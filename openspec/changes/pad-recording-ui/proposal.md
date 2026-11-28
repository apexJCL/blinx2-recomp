# Change: In-game pad recording, playback and sharing

The tracker item (spike, spec only), feeding the tracker item. The user asked on
2026-11-07 for in-game pad recording and playback in the toolkit, with
import and export, so a player who hits a bug mid-game can send a save and
a recording, and we can reproduce it without playing up to that point. A
`setup` recording can run first (open the debug menu, pick the level) to
bring the game to the place where the player's recording starts. The tracker item
called this a mod; it predates the shared-layer-first rule (the user,
2026-11-07), and nothing here needs game addresses or game code, so it is
a toolkit feature for every game.

## Why

- **The engine exists, but only behind env keys.** `src/usb/pad_script.{c,h}`
  and `src/usb/usb_gamepad.c` record
  what the title reads (`RECOMP_DEBUG=pad_record=<file>`) and replay it
  (`RECOMP_PAD_SCRIPT=@<file>`), on the flip (`f`) or poll (`g`) clock, with
  `@open` anchors and an `@end` line. Every game reaches them, through the
  game tap (BLiNX 2) or the USB model (BLiNX 1, KUF, Burnout 3). But the
  script is read once at start into static state, the record starts at the
  first poll and ends at exit, and both name a path in the environment. A
  player cannot start or stop either one, and a recording's clock counts
  from boot.
- **The input order already isolates the menu.** On both paths the host pad
  goes through `xbox_enhance_pad_filter` first, which gives the title a
  released pad while the menu is open (`enhance_menu.c` `neutral()`) and
  takes a consumed chord's buttons out. The script is pressed after the
  filter, and the record is written after the script (`pad_input.c`
  1600-1635 in cat, `usb_gamepad_report` in the toolkit). So menu
  navigation and shortcut chords never reach a record, a replayed pad never
  drives the menu, and a replay reaches the title while the menu is open.
  The feature needs controls, not a new input path.
- **Files must travel.** A player exports on macOS and we import on Windows
  or the Deck. The text format is ASCII and its parser takes CRLF, but a
  record holds no game, build, clock origin or format version, so an import
  cannot refuse a recording of another game or a newer format, and the
  recorder opens its file with `fopen`, which fails on a non-ASCII Windows
  path.
- **The overlay already has the pieces.** overlay-revamp D6 (phase G,
  the tracker item) built the in-overlay file browser, the exports folder, atomic
  writes, the `# xbr-export: <kind> <format>` marker and the name rules;
  overlay-saves built the saves zip. A recording and a bug-report bundle
  reuse them.

## What Changes

- **A recording session in the toolkit** (`usb_gamepad.c`, new
  `pad_session.{c,h}`): start and stop a record to a path, play a file or a
  chain of files, stop, play again, and a status snapshot, callable from the
  menu's thread at any time. In-game recordings count from the poll the
  session starts on (origin `session`), so a file replays from wherever the
  player starts it. The env keys keep working as they are, and win: while
  `RECOMP_PAD_SCRIPT` or `pad_record` is set, the session controls are read
  only.
- **A Recordings page in the in-game menu** (`enhance_menu.c`): status,
  record and stop, the list of recordings in `<user dir>/recordings/`, play,
  rename, delete, import, export, and a bug-report export with the save.
- **Host actions** `padrec.record`, `padrec.play`, `padrec.stop`, on
  `F1`, `F2` and `F5` by default on every game (clear of the stats F3,
  the free camera's F6 and F7, the mouse release F9, the menu F10 and
  Steam's F12), rebindable on the Controls page.
- **A playback and record strip** on its own overlay layer, armed the first
  time a session starts, visible with the menu open or shut.
- **A file header** of `# xbr-pad:` comment lines (format, game, title id,
  builds, clock, origin, start point, created, host OS, name, notes), so a
  recording stays a valid `RECOMP_PAD_SCRIPT` file and an import can check
  it.
- **Chains** (`setup` then the player's recording): segments that start
  when the previous one ends, each on its own clock. Setups may fire host
  actions by name once the tracker item lands (`!debug_menu.open`).
- **A bug-report bundle**: a zip with the saves, the recordings and a
  manifest, written from the menu, and a CLI verb that replays it on a
  dev machine (`<game> report replay <bundle>`).

## Impact

- Toolkit: `src/usb/usb_gamepad.c`, `src/usb/pad_script.{c,h}`, new
  `src/usb/pad_session.{c,h}` and `src/usb/pad_header.{c,h}`,
  `src/enhance/enhance_menu.c`, `enhance_actions.c`, `saves_zip.c` (a report manifest and
  `report_zip_check`; `fb_import_entry` already takes a per-call cap), a new overlay
  layer in `nv2a_overlay.{c,h}`, `enhance_input.c` and `mod.h` (mod API v9:
  `input_capture_try`, `on_capture_lost`), `src/platform/recomp_env.h` rows,
  `docs/runtime/config.md`; ctests in `tests/pad_script`,
  `tests/usb_pad_*`, a new `tests/pad_session`, `tests/enhance_menu`.
- Games: nothing required. A game may give defaults for `pad_clock` and
  `pad_anchor` (BLiNX 2 already does) and may ship setups in
  `config/pad-setups/`, published with the game repo.
- CLI: staging `config/pad-setups/` in packaging (phase 3);
  `<game> report inspect|replay` (phase 4), stdlib only, beside the
  existing `pad_script.py` mirror, which learns the header and `!action`.
- Stock behaviour: unchanged. The page is shown by default, an exception to
  opt-in default off like the menu itself (the user, 2026-11-07), but
  nothing records, plays or draws until the player starts a session; goldens run with `RECOMP_MENU=0` and with env
  scripts, whose strip is off by default.
- Specs: `input` (session, header, chains, isolation), `enhancements`
  (page, actions, strip, bundle).
