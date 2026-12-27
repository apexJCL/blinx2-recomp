## 1. Measure

- [x] 1.1 Per-poll trace (`RECOMP_TRACE=net_pace`) carries the ratio, tails, starved, drops, tempo and splices; the `[NETPACE]` summary the tempo and splices (toolkit ba8ab768, 6a9eeb2f).
- [x] 1.2 `coop_pace_report.py`: an "in play" column (tails, starved ms and drops a minute, ratio off 1 at p95, tempo p5-p95) with pytest.
- [x] 1.3 Harness `runs/coop-audio/` (from coop-pacing): PC solo stock and det, PC↔Deck, Mac↔Deck; Deck capture with `pw-record`, Mac with SDL's disk driver, `wavscan.py`.
- [x] 1.4 Baselines on main: pc-solo-1, pc-det-1, pd-base-1.

## 2. Time stretch

- [x] 2.1 `apu_stretch` (pure WSOLA, D1) + ctest `tests/apu_stretch`: identity at tempo 1, flush gives back the whole input, pitch kept at 0.7/1.3/0.95 and a wobbling tempo, no step above the tone's own.
- [x] 2.2 `apu_drc_tempo` (D2) and the ctest's producer/device simulation (full speed, 70%, heavy frames, ramps, a step, a hitch).
- [x] 2.3 SDL3 and XAudio2 session paths through the stretch, the ratio held at 1, flush at session end (D3); `audio_stretch=0` A/B key; env and reset-statics rows.

## 3. Wine's XAudio2

- [x] 3.1 Tails only when the voice is down to its last buffer: an own in-flight count (submit +1, OnBufferEnd -1), since FAudio reports bytes required at passes with ~20 buffers still queued (D5).
- [x] 3.2 `audio_out_raw` debug tap: what the backend hands the voice, in order, tails included.

## 3b. Stalls

- [x] 3b.1 The tempo's rate holds through a stall over 100 ms and its catch-up (1 s); the integral grows only near the target and always unwinds (8dced6b5, 557405b7). The ctest's simulation gains 1 s stalls, 2.5x catch-ups and a repeated stall.

## 3c. Review (notes/coop-audio/review.md)

- [x] 3c.1 F1 flush capped to the voice's room with a faded cut; F2/F3 `apu_guard_starving` counts frames, ctest, drift shown in the session line; F4 no search at tempo 1 (ctest: quiet then loud); F5 SDL keeps going after a refused piece.

## 4. Verify

- [x] 4.1 PC↔Deck (pd-new-3) and Mac↔Deck (md-new-4) after numbers (design table). PC↔Deck was not rerun on the stall rule and the unwind (the PC went down at 09:38).
- [x] 4.2 Gates on toolkit 557405b7: Mac build; POSIX ctests (248 pass, 0 FAIL); cat pytest (491 pass) and ruff; Metal goldens (attract, stage1, story pass); D3D11 goldens under Proton on the Deck (pass; the PC was down, so the exe was cross-built on the Mac).
- [x] 4.3 build-all on toolkit 557405b7 (`runs/build-all/20261225-111809`): BLiNX 2 and BLiNX 1 pass on macOS and Windows (Windows cross-built on the Mac, the PC being down); Linux skipped. The PC D3D11 native goldens are follow-up 5.1.

## 5. Follow-ups

- [ ] 5.1 PC↔Deck rerun on the final toolkit (557405b7) and the PC D3D11 native goldens, when the PC is back.
- [ ] 5.2 Stalls of 200-450 ms in the VS race that both peers see at the same poll (ADX opens near them) are now the only starvations in play; they are pacing, not audio.
- [ ] 5.3 pd-new-2 hit a guest-RAM desync at poll ~3770 (pages 0x008e0000, 0x00ec0000, 0x03d80000, 0x03da0000), once in about 14 sessions; the code this change touches is host-side only (unconfirmed whether it is related; pd-new-3, md-new-3 and md-new-4 on later builds ran clean). Report kept on the Deck (`coop-audio/pd-new-2/net/reports`).
- [ ] 5.4 Det mode outside a session starves at loads and refuses buffers in catch-ups (pc-det-1: 34 starves, 4.2 s, 167 refused); replays only, nobody hears it.
- [ ] 5.5 A game under half speed (tempo floor 0.5) still starves; the D7 tail covers it.
- [ ] 5.6 coop-pacing 7.1 is done here: tick it when this merges.
