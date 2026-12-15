# Suite 5153

**Version 0.1.0-alpha** · Linux x86_64 · GPL-3.0-or-later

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
plugin. The non-amp pages use Tre Suite's flat knob style.

The **Pedals** page has a Tight Gate, an 1176-style FET compressor and a TS9/808
overdrive. The **Cab** page loads two real WAV IRs with Level A/Level B blend,
Pan, Phase and Tre Suite's peak-based Auto-align. No simulated mics, no
generated IRs and no room section. **Delay + Reverb** uses the `pedal-dsp`
Tape/Analog/Digital delay and Plate/Room/Spring reverb modules.

## Defaults

- Channel 3 Lead.
- Cab on: Slot A **Metal Rhythm 1**, Slot B **I Am Ready** preloaded but off.
- Auto-align on.
- Gate, Comp, 808, Delay and Reverb off.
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

The Amp page uses cropped art from the supplied `Amp Assets.png` sheet with live
Cairo controls over the face. The clean layered plate, separate concentric
knob layers and realistic pedal/cab/time art are still to be generated. Those
replacements plug into `assets/ui/` and the panel layout without changing the
DSP or host contract.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
