Branches: toolkit `input/tilt` off `posix-host/portability` `083d9df1`, in
`wt/tilt-steer/xboxrecomp`; cat `tilt-steering/spec` (this spec and the
`docs/env.md` rows), in `wt/tilt-steer/cat`; AM `tilt/am` off
`android/am-fresh`, in `wt/tilt-steer/am`. No CLI branch (D7).

Mac builds use `export DEVELOPER_DIR=/Library/Developer/CommandLineTools`
under `lockf -t 3600 ~/.recomp-mac.lock`; iOS builds set
`DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer` per command
(notes/am-ios/README.md). Android APKs build on the PC in
`D:\bench\scratch\tilt-steer-bench` under `D:\bench\.bench-lock`. `df -h /`
before anything that writes more than 1 GB.

## 1. The pure model (D1 to D4, D6)

- [x] 1.1 `src/input/tilt.h`: `xbox_tilt_config`, the axis names, the
  sample feed, re-centre, orientation and staleness calls, the published
  value, the arbiter and the core's hook.
- [x] 1.2 `tilt.c`: the gravity filter (D2), theta, steer, the quadrant
  calibration and orientation change (D3), the axis value (D4), the clamps.
- [x] 1.3 `tilt.c`: the arbiter (D6) and the hook `input_core.c` calls,
  with its change count.
- [x] 1.4 `tests/input_tilt` (D11); `docs/reset-statics.md` rows;
  `src/input/README.md` "Tilt steering" section.

## 2. The input core (D5)

- [x] 2.1 `input_core.c`: `xbox_InputSetTiltFilter`, called in `probe` on
  port 0 after the map; the change count into the packet.
- [x] 2.2 `tests/input_tilt` core cases with a fake backend.

## 3. Touch (D9)

- [x] 3.1 `touch.c`/`.h`: the `tilt_centre` control, shown only while the
  config's `tilt` flag is set; its lift calls the re-centre function.
- [x] 3.2 `fb_present_sdl.c`: its CENTRE label.
- [x] 3.3 `tests/input_touch`: the new control.

## 4. SDL and the window loop (D7, D8)

- [x] 4.1 `tilt_sdl.c`/`.h`: sensor init only when offered, open and close
  with `tilt.enabled`, sample events, orientation, staleness; a stub away
  from Android and iOS.
- [x] 4.2 `fb_present_sdl.c`: the event feed and the per-pass sync; a
  re-centre on the return from the background.

## 5. Keys, menu and mod API (D7, D9, D10)

- [x] 5.1 `recomp_env.h`: `RECOMP_TILT_AXIS`, `RECOMP_TILT`,
  `RECOMP_TILT_RANGE`, `RECOMP_TILT_DEAD_ZONE`, `RECOMP_TILT_SMOOTHING`,
  `RECOMP_TILT_INVERT`; trace `tilt`; debug `tilt_nogyro`.
- [x] 5.2 `src/enhance/enhance_tilt.c`/`.h`: the keys, their env binds,
  the clamps and lines, publish to `tilt.c` and the touch flag; get and
  set for the menu.
- [x] 5.3 `enhance_menu.c`: the Controls page group, shown only when
  offered, and the Re-centre action.
- [x] 5.4 `mod.h`/`mod.c`: API v15 `tilt_recentre`.
- [x] 5.5 `docs/runtime/config.md`: "Tilt steering"; the mod API's v15
  line.
- [x] 5.6 cat `docs/env.md`: the six config rows, the trace and debug rows.

## 6. Gates (toolkit)

- [ ] 6.1 Mac build (done: BLiNX 2 macOS); `tests/posix_ctest.sh build/posix-ctest`
  0 FAIL (owed: the full tree needs about 7 GB, under the 40 GB floor;
  the 15 targets the change touches pass).
- [x] 6.2 One BLiNX 2 Metal golden attract run on the Mac against this
  toolkit (stock unchanged).

## 7. Auto Modellista

- [x] 7.1 `packaging/config.default.toml`: `[tilt]` with `axis = "left_x"`
  and the defaults, commented.
- [x] 7.2 `src/tilt_race_mod.c`: the race-start re-centre, guarded by the API
  size; registered in `main.c`.
- [x] 7.3 AM `docs/env.md` rows if the game documents the toolkit's keys
  (it does not: only its own; `docs/android.md` and `docs/ios.md` get a
  "Tilt steering" section instead).
- [x] 7.4 Android APK on the PC against the local toolkit, re-signed on
  the Mac; iOS app on the Mac. Paths and sha256s to the orchestrator; the
  user tests the feel on both phones.

## 8. Hand-off

- [x] 8.1 `notes/tilt-steer/merge-note.md`: squash messages, gates, what
  the user should try.

## 9. Review fixes (review, merge after fixes)

- [x] 9.1 Arbiter: the kept steer follows the active stick; 200 ms of
  rest before tilt takes back; a finger on the touch stick holds it.
- [x] 9.2 A real pad always has the axis (the core passes the source).
- [x] 9.3 The other landscape on the accelerometer's time, opposite only.
- [x] 9.4 Near-flat band (0.30 / 0.40, 0.1 s hold); 9.5 non-finite samples
  dropped; 9.11 repeated and backward timestamps.
- [x] 9.6 AM: re-centre on the grid (countdown start and "1"); tilt gated
  to driving (mod API v15 `tilt_gate`), the menus read the stick.
- [x] 9.8 mods.md v15 row; 9.9 no [TILT] start line on a desktop; 9.10
  sensors closed in the background; 9.12 the re-centre takes the pose
  exactly; 9.13 a failed open keeps the group; 9.14 tilt_centre's zone
  clear of White in AM's layout (test).
- [x] 9.15 Tests: non-finite, dt, rate-free settle, stick reversal after
  drift, real pad vs touch stick, enhance_tilt desktop and phone.
- [ ] 9.16 Gates: full posix_ctest and build-all (on hold for the disk);
  the BLiNX 2 D3D11 attract golden on the PC; the phone builds again.
