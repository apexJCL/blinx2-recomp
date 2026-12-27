## 1. Measure

- [x] 1.1 `src/net/net_pace.{c,h}` (samples, percentiles, trimmed mean, spread, summary line); ctest `tests/net_pace`.
- [x] 1.2 net_session: per-poll interval, wait and slack (arrival stamps per remote poll); `[NETPACE]` line every 1800 polls and at the end; `RECOMP_TRACE=net_pace` per-poll lines; env row.
- [x] 1.3 Audio counters `xa2_stats` (underruns, starved ms, tails, refused) in apu_sdl.c and apu_xaudio2.c.
- [x] 1.4 Harness `runs/coop-pacing/` (Mac host, Deck joiner, PC host; pad scripts from coop-demo2) and `cat/scripts/coop_pace_report.py` with pytest.
- [x] 1.5 Baseline A/B numbers on the current build: Mac↔Deck, PC↔Deck (posted).

## 2. Pacing

- [x] 2.1 kernel: `xbox_GuestDetPaceRate(ppm)`, `xbox_GuestDetPaceRebase()`; session slip 4 periods (D2). Later: a wait rebases, a host's own lateness is caught up for 60 periods (the 4-period limit cost the Deck 6%).
- [x] 2.2 net_session: slack trimmed mean, partner slack in INPUT (proto v2), rate from E (D3); enhance_net applies it each poll and rebases after a wait.
- [x] 2.3 Adaptive delay per peer (D4): target, hysteresis, step up/down at the poll; `net.delay_auto` key and env row; START carries it.
- [x] 2.4 Packets (D5): history 16, 10 ms resend while waiting, resend on a stale ack.
- [x] 2.5 net_session ctest: two sessions over loopback with injected per-peer frame jitter and a hitch; same pairs on both sides, delay change mid-run, rate sign and convergence.

## 3. Hitches

- [x] 3.1 Shader cache root pinned to the first `xbox_path_init` (D6); ctest `tests/path_shader_cache`.
- [x] 3.2 macOS AWDL line at session start.
- [x] 3.3 Windows sleep precision check (`xbox_HostSleepNs`): already a high-resolution waitable timer; nothing to change.

## 4. Audio

- [x] 4.1 `apu_drc` (pure) + ctest; `xa2_set_ratio` in both backends; no queue trim (D7); the target grows on starvation, 48-128 ms; XAudio2 session voice 16 buffers (32 after the review run pd-rev-1).
- [x] 4.2 `apu_guard` (pure) tail and fade-in + ctest (no step above the signal's); device-side hook in SDL (get callback) and XAudio2 (voice callback).
- [x] 4.3 `xa2_session(on)` from enhance_net; remove the old 100 ms fade event.

## 5. Line and docs

- [x] 5.1 `net_status` slack/rate, live delay in the connection line; net_stats ctest.
- [x] 5.2 Toolkit docs (`docs/runtime/netplay.md`), cat `docs/env.md` rows.

## 6. Checks

- [x] 6.1 Mac build, posix ctests 0 FAIL, cat pytest + ruff.
- [x] 6.2 After A/B: Mac↔Deck, PC↔Deck, 0 desyncs, numbers.
- [x] 6.3 Metal goldens, D3D11 native goldens (stock unchanged), build-all with this TOOLKIT.

## 6b. Review fixes (2026-12-25)

- [x] R1 The frame thread owns the drc, the ratio and the XAudio2 voice size; `xa2_session` only sets the flag; `apu_drc_follow` resets on a change (SDL and XAudio2); ctest `test_follow`.
- [x] R2 Session queue ceiling (target + 150 ms; XAudio2 capped to leave a buffer free) with a fade-out, drops and the guard's fade-in; `dropped`, `queue max` and the trace's `hw`; `coop_pace_report` reads them; ctest `test_ceiling`.
- [x] S1 `net_pace_legacy` forces a fixed delay on a joiner too; the env row notes that the old fade is gone.
- [x] S2 `RECOMP_AUDIO_BUF_COUNT` keeps its stock clamp of 8; only a session takes 32 (16 cut ~2000 periods a session on the Deck), and after it the limit returns to the stock count.
- [x] S3 `test_paced`: the det pacer's debt-only rebase, the delay steps down, a run with 20% loss, and a second try for the wall-clock checks.
- [x] S4, N1, N2, N4, N6 Comments, atomics on the device threads, stale pace fields ignored, the "or `net.delay` when higher" text.
- [x] O3 `net_session_delay()` documented as live and host-only; `net_session_delay_floor()` added for anything guest-visible.
- [x] Re-review: F1 the XAudio2 limit returns to stock only under the stock count (no refusal of the buffer that brought it there); F2 the ceiling's cap leaves a buffer free for buffers under a period; N8 the first solo period after a session that ended mid-drop fades in (both backends).
- [x] N5 `net.delay_auto` default on: approved by the user (2026-12-25).
- [x] Rerun the checks: Mac build, posix ctests (246 pass, 0 FAIL; net_session 6 of 6), cat pytest and ruff, Metal and D3D11 native goldens, PC↔Deck runs pd-rev-1 (16 buffers) and pd-rev-2 (32), the Deck's session end then solo play at ratio 1.0, build-all (runs/build-all/20261225-024532).

## 7. Follow-ups (TASKS)

- [x] 7.1 Sound time-stretch for a peer slowed past 5% (a partner that cannot hold the speed). Done in openspec change coop-audio.
- [ ] 7.2 Shader warm-up pass before a session's first frames (research item 5).
- [ ] 7.3 The Steam Deck at render scale 2 in split screen runs below the game's speed in the heavy scenes under Proton (both pacings); per-player settings would let it play at scale 1.
- [ ] 7.4 GLES: the audio rate control and tail are backend-agnostic (SDL), nothing to mirror; the pacing is in the kernel.
- [ ] 7.5 After a session the device queue keeps the level the session left (up to the ceiling, about 280 ms at a 128 ms target): det runs have no queue-depth pacing and the ratio is 1, so solo play can hear the game that late for the rest of the run. Let the drc drain to the stock level after ENDED, or drop once with a fade at ENDED (re-review N9).
