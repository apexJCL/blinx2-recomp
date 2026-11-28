# Tasks

- [x] Provenance check of SMAA.hlsl, AreaTex and SearchTex; licences in the
      NOTICE, LICENSES/ and beside the files
- [x] Root cause of the SMAA near no-op: librashader's pass-output filter
- [x] Toolkit: `smaa.slangp`, `xboxrecomp/passthrough.slang`
- [x] Toolkit: `xboxrecomp/cas.slang`, `cas.slangp`, default from measurements
- [x] Toolkit: `NV2A_PRESENT_CHAIN_NAMES`, env help, `docs/runtime/config.md`,
      shaders README; cat `docs/env.md`
- [x] Ctests: shader_param_kinds, shader_profile (alone and stacked),
      present_chain, enhance_menu
- [x] Gates: Mac build, POSIX ctests (159 pass, 0 FAIL), build-all with the
      toolkit worktree
- [x] Both presets load and run on D3D11 (PC native) and Metal in BLiNX 2 and
      BLiNX 1; on Metal, a BLiNX 2 profile stacking smaa, cas and crt-lottes
      too
- [x] BLiNX 2 PC golden with the presets off (attract and story
      pass-with-known, stage1 pass)
- [x] Draft librashader issue on the tracker item for the user to file
