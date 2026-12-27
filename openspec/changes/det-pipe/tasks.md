## 1. Toolkit

- [x] 1.1 The spike's split (a6d998c6) and state_hash_every (1fa82646) on
      `feat/det-pipe` off posix-host/portability.
- [x] 1.2 `det.pipe` / `RECOMP_DET_PIPE`: config row, main-table bind,
      `nv2a_pb_det_pipe_set` from enhance.c; the spike's debug key removed.
- [x] 1.3 `nv2a_pipe_sync.c`: drain, barrier, position-aware gate.
- [x] 1.4 The fence guard and marks (`fence`, `all`, `off`); measured (D3).
- [x] 1.5 The copy guard: `nv2a_pipe_track.c`, the shadow, `vtx_mem`,
      `tex_read_mem` on Metal and D3D11; `verify`. After review: the whole
      segment copied, array spans over merged batches, textures once a
      flip, reads the copy lacks wait for the next grant, alias checks use
      the copy or skip, bounded shutdown (D3, D7b).
- [x] 1.6 PacingFlip from the visible half (D5).
- [x] 1.7 The handshake compares `det.pipe` as it will run (D4).
- [x] 1.8 docs/runtime/config.md, netplay.md, reset-statics rows.

## 2. Tests

- [x] 2.1 tests/pipe_sync: plain, TSan, ASan+UBSan; mutation checked.
- [x] 2.2 tests/pipe_track (spans, cube, program change, RANGE_MAX, tex_out, cache).
- [x] 2.3 tests/posix_ctest.sh 0 FAIL (252 pass, Mac).

## 3. Game (cat)

- [x] 3.1 docs/env.md rows: `RECOMP_DET_PIPE`, `det_pipe_guard`,
      `state_hash_every`.
- [x] 3.2 packaging/config.default.toml: commented `[det] pipe`.
- [ ] 3.3 TASKS: GLES and CPU keep the stock walk under det.pipe (GLES needs
      its context on the pipe thread); filed at merge.

## 4. Validation

- [x] 4.1 Det RAM hash, stock vs det.pipe: Mac Metal, Deck native, Deck
      Proton, native Windows D3D11 (D9).
- [x] 4.2 Mac host + Deck joiner session with det.pipe on, in step (180 checks, no desync).
- [x] 4.3 fps table, stock vs det.pipe per host (D9).
- [ ] 4.4 Goldens, key off and on: BLiNX 2, BLiNX 1, Breakdown, Shadow on
      Metal, the Deck and native Windows.
- [x] 4.5 build-all with the toolkit and CLI worktrees (BLiNX 2, BLiNX 1: macOS and Windows pass).
- [x] 4.6 Review, re-review after fixes.
