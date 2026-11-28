# Ambient occlusion on the 3D scene, before the HUD

## Why

The post-fx spike funded an AO prototype for every game. The
user's decision of 2026-11-07: AO only where the art suits it, off on the
cel-shaded games (JSRF, Auto Modellista), and no screen-space reflections.
A present-time effect cannot do it: by the present, the HUD, the text and
the 2D effects sit on top of the 3D, and AO darkens them too. The spike's
probe (zfit2.py) showed two things a runtime needs:

- the moment the last 3D pass of a frame ends can be found from the draw
  stream alone, with no game addresses;
- each game's depth projection can be recovered from the vertices the
  walker already transforms, by a robust fit of the stored depth against
  1/w, with no game constants.

## What changes

- **Toolkit, shared layer (no game code):**
  - `src/kernel/nv2a_scene_ao.{h,c}`: the trigger (the last scene event of a
    frame, remembered from the previous frame), the depth fit (RANSAC of
    d against 1/w, W-buffer mode, refusal on a poor fit) and the passes'
    constants. Pure C; a ctest pins it.
  - Metal and D3D11: the 3D target's depth buffer made samplable only when
    `render.ao` is on (Metal `ShaderRead`; D3D11 `R32G8X24_TYPELESS` with a
    DSV and an SRV), no readback. Two passes at the trigger: an HBAO-like
    occlusion into an R8 target, then a bilateral 4 x 4 filter multiplied
    onto the colour.
  - Keys: `render.ao`, `render.ao_strength`, `render.ao_radius`,
    `render.ao_suited` (config tier, enhancements layer); the `ao` trace;
    the `ao_view` and `ao_dump` debug keys.
  - The menu's Render page: AO on/off, strength and radius, live. Where a
    game sets `render.ao_suited = false`, the row says it does not suit the
    game's art.
- **Games:** `render.ao_suited = false` in the `config.default.toml` of the
  cel-shaded games (JSRF, Auto Modellista). No game code.

## What does not change

- `render.ao` defaults off in every game. Off, no depth buffer changes
  usage, nothing samples it, no pass runs: stock frames and the goldens are
  unchanged.
- No MXAO or other third-party AO code; no temporal accumulation.
- The CPU backend ignores the keys.
