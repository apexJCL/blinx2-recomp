# Tasks

- [x] Toolkit: `src/apu/apu_gain.{c,h}`, the call in
      `mcpx_apu_monitor_frame` after the extra-source mix
- [x] Toolkit: `audio.volume` bind, `RECOMP_AUDIO_VOLUME` env row, the
      read and clamp in `xbox_enhance_init`
- [x] Toolkit: the Audio page, the Master volume row, the `volume-2` icon
      (`LUCIDE_ICONS`, the rebuilt subset, `NV2A_OVL_ICON_VOLUME`)
- [x] Toolkit tests: `tests/apu_gain`; `test_volume_row`; page count and
      index fixes; the page sums repinned after the shots were checked;
      the overlay icon list
- [x] Docs: toolkit `docs/runtime/config.md`; cat `docs/env.md` (row,
      key table, tier count)
- [x] CLI template checked: it lists only selected keys, so no change
- [x] Gates on the Mac: POSIX ctests, glyph reproduce test, BLiNX 2 Mac
      build, Metal golden, build-all with `TOOLKIT=`, cat pytest and ruff
- [ ] Deck: an audible check in BLiNX 1 and 2 at 100, 50 and 0 (the
      Deck was offline on 2026-11-24)
- [ ] PC: the D3D11 goldens, native or on the Linux/Proton host (the PC was offline
      on 2026-11-24)
