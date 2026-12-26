## A. Per-player render scale

- [x] A.1 `~render.scale` in the info text; `render.scale` out of the compared keys.
- [x] A.2 `net_info_uint`, `net_info_sim_scale` (pure, net_session.c); `enhance_net_sim_scale()`; lod_scale.c follows it.
- [x] A.3 `net_occ`: `occ_log`, `occ_fixed`, the session rule (mixed scales: visible); env rows.
- [x] A.4 ctests: net_session (parsing, the larger wins), net_occ (rule cases, log).
- [x] A.5 Connect toast for mixed scales; wiki Online co-op page (held, local commit).
- [x] A.6 Gates: Mac build, POSIX ctests, cat pytest and ruff, Metal goldens, PC D3D11 goldens, build-all.
- [x] A.7 Mac 3x host ↔ Deck 1x joiner, 12 min, 0 desyncs (`runs/coop-indep/xm/md-session.sh`).
- [x] A.8 Review fixes: locked rows and refused scale requests in a session (R1, N6); `~render.scale_drawn`, `net_info_scales_mixed`, a refit ends the session (R2); fixed result at GET_REPORT (S2); no amend under a hook (S1); `det.occ_fixed` (S3); `RECOMP_NET_OWN_SCALE` opt-in, BLiNX 2 only (S4); toolkit netplay.md (R3); session scale capped at 8 (N1).

## A2. The host's visibility at a fixed lag

- [ ] A2.1 Push buffer kicks tagged with the guest poll; GET_REPORT takes its segment's tag; per-poll result hook on the host.
- [ ] A2.2 net_proto v3: INPUT carries the aux ack and records; net_session aux stream (push, get with timeout, ack, resend).
- [ ] A2.3 net_occ: records, fold, lag K from the delay floor; `occ_fixed=host`.
- [ ] A2.4 ctests: record encoding, fold determinism, aux stream over loopback with loss.
- [ ] A2.5 Gates and a cross-machine session with mixed scales, 0 desyncs; flares hide (occ_log on both).

## B. Per-player aspect, HUD keys, glow

- [x] B.1 The guest's aspect readers follow the session's aspect (lod_guest_aspect): planes, split restore and sides, sea fan. The draw-path route was measured and dropped (D4).
- [x] B.2 The HUD layer's sprite queues declared (enhance_net_exclude_aspect).
- [ ] B.3 Long A/B (16:9 vs 4:3, HUD on and off) inside the declared ranges.
- [x] B.4 Aspect and HUD keys out of the compared keys (`~` lines). Hud switch and glow stay compared (follow-up).
- [ ] B.5 Gates and a cross-machine session with mixed aspects.
