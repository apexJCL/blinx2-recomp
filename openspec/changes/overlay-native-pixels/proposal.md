# The menu draws at the display's pixels under present.surface=internal

## Why

The user tested BLiNX 1 on the Deck (2026-11-12): the in-game
menu still changes with render scale. "Overlay menu must follow the native
display render resolution and allow independent scale change."

The tracker item fixed the menu's size and its touch at every render scale, not its
pixels. Under gamescope `present.surface = auto` resolves to `internal`:
the D3D11 swap chain is the frame itself, 640x480 times `render.scale`
(`init`, `internal_client`, `internal_resize` in `nv2a_pb_d3d11.c`). The
overlay is drawn into that swap chain (`ovl_present`), and gamescope, or
DXGI when the frame is larger than the screen, scales the whole surface to
the 1280x800 panel afterwards. So the menu is rasterised at the frame's
resolution and resampled: soft and blurred at scale 1 (640x480 drawn,
shown at 1067x800), shrunk at 2 and 3 (1280x960 and 1920x1440 into 800
lines), and different at every scale. Metal keeps its drawable at the
frame's size under `internal` in the same way and lets the layer scale it
(`fbm_present`).

## What changes

- **Toolkit, the overlay (`nv2a_overlay.{h,c}`):**
  `nv2a_overlay_wants_output(visible)` says whether the visible layers
  need the output's own pixels. Today that is the menu only.
- **Toolkit, the present rule (`nv2a_backend_common.{h,c}`):**
  `nv2a_present_held_filter(filter, compositor)` gives the filter the
  frame is scaled with while the menu holds the output, so the frame
  stays where the scaler showed it a moment earlier: an aspect fit, never
  an integer multiple in a corner.
- **D3D11:** `chain_surface` becomes `output_surface`. Under `internal`
  the surface is the output while a shader chain is built (as today) or
  while the menu is open. Under gamescope or `present.fullscreen` the
  window is a borderless popup over the monitor and the swap chain takes
  its size. Otherwise the swap chain follows the client area. When the
  menu closes, the frame-sized surface comes back at the next present.
  `fullscreen_switch` follows the held state, not only the chain.
- **Metal:** `fbm_present` draws at the window's pixels while the menu is
  open, with the frame placed by the same rule.
- **Docs:** `docs/runtime/config.md` (`present.surface`, Overlay scale)
  describe the hold and its trade-off.

## What does not change

- Stock output with the menu closed. The goldens run `RECOMP_MENU=0`, so
  the menu never opens and no surface changes.
- The menu's size. It still follows only `overlay.ui_scale` and
  `overlay.ui_fit` over the lines shown. The output surface
  shows 800 lines with no compositor fit, the same height the frame-sized
  surface showed after gamescope's fit (`test_shown_size` proves it).
- `present.surface = window`: its surface already is the window, so the
  menu is already at the display's pixels there.
- The stats strip, toasts, the pad-recording strip and the mods' status
  panels on their own (menu closed): they stay in the frame-sized
  surface, at the right size but at the frame's pixels. See design.md.
- The mods' debug draw (`dbg_present`): drawn into the game's frame
  target by design, in scene space.
- No new config key or environment variable.
