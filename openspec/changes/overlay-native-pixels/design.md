# Design: overlay-native-pixels

## The cause

Under `present.surface = internal` the only surface the game hands the
compositor is the frame: D3D11's swap chain is 640x480 times
`render.scale`, Metal's drawable is the same. The overlay is drawn last
into that surface, at its pixels, and the whole surface is then scaled
to the screen by someone else: gamescope on the Deck, DXGI's stretch
when the frame is larger than the screen (the tracker item's `internal_client`),
the CAMetalLayer's fit on the Mac. There is no surface at the display's
pixels to draw the menu into, so no change to the overlay's own code can
make it sharp. The surface has to change.

## Options

| | What | The menu | The game frame | Cost |
|---|---|---|---|---|
| A | Hold the output-sized surface while the menu is open (chosen) | display pixels | scaled by our blit while the menu is open, by the compositor (Steam's filter, FSR) otherwise | one surface switch at open and one at close |
| B | Always present at the output size under gamescope | display pixels | always our blit: Steam's FSR never applies (FSR only upscales a surface smaller than the output) | none, but it removes the reason `internal` exists |
| C | Draw the menu supersampled, then downsample into the frame-sized surface | still resampled by the compositor; at scale 1 still 640x480 of menu | unchanged | a second target and pass, no gain at scale 1 |
| D | A second surface for the overlay (gamescope's external overlay window, an X11 property, as Steam's own overlay uses) | display pixels | unchanged, FSR kept | needs X11 from Win32 code under Proton, which Wine does not expose; nothing like it on Metal |
| E | A with the bundled `fsr` preset for the frame while the menu is open | display pixels | FSR-like while the menu is open | the chain's build on every open; the library may be missing |

A is the only one that meets "the menu at the display's pixels at every
render.scale" on both backends with what exists. The shader chain already
does the same switch under `internal` (a chain draws at the
output size), on D3D11 (`chain_surface`) and Metal (`internal = 0` in
`fbm_present`), and that path has run on the Deck since the tracker item. A
reuses it, so the new code is the trigger, not the switch. E stays a
possible follow-up if the frame beside the menu looks worse than the
player expects.

## The rule

A present is at the output size when the config asks for
`present.surface = internal` and either a shader chain is built or the
overlay's visible layers want the output (`nv2a_overlay_wants_output`).
Only the menu (`NV2A_OVL_MENU`) wants it. The menu's visible bit is set
at open and cleared at `enhance_menu_close`, and nothing else hides it
while it is open, so one open is one switch each way.

The hold outlives the menu by `NV2A_OVL_HOLD_MS` (1.5 s, a constant, not
a config key; `nv2a_overlay_hold_output`). A quick reopen, or the
"Saved" toast right after the close, then costs no second switch, and
the toast is drawn at the output's pixels too.

The other layers do not switch the surface:

- **Stats strip (`overlay.stats`)**: shown for whole sessions. Holding
  the output for it would turn FSR off for as long as it is on.
- **Toasts**: 2 s each, often right after the menu closes ("Saved").
  Two switches for one line of text would be a hitch per toast.
- **Pad-recording strip (`overlay.padrec_hud`)**: shown while a record or
  playback runs, in play. Same as the stats strip.
- **Mods' status panels**: shown in play. Same.
- **The pointer (`NV2A_OVL_CURSOR`)**: drawn with the menu, so it is at
  the output's pixels whenever the menu is.

These keep the right size at the frame's pixels. While the menu
is open every layer is drawn into the output surface, so all of them are
sharp then. The mods' debug draw (`dbg_present`) is not an overlay layer:
it draws into the game's frame target in scene space before the present,
so it scales with the frame by design.

## Where the frame goes while the menu holds the output

The frame stays where the scaler showed it a frame earlier, so opening
the menu does not move or resize the game behind it:

- The rectangle is the aspect fit of the frame (or its overscan crop) in
  the output, centred: what gamescope's fit and the Metal layer's
  `kCAGravityResizeAspect` give. `integer` never applies: a 640x480
  frame on an 800-line output would sit at 1x in the middle.
- The filter (`nv2a_present_held_filter`): under a compositor
  (gamescope) linear, its default scaler and the nearest to what FSR
  showed; without one, the Metal layer's rule (`nearest` stays nearest,
  `linear` and `integer` are linear). When the held blit shrinks the
  frame (a 1920x1440 frame into 1067x800) it is linear in every case,
  since nearest would drop rows and columns.
- The first held present, and the present that ends the hold, come
  before the menu has laid itself out for the new surface. Both
  presenters (D3D11's `ovl_present`, Metal's `ovl_draw`) skip an overlay
  list whose aspect does not match the surface on those presents, so no
  stretched menu frame is shown.
- `down` (the blit shrinks the frame) is worked out from the part of the
  target the flip shows, at its host scale, not the whole target: a grown
  target's margin is never shown.

## The hold's start and end (D3D11)

At the start of a hold the presenter saves what it found: the swap
chain's size and, on Windows, the window's style, placement and client
size (`d3d11_host_hold_save`). The release restores exactly those
(`d3d11_host_hold_restore`, then `ResizeBuffers` to the saved size), not
a size worked out again from the config:

- **Grown target (`rt_grow`).** When the frame is larger than its
  target's nominal size, `internal_resize` compares the client with the
  render target and returned early, so a release through it left the
  swap chain at 1280x800 and a 4:3 frame stretched to 16:10 until the
  next render.scale change. The saved size does not depend on that test.
- **A window the player resized.** With an explicit `internal`, working
  the size out again would snap a window the player had resized back to
  the frame's size on every close. The saved client size keeps theirs.
- **Under gamescope** the first hold restyles the window to `WS_POPUP`
  once; the release keeps the popup style and only sizes the client back
  (gamescope fits the window whatever its style), and the next hold sees
  `WS_POPUP` already and skips `SetWindowLongPtr` and `SWP_FRAMECHANGED`.
  Without gamescope the release restores the saved style and placement.
- **A render.scale change during the hold** is the only case left to
  `internal_resize`: the frame-sized surface of the new scale comes at
  the next present after the release. `d3d11_host_set_client_size` builds
  the window from its current style: under gamescope the window is still
  `WS_POPUP` then, and the overlapped frame it used to add made a
  1067x800 client a 1083x839 window, past the Deck's 800 lines (the tracker item's
  off-screen bottom).
- **A fullscreen switch during the hold** drops the saved window (the
  switch already set it); the release then sizes for the current
  fullscreen state instead.
- If `ResizeBuffers` fails the back-buffer size is cleared too, so the
  next present retries instead of taking the stale size for done. The
  failure is logged once per size, not on every retried flip.
- After a fullscreen switch during the hold the release still calls
  `d3d11_host_fullscreen`: the switch sized the window for the output,
  and the release has to size it for the frame, so the call is not
  redundant even when the mode already matches.

## Trade-offs

- **Steam's scaling filter and FSR** do not apply to the frame while the
  menu is open: the surface is the output's size, so gamescope has
  nothing to scale. They apply again from the present after the menu
  closes. The game frame beside or under the menu is a preview in a
  paused or dimmed state; the menu is what the player reads.
- **Hitch at open and close (D3D11):** `ResizeBuffers` plus, the first
  time under gamescope or with `present.fullscreen`, a window restyle
  (`WS_POPUP` over the monitor). That is the same switch a shader
  profile change makes. Measured on the Linux/Proton host (gamescope 1280x800, Proton,
  attract, render.scale 2, F10 at 30, 45, 55 and 70 s), with the
  presenter's own timing of the two steps:

  | Event | Window | Swap chain | Slow flip | Before exe |
  |---|---|---|---|---|
  | First open | 1.1 ms | 3.3 ms | 157 ms (present 149) | none over 45 ms |
  | Close (release 1.5 s later) | 0.2 ms | 2.2 ms | 62 ms | none |
  | Reopen | 0.8 ms | 2.0 ms | 61 ms | none |
  | Second close | 0.3 ms | 2.4 ms | 78 ms | none |

  The restyle and `ResizeBuffers` take under 5 ms together; the cost is
  in the first `Present` at the new size (DXVK's swap chain rebuilt for
  gamescope), about 45 ms per switch, and about 100 ms more the first
  time. Skipping the restyle after the first hold did not change the
  first open (155 ms on 4d30f267, 157 ms now) but keeps later switches
  to one frame of about 60 ms. A frame at 30 fps is 33 ms, so each
  switch shows as one dropped frame, and the first open as four. The
  hitch is accepted as it is; two probes to cut it are follow-ups:
  - `IDXGISwapChain2::SetSourceSize` on a swap chain kept at the
    output's size, so a hold changes only the source rectangle and no
    `ResizeBuffers` happens at all. Only worth it if DXVK honours the
    source size under gamescope (it must still present a frame-sized
    surface there, or FSR stops applying outside the menu).
  - A one-time warm-up at init of the held blit and overlay pipelines at
    the output's size, to move the extra ~100 ms of the first open off
    it.
- **Metal:** only `drawableSize` changes; no window change, no hitch
  beyond one drawable allocation.
- **Memory:** the swap chain is 1280x800 while the menu is open (8 MB
  for two buffers), smaller than the 1920x1440 frame-sized one at scale 3.
- **A `render.scale` change from the menu** is shown at once in the held
  surface (the blit scales the new frame size); the frame-sized surface
  of the new scale comes back after the close (`internal_resize`, at the
  first present after the release).
- **dxvk-native D3D11 (Linux native):** its host has no popup
  (`d3d11_host_popup` is a no-op on SDL) and no chain, so it keeps the
  stub and the menu at the frame's pixels there. Recorded as a follow-up.

## Tests

- `tests/overlay`: `nv2a_overlay_wants_output` for every layer alone and
  with the menu; and the menu's size on the held output equals its size
  on the frame-sized surface at render.scale 1, 2 and 3
  (`test_shown_size`); `nv2a_overlay_hold_output` holds through the
  tail and lets go after it, and a toast alone does not start a hold.
- `tests/present_crop`: `nv2a_present_held_filter` and the held rectangle
  of 640x480, 1280x960 and 1920x1440 frames on 1280x800: the same
  1067x800 rectangle at x 106 for all three, under every present.filter;
  linear whenever the held blit shrinks the frame.
- Under gamescope at render.scale 2: open, close, reopen and close
  again, with a screenshot after each close showing a 4:3 1067x800
  window (not stretched to 16:10).
- Screenshots under gamescope 1280x800 (the Linux/Proton host, D3D11 under Proton)
  and on Metal, render.scale 1, 2 and 3, before and after, in
  `runs/ITEM-bench/` (game frames: never committed or published).
