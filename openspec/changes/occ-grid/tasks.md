# Tasks: occ-grid

- [x] 1.1 Spike: cause, prototype (Metal, D3D11), clip2 measurements
      (notes/glare-occ/findings.md).
- [x] 2.1 Shared fit, scale, batch and alpha_lo picks; tests/occ_grid.
- [x] 2.2 alpha_lo in the MSL, HLSL and GLSL emitters and the basic
      shaders; msl_split compiles them with Metal, glsl_split adds them to
      the glslang corpus, basic_shaders compiles the Metal texts.
- [x] 2.3 Metal, D3D11, GLES backends.
- [x] 2.4 recomp_env row, docs/env.md rows, occ_fixed=shadow.
- [x] 2.5 Netplay: ~det.occ_grid, the GPU answer for a pair that both have it.
- [x] 3.1 Shadow A/B (clip2) on Metal and D3D11 at 2x/3x/4x: 0 flips; hor+
      16:9 on Metal at 2x/3x: 0 flips.
- [x] 3.2 Screenshots: foliage at 3x/4x (cutouts unchanged), even-scale
      shift at 2x/4x.
- [x] 3.3 Gates: Mac build, POSIX ctests, cat pytest/ruff, Metal goldens,
      PC D3D11 goldens, build-all.
- [x] 3.4 Mac <-> Deck mixed-scale session, 10 min, 0 desyncs, flares
      hidden behind walls on both.

## Review fixes (review, notes/glare-occ/review.md)

- [x] 4.1 R1: registered reads at even scales (read shift on render-target
      and depth sources, `occ_sh` in the snaps, the shifted write-back
      box), Metal, D3D11, GLES; tests/occ_grid registered-reads and
      write-back cases.
- [x] 4.2 R2: stencil writers drawn twice on Metal and D3D11 (grid draw
      counted with stencil writes off, stock draw paused out), counted
      whole on GLES; t_picks and occ_reports cases.
- [x] 4.3 R3: docs/runtime/netplay.md on the occ_grid rule.
- [x] 4.4 R4: GPU cost at 3x/4x on stage1, occ_grid on vs 0, Metal and
      PC D3D11.
- [x] 4.5 Nits: no alpha_lo off the grid, snapped 2D gradients once, fit
      capped at 15, ~det.occ_grid from the build.
- [x] 4.7 R5 (re-review): a GLES session advertises `~det.occ_grid=0`
      until it draws stencil writers twice; occ_grid test case.
- [x] 4.6 Proof: 2x/4x visual diff on vs off (glow), clip2 shadow A/B at
      2x/4x on Metal and PC D3D11, gates again.

Follow-ups (TASKS):
- GLES occ_grid never ran (no Mesa run; the PC is on Windows): the grid
  and alpha_lo texts and the registered reads (tex_oy, occ_sh) are
  unverified at run time, and the runtime grid text is not in the glslang
  corpus (a fixed template: add it).
- GLES: check that `occ_variant` finds a counting variant for the grid
  text (compiled with a NULL description), else every grid test is
  `occ_inexact` in counting mode; and the boolean queries use
  ANY_SAMPLES_PASSED_CONSERVATIVE although ES 3.0 has the exact
  GL_ANY_SAMPLES_PASSED. Until then `~det.occ_grid=1` from a GLES peer
  promises more than it checks.
- GLES: occ_grid counts a stencil-writing test whole (Metal and D3D11
  draw it twice: grid counted with stencil writes off, then stock,
  paused out), so a GLES session says `~det.occ_grid=0`
  (`nv2a_occ_grid_advertise`, review R5). Port the split
  (glStencilMask 0 on the grid draw), then advertise 1.
- occ_grid read shift (review R1-a): a batch the fit cannot place (a
  stretch, an aspect fill) is not moved, but a pass reading its target
  still adds the half pixel: one resample of that element at even
  scales. Track unmoved writes per target, or accept.
- occ_grid stencil split (review R2-a): a self-overlapping
  stencil-writing test (a box drawn with both faces) sees its own
  REPLACE writes in the stock draw but not in the masked grid draw.
  Not BLiNX 2's (quads); count whole above 2 primitives if a title
  needs it.
- GLES warm list: it keeps the alpha_lo nibble (desc strips only
  NV2A_PS_KEY_SETTINGS), so a list recorded at 3x warms alo3 variants at
  2x and misses alo2. On replay, rewrite a non-zero nibble to the current
  scale, and drop such entries at 1x.
