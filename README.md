# Suite 5153

**Version 0.1.0-alpha.1** · Linux x86_64, macOS universal · GPL-3.0-or-later

A single-amp guitar plugin built around a three-channel 5150III EL34 50W-style
model. It uses the shared `amp-dsp` and `pedal-dsp` trees for the amp, pedals
and time effects, with a 1600×1000 Tre Suite-style editor and a stripped-down
dual real-IR cab page.

![Suite 5153 — Amp page](docs/suite-5153-amp.png)

## Signal path

```text
input trim → Gate → Comp → 808 → 5153 channel
           → dual IR cab → Delay → Reverb → output trim
```

The **Amp** page has Clean, Crunch and Lead channels. Ch 1/2 share Low, Mid and
High and have independent Gain and Volume values; the Gain and Volume positions
each use one physical knob whose displayed position and target follow the active
channel. While Ch 3 is selected, those two knobs stay attached to whichever 1/2
channel was selected most recently. Ch 3 has independent Gain, Low, Mid, High
and Volume. Presence is global on the front panel; Resonance is the global
rear-panel control. The face SELECT buttons and LED colours match the amp
(Green = Clean, Blue = Crunch, Red = Lead), and the power jewel lights with the
plugin. The amp face uses the supplied chicken-head knob art; all other knobs
use the supplied brushed-silver knob art with Tre Suite's flat-knob track/value
arc and label placement.

The **Pedals** page has a Tight Gate, an 1176-style FET compressor and a
TS9/808 overdrive. Gate and Comp use the supplied NS-2 and CS-3 pedal bodies
with live Boss knobs (Threshold/Decay and Level/Tone/Attack/Sustain), live red
status/reduction LEDs and their baked footswitches as bypass targets. The Boss
knob is split into a fixed shaded body and rotating indicator so its specular
highlight stays still as the knob turns. Comp's Tone is a real pre-amp
high-shelf (±9 dB at 2.6 kHz) available as a host parameter. The 808 uses the supplied green TS808 pedal art (floating top knobs
cropped off) with live black knobs on its three sockets, a live red status LED
and its baked metal footswitch as the bypass target. The **Cab** page is a
fictional IR-loader pedal: the screen shows the loaded Slot A and Slot B IR
names, and clicking either name opens the IR browser. Its body holds
Level A/Pan A/Level B/Pan B, the Phase A/Phase B/Auto-align pills and one
bypass footswitch for each cab: **CAB A** and **CAB B**. The load still supports
two real WAV IRs, Level blend, Pan, Phase and Tre Suite's peak-based Auto-align,
with no simulated mics, generated IRs or room section.

**Delay + Reverb** is the **Aleviate** pedal: Reverb and Decay on the left,
Feedback and Time in the middle, Wet and Dry on the right, and Reverb/Delay
footswitches below. The underlying `pedal-dsp` delay and reverb engines run
fixed Tape/Plate voicings through those six controls. Above the pedal is a
host-parameter utility strip:

- **DELAY SYNC** locks the delay to the musical division shown on the adjacent
  buttons (1/4, 1/8, 1/8., 1/16).
- **BPM** follows host transport tempo when the host supplies it (CLAP, VST3,
  LV2), otherwise it is a manual-tempo knob; a small HOST/MANUAL tag shows
  which is in use.
- **REVERB TRAIL** is a separate toggle. With it enabled, switching Reverb off
  lets the reverb tail decay through the wet tank instead of hard-cutting.

All three controls and the BPM knob are ordinary parameters, so they can be
automated and MIDI-mapped in the host. The Aleviate face uses the supplied
pedal body and matching knob art, with live knobs on all six positions. The
baked Reverb and Delay LED lenses stay visible above the pedal-button
footswitches and light up when their effect is engaged.

## Defaults

- Channel 3 Lead.
- Cab A on with **Metal Rhythm 1**; Cab B off but preloaded with **I Am Ready**.
  The CAB A and CAB B footswitches are independent cab bypasses.
- Auto-align on.
- Gate, Comp, 808, Delay and Reverb off. Delay defaults to Wet 25% / Dry 100%,
  free time 392 ms, Sync off; Reverb defaults to 28%, Decay 40%, Trail off.
- HQ 4× power-amp oversampling off (2× is the default).
- Plugin latency is a fixed 128 samples so the cab and dry paths stay aligned.

## IR library

The cab page ships with real IRs only:

- **TK Signature IR Pack 1** — nine custom IRs supplied by the project owner
  (`Metal Rhythm 1`, `I Am Ready`, `Metal Rhythm 2`, `Intended for Cleans`,
  `Pop Punk Rhythm 1`, `Marshally 1/2`, `Solo-Leads 1/2`).
- **CC0 Jester Dyne cabinets** — nine real cabs from Jester's Brutal Pack 1.0
  and Jester's Emerald Pack 1.0: DV77, Greenback, Rockdriver and V30 variants,
  each with its three 48 kHz/96 kHz captures.

Drop a WAV anywhere on the editor to add it to the User IR library
(`$XDG_DATA_HOME/Suite5153/IRs`). TK's 44.1 kHz/24-bit/stereo files and the
Jester 48/96 kHz files are resampled to the host rate, folded to mono, trimmed
to a 140 ms tail and normalised at 1 kHz.

See [assets/irs/README.md](assets/irs/README.md).

## Knob interaction

Knobs use a vertical click-drag: drag up to increase, down to decrease. A 2 px
dead-zone absorbs click jitter, Shift slows tracking for fine moves, and a
double-click resets only after two clean clicks (dragging never arms a reset).
The editor redraws at display rate during drags and caches its ambient
background, pre-scaled art and per-radius silver knob sprites, so the pointer
tracks the mouse without the old frame-time stutter.

## Download and install

Prebuilt Linux x86_64 archives are available from the
[GitHub Releases](https://github.com/tylorismusic-commits/suite-5153/releases)
page and from Gumroad. Extract the archive and run the included installer:

```sh
tar xzf suite-5153-0.1.0-alpha-linux-x86_64.tar.gz
cd suite-5153-0.1.0-alpha
./install.sh
```

The complete corresponding source is published on GitHub and as a source
archive alongside the binaries.

## Build

Requires CMake 3.16+, a C++17 compiler, Cairo, FreeType, X11, FFTW3F,
libsamplerate, LV2 and lilv (for the LV2 host test). CLAP, clap-wrapper and the
VST3 SDK are submodules.

```sh
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Build outputs:

```text
build/Suite5153                         standalone
build/clap/Suite5153.clap               CLAP
build/clap/Suite5153.clap.resources     fonts, UI art, IRs
build/vst3/Suite5153.vst3               VST3 wrapper (loads the CLAP)
build/lv2/Suite5153.lv2                 LV2 + X11 UI
```

Install for the current user:

```sh
./install.sh
```

This installs the CLAP, VST3, LV2 and standalone copies into `~/.clap`,
`~/.vst3/tylorismusic`, `~/.lv2` and `~/.local/bin`. The VST3 is a wrapper
around the CLAP, so both must be installed together.

Render the UI pages without a host:

```sh
./build/s5153_ui_preview assets docs
```

Render an amp-only riff for voicing comparisons:

```sh
./build/s5153_voicing_render assets /tmp/lead.wav lead
```

## Sound calibration

The first-pass voicing was checked against amp-only captures from:

- Kai Down's `EVH 5150III Celestion Raven` AMP ONLY pack (24 captures at
  48 kHz, 3 channels × low/mid/high gain plus pedal variants), and
- `NAM Pack 2` EL34 captures (Green Mid, Blue Mid/High, Red).
- Amped Roots 5034 Fluff (installed) is queued as a secondary Lead-channel
  reference for the next tuning pass.

The captures remain in the owner's Downloads folder and are never bundled or
loaded by the plugin. The B/D suffix in the Kai Down filenames is undocumented;
both variants were measured as unlabeled references rather than exposed as
controls. Amped Roots' 5150III EL34 model is a single high-gain voice, so it is
useful for the Lead channel, not as a Clean/Crunch reference.

This is an alpha: the channels are calibrated first-pass approximations, not a
verified sample-for-sample clone. See [docs/voicing.md](docs/voicing.md).

## UI art status

Current raster assets are documented in [assets/ui/README.md](assets/ui/README.md):

- Amp face from `Amp Assets.png`, with the unused Ch 3 upper lens and old LED
  lenses cleaned out of the plate.
- New amp knobs from `IMG_1060.WEBP`.
- Brushed-silver knobs from `Less shiny knob.webp` for every non-amp control.
- Silver pedal buttons from `Pedal Button.WEBP`.
- Fictional IR-loader pedal from `IMG_1056.WEBP`.
- TS808 overdrive pedal body and matching live black knobs from `IMG_1058.WEBP`.
- NS-2 Gate and CS-3 Compressor pedal bodies from `Gate.webp` and
  `Compressor.webp`, sharing the supplied `Boss Knob.webp` live knob art (a
  fixed shaded body plus rotating pointer layer).
- Aleviate Delay + Reverb pedal body from `Aleviate.webp` and matching live
  knobs from `Aleviate Knob.webp`.

The Aleviate reference photo (`IMG_1065.WEBP`) is a layout guide only and is
not shipped. Clean layered amp art and any future owner-supplied pedal art can
replace `assets/ui/` files without changing the DSP or host contract.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
