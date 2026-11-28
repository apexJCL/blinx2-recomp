# Tasks

- [x] Shared: decode, key, bias helpers in `nv2a_backend_common.h`
- [x] Generators (HLSL, MSL): remap per stage, biased and stock-byte
      variants; bump and dot stages read `xr`
- [x] D3D11 and Metal: cache key `sgn`, upload bias, shader key bits,
      Metal re-pick on an unbiased signed stage
- [x] ctest `nv2a_tex_signed`: decode, key, remap against the hardware
      values, bias, generated text, MSL compile on macOS
- [x] `docs/reset-statics.md` rows for the new statics
- [x] Gates: Mac build, POSIX ctests, BLiNX 2 Metal and D3D11
      goldens, BLiNX 1 Metal smoke (it has no golden scenarios), 1-1 water
      before/after on Metal and D3D11, build-all with the worktree toolkit
- [ ] TASKS follow-up: CPU rasteriser signed channels
