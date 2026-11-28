# Tasks: ao-short-frame-fire

Toolkit branch `fix/ao-flicker-4` (off `posix-host/portability`).

## 1. Trigger

- [x] 1.1 Below the memo, fire the first pass at an event whose kinds end
      with the last frame's unique tail, or, only when the last frame has
      none, whose candidate has the last frame's depth draws by its last
      event, on a target one of the last two frames ended on
      (`looks_last`; review 1, B1 and S1).
- [x] 1.2 Keep the last frame's kinds and depth draws and the last two
      frames' final targets; clear them with the history at a loading
      screen.
- [x] 1.3 Count the early fires in the `ao` trace (both backends).
- [x] 1.4 A declined early first pass is not counted, and one at the
      event one short of the memo asks for the colour copy, so the
      fallback still runs (review 1, N1 and N2).

## 2. Repro tools

- [x] 2.1 `ao_fb_force` (debug): every frame at the low count is a
      fallback (and no early fire).
- [x] 2.2 `ao_dump` writes the fallback's copy (`snapfb`), D3D11 and Metal.
- [x] 2.3 `docs/env.md` row.

## 3. Tests

- [x] 3.1 `tests/nv2a_scene_ao` `test_short_past_memo`: a short frame every
      11, with Stage 1's kinds and with the hub's. Each frame fires at its
      last event in one pass, with no fallback. Without the rule, all four
      checks fail.
- [x] 3.2 Negative cases (review 1, S2): `test_short_tail_first` (the PC's
      short `zzzrz` whose `r` reaches the long frame's count fires at its
      last `z`, one pass), `test_short_offscreen` (a display-sized
      offscreen target drawn first never takes the first pass; the shown
      target alternates between two buffers and short frames still fire
      early), `test_short_early_dropped`. All 7 checks fail on 16ca3684.

## 4. Evidence

- [x] 4.1 Forced fallback, the same mask on both backends (Metal flip
      1402, D3D11 flip 1404).
- [x] 4.2 PC D3D11, Stage 1, Deck settings (scale 2, 16:10, lock30),
      before (`bench-logs/20261108-073755`, 6,001 frames) and after
      (`bench-logs/20261108-075443`, 6,301 frames, toolkit 16ca3684):
      fallbacks 38 → 1, missed 5 → 1, passes 5,641 → 5,927, 44 early
      fires.
- [x] 4.3 Mac Metal, deterministic, before and after (7,201 frames each), toolkit 16ca3684 (the trigger code is shared, so
      review 1's rework was measured on the PC only):
      Stage 1 fallbacks 44 → 3, missed 5 → 1, passes 6,900 → 6,910, 48
      early fires; hub fallbacks 0 → 0, missed 0 → 0, no early fire, the
      same passes. The depth-draw test had no measured effect.
- [x] 4.4 Gates at 16ca3684: Mac build, posix ctests (0 FAIL), BLiNX 2
      goldens on PC D3D11 and Metal (attract, stage1, story: pass),
      build-all (all six legs; KUF's macOS leg rerun in
      `runs/build-all/20261108-083317`).
- [x] 4.5 Review 1 rework, toolkit 8c37b96f: PC D3D11 Stage 1, Deck
      settings (`bench-logs/20261108-092853`, 6,301 frames): fallbacks 2,
      missed 1, passes 5,920, 42 early fires. 40 fired at the frame's last
      event. The 7 mid-frame early fires of 16ca3684 (flips 778, 817,
      1048, 1231, 1351, 1479, 4655) are down to 2, both outside steady
      play: 819 (a scene whose 3D grew, all `z`) and 1050 (a scene cut,
      3 events to 7). The second fallback is flip 1233, a scene cut whose
      new frame `zzz` follows `zzrz`; 16ca3684 fired it mid-frame there
      instead.
- [x] 4.6 Gates at 8c37b96f: Mac build, posix ctests (0 FAIL), BLiNX 2
      goldens on PC D3D11 and Metal (attract, stage1, story: pass),
      build-all, all six legs (`runs/build-all/20261108-093851`).
- [x] 4.7 Review 2: `test_short_order_kind` pins the order of the two
      tests (a short `zzrz` after `zzzzrz`) and the depth-draw test's
      kind check (a short `zrz` after an all-`z` frame); a depth-first
      variant and a no-kind-check variant each fail it.
      `nv2a_ao_forget` also clears a freed target from the last two
      frames' final targets (`test_forget`).
- [x] 4.8 Gates at 83b6a6a4: Mac build, posix ctests (164 pass, 0 FAIL),
      BLiNX 2 goldens on PC D3D11 and Metal (attract, stage1, story:
      pass). No build-all: only the trigger and its test changed.
