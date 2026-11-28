# Tasks

- [x] `linux-d3d11.patch`: runtime gates, vendored windows-rs crates,
      empty windows-future, lock edits
- [x] `d3dcompiler_vkd3d.c`: D3DCompile and D3DCreateBlob over
      vkd3d-shader
- [x] `build-linux.sh`, `Dockerfile.linux`, `notices-linux.py`; the zip
      built on the Linux/Proton host (sha256 590703ee…), and a second `--no-cache`
      build checked for the same sha256
- [x] `cmake/librashader.cmake`: the x86_64-linux pin, staging of the .so,
      the notices and the patch
- [x] `nv2a_pb_d3d11.c`: the chain on dxvk-native; output_surface stubbed
      off Win32
- [x] `librashader_linux_needs` ctest; it fails on a dxvk-native build
      without the .so
- [x] CLI: stage the .so and shaders/, elfcheck plugin and symbol-version
      rules, refuse a bundle with the enhancements layer and no .so,
      README.txt paragraph
- [x] Docs: both games' README and playing.md, Game Mode caveat
- [x] Gates: Mac build, posix ctest, CLI pytest and ruff, game pytest and
      ruff, Metal golden, both bundles plus elfcheck
- [x] the Linux/Proton host: native BLiNX 2 smoke run per bundled preset (fsr, smaa,
      cas, crt-hyllian, crt-lottes, crt-lottes-fast: all compile and draw
      through D3D11, 57.7-58.0 flips/s against 57.3 stock); D3D11 golden
      under Proton (attract, stage1, story pass)
- [x] Game Mode: `RECOMP_PRESENT_SURFACE=window` checked under a headless
      gamescope (back buffer 1280x960 instead of 640x480, no moiré)
- [ ] Upload the zip to the fork's release `librashader-v0.12.0-xbr1`
      (the user)
- [ ] Follow-up: the output-surface hold on SDL hosts
