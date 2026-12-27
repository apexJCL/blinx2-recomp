## 1. Toolkit (feat/det-pipe-speed)

- [x] 1.1 Tracker: spans widened in place (slot plus list epoch), cached
      bases, `cov_ok` and `tex_all_ok` fast paths (D1).
- [x] 1.2 Light walk: whole runs of 0x0B00-0x0BFF and noninc
      0x1800-0x1818, `nv2a_pipe_track_wants`, `nv2a_pb_exec_light` (D2).
- [x] 1.3 Copy: job list, sorted and coalesced, split with the `nv2a-copy`
      helper at 512 KB or more; bounded helper shutdown (D3).
- [x] 1.4 Write-backs name their rows; the shadow takes them after the
      gate; `read_base2` with one range held (D5).
- [x] 1.5 Stop gate -1, atomic `s_pipe_mode`, inline render half when there
      is no pipe thread, handshake on the dxvk-native headless build (D6).
- [x] 1.6 docs/reset-statics.md rows for every new static.

## 2. Tests

- [x] 2.1 tests/pipe_track: widen, tex once, run, fast paths (mutation
      checked), the `wants` filter.
- [x] 2.2 tests/pipe_sync: the stop gate returns -1; plain, TSan,
      ASan+UBSan.
- [x] 2.3 tests/posix_ctest.sh 0 FAIL (Mac).

## 3. Validation

- [x] 3.1 Det RAM hash equal to stock on Mac Metal, Deck native, Deck
      Proton and native Windows D3D11, every arm (D7).
- [x] 3.2 fps table, stock / `copy` / `off`, four hosts (D7).
- [x] 3.3 `verify`: copied ranges the guest rewrote while drawn are
      counted, and no read comes from guest memory.
- [x] 3.4 Mac host + Deck joiner session with det.pipe on, in step
      (239/240 checks in step, no desync).
- [x] 3.5 Goldens off and on: BLiNX 2 and BLiNX 1 on Metal, Deck Proton and
      the PC; Shadow on Metal.
- [x] 3.6 build-all with the toolkit and CLI worktrees (Linux leg skipped:
      the PC was on Windows).
- [x] 3.7 Review and re-review; findings fixed (09cec21b, 7e544eaf).

## 4. Follow-ups (TASKS at merge)

- Deck CPU clock: in gameplay, stock and det.pipe `copy` run at 2.42 GHz
  and `off` at 3.46 GHz (amd-pstate-epp, under the power cap). Look at the
  det ring's park (many short sleeps per flip) (D7).
- det.pipe inline mode keeps `nv2a_pb_pipe_busy` true from submit to drain,
  so the netplay idle overlay does not show (review #4).
- The handshake's headless check covers `RENV_HEADLESS` only, not the other
  dxvk-native demotions to the CPU rasteriser (review #5).
- A write-back that fails after its gate (out of memory, a failed map)
  still mirrors its rows from guest memory (review nit).
