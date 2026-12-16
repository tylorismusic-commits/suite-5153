# Suite 5153 UI assets

The source art is supplied by the project owner. Raster assets are RGBA PNGs;
Cairo composites and rotates them at runtime.

| File | Source | Processing |
|---|---|---|
| `amp/head.png` | `Amp Assets.png` — generated 5150III-style head sheet | Cropped to `(25,311)-(1127,716)`. The unused upper lens beside the Ch 3 SELECT switch and the baked LED lenses were inpainted to clean brushed gold so live LEDs can be drawn over them. |
| `amp/knob.png` | `IMG_1060.WEBP` — new chicken-head knob | Rotated so the pointer is at 12 o'clock, cropped to a centred 256×256 sprite, pivot `(128,128)`. |
| `controls/knob_silver.png` | `Less shiny knob.webp` — brushed-silver knob | Pointer rotated to 12 o'clock, centred 256×256 sprite, pivot `(128,128)`. Used by every non-amp knob with Tre Suite-style track/value arc and labels. |
| `controls/pedal_button.png` | `Pedal Button.WEBP` — silver stomp switch | Tight crop, centred 256×256 sprite. Used for the Cab, Reverb and Delay footswitches; Gate, Comp and 808 use their baked footswitches as hit targets. |
| `cab/ir_pedal.png` | `IMG_1056.WEBP` — fictional IR-loader pedal | Original 1152×864 RGBA geometry. The live display is overlaid at source `(345,182)-(804,246)`; the name rows open the IR browser. |
| `pedals/ts808_body.png` | `IMG_1058.WEBP` — green TS808 pedal | Cropped to the pedal body `(110,250)-(720,1220)` so the floating knob row is removed; scaled to 428×680 for the Pedals page. |
| `pedals/ts808_knob.png` | `IMG_1059.WEBP` — supplied black overdrive knob | Cropped around the knob centre, scaled to an ~82 px knob inside an 88×88 transparent canvas (pointer at 12 o'clock), pivot centre, so the rim never clips. Knob centres are fitted to the 11-dot rings around each socket. Live OVERDRIVE, TONE and LEVEL knobs rotate this sprite on the three sockets; the baked red LED and metal footswitch stay in the art. |
| `pedals/gate_body.png` | `Gate.webp` — supplied NS-2 noise-suppressor body | Cropped to `(471,51)-(838,686)`; scaled to 393×680 at `(104,220)` on the Pedals page. Baked footswitch is the bypass target; live red LEDs overlay the CHECK/MUTE and REDUCTION lenses. |
| `pedals/compressor_body.png` | `Compressor.webp` — supplied CS-3 compressor body | Cropped to `(224,4)-(800,1022)`; scaled to 385×680 at `(608,220)` on the Pedals page. Baked black footswitch is the bypass target; live red LED overlays the CHECK lens. |
| `pedals/boss_knob_body.png` | `Boss Knob.webp` — supplied Boss knob | Cropped to `(164,164)-(860,860)` and scaled to a centred 256×256 sprite. The pointer line and white rim tab are removed by angular interpolation so the directional highlight on the black skirt stays fixed while the knob turns. |
| `pedals/boss_knob_pointer.png` | `Boss Knob.webp` — supplied Boss knob | The extracted pointer line and white rim tab from the same source, kept in exact registration with the body sprite. Rotates only this indicator over the fixed shaded body for Gate and Comp (Threshold/Decay and Level/Tone/Attack/Sustain). |
| `pedals/aleviate_body.png` | `Aleviate.webp` — supplied Delay + Reverb pedal body | Cropped to `(44,165)-(979,859)`; scaled to 938×696 at `(331,214)` on the Delay + Reverb page. The baked socket/label/LED layout guides the six knob targets, while the Reverb and Delay footswitches sit in the blank lower body below the baked LED lenses. |
| `pedals/aleviate_knob.png` | `Aleviate Knob.webp` — supplied Aleviate knob | Cropped to `(164,164)-(860,860)` and scaled to a centred 256×256 sprite with the pointer at 12 o'clock. Drives all six live Aleviate knobs. |

The Aleviate reference photo (`IMG_1065.WEBP`) is a layout guide only. It is
not shipped; the Delay + Reverb page now uses the supplied `Aleviate.webp`
body and `Aleviate Knob.webp` knob art above.

`Amp Assets.png` source-derived files are no longer used separately for the
face SELECT buttons or channel LEDs; those are now composited directly from the
face-plate positions.
