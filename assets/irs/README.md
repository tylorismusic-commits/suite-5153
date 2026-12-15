# Suite 5153 impulse responses

Only real cabinet IRs ship here. There are no generated or simulated-mic IRs.

## Bundled libraries

| Folder | Source | Files | License |
|---|---|---|---|
| `tk/` | TK Signature IR Pack 1, supplied by the project owner | 9 WAVs, 44.1 kHz / 24-bit; mostly stereo, 1 s, `Pop Punk Rhythm 1` mono 4096 taps, `I Am Ready` 0.45 s | Supplied custom pack; not redistributed separately |
| `jester/` | Jester's Brutal Pack 1.0 and Jester's Emerald Pack 1.0 by Bastian Karschewski / Jester Dyne Productions | 9 cabinets × 57 / 121 / blend variants, 48 kHz and 96 kHz, 24-bit mono, 4096/8192 taps | CC0-1.0 |

Jester source: <https://jester-dyne-productions.com>

The Jester manifests are kept beside the WAVs and record the original file
names, speaker/microphone notes and the CC0 dedication. The nine cabinets are
V30, Greenback, Rockdriver and DV77 variants. The per-cabinet `121` file is the
second capture supplied in the pack (some are in fact a different microphone or
a blend); the original manifest is authoritative.

## Loader behaviour

- Decodes 16/24/32-bit PCM and float32 WAV.
- Accepts mono or stereo; folds stereo to mono.
- Resamples 44.1/48/96 kHz to the host rate with libsamplerate's sinc converter.
- Keeps a 140 ms tail at 48 kHz (bounded by the partitioned convolver), with a
  64-sample fade if a file is longer.
- Normalises each IR to unity at 1 kHz so A/B levels compare predictably.
- Auto-align computes the absolute peak of each loaded IR and delays the
  earlier IR so both transients line up.

The TK files' energy is effectively contained in their first 4096 samples at
44.1 kHz; the longer tail is decay/noise below the useful level.

## Library order

The built-in order is stable and matches the parameter defaults:

1. `Metal Rhythm 1` (index 0)
2. `I Am Ready` (index 1)
3. Remaining TK IRs, alphabetical
4. Jester cabinets, alphabetical, each 57 → 121 → blend
5. User IRs from `$XDG_DATA_HOME/Suite5153/IRs`, alphabetical

Slot A defaults to Metal Rhythm 1, slot B to I Am Ready, with slot B off.

## Not bundled

TONE3000 files, the Kai Down NAM capture packs, Amped Roots and any generated
IRs are not in this repository and are never redistributed by Suite 5153.
