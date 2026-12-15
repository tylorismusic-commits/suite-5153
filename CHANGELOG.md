# Changelog

## 0.1.0-alpha — 2026-12-14

Initial working alpha.

- Single 5150III EL34 50W-style amp in `amp-dsp`: Clean, Crunch and Lead.
- Ch 1/2 dual-concentric Gain/Volume, shared Low/Mid/High; Ch 3 independent
  Gain/Low/Mid/High/Volume; global Presence and rear Resonance.
- `pedal-dsp` Gate → Comp → 808 chain.
- Dual real-IR cab loader: TK Signature pack + nine CC0 Jester Dyne cabinets,
  Metal Rhythm 1 default, I Am Ready preloaded in Slot B, Level/Pan/Phase and
  peak-based Auto-align.
- `pedal-dsp` Tape/Analog/Digital delay and Plate/Room/Spring reverb.
- 1600×1000 Cairo/X11 editor with Amp, Pedals, Cab and Delay + Reverb pages.
- Formats: CLAP, VST3 (via clap-wrapper), LV2 + X11 UI, standalone.
- User IR import by drag-and-drop into `$XDG_DATA_HOME/Suite5153/IRs`.
- 56 host parameters; CLAP and LV2 state save/restore.
- Fixed 128-sample reporting latency for cab/dry alignment.
- First-pass voicing calibrated against Kai Down and NAM Pack 2 EL34 amp-only
  references; see `docs/voicing.md`.

Known alpha gaps: final layered UI art, user preset browser, MIDI, tuner,
per-control reference sweeps and broader real-world hosting validation.
