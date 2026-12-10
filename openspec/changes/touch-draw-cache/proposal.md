# touch-draw-cache: draw the touch pad once, move only the knob; release APKs for players

## Why

The tracker item (notes/am-race-perf/README.md) measured Auto Modellista on the Moto
Edge 20 Lite at render.scale 2: steering with the touch stick cost 2-4
flips/s and 3-5 ms p95, against nothing for a pad. simpleperf put the cost
in two places:

- **The window thread.** `nv2a_overlay_touch_draw` rebuilt the whole touch
  layer on every frame the knob moved: sinf/cosf for every outline point of
  every control, then `nv2a_overlay_list_sum` byte by byte over the whole
  list (4.7% of the UI samples), then the presenter converted every vertex
  again.
- **The Java main thread.** The APK is debuggable, so SDL's gesture
  detectors run in the interpreter with CheckJNI on every touch event.

## What changes

- **Toolkit, `nv2a_overlay_touch.c`.** The layer is composed from pieces:
  each control, and a stick's base and knob apart, is built once into its
  own vertex run and copied into the list while its inputs (position,
  size, glyph, pressed state, knob, opacity, theme, atlas) stay the same.
  A knob move builds one piece. The corner points come from tables of the
  same cos/sin values. The list stays byte for byte what the direct build
  gives.
- **The layer's checksum** combines the pieces' sums (each summed once when
  built), so a frame no longer walks the list. An unchanged snapshot
  publishes nothing.
- **`nv2a_ovl_list.dirty_lo/dirty_hi`.** A list says which vertices moved
  since the previous one. The SDL presenter (GLES on Android, the SDL
  renderer elsewhere) converts only those. Other layers leave the whole
  list dirty, and the D3D11 and Metal presenters ignore the range.
- **Android: a release APK by default.** `XBOXRECOMP_ANDROID_DEBUGGABLE`
  defaults OFF. The CLI's `build android --debuggable` turns it ON for our
  runs, and `android run --env` warns when the installed APK is a release
  one (it ignores the `xbr.env` extra).

Not in scope: the user's slowdown at their own race's draw load (the tracker item
finding 3, the GPU or the walker), and audio underruns in races (finding 4).
