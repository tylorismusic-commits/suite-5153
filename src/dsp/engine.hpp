// Suite 5153 — complete signal chain
// SPDX-License-Identifier: GPL-3.0-or-later
//
// input → gate → comp → 808 → 5153 channel → dual IR cab → delay → reverb
// Fixed 128-sample latency is reported so the cab path and the dry/cab-off
// path stay aligned in the host.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

#include "amp/engine.hpp"
#include <hdsp/biquad.hpp>
#include "dsp/cab_engine.hpp"
#include "dsp/controls.hpp"
#include "stomp/modules/delay_pedals.hpp"
#include "stomp/modules/dynamics.hpp"
#include "stomp/modules/drive808.hpp"

namespace s5153 {

struct Meters {
  float inPeakLDb = -120.0f;
  float inPeakRDb = -120.0f;
  float outPeakLDb = -120.0f;
  float outPeakRDb = -120.0f;
};

class Engine {
public:
  void prepare(float sampleRate, const std::string& resourceDir) {
    sr_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    resourceDir_ = resourceDir;
    amp_.prepare(sr_);
    gate_.prepare(sr_);
    comp_.prepare(sr_);
    compToneL_.highShelf(2600.0f, 0.0f, 0.7f, sr_);
    compToneR_.highShelf(2600.0f, 0.0f, 0.7f, sr_);
    drive_.prepare(sr_);
    tape_.prepare(sr_);
    analog_.prepare(sr_);
    digital_.prepare(sr_);
    plate_.prepare(sr_);
    room_.prepare(sr_);
    spring_.prepare(sr_);
    cab_.prepare(sr_, resourceDir_);
    latencyDelay_.reset();
    lastModeDelay_ = -1;
    lastModeReverb_ = -1;
    gainSmooth_ = 1.0f - std::exp(-1.0f / (0.010f * sr_));
    prepared_ = true;
    reset();
  }

  void reset() {
    amp_.reset();
    gate_.reset();
    comp_.reset();
    compToneL_.reset();
    compToneR_.reset();
    drive_.reset();
    tape_.reset();
    analog_.reset();
    digital_.reset();
    plate_.reset();
    room_.reset();
    spring_.reset();
    cab_.reset();
    latencyDelay_.reset();
    reverbWasOn_ = false;
    controls_ = Controls{};
    target_ = Controls{};
    primed_ = false;
    inGain_ = outGain_ = 1.0f;
    inGainTarget_ = outGainTarget_ = 1.0f;
    delayDry_ = 1.0f;
    delayDryTarget_ = 1.0f;
    delayMix_ = 0.25f;
    delayMixTarget_ = 0.25f;
  }

  bool prepared() const noexcept { return prepared_; }
  int latencySamples() const noexcept { return prepared_ ? CabEngine::kLatency : 0; }

  void setControls(const Controls& c) {
    target_ = c;
    if (!primed_) {
      controls_ = target_;
      clampControls();
      primed_ = true;
      applyControlsNow(controls_);
      snapScalars();
    }
  }

private:
  void applyControlsNow(const Controls& c) {
    controls_ = c;
    cab_.notifyRevision(c.irRevision);

    if (c.delayMode != lastModeDelay_) {
      lastModeDelay_ = c.delayMode;
      if (c.delayMode == 0) tape_.reset();
      else if (c.delayMode == 1) analog_.reset();
      else digital_.reset();
    }
    if (c.reverbMode != lastModeReverb_) {
      lastModeReverb_ = c.reverbMode;
      if (c.reverbMode == 0) plate_.reset();
      else if (c.reverbMode == 1) room_.reset();
      else spring_.reset();
      reverbWasOn_ = false;
    }

    // Gate / comp / 808.
    stomp::modules::GatePedalControls gc;
    gc.threshold = c.gateThreshold;
    gc.decay = c.gateDecay;
    gc.range = c.gateRange;
    gc.link = 1.0f;
    gate_.setControls(gc, false);

    stomp::modules::FetCompControls cc;
    cc.input = c.compInput;
    cc.ratio = c.compRatio;
    cc.attack = c.compAttack;
    cc.release = c.compRelease;
    cc.output = c.compOutput;
    comp_.setControls(cc);
    {
      const float toneDb = (c.compTone - 0.5f) * 18.0f; // +/-9 dB high shelf
      compToneL_.highShelf(2600.0f, toneDb, 0.7f, sr_);
      compToneR_.highShelf(2600.0f, toneDb, 0.7f, sr_);
    }

    stomp::modules::Drive808Controls dc;
    dc.drive = c.drive808;
    dc.tone = c.driveTone;
    dc.level = c.driveLevel;
    drive_.setControls(dc);

    // Delay. BPM sync replaces the free Time knob with a musical division of
    // the host/manual tempo; the Time knob remains live as the free fallback.
    float delayTime = std::clamp(c.delayTime, 0.0f, 1.0f);
    if (c.delaySync) {
      static constexpr float kBeats[4] = {1.0f, 0.5f, 0.75f, 0.25f};
      const float bpm = std::clamp(c.bpm, 20.0f, 400.0f);
      const float ms = (60000.0f / bpm) *
                       kBeats[std::clamp(c.delayDiv, 0, 3)];
      delayTime = std::clamp((ms - 20.0f) / 980.0f, 0.0f, 1.0f);
    }
    stomp::modules::TapeEchoControls tc;
    tc.time = delayTime;
    tc.feedback = c.delayFeedback;
    tc.wow = c.delayMod;
    tc.tone = c.delayTone;
    tc.mix = 1.0f;  // engine runs the delay fully wet, then applies Wet/Dry
    tape_.setControls(tc);
    stomp::modules::AnalogDelayControls ac;
    ac.time = delayTime;
    ac.feedback = c.delayFeedback;
    ac.tone = c.delayTone;
    ac.mix = 1.0f;
    analog_.setControls(ac);
    stomp::modules::DigitalDelayControls dc2;
    dc2.time = delayTime;
    dc2.feedback = c.delayFeedback;
    dc2.tone = c.delayTone;
    dc2.mix = 1.0f;
    digital_.setControls(dc2);

    // Reverb.
    stomp::modules::PlateReverbControls pc;
    pc.decay = c.reverbDecay;
    pc.tone = c.reverbTone;
    pc.mix = c.reverbMix;
    plate_.setControls(pc);
    stomp::modules::RoomReverbControls rc;
    rc.decay = c.reverbDecay;
    rc.tone = c.reverbTone;
    rc.mix = c.reverbMix;
    room_.setControls(rc);
    stomp::modules::SpringReverbControls sc;
    sc.decay = c.reverbDecay;
    sc.tone = c.reverbTone;
    sc.mix = c.reverbMix;
    spring_.setControls(sc);

    // Amp channel.
    const int ch = std::clamp(c.channel, 0, 2);
    amp::Controls a;
    a.amp = ch == 0 ? amp::AmpId::Clean5153
                    : (ch == 1 ? amp::AmpId::Crunch5153
                               : amp::AmpId::Lead5153);
    a.bypass = false;
    a.cabBypass = true;
    a.bright = false;
    a.hq = c.hq;
    a.inputDb = 0.0f;
    a.gain = c.chGain[ch];
    if (ch < 2) {
      a.bass = c.ch12Bass;
      a.mid = c.ch12Mid;
      a.treble = c.ch12Treble;
    } else {
      a.bass = c.ch3Bass;
      a.mid = c.ch3Mid;
      a.treble = c.ch3Treble;
    }
    a.presence = c.presence;
    a.resonance = c.resonance;
    a.master = c.chVolume[ch];
    a.output = 0.5f;
    amp_.setControls(a);

    // Cab.
    CabSettings cs;
    cs.aOn = c.cabAOn;
    for (int s = 0; s < 2; ++s) {
      cs.ir[s] = c.cabIr[s];
      cs.levelDb[s] = c.cabLevel[s];
      cs.pan[s] = c.cabPan[s];
      cs.phase[s] = c.cabPhase[s];
    }
    cs.bOn = c.cabBOn;
    cs.align = c.cabAlign;
    cab_.setConfig(cs);
  }

  static void approach(float& cur, float target, float alpha) noexcept {
    cur += (target - cur) * alpha;
  }
  static float nextApproach(float& cur, float target, float alpha) noexcept {
    cur += (target - cur) * alpha;
    return cur;
  }

  void snapScalars() noexcept {
    inGainTarget_ = dbToGain(controls_.inputDb);
    outGainTarget_ = dbToGain(controls_.outputDb);
    delayDryTarget_ = controls_.delayDry;
    delayMixTarget_ = controls_.delayMix;
    inGain_ = inGainTarget_;
    outGain_ = outGainTarget_;
    delayDry_ = delayDryTarget_;
    delayMix_ = delayMixTarget_;
  }

  void advanceControls(int frames) noexcept {
    if (!primed_) {
      controls_ = target_;
      clampControls();
      primed_ = true;
      applyControlsNow(controls_);
      snapScalars();
      return;
    }
    // Short per-chunk glide (~15 ms) keeps every pot smooth even for modules
    // whose own controls are not internally smoothed (amp tone stack,
    // compressor, gate, delay wet/dry, ...).  Discrete switches and model
    // pickers take effect immediately.
    const float sec = static_cast<float>(std::max(1, frames)) / sr_;
    const float a = 1.0f - std::exp(-sec / 0.015f);
    Controls& c = controls_;
    const Controls& t = target_;
    approach(c.inputDb, t.inputDb, a);
    approach(c.outputDb, t.outputDb, a);
    for (int i = 0; i < 3; ++i) {
      approach(c.chGain[i], t.chGain[i], a);
      approach(c.chVolume[i], t.chVolume[i], a);
    }
    approach(c.ch12Bass, t.ch12Bass, a);
    approach(c.ch12Mid, t.ch12Mid, a);
    approach(c.ch12Treble, t.ch12Treble, a);
    approach(c.ch3Bass, t.ch3Bass, a);
    approach(c.ch3Mid, t.ch3Mid, a);
    approach(c.ch3Treble, t.ch3Treble, a);
    approach(c.presence, t.presence, a);
    approach(c.resonance, t.resonance, a);
    approach(c.gateThreshold, t.gateThreshold, a);
    approach(c.gateDecay, t.gateDecay, a);
    approach(c.gateRange, t.gateRange, a);
    approach(c.compInput, t.compInput, a);
    approach(c.compRatio, t.compRatio, a);
    approach(c.compAttack, t.compAttack, a);
    approach(c.compRelease, t.compRelease, a);
    approach(c.compOutput, t.compOutput, a);
    approach(c.compTone, t.compTone, a);
    approach(c.drive808, t.drive808, a);
    approach(c.driveTone, t.driveTone, a);
    approach(c.driveLevel, t.driveLevel, a);
    for (int i = 0; i < 2; ++i) {
      approach(c.cabLevel[i], t.cabLevel[i], a);
      approach(c.cabPan[i], t.cabPan[i], a);
    }
    approach(c.delayTime, t.delayTime, a);
    approach(c.delayFeedback, t.delayFeedback, a);
    approach(c.delayTone, t.delayTone, a);
    approach(c.delayMod, t.delayMod, a);
    approach(c.delayMix, t.delayMix, a);
    approach(c.delayDry, t.delayDry, a);
    approach(c.bpm, t.bpm, a);
    approach(c.reverbDecay, t.reverbDecay, a);
    approach(c.reverbTone, t.reverbTone, a);
    approach(c.reverbMix, t.reverbMix, a);
    // Discrete / mode controls.
    c.power = t.power;
    c.hq = t.hq;
    c.channel = t.channel;
    c.gateOn = t.gateOn;
    c.compOn = t.compOn;
    c.driveOn = t.driveOn;
    c.cabAOn = t.cabAOn;
    c.cabBOn = t.cabBOn;
    c.cabAlign = t.cabAlign;
    c.delayOn = t.delayOn;
    c.delayMode = t.delayMode;
    c.delaySync = t.delaySync;
    c.delayDiv = t.delayDiv;
    c.reverbOn = t.reverbOn;
    c.reverbTrail = t.reverbTrail;
    c.reverbMode = t.reverbMode;
    c.irRevision = t.irRevision;
    for (int i = 0; i < 2; ++i) {
      c.cabIr[i] = t.cabIr[i];
      c.cabPhase[i] = t.cabPhase[i];
    }
    clampControls();
    applyControlsNow(controls_);
    inGainTarget_ = dbToGain(controls_.inputDb);
    outGainTarget_ = dbToGain(controls_.outputDb);
    delayDryTarget_ = controls_.delayDry;
    delayMixTarget_ = controls_.delayMix;
  }

  void processChunk(float* left, float* right, int frames, float& inPeakL,
                    float& inPeakR, float& outPeakL, float& outPeakR) noexcept {
    const bool power = controls_.power;
    for (int i = 0; i < frames; ++i) {
      const float rawL = left[i];
      const float rawR = right[i];
      inPeakL = std::max(inPeakL, std::fabs(rawL));
      inPeakR = std::max(inPeakR, std::fabs(rawR));
      const float gainIn = nextApproach(inGain_, inGainTarget_, gainSmooth_);
      if (!power) {
        reverbWasOn_ = false;
        float dl = rawL;
        float dr = rawR;
        latencyDelay_.process(dl, dr);
        left[i] = dl;
        right[i] = dr;
        outPeakL = std::max(outPeakL, std::fabs(dl));
        outPeakR = std::max(outPeakR, std::fabs(dr));
        continue;
      }
      float l = rawL * gainIn;
      float r = rawR * gainIn;
      if (controls_.gateOn) gate_.process(l, r);
      if (controls_.compOn) {
        comp_.process(l, r);
        l = compToneL_.process(l);
        r = compToneR_.process(r);
      }
      if (controls_.driveOn) drive_.process(l, r);
      left[i] = l;
      right[i] = r;
    }

    if (power) {
      amp_.process(left, right, frames, nullptr);
      const bool cabSound = cab_.active();
      for (int i = 0; i < frames; ++i) {
        float l = left[i];
        float r = right[i];
        if (cabSound) {
          cab_.process(l, r);
        } else {
          latencyDelay_.process(l, r);
        }
        const float dryLevel =
            nextApproach(delayDry_, delayDryTarget_, gainSmooth_);
        const float wetLevel =
            nextApproach(delayMix_, delayMixTarget_, gainSmooth_);
        if (controls_.delayOn) {
          const float dryL = l, dryR = r;
          float wetL = l, wetR = r;
          if (controls_.delayMode == 0) tape_.process(wetL, wetR);
          else if (controls_.delayMode == 1) analog_.process(wetL, wetR);
          else digital_.process(wetL, wetR);
          l = dryL * dryLevel + wetL * wetLevel;
          r = dryR * dryLevel + wetR * wetLevel;
        }
        if (controls_.reverbOn) {
          if (controls_.reverbMode == 0) plate_.process(l, r);
          else if (controls_.reverbMode == 1) room_.process(l, r);
          else spring_.process(l, r);
          reverbWasOn_ = true;
        } else if (controls_.reverbTrail && reverbWasOn_) {
          const float dryL = l, dryR = r;
          float tailL = 0.0f, tailR = 0.0f;
          if (controls_.reverbMode == 0) plate_.process(tailL, tailR);
          else if (controls_.reverbMode == 1) room_.process(tailL, tailR);
          else spring_.process(tailL, tailR);
          l = dryL + tailL;
          r = dryR + tailR;
        } else {
          reverbWasOn_ = false;
        }
        const float gainOut = nextApproach(outGain_, outGainTarget_, gainSmooth_);
        l *= gainOut;
        r *= gainOut;
        left[i] = std::clamp(l, -4.0f, 4.0f);
        right[i] = std::clamp(r, -4.0f, 4.0f);
        outPeakL = std::max(outPeakL, std::fabs(left[i]));
        outPeakR = std::max(outPeakR, std::fabs(right[i]));
      }
    }
  }

public:
  void process(float* left, float* right, int frames, Meters* meters = nullptr) {
    if (!left || !right || frames <= 0 || !prepared_) return;
    float inPeakL = 0.0f, inPeakR = 0.0f, outPeakL = 0.0f, outPeakR = 0.0f;
    constexpr int kChunk = 32;
    int pos = 0;
    while (pos < frames) {
      const int n = std::min(kChunk, frames - pos);
      advanceControls(n);
      processChunk(left + pos, right + pos, n, inPeakL, inPeakR, outPeakL,
                   outPeakR);
      pos += n;
    }
    if (meters) {
      meters->inPeakLDb = toDb(inPeakL);
      meters->inPeakRDb = toDb(inPeakR);
      meters->outPeakLDb = toDb(outPeakL);
      meters->outPeakRDb = toDb(outPeakR);
    }
  }

private:
  struct LatencyDelay {
    static constexpr int kSize = CabEngine::kLatency;
    float l[kSize] = {};
    float r[kSize] = {};
    int pos = 0;
    void reset() {
      std::fill(std::begin(l), std::end(l), 0.0f);
      std::fill(std::begin(r), std::end(r), 0.0f);
      pos = 0;
    }
    void process(float& xl, float& xr) noexcept {
      const float ol = l[pos];
      const float orr = r[pos];
      l[pos] = xl;
      r[pos] = xr;
      pos = (pos + 1) % kSize;
      xl = ol;
      xr = orr;
    }
  };

  static float dbToGain(float db) noexcept {
    return std::pow(10.0f, std::clamp(db, -60.0f, 24.0f) * 0.05f);
  }
  static float toDb(float peak) noexcept {
    return peak > 1.0e-6f ? 20.0f * std::log10(peak) : -120.0f;
  }
  void clampControls() noexcept {
    Controls& c = controls_;
    c.channel = std::clamp(c.channel, 0, 2);
    c.delayMode = std::clamp(c.delayMode, 0, 2);
    c.reverbMode = std::clamp(c.reverbMode, 0, 2);
  }

  float sr_ = 48000.0f;
  std::string resourceDir_;
  bool prepared_ = false;
  Controls controls_;
  Controls target_;
  bool primed_ = false;
  float gainSmooth_ = 0.002f;
  float inGain_ = 1.0f, outGain_ = 1.0f;
  float inGainTarget_ = 1.0f, outGainTarget_ = 1.0f;
  float delayDry_ = 1.0f, delayDryTarget_ = 1.0f;
  float delayMix_ = 0.25f, delayMixTarget_ = 0.25f;
  bool reverbWasOn_ = false;
  int lastModeDelay_ = -1;
  int lastModeReverb_ = -1;

  amp::Engine amp_;
  stomp::modules::GatePedal gate_;
  stomp::modules::FetComp comp_;
  hdsp::Biquad compToneL_;
  hdsp::Biquad compToneR_;
  stomp::modules::Drive808 drive_;
  CabEngine cab_;
  LatencyDelay latencyDelay_;

  stomp::modules::TapeEcho tape_;
  stomp::modules::AnalogDelay analog_;
  stomp::modules::DigitalDelay digital_;
  stomp::modules::PlateReverb plate_;
  stomp::modules::RoomReverb room_;
  stomp::modules::SpringReverb spring_;
};

} // namespace s5153
