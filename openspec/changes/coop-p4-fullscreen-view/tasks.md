## 1. Shared code (toolkit)

- [x] 1.1 `src/kernel/nv2a_view.{c,h}`: local view, per-flip clip census and layout (halves, quarters), the scene and HUD transforms, the constants and scissor fold, the band's present flag.
- [x] 1.2 ctest `nv2a_view`: layout detection (halves, quarters, partial, none), ordering, the scene transform at 4:3 and 16:9 (crop stays inside the view), HUD anchors by third, the scissor fold, the constants fold against a hand-computed NDC.

## 2. Backends

- [x] 2.1 Metal: tall targets and depth buffers while armed (from the start), duplicate draw with the band viewport and remapped constants, band clear, present and host dump from the band, `nv2a_ps_consts_rt` stack.
- [x] 2.2 D3D11: the same.
- [x] 2.3 GLES and the CPU rasteriser: nothing armed; the session's start says the view is Metal and D3D11 only (D8). The CPU rasteriser builds.

## 3. Run glue

- [x] 3.1 `net.own_view` key, env row, Netplay page item; local view set on session start (role) and cleared when the session leaves running.
- [x] 3.2 Debug key `own_view`; env rows in the toolkit table and cat `docs/env.md`.

## 4. Gates

- [x] 4.1 Mac build, POSIX ctests 0 FAIL, cat pytest and ruff.
- [x] 4.2 Metal goldens (feature off, stock).
- [x] 4.3 D3D11 goldens on the PC (native Windows).
- [x] 4.4 Single-instance 2P run with `own_view=0` and `=1`: band shots, HUD placement.
- [x] 4.5 PC host and Deck joiner session with `net.own_view` on both: each window shows its own player, checks in step; one small JPEG per side in `runs/coop-p4/`; frame time against the key off.

## 5. Review fixes (review, notes/coop-p4/review.md)

- [x] 5.1 F1: the render scale is fitted with the band's doubled height (`nv2a_host_scale_fit`, so `nv2a_host_size` and `nv2a_host_scale_max` and the menu's top follow); ctest rows in `render_scale`.
- [x] 5.2 F2: D3D11 grows the shown target for the display mode before the present copy, and never grows `s_vshow`.
- [x] 5.3 F4 and F6: the band only for targets of the frame's size; D3D11 keeps the factor per target.
- [x] 5.4 F7: `view_follow` follows the state again when it moved during the store. F8: dumps documented in the debug row, `s_vshow` released with the old scale's targets, the debug key Metal and D3D11 only; the census says once when it is full.

## TASKS rows (for the coordinator to copy into cat/TASKS.md)

- GLES has no own-view band (coop-p4-fullscreen-view D8): `net.own_view` keeps the split screen there and says so at the session's start. Port the Metal/D3D11 band once GLES passes P3.
- Own view, HUD by thirds (D5): BLiNX 2 draws P1's timer in one batch with lower elements, so in P1's own view the timer lands at mid-left instead of under the bar; P2's sits just under the bar, touching it. Anchor per element (the hud mod's anchor table) instead of per batch.
- Own view, D3D11: the mods' debug draw (`dbg_present`) lands on the frame before the present copy (`s_vshow`) and is not in the own view.
- Own view, left/right splits: the view keeps its height, so a narrow view sits in the window's middle with black at the sides (D5's scale is the view's height ratio). A title with side-by-side splits would want a crop or a fit choice.
- Own view, full-clip passes (F5): a pass that draws with the whole frame's clip during a split (a fade, a full-screen overlay) is not drawn into the band, so it is missing from the own view; exact-half menus are taken as a split while a local view is set.
- Own view, depth and colour bands: the band is chosen per target by size against the display mode (`nv2a_host_view_band_for`); a mode change between a colour target and its same-size depth buffer could give them different factors. Not reachable in BLiNX 2 (always 640x480); check the depth's factor in the duplicate draw if a title changes modes.
