## Context

P1 (`coop-p1-lockstep`) runs BLiNX 2's own split-screen co-op on two
machines in input lockstep. Each peer's guest computes the same state; the
per-poll hash of guest RAM checks it. P4 shows each player only their own
view, full screen. Constraints:

- **Render-only.** The simulation reads the split-screen view count
  (`0x4B2728`, `gfx_lod_select`'s cap, detail-bundle D6), both cameras, both
  cull passes and the node-58 hand point that aims shots. None of it may
  change, and neither may anything else the guest can read: occlusion
  results, frame read-backs.
- **Detail level canonical.** `render.scale`, `display.aspect` and the `lod`
  keys stay locked equal by the handshake (coop-p1 D3, D15); P4 does not
  relax them.
- **The tracker item compatible.** Long term each player keeps their own render
  scale; P4 must not close that door, and does not build it.

## Decisions

### D1. How BLiNX 2 draws split screen (measured)

A method log (`pb_mlog`) of one 2P co-op frame on stage 1-1 (Metal, the
installed build, a single-instance two-pad script from a copy of the user's
save, flip 7000):

- One 640x480 back buffer. Each view is a `SET_SURFACE_CLIP` half, top
  `y 0..240` and bottom `y 240..480`, with its own viewport (`SET_VIEWPORT_
  OFFSET` y 120.53 and 360.53, scale y -120). The window clip stays the
  full surface.
- Order in the frame: one full clear (colour and depth); the top view's 3D
  (about 2400 batches, with 256x256 reflection targets between); the
  bottom view's; each view's HUD (41 batches each), each under its own half
  clip; one batch under the full clip.
- 34 visibility tests (`SET_ZPASS_PIXEL_COUNT_ENABLE`, one batch each,
  `GET_REPORT`): 21 in the top view, 13 in the bottom.
- One 320x240 target filled from the frame (a half copy for a later pass).
- The split views keep the single-player vertical field of view and are
  8:3 (detail-bundle D6: `P11` 2.08, `P00` 0.78 against 1.56).

### D2. Rejected: remap the local half in place, skip the other

The epic's sketch (D7 there) drew the local view over the whole target and
dropped the partner's. The 34 tests then measure a different picture on
each peer (the partner's half missing, the local half scaled and cropped),
so the occlusion results part and the session desyncs. Making them
canonical (every test visible, or every test hidden) changes guest state
against a stock session, loses the flares' occlusion (through walls, or
never), and forces the setting to match on both peers. Effects that read
the frame back (the half copy) would read the remapped picture and come out
misaligned.

Measured on the Mac (Metal, deterministic, the same 2P pad script): with
every visibility result forced hidden (`zpass_fixed=0`) the stage timer
read 0'00"63 at flip 6000 where stock read 0'00"60. The results reach game
state, so canonical results are not render-only either.

### D3. Chosen: the stock frame untouched, plus an own-view band

- Armed for the run (`nv2a_host_set_view_band(2)`, at the session's
  configure, before the backend makes a target), every render target and
  depth buffer at least the display mode's frame size gets a band below the
  frame: textures are `2 x` the host height, so nothing is converted
  mid-frame. Smaller targets (shadow, glow, the per-view copies) stay one
  frame tall (`nv2a_host_view_band_for`), and D3D11 keeps the factor per
  target (`RenderTarget.band`, `DepthTarget.band`; Metal reads the texture's
  height). The render scale is fitted with the doubled height, so a scale
  whose tall target would pass the GPU's texture limit drops a step (17 at
  16:9 on a 16384 GPU instead of 19) rather than every target failing. Every stock path (draws, clears, read-backs,
  write-backs, blits, the target sampled as a texture) addresses only the
  top band, at the same coordinates as before; a target sampled as a
  texture divides its v by the stack (`nv2a_ps_consts_rt` with `h x 2`;
  the window copy of a sampled region, `s_win`, holds the frame rows alone
  and keeps `h`). The self copy (`s_self`) is made as tall as its source.
- Each batch the local view draws (its surface clip equals the local view's
  rectangle) is drawn a second time into the band: same pipeline, textures
  and constants, its viewport set to the band and its pixel mapping remapped
  (D5). The band has its own depth, so the duplicate's depth test is against
  the duplicates alone.
- The guest sees exactly the stock frame: occlusion counts, read-backs and
  copies are unchanged. **Render-only by construction**: no guest write, no
  handshake key, each peer chooses for itself, and the per-poll hash stays
  the stock session's.
- A batch drawn while visibility counting is on is not duplicated: D3D11
  counts every draw between a query's begin and end and Metal cannot resume
  a pass's counting, and the tests are invisible (one test quad each).
- A partial clear whose box equals the local view's rectangle clears the
  whole band; a full clear already clears the whole texture.
- Effects that read the frame (the half copy and its composite) read the
  stock band, and their composite, drawn in the local view, is duplicated
  through the same remap as the scene, so it lines up in the band.

### D4. Layout and the local view

- **Census.** Per flip, the toolkit keeps the distinct surface clips of the
  batches drawn on targets the size of the last presented frame
  (`nv2a_view_census`). At the flip (`nv2a_view_flip`) it looks for a
  tiling: both halves of a top/bottom or left/right split, or all four
  quarters. Views are ordered by rows, then columns, which for BLiNX 2 is
  player order (P1 top). The layout found is used for the next frame, so a
  split starts one frame late and ends at once (a frame with no view
  clip has nothing to duplicate).
- **Local view.** `enhance_net` sets it from the session role (host 0,
  joiner 1) when a session starts running with `net.own_view` on, and
  clears it when the session leaves the running state (partner gone,
  desync freeze, end), so a peer playing on alone sees the split screen
  the game asks to fill. A view index beyond the layout's count does
  nothing.
- **Debug key** `own_view=<index>`: forces the local view without a
  session (the remap on a single-instance 2P run, the ctest's twin).
- Game code is not needed: the census reads only the surface clip. A game
  whose views are drawn otherwise (one clip and viewports only, or
  render-to-texture halves) is not detected and stays split.

### D5. The remap

Guest pixels of the target, `x` across `-pad..w+pad`, `y` across `0..h`.
A transform is `x' = sx x + tx`, `y' = sy y + ty`, folded into the
pixel-to-NDC constants after the Hor+ placement (`c[0] *= sx`, `c[4] +=
c[0] tx`, the same for y), then the tie shift as usual. The scissor is the
surface clip through the same transform, clamped to the band.

- **Scene** (3D, and 2D whose box is at least 3/4 of the view's height:
  fills, composites, fades of the view): `s = h / view_h` for both axes,
  about the view's centre: `x' = s (x - cx) + w / 2`, `y' = s (y - y0)`.
  The vertical field of view is the view's own (the single player's), and
  a top/bottom half at 8:3 covers 4:3 to 21:9 windows by cropping its
  sides: `x` stays within `w/2 +- (w/2 + pad) / 2`, inside `0..w` up to
  `pad = w / 2` (2.67:1 at 640). A left/right half keeps `s = 1`,
  centred (pillarboxed). Wider windows show the band's empty edge.
- **HUD** (2D, box under 3/4 of the view's height): moved, not scaled; x
  stays (the HUD layer already placed it for the aspect), y moves by the
  third its box's centre sits in: the top third keeps its distance from the
  view's top to the window's top, the bottom third from the view's bottom
  to the window's bottom, the middle its distance from the view's centre.
  A batch holding elements of two thirds moves as one (by its box's
  centre).
- 2D is the existing test (pass-through positions, or a program whose
  `oPos` has one w and one z over the batch), run for duplicates only, with
  the box's y range added.

### D6. Present

A target that got duplicates since its last flip is presented from the
band, otherwise from the frame, so the window never shows an empty band.

- Metal: the layer copy's source origin, the read-back region and
  `metal_host_dump` take the band's rows; the guest write-back keeps the
  frame's.
- D3D11: its present paths (the stock copy, the blit, the shader chain,
  the internal surface) all assume a target of the frame's size, so armed,
  the frame goes to them through `s_vshow`, a frame-sized target filled by
  one copy a flip from the band or the frame. `d3d11_dump` reads it too.
  The mods' debug draw (`dbg_present`) lands on the frame before the copy
  and is not in the own view: a gap while the key is on.

### D7. Lockstep and the hash

Nothing in P4 writes guest memory or changes what the guest reads, so the
handshake does not compare `net.own_view`: one peer may use it and the
other not. Gate: a PC and Deck session with the key on both sides keeps
its checks in step, and each side's window shows its own player.

### D8. Backends and cost

- Metal and D3D11 implement D3 to D6. On any other backend (GLES, opt-in
  subset until its P3; the CPU rasteriser) the session's start says
  `own full-screen view: Metal and D3D11 only; the split screen stays`,
  and nothing is armed; TASKS row for GLES.
- `render.ao` stays off while armed: its passes read whole targets and
  would mix the band in.
- Cost while on: the local view's batches twice (about 1.5x the frame
  target's batches in split screen), the frame targets and their depth at
  twice the memory. Off, the census is one compare per batch while a
  session with the key runs, and nothing otherwise.

### D9. Settings

- `net.own_view` (bool, default off; `RECOMP_NET_OWN_VIEW`; Netplay page,
  "Own full-screen view"). Read when the session starts.
- `own_view=<index>` (DEBUG tier): arms at boot and forces view `index`
  without a session, for tests and screenshots.

## Risks

- The HUD rule is a heuristic; a game drawing its whole HUD in one batch
  gets one anchor for it. Seen in BLiNX 2: P1's timer shares a batch with
  lower elements, so in P1's own view it lands at mid-left, not under the
  bar (TASKS row: anchor per element from the hud mod's table).
- A clip edge on the frame's edge reaches the Hor+ pads in the band's
  scissor, as the stock scissor's does: the HUD layer places a view's
  elements there (the name panel, the bar's left end, the radar were cut
  off before).
- A bilinear read of the frame target at its last row can sample the band's
  first row (the texture no longer ends there). Only while the feature is
  on, and only on the frame's bottom edge.
- Draws whose clip is the view but which are meant for the whole frame
  (none seen in BLiNX 2) would be remapped.
- The duplicate costs frame time on slow hosts (the Deck); measured in
  tasks 4.
