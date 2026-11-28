Conventions: toolkit branch `ITEM/walker-idle` off `posix-host/portability`
(159860c2); cat branch `ITEM/walker-idle` off `main` (8608dd1a).

## 1. Default (toolkit)

- [x] 1.1 `nv2a_run_ahead_depth`: unset 64, deterministic off, `0`/`off`
      off, N capped at 1024, other values 1.
- [x] 1.2 `run_ahead_init` takes it; an explicit off prints one line.
- [x] 1.3 `recomp_env.h` row text.

## 2. Tests and gates

- [x] 2.1 `tests/gr_notify`: the depth cases.
- [x] 2.2 POSIX ctests, 0 FAIL (169 pass at 5961ea65); Mac build (BLiNX 1
      and 2). build-all on the toolkit at f08db014 (TOOLKIT=wt/ITEM):
      BLiNX 1 938eb5f macOS and Windows pass (runs/build-all/
      20261111-150225); BLiNX 2 8608dd1 macOS and Windows pass with the
      workspace CLI (runs/build-all/20261111-150405). Its first leg failed
      at its `[cli]` pin v0.22.0, which predates `enhance.hud.font_gap`
      in cat main's game.toml: not this change.
- [x] 2.3 Deck: the user's 1-3 recording, stock and enhanced, before and
      after (method). Heavy section: stock 27.6-29.5 -> 30.0 fps,
      kick wait 19-24 -> 3 ms; enhanced 20.8 -> 25.9 fps, 35 -> 4 ms.
- [x] 2.4 PC (D3D11 native) goldens: BLiNX 1, BLiNX 2, JSRF, SSX 3, Auto
      Modellista, Burnout 3 (BLiNX 1, AM and B3 have no golden: on/off
      route A/B instead). BLiNX 2 pass; BLiNX 1 and AM clean and equal
      on/off; JSRF, SSX 3 and B3 pass or run clean with their game-level
      off (2.7).
- [x] 2.5 Metal and Deck goldens: BLiNX 2 pass on both (attract, stage1,
      story). BLiNX 1 has no golden: a Mac Metal 90 s on/off run (16.7 ms
      steady, no fault) and the Deck runs of 2.3.
- [x] 2.6 Deck soak: 30 min of BLiNX 2, no hang, desync or audio drift
      (60000 flips, timeouts/dropped/late 0, audio +12 ms over 1792 s,
      starves 0).
- [x] 2.7 Any game that diffs or misbehaves: game-level off plus a follow-up.
      Burnout 3 (flips stop after _FEMain.xmv), SSX 3 (menu 45
      against 55 fps, notify stall), JSRF (dogenzaka captures
      shift one flip); each on `ITEM/run-ahead-off` in its
      repo, guarded by the toolkit's RECOMP_ENV_HAVE_RUN_AHEAD_DEFAULT.
- [x] 2.8 Movie transitions with run-ahead on (B3's hang came after a
      movie). BLiNX 2: logo_mgs, logo_artoon, blinx2_opening,
      title_movie_1a (Deck soak, 60 loops, 1200 flips after the last) and
      r0_opening (Mac Metal @story-load, 1200 flips after, timeouts 0).
      BLiNX 1: microsoft, artoon001, op01, h_title02a, h_title01a (PC
      1200 flips after, Mac 600, Deck 1200). The other in-game movies
      (BLiNX 2 prologues, IM_*, boss, ending, extras; BLiNX 1 Boss*,
      end_*, tomtom*) have no scripted route and are not covered; every
      movie in both games plays through the same CRI Sofdec player.

## 3. Docs

- [x] 3.1 `docs/env.md` row (cat).
