# Tasks: occ-settle-wait

- [x] 1.1 Deck baseline: base and base `occ_settle_us=0`, stock and
      enhanced, ABBA, plus a GetData trace run.
- [x] 2.1 `nv2a_occ_ops.wait`, the settle's wait loop, `spin`, the waits and
      polls in the totals line.
- [x] 2.2 D3D11: `OccQ` with end counts, the fence, `occ_wait`.
- [x] 2.3 Metal: completed handler, condition variable, `occ_wait`.
- [x] 2.4 `RECOMP_DEBUG=occ_settle_spin` (recomp_env row, `docs/env.md`).
- [x] 2.5 occ_reports: the four-way case.
- [x] 3.1 Deck A/B: branch vs branch `occ_settle_spin`, stock and enhanced
      (BLiNX 1 stage 1-3 replay, flips 1499-1799, ms per flip):
      enhanced fence-read walk 32.24 / 32.41 / 32.06, draw 13.8-14.1,
      settle 7.8, 6-7 queries read per flip; spin walk 32.13 / 30.21,
      17-21k polls per flip. Stock fence-read walk 22.26, spin 22.79.
      Wall 33.33 on every run. The blocking wait (656d6a51) had walk
      40.7-41.6 in 4 of 5 enhanced runs (see design.md). Not run, because
      the Deck went offline mid-series: spin stock 2nd run, fence-read stock
      2nd run, and the `d3d11_calls` GetData traces of dd6c377f.
- [ ] 3.2 Gates: Mac build (done), POSIX ctests 0 FAIL (done), BLiNX 2 Metal
      golden attract, stage1 and story CLOSE (done, at beb7d35b; Metal code
      unchanged since). Open: Deck D3D11 golden (attract, stage1, story) at
      dd6c377f (exe built, Deck offline).
- [ ] 3.3 Open for the orchestrator: Burnout 3 sun glare on native Windows.

## 4. Review fixes (review)

- [x] 4.1 Rebased onto `posix-host/portability` 43f0c7ae (the host
      seam). In reset-statics.md, the `occ_now_us` row moved to
      `d3d11_host_now_us`.
- [x] 4.2 Host seam: the D3D11 body calls `d3d11_host_yield` and
      `d3d11_host_cpu_relax` (Win32: `SwitchToThread`, `YieldProcessor`;
      SDL: `sched_yield`, `pause` or `yield`).
- [x] 4.3 A wait op returns -1 when it cannot wait (D3D11 below 11.4). The
      settle counts no wait for it, so the totals line reads as the spin
      did. The occ_reports case checks this.
- [x] 4.4 The fence is released when the `ID3D11DeviceContext4` query
      fails.
- [x] 4.5 Metal comment: the 1 ms slices are defensive (the status is set
      before the handler, and the broadcast and the check share
      `s_occ_mu`).
- [x] 4.6 Fence flag: `D3D11_FENCE_FLAG_NONE` is 0x1 in the SDK's
      d3d11_3.h (10.0.16299) and mingw's, but 0 on Microsoft's reference
      page. DXVK logs any flag but SHARED as unsupported. The call keeps a
      literal 0.
- [ ] 4.7 Cross-reference for the tracker item (linux-native-vulkan 3.6): the
      dxvk-native build must check that `nv2a_pb_d3d11.c`'s
      `<d3d11_4.h>` include (`ID3D11Fence`, `ID3D11DeviceContext4`)
      resolves against dxvk-native's headers and that DXVK's fence works
      there. The task is tracked there; this is a pointer only.

## 5. Follow-ups (owed, not blocking the merge)

- [ ] 5.1 Native Windows run: the log line reads `occlusion settle: reads
      an ID3D11Fence`, the fence is made with flags 0, and the walk is
      compared fence-read vs `occ_settle_spin` (and the blocking wait of
      656d6a51, to see whether the Deck's clock-down shows on a desktop
      CPU).
- [x] 5.2 Metal walk A/B at c9926f33: the blocking condition-variable wait
      vs `occ_settle_spin`. BLiNX 2 stage1 golden scenario, stock, headless,
      `SDL_AUDIODRIVER=dummy`, ABBA (m1 wait, m2 spin, m3 spin, m4 wait), ms
      per flip over flips 600-2749:

      | Run | Arm | Walk | Draw | Settle | Polls/flip | Flips/s |
      |---|---|---|---|---|---|---|
      | m1 | wait | 8.29 | 3.64 | 2.41 | 11.5 | 33.87 |
      | m4 | wait | 7.77 | 3.51 | 2.45 | 12.8 | 34.29 |
      | m2 | spin | 8.09 | 3.48 | 2.78 | 45124 | 34.30 |
      | m3 | spin | 8.03 | 3.46 | 2.67 | 46502 | 34.14 |

      Wall is 32.1-32.25 ms (paced) in every run. The walk means are equal
      (8.03 wait, 8.06 spin). The waiting settle is about 0.3 ms shorter
      and polls 12 times a flip instead of 45k. The Deck's slowdown does not
      show on the Mac, so Metal keeps the blocking wait. The Mac's walker is
      lightly loaded (8 of 32 ms), so a heavier Metal host (enhanced, or an
      iPad) could still show a clock-down; nothing measured here says so.
- [ ] 5.3 Deck D3D11 golden (attract, stage1, story) at the rebased tip, if
      3.2 is still open.
