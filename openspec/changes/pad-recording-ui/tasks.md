Worktrees:
- `wt/<name>/xboxrecomp`: a branch off `posix-host/portability`.
- `wt/<name>/cat`, `wt/<name>/xboxrecomp-cli`: a branch off `main`.

Runs and locks:
- Raw runs under `xbox-recomp/runs/pad-recording-ui/`; player bundles under
  `xbox-recomp/runs/report/`. Never committed or published.
- Mac jobs under `lockf -t 3600 ~/.recomp-mac.lock`, `SDL_AUDIODRIVER=dummy`,
  `DEVELOPER_DIR=/Library/Developer/CommandLineTools`. No game window without
  asking the user.
- Windows builds and goldens natively on the PC (`BENCH_BUILD_HOST=bench host-win`)
  when it is up on Windows. The Deck is off-limits since 2026-11-07: Proton
  legs are follow-ups, not gates.

Gates per phase: the Mac build, `tests/posix_ctest.sh` with 0 FAIL, a review. Phases 1-3 change the input path and the menu, which the game
executes, so each also runs the BLiNX 2 and BLiNX 1 goldens on the PC
(D3D11 native), with `RECOMP_MENU=0` as golden.py sets it; nothing may
differ, since no session runs. Metal goldens at the next release round (the
user, 2026-10-30). `sh notes/build-all.sh` with `TOOLKIT=` for each toolkit
merge. Phase 4 (CLI) runs the CLI's pytest and ruff gates.

## 0. Before code

- [x] 0.1 The user answers Q1-Q5 (2026-11-07): page shown, F1/F2/F5 on
  every game, host pad ignored, all saves, setups public.
- [x] 0.2 Read the tracker item's state (2026-11-07: Backlog, not started, so phase 3
  carries it). Phase 3's `!action` steps wait for it; if it
  has not started, phase 3 carries it (its scope as written on the item).

## 1. Session core and the minimal page (toolkit; about 3 days)

- [x] 1.1 `src/usb/pad_header.{c,h}`, pure: write and read the `# xbr-pad:`
  lines under the `# xbr-export: pad 1` marker (design R5); TOML scalars;
  unknown keys kept; control characters (CR and LF included) dropped from
  text values; a BOM skipped; bounded (1024-byte lines, 64 keys, 512-byte
  values). `pad_script_parse` skips a leading BOM too.
- [x] 1.2 `src/usb/pad_session.{c,h}`: the session object (R7): heap step
  buffer, anchors, clock, origin, segment list, state, status under a
  seqlock; `padrec_record_start(path, meta)`, `padrec_record_stop()`,
  `padrec_play(paths, n)`, `padrec_stop()`, `padrec_again()`,
  `padrec_status(&out)`; the menu thread builds into a pending slot, the
  pad thread swaps it in on a port-0 poll under the pad lock (`pad_lock()`,
  formerly `s_anchor_lock`), and the old one is freed only at a later swap
  under that lock (R7). Also `PADREC_ARMED`, `padrec_release()` (an armed
  session starts) and `padrec_set_clock_key()`; `padrec_play` takes one
  segment in phase 1 (chains are phase 3).
- [x] 1.3 `usb_gamepad.c`: route `pad_script_apply`, `script_at`,
  `pad_record` and `usb_gamepad_file_open` through the active session when
  no env key (`RECOMP_PAD_SCRIPT`, `RECOMP_PAD_LIVE`, `RECOMP_PAD_PRESS`,
  `pad_record`) is set; the session's ports join `script_pads()`, so
  `usb_gamepad_game_pads()` and `usb_gamepad_present()` include them (cat
  presses only for those ports); `file_open`'s cached `on` also tests the
  session pointer; `start_open` tracked only with `pad_anchor` set,
  through a lock-free last-name slot (R2); one `PAD_STEPS_MAX` step cap,
  the env script moved to the heap, a record stopped at the cap; rebase counts to the session origin (R2); the host
  state zeroed before the steps while playing (R3; no key, `takeover`
  later); the record's `@end` on stop, exit and signals as for the env record;
  `start_open` kept from the last `pad_anchor` match. Files through
  the usb layer's `utf8_fopen` (`_wfopen` on Windows; `src/usb/` does not
  link `fb_read_file`). The env behaviour is unchanged;
  its storage moves to the heap.
- [x] 1.4 `padrec.clock = auto` (R2): the game default, else poll on the
  game tap, flip on the USB path when flips count, else poll; one
  `[PADREC]` line naming the pick and why.
- [x] 1.5 Actions `padrec.record` (toggle), `padrec.play` (the selected or
  last recording), `padrec.stop`, defaults `F1`, `F2`, `F5` (R3),
  with `mask_until_release` on a chord; each game's `config.default.toml`
  lists them in `[input.actions]` with a comment, and cat's
  `scripts/test_config_default.py` knows the keys; refused with a toast while an env key
  drives the pad, and with the page's toast when the page would refuse
  (record over a playback, play over a record). During a playback a capture request is refused and
  `xbox_enhance_pad_seen` returns 0. Mod API version 9 (R3):
  `XBOX_MOD_API_VERSION` 8 to 9, a "check size before using these" block
  in `struct xbox_mod_api` with `int (*input_capture_try)(int on)` and the
  registration call `void (*on_capture_lost)(void (*fn)(void *user), void
  *user)`; `input_capture` unchanged (ignored during playback); docs and
  the mod template updated. cat's free camera checks `api->size`; its
  toggle uses `input_capture_try` and stays landed with a toast when
  refused; its capture-lost handler lands the camera with the toast.
- [x] 1.6 The Recordings page, minimal: status rows; Record or Stop; the
  start point text (OSK); the list of `<user dir>/recordings/*.pad`, newest
  first, with Play; Stop and Play again while playing; `padrec.start`
  honoured (`ARMED` until the menu closes).
- [x] 1.7 The strip (R4): `NV2A_OVL_PADREC`, with rows in `s_cap_vtx`,
  `s_cap_cmd` and `s_layer_name` (`nv2a_overlay.c`; D3D11 and Metal
  iterate the layers already), armed at the first session; times at the
  session's measured rate;
  states, name, elapsed and total, step and count, progress, warnings,
  action hints; moves to the top when the menu panel overlaps it; ENDED for
  5 s; `overlay.padrec_hud = auto|off` (`on` dropped for phase 1, see 5). The CPU rasteriser only has to
  build; Metal and D3D11 draw it through the shared overlay path.
- [x] 1.8 Keys (R8): CONFIG rows in `recomp_env.h`, `enhance_cfg` reads,
  `docs/runtime/config.md`; cat `docs/env.md` rows.
- [x] 1.9 ctests:
  - `tests/pad_script`: header round trip, a BOM, CRLF, an unknown key, a
    newer format refused, a file with no header read as `boot`, an
    over-long line or too many keys refused, a CR in `notes` written as
    one comment line, a 257-anchor file refused;
  - `tests/pad_session` (new): rebase (a record started at poll 1000 writes
    `g0`; a playback started at poll 5000 presses it at 5000), stop writes
    one `@end`, a swap at the next poll, play again re-arms, the env key
    wins;
  - `tests/usb_pad_game` and `usb_pad_poll` (extended), the isolation the
    design relies on: with a filter that returns `neutral()` (menu open) a
    host press records idle and a session step still reaches the title; a
    host press during playback does not reach the title; an action chord
    never appears in the record;
  - `tests/input_actions`, the defaults clash with nothing: with the
    toolkit's key map, `menu.open` (F10), `overlay.stats` = F3,
    `input.mouse_release_key` = F9 and the free camera's defaults
    (`F6`, `F7`, `End`, `Home`, `guide+y`, `back+right_thumb@400`)
    registered, and BLiNX 2's `walk_key = "LAlt"` set, no `padrec.*` or
    other refusal line appears; F1 fires `padrec.record` and nothing else,
    F7 fires `camera.free.hud` and not a padrec action, and F9 still
    releases the mouse;
  - `tests/enhance_menu`: the page's rows and the actions' registration;
  - `tests/input_actions`: with `menu.enabled` and `overlay.stats` off
    (`RECOMP_MENU=0`), F1, F2 and F5 fire nothing (rule 6, R8);
  - `tests/usb_pad_game`: a session with no env key reaches the title
    through `cat_pad_get_state`'s path (`usb_gamepad_game_pads()` names
    its port) and its anchors see `usb_gamepad_file_open`; a capture
    request during playback is refused and `pad_seen` returns 0;
  - `tests/pad_session/test_threads.c` (new `pad_session_tsan` variant in
    `posix_ctest.sh`; the usb test dir has no TSan wiring): session swaps
    on port-0 polls against file opens in `pad_anchors_open` and flips,
    under TSan; a recording stopped at `PAD_STEPS_MAX` ends with `@end`.
    The capture refusal and `pad_seen` during playback are covered in
    `tests/input_actions`, the session behind a game's own XInputGetState
    in `tests/usb_pad_game/test_session.c`.
- [ ] 1.10 Hand check on the Mac (window only with the user's go): record
  BLiNX 2 from the stage select into 1-1 for about 30 s with the menu
  opened once mid-run, play it back from the stage select with the menu
  kept open for part of it; the same on BLiNX 1. Note the drift in
  `notes/pad-recording-ui/`.

## 2. Import, export and file management (toolkit; about 2 days)

- [x] 2.1 Export: the selected recording through the Files browser's
  export, opening on the Exports root (any folder may be picked; a taken
  name asks before it is replaced, then `fb_write_atomic`), header and
  bytes unchanged. Deviation: the default name is the recording's own,
  since a new recording is already named `<game>-<yyyymmdd-hhmm>.pad`
  (2.2) and a second stamp would only differ by the export's minute.
- [x] 2.2 Import through the in-overlay browser (`.pad`, and `.zip` for
  phase 3): the 4 MB cap (`PAD_FILE_MAX`, `pad_script.h`) passed to
  `fb_import_entry`, then `pad_file_check` (`pad_header.c`: no NUL, the
  marker, the title id naming both games, the anchor and step caps,
  one step at least), a preview with the file's Info and Import or Cancel,
  copied in with `fb_import_unique` (the source's stem, else the default
  name). New recordings are named `<game>-<yyyymmdd-hhmm>.pad` (the
  title's name as a slug, `pad` before the title is known) through
  `fb_import_unique` too (R5).
- [x] 2.3 Rename (OSK, `fb_name_check`; the header's `name` follows through
  `pad_header_replace`; a case-only rename on a case-insensitive file
  system is allowed), delete (confirm, focus on No), Info (the header:
  game and title id, origin, start point, clock, builds, created, host
  OS, notes, length, steps, anchors; "Cannot be played" with the reason
  when the check fails). Deviation from 1.6: A on a list row opens the
  recording's own page (Play, Rename, Export, Delete, then Info), as a
  mod opens its own page, instead of playing at once; F2 still plays the
  last recording. The file a record is still writing refuses Play,
  Rename, Export and Delete with "Stop the record first". While an env
  key drives the pad, Import, Rename, Delete and Play are refused; the
  file's page, Info and Export stay, since they change neither the pad nor
  `recordings/`.
- [x] 2.4 ctests (`tests/file_browser`, `tests/pad_script`): a recording of
  another title refused, a newer format refused, a 5 MB file refused before
  it is read, a Windows reserved name refused on every host, a non-ASCII
  name round trip; the anchor and step caps; the header replace keeping
  CRLF steps. `tests/enhance_menu` drives import, Info, rename, export,
  delete and the env read-only page.
- [ ] 2.5 Cross-host check: record and export on the Mac, import and play on
  the PC (native Windows); a Linux or Deck leg is a follow-up while the Deck
  is off-limits. Pending on a hands-on check (2026-11-07): a Mac record
  needs a game window (the user's go), and an import on the PC goes
  through the menu, which no bench run can drive until phase 3's
  `!action` steps. Covered meanwhile by ctests on the Mac: a CRLF file
  (as Windows writes) imported, renamed and exported byte for byte, and a
  non-ASCII name round trip through `fb_import_unique`.

## 3. Chains, setups and the bug-report bundle (toolkit + cat; about 3 days)

- [x] 3.1 Chains (R6): segments, each with its own clock and anchors, the
  next starting on the poll after the previous one's end; `;` in
  `RECOMP_PAD_SCRIPT`; a `boot` file only first. The strip shows `n/m`.
  Done (toolkit 47e9b523, `pad_session.c`).
- [x] 3.2 `!<action>` steps (if not already merged): the parser,
  the recorder writing fired actions, the replay firing them by name; the
  pad-fireable flag at registration; imported and bundled files fire none
  unless they are `<exe dir>/pad-setups/` setups or the player confirmed
  the listed actions; a refused step skipped and logged once.
  Done (toolkit 47e9b523, dca96f94; cat 0565053a; the tracker item's scope).
  Deviations: the player's own recordings ask for their actions too, as
  imported ones do: only a shipped setup and the command line are
  trusted. A recorded action line takes the last synced poll's count.
  The overlay's actions (and the menu's, screenshots', the recorder's,
  saves', files') are never pad-fireable. Review 1: a mod marks only its
  own actions, during its init (F2). Play uses the action list the
  player confirmed: a file that names another since is refused, on Play
  and on Play again (F8).
- [x] 3.2b "Play setup, then record" (R3): the record arms at the setup's
  `@end`, so its `g0` is where the next segment starts.
  Done (toolkit 47e9b523).
- [x] 3.2c The `requires = [...]` header key (R6): Play refuses a chain
  with an unmet key and names it; the page offers to turn it on.
  Done (toolkit 47e9b523, dca96f94, bcde231f). Deviations: with no
  requires hook (no menu), every `requires` key counts as unmet. A key
  that is a mod's switch goes through the Mods page's toggle and counts
  only while the mod runs, so one that cannot switch live stays unmet
  until the next start. Review 1 (F1): the page turns on only an
  installed mod's switch (`mods.<id>` or its enable key); any other key a
  file names is shown "Needs" with no Turn on, since the file is not
  trusted to write config.
- [x] 3.3 Setups: `<exe dir>/pad-setups/` read only, plus user files whose
  header says `kind = "setup"`; a "Setup" choice on Play (none or one).
  The public export publishes `config/pad-setups/` (the user, 2026-11-07).
  Done (toolkit dca96f94).
- [x] 3.3b xboxrecomp-cli `package/`: stage `config/pad-setups/` beside the
  exe as `pad-setups/` when the game repo has it; pytest case for a game
  with and without it; the CLI's `uv run pytest tests` and ruff gates.
  Done (CLI 3b41c1b). Deviation: the CLI copies the setups as they are
  (4 MB cap each); the runtime checks them when they are read.
- [x] 3.4 cat: `config/pad-setups/` (public) with a first BLiNX 2 setup (boot to the
  debug menu's stage select through `!debug_menu.open`) whose
  header says `requires = ["mods.debug_menu.enable"]`, since that mod
  defaults off.
  Done (cat b9f85651), untested in the game: a bench run can not reach
  the title's PRESS START and then play a setup without a hands-on run, so
  `stage-select.pad` is written from the debug menu's known inputs
  (`scripts/test_pad_setups.py` holds it to what the page reads). A
  hands-on check plays it from PRESS START.
- [x] 3.5 The bundle (R6): `saves_zip` writer with `xbr-report.toml`
  (with the saves manifest's `keys`, `files`, `bytes`), the chain's files
  and both save trees, all of the game's saves; `report_zip_check`: the
  manifest, each `chain` entry matching exactly one `pad/` entry and back,
  `pad/` one level deep and capped, then the saves rules on the two trees; Export bug report on the page with the
  setup choice and a note; the optional log, redacted.
  Done (toolkit 7170a0f2, 796f4d63). Deviations: no log toggle and no
  `game_build` (design R6: no session log file, no game build string;
  the toolkit's version stands in); the note is one line of at most 80
  bytes; chain names are cut to 42 bytes per component.
- [x] 3.5a ctest `tests/saves_keys` (R6 safeguard 1): it links the real
  `xbox_saves_keys_id` and checks that it returns `"zero"` and that
  `xbox_HDKey` and `xbox_SignatureKey` are all zero. If `kernel_xbox.c`
  does not link standalone, the key arrays and the function move to a
  small `kernel_keys.c`.
  Done (toolkit fe8115b8): `kernel_keys.c`.
- [x] 3.5b Re-sign on a keys mismatch (R6 safeguard 2), for the Saves page
  and bundles alike. `saves_zip_check` reports the mismatch instead of
  failing.
  - A C port of save-import's `resign` (glob, size, data range, digest;
    HMAC-SHA1 under the zero key through `xbox_XcHMAC`; roamable only)
    re-signs while the import stages the saves.
  - The reader bounds-checks `saves-signing.toml`: 64 entries, a 128-byte
    glob, `0 <= start < end <= size`, `digest + 20 <= size`, the digest
    outside the data ranges. The file's size must equal the recipe's
    before any write.
  - The file is read only from beside the exe. With no file, every signed
    save is skipped, logged once.
  - Each save shows its plain-words line (R6): "re-signed for this build;
    it may not load on the console it came from" or "skipped: this game's
    non-roamable (console-locked) saves aren't supported yet". A
    re-signed save is also marked "re-signed (keys differed)", and the
    replay is said to run without the skipped ones.
  - `signing = "none"` imports all saves; a missing `signing` key skips
    every signed save.
  Review 1: globs are ASCII only (F7), and the overlap and inside checks
  compare every pair of same-size recipes whose globs can match one file
  name (F5), not only equal globs.
  Done (toolkit 1b3569e9). Deviation: under `signing = "resign"` a save
  none of whose files a recipe matches is skipped too, since nothing says
  how it is signed.
- [x] 3.5c xboxrecomp-cli:
  - Write `saves-signing.toml` from `[saves]` into the build dir and the
    package (beside `pad-setups/`), with a pytest for a game with and
    without `[[saves.signed]]`.
  - `manifest.py` gains the 64-entry and 128-byte glob caps; the range
    checks are already there.
  - `importer.py` `resign` gets the same bounds checks and the size check
    before it writes, with pytests for a short file, an out-of-range
    digest and a digest inside its data range.
  Done (CLI 179bb86). A game with no `[saves]` gets no file, so the
  runtime skips every signed save under a keys mismatch.
- [x] 3.6 Import of a bundle: recordings copied, saves through the Saves
  page's import unchanged (backup to `save-backups/` before any overwrite,
  confirm, quit); under a keys mismatch, the saves are re-signed (3.5b),
  and the import result names any skipped and says the replay runs without
  them.
  Done (toolkit 796f4d63). Import on the Recordings page takes `.pad`
  and `.zip`; a bug report is checked whole at the pick (every chain file
  as a `.pad` import, the saves re-signed under a mismatch) and refused
  whole on any problem. Import copies the recordings in under free names,
  then the Saves page's own preview takes the saves. Imported setups
  become the player's files: their actions are confirmed on Play.
- [x] 3.7 ctests (`tests/saves_zip`, `tests/pad_session`): a bundle round
  trip, a bundle of another title refused, a chain of a flip setup and a
  poll recording, a `boot` file second in a chain refused, a chain entry
  with no `pad/` entry and a stray `pad/` entry refused, a keys mismatch
  re-signing a recipe file to the bytes this build writes (a fixture with
  a fake recipe, no game data) and skipping a file with no recipe, the
  Saves page's mismatch path the same, the C port giving the same bytes
  as `importer.py` `resign` on the BLiNX 2 recipe (81920 bytes, data
  `[0, 33972)`, digest at 33972; a synthetic file, its expected digest
  from Python's `hmac`, checked in as hex), each bounds check refusing
  its recipe, a `saves-signing.toml` inside a zip never read, a refused `!action` skipped and logged, an unmet
  `requires` refused, a chain whose segments together pass
  `PAD_STEPS_MAX` refused before it plays.
  Done: `tests/saves_zip` (the report manifest, names, export,
  check and every refusal, the resign fixtures), `tests/pad_session`
  (chains, actions, requires, the cap), `tests/saves_keys`, and
  `tests/enhance_menu` (a report exported through the page and read back,
  another game's chain file refused, a report with no saves, a full one
  through the saves preview).

## 4. The CLI (xboxrecomp-cli; about 1 day)

- [x] 4.1 `pad_script.py`: the header, `g` and `!action` steps, chains;
  the same `PAD_STEPS_MAX` (131072) over a whole chain, with a test.
- [x] 4.2 `<game> report inspect <zip|pad>`: the manifest, the header, the
  checks. Zip safety as the runtime's: no `extractall`; each name through
  the `sz_name_ok` rules (no `..`, no absolute path, no drive letter, no
  backslash, at most `SZ_MAX_DEPTH` parts); the `SZ_MAX_*` caps (zip,
  entries, file, total) checked from the central directory before reading;
  chain paths only under `pad/`.
- [x] 4.3 `<game> report replay <zip> [--det] [--window] [--trace input]
  [--keep]`:
  - The bundle's `hdd/` is extracted, under the 4.2 rules, into a fresh
    `hdd/` in `runs/report/<stamp>/`, never into a user's saves. It is
    written as plain files and folders with no symlinks, and `UDATA/` is
    always created.
  - `seed_dir`'s checks run on the extracted tree.
  - A keys mismatch re-signs it there with `importer.py`'s `recipes_for`
    and `resign`.
  - `seed_hdd`'s tail becomes `use_hdd(env, dst)`, which makes the tree
    writable and sets both `RECOMP_HDD_DIR` and `RECOMP_SAVE_DIR`. It does
    not remove the tree: the caller removes it in a `finally` unless
    `--keep`, as the golden callers do.
  - `report inspect` and `replay` print each save's plain-words line, mark
    re-signed saves "re-signed (keys differed)", and say the replay runs
    without the skipped ones.
  `RECOMP_PAD_SCRIPT=@...;@...`, the `requires` keys set, `pad_quit`; the Mac locally,
  the PC through `bench`. `--det` adds the deterministic mode, and is the
  default when the header says `deterministic = 1`.
- [x] 4.4 Tests in `tests/` (a fixture bundle with fake saves, no game data;
  fixtures for a `../` name, an absolute name, a drive letter, a
  backslash, too deep, an oversize entry and a chain path outside `pad/`,
  each refused) and the README's entry.

## 5. Later (not in this change)

- `padrec.host_pad = takeover` (R3): a host press stops the playback and
  is masked; the strip's TAKEN OVER state.
- Save-state start points (save-states, parked): a bundle carries a state
  instead of a setup, and Play again loads it.
- A mod API (`padrec_*`) when a mod asks for one.
- `overlay.padrec_hud = on`: the strip for env-driven scripts too, once the
  env path reports a status (dropped from phase 1, the tracker item review).
- Frame advance and pause, with the deterministic mode.
- `cat/TASKS.md`: each phase's merge, the drift notes from 1.10, the Deck
  leg of 2.5.
