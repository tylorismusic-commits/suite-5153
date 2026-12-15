# Suite 5153 — voicing notes

Status: **first-pass alpha calibration**. The three channels run the real
`amp-dsp` tube/power-amp code; the numbers below are the tuning delta measured
against amp-only references, not a claim of a verified physical-amp clone.

## References

Analysis-only material in the owner's Downloads folder:

- **Kai Down — EVH 5150III Celestion Raven / AMP ONLY**: 24 NAM captures at
  48 kHz. 18 core captures are Green/Blue/Red × High/Mid/Low gain × B/D, plus
  TS9, GUPT, SVNT, SD1, WHSP and BEAN pedal variants.
- **NAM Pack 2**: `5150 EL34 Green Mid`, `Blue Mid`, `Blue High`, `Red` (the
  6L6 files are a different amp and are ignored).
- **Amped Roots 5034 Fluff** (yabridge VST3): a single high-gain EL34 voice.
  It has no Clean/Crunch channels and is queued as a secondary Lead reference
  for the next tuning pass; it was not part of this first-pass table.

The B and D suffix has no public key in Kai Down's pack. Both were rendered and
treated as two unlabelled voicing/tone variants; neither becomes a control.

None of these NAM files or Amped Roots is bundled, loaded or required at
runtime.

## Method

`tools/voicing_render.cpp` uses the same synthetic DI riff as Tre Suite's
`tre_voicing_render`. The NAM references were rendered amp-only (`--no-cab`) with
`tre_voicing_render`; Suite 5153 was rendered with `P_CAB_ON=0`. Each rendered
clip was analysed by FFT and summarised as octave-band energy relative to the
total over 63 Hz–12 kHz.

## First-pass result

Energy per octave band, dB relative to each clip's total (63 Hz–12 kHz). Lower
is not louder; the columns are normalised shape, not level.

| Band | Clean ours | Clean ref | Crunch ours | Crunch ref | Lead ours | Lead ref |
|---|---:|---:|---:|---:|---:|---:|
| 63–125 | -3.0 | -2.3 | -2.9 | -1.5 | -4.1 | -4.1 |
| 125–250 | -4.3 | -4.9 | -4.8 | -7.7 | -6.5 | -5.3 |
| 250–500 | -13.0 | -16.7 | -14.2 | -18.5 | -13.6 | -16.3 |
| 500–1k | -19.8 | -21.8 | -22.1 | -24.6 | -17.3 | -20.6 |
| 1–2k | -17.1 | -19.5 | -15.6 | -16.9 | -10.0 | -9.9 |
| 2–4k | -20.5 | -19.5 | -16.1 | -14.9 | -9.9 | -11.1 |
| 4–8k | -16.9 | -16.5 | -15.7 | -15.1 | -11.4 | -11.9 |
| 8–12k | -19.5 | -19.6 | -15.6 | -18.4 | -13.4 | -16.6 |

Reference columns:

- Clean: `NAM Pack 2 — 5150 EL34 Green Mid` (Kai Down GM-D/B was substantially
  more scooped and is kept as a second check).
- Crunch: `NAM Pack 2 — 5150 EL34 Blue Mid` (Blue High as cross-check).
- Lead: Kai Down `KD-EV53-RM-D-DIR` (RM-B as brighter cross-check).

Approximate RMS octave-band difference: Clean **1.8 dB**, Crunch **2.4 dB**,
Lead **2.0 dB** (against the references above). Crunch still has the largest
low-mid build-up and is the next tuning target.

## What changed in the first pass

- Cut low-mid build-up with post-power body/focus filters at 480–750 Hz.
- Added upper-mid/air presence so the channels sit closer to the EL34 captures.
- Kept the tube stages, passive stacks and power tables from `amp-dsp`; no new
  coupling or NFB model was added in this pass.
- Output level is kept safe in the engine; final loudness matching belongs in
  presets and the host.

Tone controls, Presence, Resonance and the 808/Gate/Comp interactions are
modelled first-pass and have not been swept against captures.

## Next pass

1. Compare Amped Roots Lead at several Gain/Low/Mid/High/Presence settings.
2. Sweep the shared Ch 1/2 and Ch 3 tone controls, Presence and Resonance.
3. Verify the 808 against the TS9 capture and the pedal-on captures.
4. Re-run the 63 Hz–12 kHz octave-band regression after any voicing change.
