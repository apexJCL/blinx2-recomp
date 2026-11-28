## Context

What exists (toolkit `posix-host/portability`, read 2026-11-07):

| piece | where | today |
|---|---|---|
| grammar, recorder, anchors | `src/usb/pad_script.{c,h}` | pure, ctested (`tests/pad_script`) |
| script and record glue | `src/usb/usb_gamepad.c` | `pad_script_read` runs once (static `s_script`, 65536 steps); the script's `t0` is a function static; the record's file comes from `pad_record=` at the first poll and ends at exit, signal or `pad_quit` |
| clocks | `usb_gamepad.c` `s_flip`, `s_polls` | absolute since boot; `pad_clock` picks the record's; a script's first timed entry picks its own |
| game defaults | cat `recomp_env_game.h` | BLiNX 2: `pad_clock=poll`, `pad_anchor=stg\|jingle_stagestart\|song_TITLE\|.sfd` |
| host actions | `src/enhance/enhance_actions.{c,h}` | bindings, chords consumed before the title, `mask_until_release` |
| menu | `src/enhance/enhance_menu.c` | ships on; pages Render .. Saves, Files; title gets `neutral()` while open |
| file browser | `src/enhance/file_browser.{c,h}` | roots, name rules, UTF-8 to UTF-16 on Windows, atomic writes, per-call import cap |
| export marker | `src/enhance/enhance_files.h` | `# xbr-export: config 1` |
| saves zip | `src/enhance/saves_zip.{c,h}`, `saves_store.{c,h}` | stored zip, manifest, UDATA and TDATA trees |
| status panels | `src/enhance/enhance_mod_status.{c,h}` | own layer, hidden while the menu is open |

The order of one poll, both paths:

| step | game tap (cat `pad_input.c`) | USB model (`usb_gamepad_report`) |
|---|---|---|
| 1 host pad + keyboard + mouse look | merged into `g` | `xbox_InputGetState` (or a game's `UsbPadSource`, BLiNX 1) |
| 2 `xbox_enhance_pad_filter` | menu `neutral()`, consumed chords out | inside `xbox_InputGetState` (`input_core.c` `FILTER`), or in the game's `UsbPadSource` (BLiNX 1, `blinx/src/pad_input.c` `pad_get_state`) |
| 3 script | `usb_gamepad_game_press`, OR'd on | `pad_script_apply`, OR'd on |
| 4 mod capture | `xbox_enhance_pad_seen` zeroes `g` | before step 3 (inside step 1) |
| 5 record | `usb_gamepad_game_record` | `pad_record` |
| 6 poll clock | `poll_done(0)` | `poll_done(0)` |

What the poll clock counts differs by path. On the game tap it is the
title's own XInputGetState, about one a frame, and it stops while the title
stops polling (loading screens). On the USB path it is the OHCI model's
report, every 4 ms of host time outside the deterministic mode (det-mode
D20), so it is close to a millisecond clock with a 4 ms grain.

Drift measured so far (det-mode D17 and D22):

- BLiNX 2, flip clock, no anchors: menus and the stage load replay in step
  (stage open at 10.83 s recorded, 10.67 s replayed); in the stage every
  step landed about 1 s late after a load 30 flips shorter. Anchors on load
  ends fixed that.
- BLiNX 2, poll clock: the replay's own record matches the source poll for
  poll. A frame-exact clip (clip3) still ends in death or no death about
  half the time, from state derived from time.
- With the deterministic mode on, the same host replays identically (clip2,
  4073 polls, 5 of 5), but the mode runs BLiNX 2 at about 8 flips a
  second (D24), and the Mac and the PC differ from poll 0.

## Goals / Non-Goals

Goals:
- Record and play pad input from the menu or a shortcut, in any game.
- Keep the menu usable during a playback and out of every record.
- Share recordings between macOS, Windows, Linux and the Deck.
- One bundle for a bug report (save, setup, recording) and one command that
  replays it on a dev machine.

Non-goals:
- Frame-exact replays for players. A recording made without the
  deterministic mode replays "roughly the same" (the user's wording); the
  deterministic mode stays a debug tool.
- Save states (save-states is parked), frame advance, an input editor.
- Recording the keyboard or mouse as such: they are recorded as the pad
  state they produce, which is what the title reads.

## Decisions

### R1. A toolkit feature; a game provides nothing

- **Decision:** toolkit core: `src/usb/` for the session, `src/enhance/`
  for the page, the actions, the strip and the bundle. No mod API surface
  in phase 1-3.
- **Why:** nothing needs game addresses or game code (shared layer first,
  the user, 2026-11-07). Both input paths already call into
  `usb_gamepad.c`, so every game gets it with no per-game code.
- **What a game may provide** (all optional):
  - `pad_clock` and `pad_anchor` defaults in `RECOMP_ENV_GAME_DEFAULTS`, as
    BLiNX 2 does. Anchors make a recording survive load-time differences;
    a game without them still works, with more drift.
  - Setups, as pad files in the game repo's `config/pad-setups/*.pad`
    (cat, blinx, jsrf/skates, kuf/project, b3 alike), staged beside the exe
    in `pad-setups/`. They hold button presses we wrote, no game data, so
    they are published with the game repo (the user, 2026-11-07):
    `<game> public export` keeps `config/` and its audit reads them as
    any other text file.
  - The title id and the game slug come from the toolkit already
    (`xbox_path_title_id`, the user dir name).
- **Mod API later:** a mod may want to start or stop a record (a
  "record this boss" button). Add `padrec_*` calls only when one asks.

### R2. Clock: `auto`, picked per path, rebased to the session

- **Decision:** `padrec.clock = auto|poll|flip` (default `auto`).
  - `auto` is the game's `pad_clock` default when it gives one (BLiNX 2:
    poll); else `poll` on the game tap; else `flip` on the USB path when
    the walker counts flips; else `poll`.
  - Why per path: on the game tap a poll is a title frame and stops during
    loads, so it is the best clock there. On the USB path a poll is 4 ms of
    host time; a flip follows the title's frames better. On the HLE present
    path the flip count stays 0, so only `poll` works.
- **Origin.** In-game recordings write counts relative to the session's
  first poll or flip: `g0` is the poll the record started on. The header
  says `origin = session`. Playback adds the poll it starts on. Env
  recordings stay `origin = boot` (absent header means boot), so every old
  file replays as before. A `boot` file played from the menu is refused
  unless it is the first segment of a chain started at boot (the CLI's
  case, R6).
- **Start marker.** Yes, automatic, in the header rather than as a step:
  - `start_open`: the last file open that matched `pad_anchor` before the
    record started (e.g. `stg0201_a.bin`). Playback compares it with its
    own last matching open and warns on the strip when they differ ("Recorded
    after stg0201..., this run last opened stg0105"). It never blocks.
  - Tracking it before any session costs work on every guest file open in
    a stock run, where `usb_gamepad_file_open` today returns after one
    load. So it runs only in games with `pad_anchor` set (BLiNX 2 today),
    as a pattern match and a store into a lock-free last-name slot (a
    sequence count and a fixed buffer, no pad lock); other games
    write no `start_open`.
  - `start_point`: a free text the player may type ("2-1 start").
  - Anchors keep working inside a session recording, counted from the
    session origin.
- **Expected drift without the deterministic mode** (from the measurements
  above): menus, stage select and short routes land on the same screens;
  with anchors a load's length does not shift later steps. In play, a route
  holds for seconds to tens of seconds, then may split wherever the game
  reads time or a random seed. Good enough to reach a bug's place and
  usually to trigger it; not a promise. The strip and the docs say so.
- **The deterministic mode** stays a debug key. A record made in the mode
  says `deterministic = 1` in its header; the CLI replays such a bundle in
  the mode too (R6). Players never see it.

### R3. Input isolation

- **Menu open while recording:** the title reads a released pad, and the
  record is written after that, so menu navigation records as idle polls.
  The clock keeps counting (the title still polls), so time spent in the
  menu stays in the recording as idle time. No change needed; a ctest pins
  the order (task 1.7).
- **Menu open while playing:** the script is pressed after the filter, so
  the replayed pad reaches the title and the menu reads only the host pad.
  No change needed; the same ctest pins it.
- **The host pad during playback: ignored by default.** The session zeroes
  the merged host state (pad, keys, mouse look) before pressing its steps,
  after the filter, so the menu and every host action still work and only
  the title stops seeing the host. Why: a resting thumb, a mouse captured
  for look (found mouse look feeding RS in two replays) or a held
  trigger would OR into the replay and corrupt it.
  The user chose this (2026-11-07). Stopping is the Stop action or the
  page, never a stray press.
  - Later, not in phase 1: `padrec.host_pad = takeover`, where the first
    host press past the deadzone stops the playback and hands the pad back
    (the strip says "Taken over at poll N") and the press is masked until
    released. It needs a deadzone per source and a test of its own, so it
    is not free; phase 1 has `ignore` only and no key.
- **Shortcuts out of the record:** host actions bound to keys or host-only
  buttons (Guide, paddles) never reach the guest pad; a guest chord bound
  to an action is consumed by the filter before step 5. The new actions
  follow the same rule. When a record starts or stops by a pad chord, its
  buttons are masked until released (`enhance_actions_mask_until_release`),
  so the record does not begin with the chord's tail.
- **Default keys** (the user, 2026-11-07): one layout for every game,
  `padrec.record` = `F1`, `padrec.play` = `F2`, `padrec.stop` = `F5`, with
  no pad chord and no per-game exception. Checked on 2026-11-07: no
  default binds F1, F2 or F5 in the toolkit, cat, blinx, jsrf or kuf (no
  action default, key map row, walk key or mouse release key), so rule 2
  accepts them and rule 8 finds no other taker. Why not the others:
  - F3 is the stats strip, F4 cat's collision mod, F6 and F7 the free
    camera (toggle and HUD), F8 the mod template's reset and the parked
    save-states quick save, F9 the mouse release key (rule 2), F10 the
    menu.
  - F12 is Steam's screenshot key, so a Deck or Steam player would get a
    screenshot with every press; F11 stays free for a later action.
  - `Ctrl+` and `Shift+` are refused on every game: the toolkit's key map
    (`keyboard.c` `xbox_key_map`) gives Ctrl to R3 and Shift to L3, and
    rule 2 counts modifiers (`tests/input_actions` pins "'Ctrl+F8'
    refused"). `Alt+` is refused on BLiNX 2, whose walk key is LAlt.
  - On a Mac, F1 and F2 are the brightness keys unless fn is held or "Use
    F1, F2, etc. keys as standard function keys" is on, as F10 for the
    menu is today; the Controls page rebinds them.
- **A mod capture** (the free camera, a cat mod): on the game tap it
  zeroes `g` after the script, so a playback with the camera in flight
  feeds the title nothing. The toolkit cannot end a mod's capture for it
  (`enhance_input_capture(0)` from outside desyncs the mod's own state) nor
  refuse a mod's toggle without mod code, which R1 rules out. The generic
  rule instead, in the toolkit: while a playback runs, a capture request
  is refused and `xbox_enhance_pad_seen` returns 0, so the title gets the
  replay. A capture held when a playback starts is lost, and the mod is
  told.
  - The mod API's existing `void (*input_capture)(int on)` does not change
    (`mod.h`: "fields are only added"); while a playback runs it is
    ignored. A version 9 block is added to `struct xbox_mod_api`
    (`XBOX_MOD_API_VERSION` 8 to 9, "check size before using these"):
    `int (*input_capture_try)(int on)`, which returns 0 when refused, and
    `void (*on_capture_lost)(void (*fn)(void *user), void *user)`, a
    registration call (not a field of `struct xbox_mod`). A mod that never
    registers sees `enhance_input_captured()` turn 0.
  - cat's free camera checks `api->size` before using either. Its toggle
    calls `input_capture_try` and, when refused, stays landed with a toast
    ("free camera off during playback"); its capture-lost handler lands the
    camera with the same toast. Both in the same phase.
- **The env keys win.** While any of `RECOMP_PAD_SCRIPT`,
  `RECOMP_PAD_LIVE`, `RECOMP_PAD_PRESS` or `pad_record` is set, the page
  shows their state read only, and the actions toast "driven by
  RECOMP_PAD_...". One owner of the pad at a time. cat's own script
  (`g_script` in `pad_input.c`, the `[INPUT] script=` presets) is a
  game-level driver the toolkit cannot see: it is part of the host state
  that a playback zeroes, so it neither mixes into a replay nor is
  recorded during one.
- **Recording during a playback** is allowed and holds what the title
  read, the replay included. That is not how a player records after a
  setup: the chain would then press the setup's steps twice. "Play setup,
  then record" arms the record at the setup's `@end`, so its `g0` is the
  poll the next segment of a chain starts on, and the record holds only
  what the player did after the setup.

### R4. The strip (playback and record HUD)

- **Its own overlay layer**, `NV2A_OVL_PADREC`, between `STATUS` and
  `TOAST`, armed the first time a session starts, so stock runs arm and
  draw nothing more. Drawn with the menu open too: it sits at the bottom
  centre of the title-safe area; when the menu panel's rectangle (from
  `enhance_menu_layout`, compact or expanded) overlaps it, it moves to the
  top edge instead, so neither covers the other.
- **Contents**, one line, two at most:
  - state glyph and word: `REC`, `PLAY`, `ARMED` (waits for the menu to
    close), `WAIT` (an anchor is late; retry taps shown), `ENDED`,
    `STOPPED` (`TAKEN OVER` comes with the later `takeover`);
  - the name, and for a chain `2/2 my-run` (setup first);
  - elapsed and total in m:ss, converted at the session's measured rate
    (counts over host time since the session started; the USB path's poll
    clock runs at 250/s, one poll per 4 ms, so a fixed 60/s would be
    wrong), with the raw counts on the Recordings page;
  - for playback, the step index and count, and a thin progress bar;
  - a warning slot: a late anchor ("waiting for jingle_stagestart"), a
    given-up anchor, a start-point mismatch (R2).
  - the hints for the stop and play actions (`{act:padrec.stop} Stop`),
    through the panel tokens, so they follow rebinding and the device.
- **Controls:** stop, play again, nothing else in the strip; it takes no
  input. **No pause:** pausing the pad while the game runs desyncs the
  replay, so it has no use without a paused game (save-states or the
  deterministic mode's frame advance, later).
- **Play again** does not rewind the game. It stops and re-arms the same
  chain to start at the next menu close; the page says "go back to the
  start point first". With save states it would load the state first.
- **ENDED** stays 5 s, then the strip hides. The strip shows in-game sessions
  only (`overlay.padrec_hud = auto`, the default; `off` hides it), so
  goldens and bench runs draw nothing new. Phase 1 has no `on`: showing
  env-driven scripts too needs the env path to report a status (tasks 5).

### R5. File format and sharing

- **The text grammar stays.** It is ASCII and line based, the parser skips
  `\r`, `#` comments, and has no paths or binary fields. Additions:
  - a UTF-8 BOM at the start is skipped (Windows editors add one);
  - the session opens and writes its files through the usb layer's own
    `utf8_fopen` (`_wfopen` after a UTF-8 to UTF-16 conversion on Windows),
    so a non-ASCII Windows path opens; `src/usb/` does not link the
    enhance layer, so `fb_read_file` is out of its reach (phase 1, 2026-11-07);
  - names and notes live only in header comments, UTF-8, one line each,
    control characters dropped;
  - files are written with LF; CRLF reads the same.
- **Header**, leading comment lines the runtime parser already skips:

  ```
  # xbr-export: pad 1
  # xbr-pad: game = "blinx2"
  # xbr-pad: title_id = "4d530065"
  # xbr-pad: title = "BLiNX 2"
  # xbr-pad: toolkit = "blinx2-v0.15.0+ab30ac2a"
  # xbr-pad: game_build = "7c7ac2d9"
  # xbr-pad: clock = "poll"
  # xbr-pad: origin = "session"
  # xbr-pad: start_open = "stg0201_a.bin"
  # xbr-pad: start_point = "2-1 start"
  # xbr-pad: created = "2026-11-07T15:04:05Z"
  # xbr-pad: host_os = "macos"
  # xbr-pad: name = "boss-2-1-softlock"
  # xbr-pad: notes = "the door does not open"
  # xbr-pad: deterministic = 0
  # xbr-pad: length = 5412
  ```

  `game`, `toolkit` and `game_build` are written only once the build
  names them: in phase 1 the toolkit has no build or version string to
  read (none exists in `src/`), so a record carries `title_id`, `title`,
  `clock`, `origin`, `created` and the rest, and the reader treats the
  three as optional (phase 1, 2026-11-07).

  The first line is the overlay-revamp marker (`ef_marker`), kind `pad`,
  format 1. Values are TOML scalars, so the CLI and the runtime read them
  the same way. Unknown keys are kept and ignored. The reader is bounded: a
  header line of at most 1024 bytes, at most 64 keys, a value of at most
  512 bytes; past that the file is refused. The writer drops CR, LF and
  other control characters from text values (`notes`, `start_point`,
  `name`), so a raw CR can never split a comment line into a step. No host path, user name
  or host name is written (`host_os` only).
- **Import checks:**
  - a marker of a higher format, or another kind: refused;
  - `title_id` of another game: refused, with the title named;
  - a missing header: read as an env record, `origin = boot`, playable only
    as a chain's first segment;
  - `toolkit` or `game_build` newer or older: allowed, shown in Info;
  - a file over 4 MB (`FB_IMPORT_CAP` stays 256 KB for configs; the
    import passes its own cap to `fb_import_entry`), one that parses to
    more than `PAD_STEPS_MAX` steps, or one with more than
    `PAD_ANCHOR_MAX` (256) anchors: refused with the count.
  - `PAD_STEPS_MAX` (131072, a 4 MB file's worth at about 32 bytes a
    step) is the one step cap for record, import and replay, the env path
    and an env chain included: the env script moves from the static
    65536-step `s_script` to the heap too, since `report replay` runs
    bundles through it. The cap covers a whole chain, every segment
    together, since it bounds the memory a session holds: a chain over it
    is refused before it plays. A record that reaches the cap stops,
    writes `@end`, and the strip warns "recording full". The CLI's
    `pad_script.py` mirror uses the same constant.
- **Where files live:**
  - recordings: `<user dir>/recordings/`, per game since the user dir is;
  - exports: the browser's Exports root (`<user dir>/exports/`);
  - imports: picked with the in-overlay browser (any root), copied into
    `recordings/` with `fb_import_unique`;
  - setups: `<exe dir>/pad-setups/` (read only, from the game repo) and
    `<user dir>/recordings/` files whose header says `kind = "setup"`.
- **Names:** `<game>-<yyyymmdd-hhmm>.pad` by default, created through
  `fb_import_unique` like an import, since two records in one minute, or
  names that differ only by case on a case-insensitive file system, would
  otherwise collide; renamed through the
  OSK with `fb_name_check` (the Windows reserved names are refused on every
  host). The extension is `.pad`, as the env records already use.
  `<game>` is the title's name as a slug (`pad` before the title is
  known). A rename rewrites the header's `name` to the new stem; an
  export keeps the recording's own name and bytes.

### R6. Chains, setups and the bug-report bundle

- **A chain is a list of segments.** Each segment is one file with its own
  clock and anchors. A segment starts on the poll after the previous one
  ends (its `@end`, else its last step's end). Clocks are per segment, so a
  flip setup may precede a poll recording. The env form joins files with
  `;`: `RECOMP_PAD_SCRIPT=@setup.pad;@run.pad`. An `origin = boot` file
  may only be first.
- **Setups fire host actions** with a step `<clock><n>:!<action>` once
  the tracker item lands, e.g. `g0:!debug_menu.open`. Only actions on an allowlist
  of pad-fireable ones may fire (a mod or the toolkit marks an action
  fireable at registration; `menu.open`, `shot.window`, file and save
  actions never are). An imported or bundled file fires none, unless it is
  a setup from `<exe dir>/pad-setups/` or the player confirms the list of
  actions it names, shown in Info and on Play; a file that names another
  action after the confirm is refused. A mod marks only its own actions,
  during its init. A refused `!action` step is
  skipped and logged once with its name.
- **Requirements.** A setup names what it needs in its header,
  `requires = ["mods.debug_menu.enable"]` (config keys that must be on):
  BLiNX 2's debug menu is a mod that defaults off. Play refuses a chain
  with an unmet requirement and names the key on the page, with a Turn
  on only for an installed mod's switch (a file never writes other
  config keys); `report replay`
  sets the keys for its run. Until then a setup is a pad
  route from a known screen (the title screen after boot). Memory pokes are
  game code and stay out (a game's mod may add a debug action that a setup
  then fires).
- **What the player does** for a bug report:
  1. reaches a well-known point (a save's load screen, the stage select);
  2. opens the menu, Recordings, Record (starts when the menu closes) or
     presses `padrec.record`; types a start point if they want;
  3. plays up to the bug, presses `padrec.stop` or Stop on the page;
  4. Recordings > the file > "Export bug report": optionally a setup,
     types a note; all of the game's saves go in (the user, 2026-11-07). The bundle goes
     to Exports; the status names the path and Files has "Open exports
     folder".
- **The bundle** is a saves zip (stored, `saves_zip` writer) with
  `xbr-report.toml` instead of `xbr-saves.toml`:
  - `xbr-report.toml`: format, game, title id, builds, host OS, created,
    note, `chain = ["pad/1-setup.pad", "pad/2-run.pad"]`, and the saves
    manifest's `keys`, `files` and `bytes`;
  - `pad/*.pad`: the chain's files as they are;
  - `hdd/UDATA/<tid>/...`, `hdd/TDATA/<tid>/...`: the saves, as the Saves
    export writes them (all of them; the title picks the slot);
  - no log, no screenshot by default (they may hold paths); a toggle adds
    the session log, run through the same redaction as `host_os`.
    Deviation (phase 3): no toggle. The runtime writes no session log
    file (stderr and `xbox_kernel.log` only), so there is nothing to add;
    it waits for a session log. The builds are the toolkit's version: the
    runtime holds no game build string, so `game_build` is left out (the
    reader takes it when a later build writes it). `host_os` is the OS
    name only (`windows`, `macos`, `linux`).
  - the chain's names are `pad/<n>-<file name>`, each component cut at a
    character to 42 bytes (`sz_name_ok`'s FATX rule) with `.pad` kept;
    the note is one line of at most 80 bytes (the page's name editor).
  - name: `<game>-report-<yyyymmdd-hhmm>.zip`, so every OS opens it.
- **Checking a bundle:** `saves_zip_check` reads only `xbr-saves.toml`
  and refuses entries outside the save trees, so a bundle gets its own
  `report_zip_check`: `xbr-report.toml` parsed and checked as a saves
  manifest is (title, format, `keys`, `files`, `bytes`); every `chain`
  entry names exactly one `pad/` entry and every `pad/` entry is in the
  chain; `pad/` names one level deep and each under the import cap; then
  the saves rules over the two save trees. A `keys` mismatch re-signs
  (below) instead of refusing.
- **Save safeguards** (the user, 2026-11-07):
  1. *The keys stay zero.* `kernel_xbox.c` leaves `xbox_HDKey` and
     `xbox_SignatureKey` zero, and `xbox_saves_keys_id()` returns
     `"zero"` for them. No ctest pins this today: the `mod_status` and
     `enhance_menu` ctests stub `xbox_saves_keys_id` to return `"zero"`.
     A new ctest links the real function and checks both arrays and the
     `"zero"` id. Every build of every host then writes `keys = "zero"`,
     so a mismatch can only come from a foreign or hand-edited zip.
  2. *A mismatch re-signs; it no longer refuses.* This applies to a bundle
     and to the Saves page alike. `saves_zip_check` stops failing on
     `keys` and reports the mismatch to its caller instead. The import
     then re-signs each save as save-import does (cat
     `openspec/changes/save-import` D3, `importer.py` `resign`): the
     `[[saves.signed]]` recipes in `game.toml` give the file glob, size,
     data range and digest offset, and the re-sign writes an HMAC-SHA1
     under the zero key. Only `key = "roamable"` recipes exist in v1.
     - *Why the zero key is right.* Recomp's `xbox_SignatureKey` and
       `xbox_HDKey` are zero (`kernel_xbox.c`), so a roamable digest this
       build writes is HMAC-SHA1 under the zero key, as `importer.py`
       `resign` computes it. Save-import task 0.1 measured this on a save
       the build wrote, and the CLI's `test_blinx2_recipe` pins it. A
       retail console derives the title's key from the XBE certificate's
       signature key and a per-console kernel key. That is why a
       console's save carries a different digest and needs the re-sign.
     - *Importing never needs the source console's keys.* Re-signing
       recomputes the digest with this build's key and never verifies the
       old one. Only a missing recipe blocks a save, which today means
       every non-roamable (console-locked) save. Verifying or exporting
       with a player's own keys is the tracker item, out of scope here.
     - *Recipes are bounds-checked at parse*, with the same checks in
       three places: the C port's reader of `saves-signing.toml`,
       `importer.py`'s `resign`, and `manifest.py`. In `manifest.py` a bad
       `[[saves.signed]]` fails at configure.
       - The checks: at most 64 entries; a glob of at most 128 bytes;
         `0 <= data start < data end <= size`; `digest + 20 <= size`; and
         the digest outside every data range of its glob. Globs are ASCII
         only. Two recipes of one size whose globs can match one name
         count as one glob for the overlap checks.
       - Before any write, the file's size must equal the recipe's size.
       - `manifest.py` already has the range and overlap checks. It gains
         the two caps.
       - `resign` has no checks today. On a short file its slice
         assignment would grow the buffer instead of failing.
     - *Where recipes are trusted.* `saves-signing.toml` is read only from
       beside the exe, as build or package output. A file of that name
       inside a bundle or a saves zip is never read (the saves rules
       already refuse entries outside the save trees). With no file, every
       signed save is skipped under a mismatch, and the log says so once.
     - *What the player sees* (the user, 2026-11-07). Every import that
       re-signs or skips a save says why, in plain words, per save. The
       Saves page, the bundle import and `report inspect` and `report
       replay` all use the same text:
       - re-signed: "re-signed for this build; it may not load on the
         console it came from";
       - skipped: "skipped: this game's non-roamable (console-locked)
         saves aren't supported yet". A save with no recipe for another
         reason (a wrong size, no `[saves]`) uses this line too, with the
         reason after it in the log.
       - The import result and `report inspect` mark each re-signed save
         "re-signed (keys differed)", so a tampered bundle is visible.
       - When any save is skipped, they add "the replay runs without the
         skipped saves".
     - With `[saves] signing = "none"`, nothing is signed, so every save
       imports. With no `signing` key, every save is skipped under a
       mismatch, since nothing says how to re-sign it.
     - The in-game path gets a C port. It does not route through the CLI:
       the menu runs on a player's machine, where the CLI is not on hand
       at run time and a Python call from the menu is no option. The port
       is small: `xbox_XcHMAC` already exists in `kernel_crypto.c`, and
       the recipe is a range and an offset.
     - The recipes reach the exe as `saves-signing.toml` beside it, which
       the CLI writes from `[saves]`: at build time into the build dir,
       and at package time into the bundle, as `pad-setups/` is staged.
       This keeps game constants in `game.toml`. A missing file means no
       recipes, so every signed save is skipped under a mismatch.
     - A save whose keys match is not re-signed, as today.
     - The CLI's `report` reuses `importer.py`'s `recipes_for` and
       `resign` as they are.
  3. *A replay never touches the player's live saves.* See "What we do"
     below.
- **In-game import of a bundle:** Import on the Recordings page sees
  `xbr-report.toml` and offers the recordings (copied in) and the saves.
  The saves go through the Saves page's import unchanged: it backs up the
  current saves to `save-backups/` before anything is overwritten (a
  failed or torn backup refuses the import), asks to confirm, puts the
  saves in and quits the game. A player can then play the chain from the
  title screen.
- **What we do:** `<game> report inspect <zip>` prints the manifest and the
  checks; `<game> report replay <zip> [--det] [--window] [--trace input]`
  runs in `runs/report/<stamp>/`.
  - It never imports into any user's saves. It extracts the bundle's
    `hdd/` tree into a fresh `hdd/` of the run, re-signing it there under
    a mismatch, so the game reads the saves at boot as the player had
    them.
  - This follows `golden_run.seed_hdd`. That function copies a scenario's
    `@seed:` hdd tree into the run's `hdd/`, makes it writable, sets both
    `RECOMP_HDD_DIR` and `RECOMP_SAVE_DIR` to it, and removes it after the
    run. It sets the save dir too because any save dir set turns off the
    fallback to the game dir's `UDATA`, and without an hdd dir the runtime
    uses the player's own disk.
  - `seed_hdd` (`golden_run.py:278`) takes only a seed path under the game
    root, which `seed_dir` (`golden.py:2255`) checks. A bundle's tree is
    already a throwaway copy, so its tail moves into a helper,
    `use_hdd(env, dst)`, which `report replay` shares. The helper makes
    the tree writable and sets both env keys.
  - The helper does not delete the tree, just as `seed_hdd` does not
    today: its callers `rmtree` it (`golden_run.py:393`, `:963`). Removal
    stays with the caller, so `report replay` removes its tree in a
    `finally`, unless `--keep`.
  - Extraction always creates `hdd/UDATA/`, even with no saves, so the
    runtime never falls back to the game dir's. It never creates a
    symlink: entries are written as plain files and folders after the
    4.2 name rules. `seed_dir`'s checks then run over the extracted tree.
    `seed_hdd`'s `cp -c -R` and `copytree(symlinks=True)` are safe only
    because `seed_dir` refuses symlinks, so the bundle's tree gets the
    same check before the game boots.
  - `--keep` keeps the tree. The run sets `RECOMP_PAD_SCRIPT=@...;@...`
    and `pad_quit`, and runs the game on the Mac (headless,
    `SDL_AUDIODRIVER=dummy`) or through `bench` on the PC.
  - Raw bundles from players go in `runs/report/`, never in a repo.
  - *As built (phase 4, CLI `report.py`).* Where the CLI had a choice,
    it follows the runtime:
    - Keys mismatch: a save that no recipe matches (or whose file has the
      wrong size, or whose recipe is console-locked) is skipped with its
      reason, never brought in unsigned, as `saves_resign_archive` does.
      This differs from `saves import` (importer.py), which keeps such a
      save. A report whose saves are all skipped is refused, as in game.
    - `requires`: the replay turns on only what the runtime counts as a
      mod's switch (`mod_of_key`): `mods.<mod>.enable` (the toolkit's
      name for the enable setting) or `mods.<mod>`. For either it writes
      both lines a mod needs to run (`<mod> = true` and
      `"<mod>.enable" = "on"`, as `xbox_mod_enabled` reads the switch
      and the enable setting) to the run's own `config.toml` under
      `[mods]`, points `RECOMP_CONFIG` at it and prints the mods it turns
      on. The player's config is never read or written, and neither are
      the developer's own settings, so runs repeat. Any other key,
      `mods.<mod>.<setting>` included, is refused up front, by name.
      The enable value is the "off"/"on" choice cat's mods use; a game
      whose enable setting is a bool would need `true` there (follow-up
      if one appears).
    - The run's recordings are written as `pad/<pos>.pad`, never under
      the bundle's names: `RECOMP_PAD_SCRIPT` splits on `;`, which a
      recording's name may hold. Saves land under the game's own spelling
      of the title folder (`%08x`), as the in-game import writes them.
    - `!action` steps: the replay lists them, then fires them only with
      `--confirm-actions` or a y at a terminal prompt. Otherwise it
      refuses: an env chain's steps are trusted by the runtime, so the
      CLI is the gate.
    - End verdict: `pad_quit` exits 0 when the chain ends, which bench's
      `check_run_end` reads as an early exit. The replay judges its own
      end from `game-stdio.log`: a crash tag fails, a refused chain fails,
      and a pass needs one `[PADREC] play ... ended` line per segment, the
      last without "the next segment starts", and exit 0. An exit at the
      time limit fails (124; the replay sends SIGINT first on POSIX, as
      golden does, so the logs end cleanly).
    - Text from a zip (entry names, chain entries, header fields) is
      printed with control bytes as `?`, so a crafted report cannot send
      escape sequences to the terminal. The manifest splits lines on
      `\n` only, as C does. Run dirs get a `-<n>` suffix on a clash, and
      the replay warns when `runs/report/` is not git-ignored.
    - `--bench` runs on a Windows bench host only. It copies `hdd/`, `pad/`
      and `config.toml` to `<base>/report/<stamp>/` there, runs through
      `Bench.run_game` (with the PC lock, the logs pulled back and
      `--frames` for the last three D3D11 dumps), and removes the copy
      unless `--keep`. The pulled dumps' run then loses its `frames/` on
      the host (`prune_frames.ps1`, as golden), through the host's own
      `pull_frames`.
    - Follow-ups: a POSIX bench host (the Deck); a local Windows replay
      takes no `D:\bench\.bench-lock` (it does default to D3D11, macOS to
      Metal); a local Linux replay has no GPU backend to name yet.
    - *Found on the PC replay (runtime, not fixed here).* `@open:` anchors in
      an env chain never fire. With `RECOMP_PAD_SCRIPT` set,
      `usb_gamepad_file_open` (usb_gamepad.c, the `o` branch) hands each open
      to the single-script anchors (`pad_anchors_open(&s_anchors, ...)`), not
      to `padrec_file_open`, which feeds the chain's session. So a chain
      waits until the give-up (1800 flips) and then runs on its own clock. A
      report whose head waits on a movie or a load needs that fix to replay
      at the right moment.

### R7. Threads and state

- The pad thread owns the active session; the menu thread builds a new one
  (parses the files into a heap buffer, sized to the steps) and publishes
  it in a pending slot. The swap happens only on a port-0 poll, under
  the pad lock (`pad_lock()` in `pad_session.c`; it was `s_anchor_lock` in
  `usb_gamepad.c`, moved so the session and the anchors share it), so one frame never reads two sessions across its ports
  and a loader inside `pad_anchors_open` never sees the session change
  under it. The old session goes to a retire slot and is freed only at a
  later swap, under the same lock, after every reader that could hold it
  has let it go; the menu thread never frees one. A TSan case in
  `tests/pad_session/test_threads.c` (ctest variant `pad_session_tsan`,
  the whole runtime instrumented) runs swaps against file opens and flips.
- Stop sets a flag; the pad thread writes `@end` at its next poll under
  the pad lock, as `pad_record_end` does (N1). Exit, `SIGINT`
  and `SIGTERM` end an in-game record the same way the env one is ended.
- Status is a small struct copied under a seqlock (state, names, segment,
  step, counts, warnings), read by the page and the strip.
- The env path keeps its own script (on the heap, R5); the session is a
  second owner that is only used while no env key is set (R3).
- **The session must reach the title on both paths.** On BLiNX 2, cat's
  `pad_input.c` presses only for ports in `usb_gamepad_game_pads()`, which
  comes from `script_pads()` (env script, `PAD_LIVE`, `PAD_PRESS`), and
  `usb_gamepad_present()` uses the same mask; `usb_gamepad_file_open`
  caches `on` from the env keys once. So the session's ports join
  `script_pads()` (and through it `game_pads()` and `present()`), and
  `file_open`'s test also reads the session pointer, so session anchors and
  `start_open` see the opens.

### R8. Keys and stock

| key | env row | default | what |
|---|---|---|---|
| `padrec.clock` | `RECOMP_PADREC_CLOCK` | `auto` | R2 |
| `padrec.start` | `RECOMP_PADREC_START` | `menu_close` | when a menu-started session begins: `menu_close` or `now`; shortcuts start at once |
| `overlay.padrec_hud` | `RECOMP_OVERLAY_PADREC_HUD` | `auto` | R4 |

- CONFIG tier rows, `docs/runtime/config.md`, cat `docs/env.md`.
- **The page is shown by default, with no `padrec.enabled` key** (the user,
  2026-11-07). This is an exception to opt-in default off, like the menu
  itself (on for every game): the page and the shortcuts only offer the
  feature, and nothing records, plays or draws until the player starts a
  session. Goldens are unaffected: they run with `RECOMP_MENU=0` and start
  no session.
- The `padrec.*` actions arm nothing: by rule 6 actions fire only while
  a feature key (`menu.enabled`, `overlay.stats`, a mod's own) arms the
  hook (`enhance_actions_start`). So with `RECOMP_MENU=0`, as goldens run,
  no padrec action can fire and stock frames stay identical; and with the
  menu off the shortcuts are dead too, which the page's absence makes
  plain. Their keyboard defaults fire only on `F1`, `F2` and `F5`, which
  no golden or scenario sends. The strip's layer is
  unarmed until a session starts. So a run where nobody starts a session is
  byte-identical, and the hot path costs one atomic load per poll.

## Risks / Trade-offs

- **Drift disappoints.** Players may expect an exact replay. The strip and
  docs say "roughly"; anchors and the poll clock carry most routes; the
  deterministic mode is the answer for us, not for players.
- **The USB path's poll is a host clock.** `auto` picks flips there; a game
  on the HLE present path with USB pads gets neither a frame clock nor
  anchors unless it sets `pad_anchor`. Logged once at record start.
- **The bottom strip may cover a game's HUD.** It shows only during a
  session and can be turned off (`overlay.padrec_hud = off`).
- **Bundles hold player saves.** They are the player's data, sent by
  choice. We keep them in `runs/report/`, never commit or publish them.
- **Large recordings.** A step line is about 40 bytes with sticks
  (clip3: 2594 steps over 4428 polls, 105 KB, so about 35 steps
  and 1.4 KB a second of play). The 4 MB cap and `PAD_STEPS_MAX` allow
  about 50 minutes of play like that, and about 30 minutes of a stick that
  changes every poll; a record stops at the cap with a warning (R5).

## Migration Plan

Old env records and scripts are untouched: no header means `origin = boot`,
one segment, the same parser. Phase 1 lands without the page's import and
export; phase 2 adds them; the bundle and the CLI come last.

## User answers (2026-11-07)

- **Q1. Page visible by default:** yes, no `padrec.enabled` gate (R8).
- **Q2. Default bindings:** F1 record, F2 play, F5 stop on every game (R3).
  The F7-F9 wish collides with the free camera and the mouse release key,
  and every modifier collides with a key map (Ctrl, Shift) or BLiNX 2's
  walk key (Alt).
- **Q3. Host pad during playback:** ignored; `takeover` is a later item.
- **Q4. Bundle content:** all of the game's saves (R6).
- **Q5. Setups in the public game repos:** yes, in each repo's
  `config/pad-setups/` (R1), under the public export's audit.

No open questions remain.
