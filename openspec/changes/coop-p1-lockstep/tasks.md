## 1. Net core (toolkit `src/net/`)

- [ ] 1.1 `net_proto`: packet layout (header, HELLO/WELCOME/REFUSE/START, SAVE chunks and acks, INPUT, DESYNC, PAGES, PAUSE, BYE), encode and decode; ctest of round trips and rejects.
- [ ] 1.2 `net_sock`: UDP socket, BSD and Winsock, timed receive.
- [ ] 1.3 `net_session`: host/join, handshake with build, settings and mod hash, save transfer, receive thread, input rings with delay `D`, blocking poll, keepalives, disconnect clock, pause.
- [ ] 1.4 `net_hash`: spread RAM hash, windows, page vectors; desync freeze and report data.
- [ ] 1.5 ctests: two peers in one process over loopback: handshake, refused settings, 2000 polls in step, forced desync (one byte changed) found in its window, disconnect (5 s note, 20 s end on a short clock), save transfer.

## 2. Run glue

- [ ] 2.1 `usb_gamepad_set_lockstep` at the game tap and on the USB report path; session ports polled and connected.
- [ ] 2.2 `enhance_net`: keys (`RECOMP_NET`, `net.*`), det profile set in code, refusals, path-ready hook, scratch hdd and saves, toasts, reports.
- [ ] 2.3 `det_pace=net` catch-up; occlusion guess counter; audio fade.
- [ ] 2.4 Mod API v18 `XBOX_MOD_LOCKSTEP_SAFE`; cat's mods flagged.
- [ ] 2.5 Netplay page.
- [ ] 2.6 Env rows (toolkit table, cat `docs/env.md`).
- [ ] 2.7 Relaunch start flow (`recomp_relaunch`, page Start, `RECOMP_NET_RELAUNCH`, back to normal play at the end).
- [ ] 2.8 Copy back on a clean end, backups (3 kept); none on desync or lost link.
- [ ] 2.9 Gaps: D3D11 waiting note (`on_idle`), joiner RTT, BYE on SIGTERM/SIGINT, clean gen diff against base.
- [ ] 2.10 The tracker item hooks: `state_exclude`, `nv2a_report_hook`, sim/render key split.

- [ ] 2.11 Review fixes (review of 2026-12-24): exit-path copy bounded at 10 s, guest held for the copy and busy checks passed to `saves_import`, page start refused while saving, pending sessions zipped to `netplay-backups/session-*.zip`, return-routability pin on the host (spoofed-HELLO ctest), GLES `on_idle` gap announced, exit hooks after the relaunch target resolves, close-on-exec by `close_range` or `/dev/fd`, early PAGES kept, D3D11 idle shows the last presented frame, stock order of the title-stick note, atomic state, `net_desync_at` row, exclusions only for mods that are on, 15 s exact settle under `det_pace=net`.
- [ ] 2.12 Re-check fixes (2026-12-24): a CSPRNG session id per host candidate, taken on at the pin (reflection-attack ctest); the D3D11 idle hook pumps the window whatever the overlay, so the copy-back hold stays responsive; Windows relaunch starts the child at once and the child waits on the parent (`RECOMP_NET_RELAUNCH_PARENT`, 15 s) before the port; `render.backend_class` refuses a GPU and CPU pair; the exit begin stage and `recomp_exit_hook_run` run once, a second caller waiting for the first; no double `render.` prefix in the handshake info.

## TASKS rows (for the coordinator to copy into cat/TASKS.md)

- GLES has no `on_idle` (coop-p1-lockstep D5): during a netplay wait the window holds still and the waiting note does not draw; `gles_on_idle` says so once per run. Port D3D11's idle redraw once the GLES backend passes P3, or with the GLES netplay leg.
- Audit GPU writes into guest RAM for netplay (coop-p1-lockstep D12, task 3.2): every path where a backend writes guest memory (report and semaphore writes, `sync_guest` read-backs, blits to guest surfaces, the CPU rasteriser) must give the same bytes on Metal, D3D11 and GLES, or sit behind the det profile; list them with their state under `notes/` and add a ctest where a path can run standalone.
- A headless peer (no GPU backend, the CPU path) against a Metal peer desyncs at hash window 124 of the coop2p pad scripts (runs/ITEM-coop-p1/smoke6-8, page 0x009f0000); Metal against Metal, Metal against D3D11 and headless against headless stay in step. Such a pair is now refused at the handshake (`render.backend_class`, D3); the difference itself is left to the GPU write-back audit, after which the refusal may be lifted.
- Division by zero is defined globally (coop-p1-lockstep D12): a title whose SEH handler relies on #DE (vector 0) would not see it. If one turns up, add a game-level switch that keeps the raised exception for that title.

- `render.backend_class` is taken at the handshake, before the first pushbuffer method: a D3D11 or GLES run that is demoted to the CPU rasteriser afterwards (no window, a lost context) still says `gpu` and would desync against a GPU peer. Have the demotion end a running session with a clear reason (or re-announce the class), coop-p1-lockstep D3.

## 3. P0 handoff

- [ ] 3.1 Lifter: defined division by zero and idiv overflow; pytest; gen diff BLiNX 2 and BLiNX 1.
- [ ] 3.2 Audit GPU writes into guest RAM; audit direct host libm calls feeding guest state; fix or gate what differs.

## 4. Gates

- [ ] 4.1 Mac build, posix ctest 0 FAIL, tools pytest, cat pytest and ruff.
- [ ] 4.2 Stock goldens: BLiNX 2 Metal and D3D11 (Proton on the Linux/Proton host); BLiNX 1 Metal (lifter).
- [ ] 4.3 build-all.
- [ ] 4.4 LAN: 30 minutes Mac against Linux native at D=2 with no desync; Mac against Windows under Proton. Native Windows at the next Windows boot.
