# SMAA and CAS: two more bundled present shaders

## Why

The post-fx spike found two present-time effects worth shipping to
every game: SMAA 1x, which smooths the edges these 480-line games leave
unfiltered, and AMD's Contrast Adaptive Sharpening, which brings back detail
that `render.scale` and the letterbox scaling soften. It also found that
slang-shaders' own `smaa.slangp` does almost nothing under librashader, and
that CAS at its usual strength rings the HUD. The user approved bundling
both on 2026-11-07, once the licences of SMAA's header and lookup textures
are checked.

## What changes

- **Toolkit (`assets/shaders`):** two new bundled names, `smaa` and `cas`,
  reach every game through the staging the tracker item added. No game code.
  - `smaa.slangp` is ours: upstream's passes with the filters librashader
    needs, and our passthrough as its first pass.
  - `cas.slang` is ours: a port of FidelityFX CAS's sharpen-only path with
    a mix control, low by default.
  - The licences of SMAA.hlsl, AreaTex, SearchTex and CAS are recorded in
    the NOTICE, LICENSES/ and beside the files.
- **Menu and profiles:** the Shaders page lists them after `fsr`; profiles
  can stack them (SMAA, then CAS, then a CRT).
- **Docs:** `docs/runtime/config.md`, the env help and cat's `docs/env.md`
  name them.
- **Upstream report:** the librashader filter difference is drafted as an
  issue for SnowflakePowered/librashader, for the user to file.

## What does not change

- `present.shader = "none"` stays the default. Stock stays stock and the
  goldens run without a shader.
- No FXAA and no colour-grading preset (the spike ruled them out).
- No change to the composer, the chain or librashader's pin.
