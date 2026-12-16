# Suite 5153 UI assets

The source art is supplied by the project owner. Raster assets are RGBA PNGs;
Cairo composites and rotates them at runtime.

| File | Source | Processing |
|---|---|---|
| `amp/head.png` | `Amp Assets.png` — generated 5150III-style head sheet | Cropped to `(25,311)-(1127,716)`. The unused upper lens beside the Ch 3 SELECT switch and the baked LED lenses were inpainted to clean brushed gold so live LEDs can be drawn over them. |
| `amp/knob.png` | `IMG_1060.WEBP` — new chicken-head knob | Rotated so the pointer is at 12 o'clock, cropped to a centred 256×256 sprite, pivot `(128,128)`. |
| `controls/knob_silver.png` | `Less shiny knob.webp` — brushed-silver knob | Pointer rotated to 12 o'clock, centred 256×256 sprite, pivot `(128,128)`. Used by every non-amp knob with Tre Suite-style track/value arc and labels. |
| `controls/pedal_button.png` | `Pedal Button.WEBP` — silver stomp switch | Tight crop, centred 256×256 sprite. Used for Gate, Comp, 808, Cab, Reverb and Delay footswitches. |
| `cab/ir_pedal.png` | `IMG_1056.WEBP` — fictional IR-loader pedal | Original 1152×864 RGBA geometry. The live display is overlaid at source `(345,182)-(804,246)`; the name rows open the IR browser. |

The Sonicake Levitate photo (`IMG_1065.WEBP`) is a layout reference only. It is
not shipped. The current Delay + Reverb pedal face is drawn as a placeholder in
`src/ui/panel.cpp` using the same six-knob, two-footswitch arrangement until
clean Levitate assets are supplied.

`Amp Assets.png` source-derived files are no longer used separately for the
face SELECT buttons or channel LEDs; those are now composited directly from the
face-plate positions.
