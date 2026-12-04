# Tasks

- [x] `nv2a_vsh_ff`: per-program light-constant base; `eye_normal` and
      `lit_colours` pulled out of `nv2a_ff_build` (same microcode, checked
      against the old builder over 200k random states)
- [x] `nv2a_ff_lit_replaces`, `nv2a_ff_lit_rows`, `nv2a_ff_lit_over`
- [x] Executor: `lit_begin`/`lit_end` around the draw, cache keyed on
      (prog_dwords, start, ff key fields), refusals counted, `[VSH]`
      report line and first-hit lines
- [x] ctest cases in `nv2a-vsh-ff`
- [x] `docs/reset-statics.md` rows for the new statics (the
      reset_statics ctest)
- [x] Gates: POSIX ctests (0 FAIL), Mac builds, build-all BLiNX 2/1
      macos + windows (linux skipped: the Linux/Proton host not up on Linux), BLiNX 2
      goldens on Metal and PC D3D11 (all pass), a BLiNX 1 Metal run to
      2-2 (it has no golden.json)
- [x] Which titles hit the state: neither BLiNX 2 nor BLiNX 1 draws a
      program batch with lighting on (counter 0 in every run)
- [x] Follow-up item: oD0 lit with lighting on whatever the specular
      flags (the wider hardware rule): the tracker item
