# Tasks: overlay-native-pixels

Toolkit branch `ITEM/overlay-display` (off `posix-host/portability`
ec099d41); cat branch `ITEM/overlay-display` (off `main` d194bbd4).

## 1. The rule

- [x] 1.1 `nv2a_overlay_wants_output(visible)`: the menu's bit only.
- [x] 1.2 `nv2a_present_held_filter(filter, compositor, down)`: linear
      under a compositor or when the blit shrinks the frame, else nearest
      stays nearest and the rest are linear.
- [x] 1.3 `nv2a_overlay_hold_output`: the hold lasts `NV2A_OVL_HOLD_MS`
      (1.5 s) past the menu's close.

## 2. Presenters

- [x] 2.1 D3D11: `chain_surface` becomes `output_surface`, held by a built
      chain or by the menu; the frame blits into the held fit;
      `fullscreen_switch` follows the held state.
- [x] 2.2 Metal: `fbm_present` draws at the window's pixels while the menu
      is open, the frame at the held fit.
- [x] 2.3 Docs: `present.surface` and Overlay scale in
      `docs/runtime/config.md`.

## 2b. Review fixes (review of 4d30f267)

- [x] 2b.1 D3D11: save the swap chain size and the window (style,
      placement, client size) at the hold's start and restore exactly
      those at release; `internal_resize` only for a scale change made
      during the hold (grown targets, player-resized windows).
- [x] 2b.2 D3D11: a failed `ResizeBuffers` clears the back-buffer size.
- [x] 2b.3 D3D11: under gamescope no restyle at release, none at a later
      open when the window is already `WS_POPUP`; time the window and
      swap chain steps in the log.
- [x] 2b.4 D3D11: skip an overlay list laid out for another surface on
      the first held present.
- [x] 2b.5 Tests: hold tail, held filter on a shrinking blit, the menu's
      size at render.scale 2.

## 2c. Second review fixes (review of 4d30f267..9263a159)

- [x] 2c.1 Win32 host: `d3d11_host_set_client_size` frames by the
      window's current style, none for `WS_POPUP` (a scale change from
      the menu under gamescope).
- [x] 2c.2 Metal: `ovl_draw` skips a stale-aspect list at the hold's
      start and end, as D3D11.
- [x] 2c.3 D3D11: the same skip on the present that ends the hold.
- [x] 2c.4 D3D11: a failed `ResizeBuffers` is logged once per size.
- [x] 2c.5 D3D11: the held filter's `down` from the shown extent.

## 3. Tests

- [x] 3.1 `tests/overlay`: `wants_output` per layer.
- [x] 3.2 `tests/present_crop`: the held filter and rectangle at render
      scale 1, 2 and 3 on 1280x800.

## 4. Evidence

- [x] 4.1 Before and after screenshots, menu open, render.scale 1, 2 and 3:
      gamescope 1280x800 on the Linux/Proton host (D3D11, Proton) and Metal.
- [x] 4.2 The open and close hitch on the Linux/Proton host (flip log around the switch).
- [x] 4.3 render.scale changed from the menu during the hold under
      gamescope (1 to 2, saved, closed; then 2 to 1): the window's client
      size after each close is the new frame's fit (1067x800, then
      640x480), and a screenshot after the close.
      Measured on the Linux/Proton host: 1067x800, then 640x480, with no frame added to
      the popup window.
- [x] 4.4 Open, close, reopen, close at render.scale 2 under gamescope: a
      4:3 window after each close; hitch per step, before and after.

## 5. Gates

- [x] 5.1 macOS and Windows builds; toolkit POSIX ctests 0 FAIL.
- [x] 5.2 cat `uv run pytest scripts`, ruff check and format.
- [x] 5.3 BLiNX 2 D3D11 golden under Proton on the Linux/Proton host; BLiNX 2 Metal golden.

## Follow-ups

- dxvk-native D3D11: no popup on the SDL host, so the menu stays
  at the frame's pixels there until the host can restyle its window.
- Option E (design.md): the bundled `fsr` preset for the frame while the
  menu holds the output, if the linear preview is not enough.
- Hitch probes (design.md, Trade-offs): `IDXGISwapChain2::SetSourceSize`
  on an output-sized swap chain if DXVK honours it; a one-time warm-up of
  the held blit and overlay pipelines at init.
