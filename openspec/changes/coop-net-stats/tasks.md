## 1. Toolkit

- [x] 1.1 `net_status.quiet_ms`, `wait_now_ms`.
- [x] 1.2 `src/net/net_stats.{h,c}`: line, levels, meter; ctest `tests/net_stats`.
- [x] 1.3 Overlay: `nv2a_overlay_set_net`, `nv2a_ovl_compose_strip` (stats on top, the line under or alone); overlay ctest `test_net_line`.
- [x] 1.4 `enhance_net`: the line source, `overlay.net_stats` key, `enhance_net_show_line`.
- [x] 1.5 Netplay page toggle "Connection strip".
- [x] 1.6 Env row `RECOMP_OVERLAY_NET_STATS`; toolkit docs (`docs/runtime/netplay.md`, `config.md`).

- [x] 1.7 Review fixes: hide race (F1), no stall share after a pause (F3), `-- ms` on a quiet link (F6), 68 ms doc threshold (F2); overlay test_threads waits for both writers.
- [x] 1.8 The handshake toast shows 3 s and is re-pushed while the handshake waits, so it goes once the session starts (`nv2a_overlay_toast_again_for`, one copy of a repeated line).

## 2. Game

- [x] 2.1 cat `docs/env.md` rows.

## 3. Checks

- [x] 3.1 posix ctests 0 FAIL (241 pass); BLiNX 2 Mac build on the branch's toolkit.
- [x] 3.2 Two-instance co-op session: screenshots with the strip off and on (stacked), and a stopped joiner (poor, lost, resumed), Metal on the Mac and D3D11 native on the PC.
- [x] 3.3 Metal goldens BLiNX 2 (attract, stage1, story) and BLiNX 1 (attract, stage1) pass.
- [ ] 3.4 D3D11 native goldens on the PC and build-all, at the merge.
