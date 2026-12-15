// Suite 5153 — low-latency partitioned convolution
// Adapted from Tre Suite (GPL-3.0-or-later).
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mono uniform-partitioned convolution for cab IRs.  Input is accumulated in
// 128-sample blocks; the impulse is split into 128-tap partitions and convolved
// through a frequency-domain delay line.  Latency is one block (128 samples at
// 48 kHz, ~2.7 ms) and is reported so the host can compensate it.  A direct-FIR
// path remains for zero-latency/very short IRs.

#pragma once

#include <algorithm>
#include <complex>
#include <cstddef>
#include <vector>

#include <fftw3.h>

namespace s5153::cab {

class PartitionedConvolver {
public:
  static constexpr int kBlock = 128;
  static constexpr int kFft = 2 * kBlock;
  static constexpr int kBins = kFft / 2 + 1;
  static constexpr int kMaxParts = 96;
  static constexpr int kMaxTaps = kBlock * kMaxParts;

  PartitionedConvolver() = default;
  ~PartitionedConvolver() { release(); }

  PartitionedConvolver(const PartitionedConvolver&) = delete;
  PartitionedConvolver& operator=(const PartitionedConvolver&) = delete;

  void prepare() {
    if (fwdPlan_) return;
    time_.assign(static_cast<std::size_t>(kFft), 0.0f);
    out_.assign(static_cast<std::size_t>(kFft), 0.0f);
    freq_.assign(static_cast<std::size_t>(kBins), {0.0f, 0.0f});
    inv_.assign(static_cast<std::size_t>(kBins), {0.0f, 0.0f});
    irFreq_.assign(static_cast<std::size_t>(kMaxParts) * kBins,
                   {0.0f, 0.0f});
    fdl_.assign(static_cast<std::size_t>(kMaxParts) * kBins, {0.0f, 0.0f});
    fifo_.assign(static_cast<std::size_t>(kBlock), 0.0f);
    overlap_.assign(static_cast<std::size_t>(kBlock), 0.0f);
    in_.assign(static_cast<std::size_t>(kBlock), 0.0f);

    fwdPlan_ = fftwf_plan_dft_r2c_1d(
        kFft, time_.data(), reinterpret_cast<fftwf_complex*>(freq_.data()),
        FFTW_ESTIMATE | FFTW_UNALIGNED);
    invPlan_ = fftwf_plan_dft_c2r_1d(
        kFft, reinterpret_cast<fftwf_complex*>(inv_.data()), out_.data(),
        FFTW_ESTIMATE | FFTW_UNALIGNED);
    reset();
  }

  // Not real-time safe.  h may be null/empty to clear the IR.
  void setIR(const float* h, int taps) {
    prepare();
    taps_ = 0;
    parts_ = 0;
    if (!h || taps <= 0) {
      reset();
      return;
    }
    taps_ = std::min(taps, kMaxTaps);
    parts_ = (taps_ + kBlock - 1) / kBlock;

    for (int p = 0; p < parts_; ++p) {
      std::fill(time_.begin(), time_.end(), 0.0f);
      const int start = p * kBlock;
      const int count = std::min(kBlock, std::max(0, taps_ - start));
      for (int i = 0; i < count; ++i) {
        time_[static_cast<std::size_t>(i)] =
            h[static_cast<std::size_t>(start + i)];
      }
      fftwf_execute(fwdPlan_);
      std::copy(freq_.begin(), freq_.end(),
                irFreq_.begin() + static_cast<std::size_t>(p) * kBins);
    }
    reset();
  }

  void reset() {
    std::fill(fdl_.begin(), fdl_.end(),
              std::complex<float>(0.0f, 0.0f));
    std::fill(overlap_.begin(), overlap_.end(), 0.0f);
    std::fill(fifo_.begin(), fifo_.end(), 0.0f);
    std::fill(in_.begin(), in_.end(), 0.0f);
    inCount_ = 0;
    outCount_ = 0;
    outPos_ = 0;
  }

  bool active() const noexcept { return taps_ > 0; }
  int taps() const noexcept { return taps_; }
  int latencySamples() const noexcept { return taps_ > 0 ? kBlock : 0; }

  float process(float x) noexcept {
    if (taps_ <= 0) return 0.0f;
    // Drain the previous block first so its final sample is not overwritten
    // when the current input block fills.
    float out = 0.0f;
    if (outCount_ > 0) {
      --outCount_;
      out = fifo_[static_cast<std::size_t>(outPos_++)];
    }
    in_[static_cast<std::size_t>(inCount_)] = x;
    if (++inCount_ >= kBlock) {
      inCount_ = 0;
      processBlock();
      outCount_ = kBlock;
      outPos_ = 0;
    }
    return out;
  }

private:
  void processBlock() noexcept {
    for (int i = 0; i < kBlock; ++i) {
      time_[static_cast<std::size_t>(i)] = in_[static_cast<std::size_t>(i)];
      time_[static_cast<std::size_t>(kBlock + i)] = 0.0f;
    }
    fftwf_execute(fwdPlan_);

    // Shift the frequency-domain delay line by one block.
    if (parts_ > 1) {
      std::copy_backward(fdl_.begin(),
                         fdl_.begin() + static_cast<std::size_t>(parts_ - 1) *
                                            kBins,
                         fdl_.begin() +
                             static_cast<std::size_t>(parts_) * kBins);
    }
    std::copy(freq_.begin(), freq_.end(), fdl_.begin());

    std::fill(inv_.begin(), inv_.end(), std::complex<float>(0.0f, 0.0f));
    for (int p = 0; p < parts_; ++p) {
      const auto* ir = irFreq_.data() + static_cast<std::size_t>(p) * kBins;
      const auto* in = fdl_.data() + static_cast<std::size_t>(p) * kBins;
      for (int k = 0; k < kBins; ++k) {
        inv_[static_cast<std::size_t>(k)] +=
            in[k] * ir[k];
      }
    }
    fftwf_execute(invPlan_);

    constexpr float scale = 1.0f / static_cast<float>(kFft);
    for (int i = 0; i < kBlock; ++i) {
      fifo_[static_cast<std::size_t>(i)] =
          out_[static_cast<std::size_t>(i)] * scale +
          overlap_[static_cast<std::size_t>(i)];
      overlap_[static_cast<std::size_t>(i)] =
          out_[static_cast<std::size_t>(kBlock + i)] * scale;
    }
  }

  void release() {
    if (fwdPlan_) {
      fftwf_destroy_plan(fwdPlan_);
      fwdPlan_ = nullptr;
    }
    if (invPlan_) {
      fftwf_destroy_plan(invPlan_);
      invPlan_ = nullptr;
    }
  }

  fftwf_plan fwdPlan_ = nullptr;
  fftwf_plan invPlan_ = nullptr;
  std::vector<float> time_;
  std::vector<float> out_;
  std::vector<std::complex<float>> freq_;
  std::vector<std::complex<float>> inv_;
  std::vector<std::complex<float>> irFreq_;
  std::vector<std::complex<float>> fdl_;
  std::vector<float> fifo_;
  std::vector<float> overlap_;
  std::vector<float> in_;
  int taps_ = 0;
  int parts_ = 0;
  int inCount_ = 0;
  int outCount_ = 0;
  int outPos_ = 0;
};

} // namespace tre::cab
