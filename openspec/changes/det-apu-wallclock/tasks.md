## 1. Probe

- [x] 1.1 Det-only counters of sequencer-held frames and of holds that ran
      out, in the `[NETPACE]` summary (toolkit 9fe6d00e)
- [x] 1.2 Mac↔Deck session det-probe-1: held 0, expired 0 on both peers;
      BLiNX 2 never stops the sequencer in the menus. The desync in that
      session (window 11, page 0x00ec0000) came from something else (see 4)

## 2. Fix

- [x] 2.1 `mcpx_apu_frame_kind_det`: the hold counts 50 granted frames
- [x] 2.2 The VP voice-lock hold gives up at once in det mode
- [x] 2.3 ctests: apu_monitor `frame_kind_det_case`, apu_vp
      `det_hold_gives_up_at_once`
- [x] 2.4 reset-statics rows for the probe counters
- [x] 2.5 Desync reports keep this peer's bytes of each differing page

## 3. Inventory of wall-clock reads reachable in det mode

- [x] 3.1 Listed in design D4: two APU reads changed guest-visible work
      (fixed); the rest are host stats, traces, or virtual already. Open:
      the GR notify handshake's wall-clock bounds (follow-up)

## 4. The det-probe-1 desync (page 0x00ec0000 after a 4.8 s host stall)

- [x] 4.1 Tried to reproduce it at the same poll (Mac host, state_hash on
      both peers). None reproduced it; whole-RAM hashes were equal on every
      poll:
      - a whole-process stop (SIGSTOP, 4.8 s);
      - CPU load (28 busy loops, 12 s);
      - disk load (two 2 GB fsync writers, 20 s).
      The original stall came while a from-scratch ctest build ran on the
      Mac, during the title's cache copies (title_tex_us.tmp,
      uniform_tex.tmp). pd-new-2 (PC↔Deck) also had 0x00ec0000 among its 4
      pages, with no big stall. The root cause is still open.
- [ ] 4.2 Byte diff of the page from the two reports. Reports now keep the
      page bytes (2.5), so the next desync in the field names the variable
      Still open at merge: the root cause of the 0x00ec0000 desync is not
      known (D1 never fired in any session: held 0, expired 0). Follow-ups
      for TASKS: this item, and the GR notify handshake's det audit (D4).
- [x] 4.3 The desync freeze: both games stopped in the det scheduler with
      no way out. Design D5 is now implemented: the game plays on alone,
      the menu offers Quit the game, and `net_desync_exit` serves harnesses.
      The harness watchdogs also end both peers on a desync or a token stall
- [x] 4.4 Checked D5 in Mac↔Deck sessions on toolkit 3babf9d4:
      - d5-1 (`net_desync_at=600` on the Mac): both peers detected the
        desync and played on alone to their quit timers, with no token
        stall. The two reports' `page-07ff0000.bin` differ only in the last
        byte, the flipped one.
      - d5-2 (`net_desync_exit` on both): both exited with code 3.
- [x] 4.5 The faithful repro (allowed once by the orchestrator): two
      attempts, repro-1 and repro-2, each a from-scratch build on the Mac
      outside the Mac lock from poll ~300. Neither desynced: whole-RAM
      hashes equal over 6749 and 8656 polls. These ran on the fix build:
      the probe build's Mac exe was rebuilt over, so there is no A/B. One
      possible cause, unproven: the VP hold, if a guest thread could unlock
      a voice during its wall-clock wait

## 5. Gates

- [x] 5.1 Mac build, POSIX ctests (0 FAIL), cat pytest and ruff
- [x] 5.2 Metal goldens; D3D11 goldens on the PC: pass on a78d5366 and on 3babf9d4
- [x] 5.3 build-all (BUILD_ALL_REF=the tracker item, toolkit 3babf9d4): BLiNX 2 and BLiNX 1 pass on macOS and Windows (PC native); Linux skipped (PC on Windows), runs/build-all/20261225-143655
- [x] 5.4 Long Mac↔Deck session long-1 (15 min, 23227 polls): no desync,
      whole-RAM hash equal on every poll, counters equal (held 0, expired 0)

## 6. Rebase and review fixes

- [x] 6.1 Rebased onto toolkit posix-host/portability 615eb6b6 and cat main
      a31271ef (the coop-audio squash). New toolkit shas: 9fe6d00e is
      b600d636, a78d5366 is 6d905f96, 3babf9d4 is eb311cb8. env.md Debug
      count 182
- [x] 6.2 Review (notes/det-apu/review.md) fixes, toolkit 8fc0dcd0:
      - R1: `end_done` set before the `net_desync_exit` block, so the exit
        hook no longer waits 10 s or logs a false copy-back line;
      - R2: the first frozen poll waits (up to 4 s) for the report, so the
        page dumps come from the guest near the window that differed;
      - R3: a launch-page session skips the guest hold on a desync and
        plays on alone, with the Quit row, until the relaunch at 20 s;
      - S1 toast period, S2 `net.quit` help, S3 one `[NETPACE] desync`
        summary, S4 no FROZEN store over ENDED
- [x] 6.3 Gates on 8fc0dcd0: ctests 248 pass, 0 FAIL; cat pytest and ruff;
      Mac↔Deck sessions:
      - d5-3 (`net_desync_at=600` on the Mac): the Mac's report came before
        it played on (polls 631), both played to their 120 s timers, no
        token stall, and the two `page-07ff0000.bin` differ only in the
        flipped last byte;
      - d5-4 (`net_desync_exit`): both exited with code 3 right after the
        report (Deck 22 s from start), no copy-back wait
      Metal goldens and the PC's native D3D11 goldens pass (attract, stage1,
      story). build-all not rerun: the fixes touch only enhance_net, the
      menu and docs, so the 3babf9d4 pass stands
