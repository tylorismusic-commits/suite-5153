# Changelog

## 0.1.0-alpha.1 — 2027-01-01

- Added macOS universal builds: Cocoa host for the Suite 5153 editor, CLAP
  bundle, VST3 and AUv2 projections, and a self-contained resources/dylib
  layout. Linux CLAP + VST3 + standalone + LV2 builds are unchanged.

## 0.1.0-alpha — 2026-12-14

Initial working alpha.

- Smooth potentiometer response across the whole amp sim: amp Biquad filters
  and the passive tone stack glide their coefficients per sample, the
  compressor and gate pedals smooth their control targets, and the engine
  ramps every continuous control (including input/output trim, delay
  wet/dry, drive and cab levels) with per-chunk and per-sample smoothing, so
  turning Gain, Low/Mid/High, Presence, Resonance, Comp, Gate, 808 and
  delay/reverb controls no longer zips or scratches.

- Single 5150III EL34 50W-style amp in `amp-dsp`: Clean, Crunch and Lead.
- Ch 1/2 share one Gain shaft and one Volume shaft whose target and position
  follow the active channel (or last-selected 1/2 channel while Ch 3 is active);
  shared Low/Mid/High; Ch 3 independent Gain/Low/Mid/High/Volume; global
  Presence and rear Resonance.
- Face SELECT buttons and channel LEDs aligned to the amp face; power jewel
  follows plugin power. No selected-knob ring; non-amp pages use Tre Suite's
  flat knob style.
- `pedal-dsp` Gate → Comp → 808 chain.
- Dual real-IR cab loader: TK Signature pack + nine CC0 Jester Dyne cabinets,
  Metal Rhythm 1 default, I Am Ready preloaded in Slot B, Level/Pan/Phase and
  peak-based Auto-align.
- Aleviate Delay + Reverb page: Reverb/Decay, Feedback/Time, Wet/Dry and
  Reverb/Delay footswitches. DSP uses fixed Tape delay and Plate reverb
  voicings; Wet and Dry are independent controls.
- Delay Sync with 1/4, 1/8, 1/8., 1/16 divisions, host-tempo following through
  CLAP transport (VST3 inherits it), manual BPM fallback, and a separate
  Reverb Trail toggle that lets the tail decay after reverb bypass. All are
  host parameters, available for automation and MIDI mapping.
- Cab page has independent CAB A and CAB B bypass footswitches (no Slot B On
  pill), with the switches placed higher on the pedal body.
- TS808 overdrive card now uses the supplied green pedal art with the floating
  top knobs cropped away, live black knobs on the three sockets, a live red
  status LED and the baked metal footswitch as the bypass target. The black
  knobs use the supplied `IMG_1059` asset with an 88px transparent canvas,
  fitted to the centre of each 11-dot socket ring so the rim never clips and
  the tick dots stay visible.
- Gate and Compressor cards use the supplied NS-2 and CS-3 pedal bodies with
  the shared Boss knob as live knob art. Comp maps Level/Tone/Attack/Sustain,
  adding `Comp Tone` as a ±9 dB pre-amp high-shelf; Gate maps
  Threshold/Decay with the input meter driving the REDUCTION LED. Both use
  their baked footswitches as bypass targets and overlaid live red status LEDs.
  Controls absent from the new pedal faces are retained as hidden parameters.
- Delay + Reverb card uses the supplied Aleviate body and matching knob art,
  replacing the placeholder face; all six knobs and both footswitch targets
  follow the baked control-panel layout.
- Boss knobs are split into a fixed shaded body and a rotating pointer/tab
  overlay so the baked specular highlight no longer orbits and makes the knob
  look wobbly while turning.
- Aleviate footswitches moved to the lower body panel beneath the baked
  REVERB/DELAY LED lenses; the lenses stay visible and glow live when their
  effects are engaged.
- X11 editors no longer call `XSetInputFocus` on button press (there is no
  text entry to focus), and the plugin/standalone windows pin an explicit arrow
  cursor, avoiding hidden-pointer and focus issues on XWayland compositors.
- Realistic raster controls: chicken-head amp knobs, brushed-silver knobs,
  silver pedal-button switches, and a fictional IR-loader pedal whose screen
  shows the two loaded IR names and opens the browser when clicked.
- Smooth knob dragging: 2 px dead-zone, incremental (Shift-smooth) deltas,
  double-click reset only after clean clicks, cached background/art/sprites
  and a fast editor redraw cadence while dragging.
- Face SELECT buttons aligned to the physical switches; live channel LEDs
  (Green Clean, Blue Crunch, Red Lead); unused second Ch 3 lens removed; power
  jewel aligned inside its metal ring.
- 1600×1000 Cairo/X11 editor with Amp, Pedals, Cab and Delay + Reverb pages.
- Formats: CLAP, VST3 (via clap-wrapper), LV2 + X11 UI, standalone.
- User IR import by drag-and-drop into `$XDG_DATA_HOME/Suite5153/IRs`.
- 63 host parameters (hidden last-1/2 UI memory plus fixed internal tone/mode
  settings); CLAP and LV2 state save/restore.
- Fixed 128-sample reporting latency for cab/dry alignment.
- First-pass voicing calibrated against Kai Down and NAM Pack 2 EL34 amp-only
  references; see `docs/voicing.md`.

Known alpha gaps: final layered UI art, user preset browser, MIDI, tuner,
per-control reference sweeps and broader real-world hosting validation.
