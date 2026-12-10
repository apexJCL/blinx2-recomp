# Tasks

- [x] Toolkit `touch/draw-cache`: pieces, corner tables, piece-sum
      checksum, skip on an unchanged snapshot, dirty range in
      `nv2a_ovl_list`, SDL presenter converts only the range
- [x] ctest overlay `touch_cache` (direct vs cached bytes, counters, dirty
      range); the old list and raster pins kept
- [x] Toolkit: `XBOXRECOMP_ANDROID_DEBUGGABLE` default OFF; manifest,
      XbrActivity and docs/android.md say why
- [x] CLI `android/release-default`: `build android --debuggable` (passed
      every build, compared with the cache), `android run --env` warns on
      a release APK; tests, docs/commands.md
- [x] Gates so far: overlay, enhance_menu, mod_status, enhance_text,
      overlay_theme ctests; changed files compiled with -Wall -Wextra in
      the runtime's Mac flags; CLI pytest (4228 passed), ruff, audit;
      BLiNX 2 attract golden on native Windows D3D11: pass
- [ ] Gates left: full `tests/posix_ctest.sh` (waits for the disk
      window), full Mac game build
- [x] Phone: release APK from `test/touch-tilt-phone` + AM `tilt/am`
      installed on the Moto; touch-steer A/B against am-race-perf t1x2
      (notes/touch-draw/README.md)

Review fixes (review of touch/draw-cache 4ff7473e):
- [x] Merge posix-host/portability ba385bf4 (tilt steering)
- [x] docs/reset-statics.md rows for s_cs, s_cs_ready, s_cs_on, s_tc
- [x] last_ok cleared when build_begin gives no room
- [x] nv2a_overlay.h: touch_draw's return value, the all-empty dirty range
- [x] A piece copies its label
- [x] ctest: theme accent and surface, atlas rebake, long label, label
      buffer rewritten, small build room, a list cut by the index room,
      hide through the visible bit (the SDL presenter's partial
      conversion has no ctest: static, needs an SDL renderer)
