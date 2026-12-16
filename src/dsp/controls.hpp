// Suite 5153 — control snapshot passed from the UI/host to the DSP engine.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace s5153 {

struct Controls {
  bool power = true;
  bool hq = false;
  float inputDb = 0.0f;
  float outputDb = 0.0f;
  int channel = 2; // 0 Clean, 1 Crunch, 2 Lead

  float chGain[3] = {0.45f, 0.55f, 0.60f};
  float chVolume[3] = {0.60f, 0.50f, 0.55f};
  float ch12Bass = 0.50f;
  float ch12Mid = 0.50f;
  float ch12Treble = 0.55f;
  float ch3Bass = 0.55f;
  float ch3Mid = 0.42f;
  float ch3Treble = 0.55f;
  float presence = 0.50f;
  float resonance = 0.50f;

  bool gateOn = false;
  float gateThreshold = 0.50f;
  float gateDecay = 0.35f;
  float gateRange = 0.60f;

  bool compOn = false;
  float compInput = 0.35f;
  float compRatio = 0.45f;
  float compAttack = 0.15f;
  float compRelease = 0.30f;
  float compOutput = 0.50f;
  float compTone = 0.50f;

  bool driveOn = false;
  float drive808 = 0.28f;
  float driveTone = 0.50f;
  float driveLevel = 0.55f;

  bool cabAOn = true;
  int cabIr[2] = {0, 1};
  float cabLevel[2] = {0.0f, 0.0f};
  float cabPan[2] = {0.0f, 0.0f};
  bool cabPhase[2] = {false, false};
  bool cabBOn = false;
  bool cabAlign = true;

  bool delayOn = false;
  int delayMode = 0; // 0 Tape, 1 Analog, 2 Digital
  float delayTime = 0.38f;
  float delayFeedback = 0.42f;
  float delayTone = 0.45f;
  float delayMod = 0.20f;
  float delayMix = 0.25f; // Wet level (Aleviate "WET")
  float delayDry = 1.0f;  // Dry level (Aleviate "DRY")
  bool delaySync = false;
  int delayDiv = 1;       // 0 1/4, 1 1/8, 2 1/8., 3 1/16
  float bpm = 120.0f;

  bool reverbOn = false;
  bool reverbTrail = false;
  int reverbMode = 0; // 0 Plate, 1 Room, 2 Spring
  float reverbDecay = 0.40f;
  float reverbTone = 0.55f;
  float reverbMix = 0.28f;

  uint32_t irRevision = 0;
};

} // namespace s5153
