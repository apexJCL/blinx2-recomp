# Tasks

Toolkit `prelaunch/screen` (off `gles/backend`); docs and this spec on cat
`prelaunch/spec`.

## 1. Spike (D1)

- [x] 1.1 The menu opened on the window's guest thread before the title's
      main, stepped by `enhance_actions_tick`; Metal presents it over black
      with no frame (`runs/prelaunch/metal-first/launch-page-metal.png`)
- [x] 1.2 Route chosen: the overlay menu; no Android Activity

## 2. Toolkit

- [x] 2.1 `recomp_prelaunch_set` / `recomp_prelaunch_run` (platform),
      called by `fb_present_sdl.c`'s guest thread; the D3D11 swap chain
      passes its reason
- [x] 2.2 `pb_backend_caps_of` / `pb_backend_caps`, `PB_CAP_*`,
      `PB_GLES_CAPS` (0 until GLES task 7.1)
- [x] 2.3 `enhance_prelaunch_rows.c` (rows, key to cap, decision, pure) and
      `enhance_prelaunch.c` (key, hook, loop, language after the page,
      `prelaunch_at`)
- [x] 2.4 Menu: Start section (shown only while the page runs; Stats,
      Debug, Recordings hidden then), Start game row (Save, close),
      `prelaunch.show` item (Start and Files), the first-launch switch off
      as a change, expanded while it runs without writing
      `overlay.menu_size`, the language without "applies at restart" there,
      GLES rows read only by caps on every section
- [x] 2.5 `RECOMP_PRELAUNCH` (config row, `prelaunch.show` bound),
      `prelaunch_at` (debug row, comma key)
- [x] 2.6 Docs: `docs/runtime/config.md` key row and "Launch page"; cat
      `docs/env.md` rows

## 3. Tests

- [x] 3.1 `tests/enhance_prelaunch`: rows by caps, phone and touch; GLES
      today and after 7.1 by caps alone; reasons; the decision
- [x] 3.2 `tests/pb_backend`: the caps
- [x] 3.3 `tests/enhance_menu` `test_prelaunch`: stock (no line, no
      section); Android default; the page (focus, switch off and unsaved,
      hidden sections, CPU rows named not offered); Start game saves the
      switch and a change and closes; the next start skips it; Files turns
      it back on (the key removed); Cancel saves nothing; GLES rows by caps
      and read only on Render; Metal offers all; `RECOMP_PRELAUNCH=0`
- [x] 3.4 The stubs in the tests that link `enhance.c` without the menu

## 4. Gates

- [x] 4.1 Mac build, BLiNX 1, ENHANCE on
- [x] 4.2 `tests/posix_ctest.sh build/posix-ctest`: 0 FAIL
- [x] 4.3 cat `uv run pytest scripts`, ruff check and format
- [x] 4.4 Stock unchanged: BLiNX 1 Metal attract frames with the key unset
      against the base build (no prelaunch line; the frames at a flip vary
      run to run on the base build itself under load, and the new build's
      fall in the base's set)
- [x] 4.5 The page on the Mac: shown, `prelaunch_at` Start game saves and
      the game boots; screenshots in `runs/prelaunch/`
- [x] 4.6 Android APK built into `wt/prelaunch/build-android`

## 5. Phone (when the orchestrator hands it over)

- [x] 5.1 Merge or rebase GLES task 7.1 (`gles/backend`) and set its
      `PB_GLES_CAPS` bits if it has not
- [x] 5.2 First launch shows the page; touch works it (rows, sliders,
      Start game); the game boots; second launch goes straight in
- [x] 5.3 Files > Launch page on brings it back; Back on the page does not
      end the app
- [x] 5.4 Screenshots of the page on the phone (`runs/prelaunch/phone/`;
      the user's config.toml backed up to the Mac and restored
      byte-identical, sha256 d6230b2c...)

## 6. iOS and iPadOS (the user, 2026-12-04)

- [x] 6.1 Default on (`enhance_prelaunch_host_default`, ctest), after the
      first-run screen; the controller banner over the page
- [x] 6.2 Docs: `docs/runtime/config.md`, `docs/env.md`, this design (D3, D5)
- [x] 6.3 iOS build check on the Mac (no device install)
- [ ] 6.4 On the iPhone when the orchestrator hands it over: first launch
      after the notices, touch, second launch straight in

## 7. Review fixes (2026-12-04)

- [x] 7.1 Finding 1: `prelaunch.seen` first-launch marker; the switch turned
      off only on the first launch; turned back on, the page shows at every
      launch (ctest: two launches after Files > Launch page)
- [x] 7.2 Finding 3: phone cost hints only on the gles backend
- [x] 7.3 Finding 4: the page and `prelaunch_at` retry the menu's lock for
      up to 500 ms
- [x] 7.4 Finding 5: Start game starts on a failed save (toast, log); no
      page under `RECOMP_CONFIG=none`
- [x] 7.5 Finding 2: recorded as a follow-up (below), not fixed

## Follow-ups

- `display.aspect` applied before the guest (design D4, Q1)
- `nv2a_pb_gles.c opts_drop` reading `PB_GLES_CAPS` (one source, D7)
- Review finding 2 (low): `PB_GLES_CAPS` has `PB_CAP_ANISO` on every
  driver, while `opts_drop` drops `render.aniso` where the driver lacks
  `EXT_texture_filter_anisotropic`, so on such a driver the Anisotropic
  filtering row (page and Render) is a switch that does nothing. Not fixed
  here: the page runs before the GLES backend makes its context, so the
  extension is unknown then. The fix goes with the one-source item above:
  the backend reports its caps once the context is up (a
  `pb_backend_caps_drop`), the menu re-asks its slots' `off` then, and the
  page either probes the extension on the window's context or names aniso
  as "depends on the driver". The test phone's Mali has the extension.
- Windows and dxvk D3D11: a launch page there (D5)
