## ADDED Requirements

### Requirement: Runtime recording sessions
The toolkit SHALL let the in-game menu start and stop a pad record and a playback at run time, on every game, through the game tap and the USB model alike. A session's counts SHALL start at the poll (or flip) it starts on (origin `session`), so a recording replays from wherever the player starts it. The clock SHALL be `padrec.clock`: `auto` picks the game's `pad_clock` default, else the poll clock on the game tap, else the flip clock on the USB path when flips count, else the poll clock, and logs the pick once. While any of `RECOMP_PAD_SCRIPT`, `RECOMP_PAD_LIVE`, `RECOMP_PAD_PRESS` or `pad_record` is set, the env keys SHALL drive the pad as before and the session controls SHALL refuse to start. A session's pads SHALL reach the title on every path, the game tap included, and its anchors SHALL see the guest's file opens. A record SHALL stop at `PAD_STEPS_MAX` steps, and a chain whose segments together pass it SHALL be refused before it plays; the env script and an import use the same cap.

#### Scenario: Rebased record
- **WHEN** the player starts a record at poll 1000 and presses A at poll 1060
- **THEN** the file holds a header with `origin = "session"` and a step at `g60`

#### Scenario: Replay from the same point
- **WHEN** that file is played from a session that starts at poll 5000
- **THEN** A reaches the title at poll 5060

#### Scenario: Env key wins
- **WHEN** the game runs with `RECOMP_PAD_SCRIPT=@clip.pad` and the player picks Record
- **THEN** nothing starts, a toast says the pad is driven by the environment, and the script plays on unchanged

#### Scenario: Session on the game tap
- **WHEN** BLiNX 2 runs with no pad env key and the player plays a recording
- **THEN** its steps reach the title through the game tap's pad state

#### Scenario: Stop ends the file
- **WHEN** the player stops a record, or the game exits or crashes during one
- **THEN** the file ends with one `@end` line at the stop's count

### Requirement: The menu and shortcuts stay out of recordings and playback
A record SHALL hold only what the title reads after the menu filter, and a playback SHALL press its steps after that filter. Menu navigation and consumed shortcut chords SHALL never appear in a record, a played step SHALL never drive the menu, and a playback SHALL keep reaching the title while the menu is open.

#### Scenario: Menu opened while recording
- **WHEN** the player opens the menu mid-record and moves through three pages
- **THEN** the record holds a released pad for that span and no menu button

#### Scenario: Menu opened while playing
- **WHEN** a playback steps through a span while the menu is open
- **THEN** the title receives the steps, and the menu's cursor does not move

### Requirement: Host pad during playback
The host pad, keyboard, mouse and a game's own scripted pad SHALL not reach the title while a playback runs; menu input and host actions still work, so the player stops a playback with the Stop action or the page. While a playback runs, a mod's request to capture the pad SHALL be refused (the mod API's `input_capture_try` returns 0; `input_capture` keeps its signature) and a capture held at its start SHALL end with a call to the handler the mod registered with `on_capture_lost`.

#### Scenario: Ignore
- **WHEN** the player presses X during a playback
- **THEN** the title does not see X and the playback continues

#### Scenario: Stop from the keyboard
- **WHEN** the player presses `F5` during a playback
- **THEN** the playback stops and the title reads the host pad from the next poll

### Requirement: Record after a setup
"Play setup, then record" SHALL arm the record at the setup's `@end`, so the record holds only what the player did after the setup and starts at the poll its chain segment will start on.

#### Scenario: No double presses
- **WHEN** the player plays a setup with record-after on, plays to a bug and stops, then plays the setup and the new recording as a chain
- **THEN** the recording holds none of the setup's steps, and its `g0` reaches the title on the poll after the setup's `@end`

### Requirement: Recording file header
A recording SHALL stay a valid `RECOMP_PAD_SCRIPT` file. Its first line SHALL be `# xbr-export: pad 1`, followed by `# xbr-pad: <key> = <TOML scalar>` lines for at least `title_id`, `clock`, `origin` and `created`, `game` and `toolkit` as soon as the build names them, and optionally `title`, `game_build`, `start_open`, `start_point`, `host_os`, `name`, `notes`, `deterministic` and `length`. It SHALL hold no host path, and text values SHALL hold no control character, so a value never splits its comment line. The reader SHALL be bounded in line length, key count and value size, and SHALL skip a UTF-8 BOM, take LF or CRLF, keep unknown keys, and read a file with no header as origin `boot`. Files SHALL open through a UTF-8 path on every host (`_wfopen` on Windows).

#### Scenario: Round trip
- **WHEN** a recording is written and read back
- **THEN** every header key and every step are equal, and unknown keys survive

#### Scenario: Old file
- **WHEN** a file recorded with `pad_record=` before this change is played
- **THEN** it plays with origin `boot`, and the strip warns that it counts from boot

#### Scenario: Non-ASCII path on Windows
- **WHEN** the user dir sits under a folder named with non-ASCII characters on Windows
- **THEN** record, play, import and export work

### Requirement: Import checks
Importing a recording SHALL refuse a file over 4 MB, a file whose marker names another kind or a newer format, a file whose `title_id` differs from the running title, a file over the step cap and a file over 256 anchors, each with a reason. A different `toolkit` or `game_build` SHALL be shown, not refused. An accepted file SHALL be copied into `<user dir>/recordings/` under a unique name.

#### Scenario: Other game
- **WHEN** a BLiNX 1 recording is imported into BLiNX 2
- **THEN** the import is refused and names both titles

#### Scenario: Other build
- **WHEN** a recording made on an older toolkit is imported
- **THEN** it is copied in, and its Info row shows both builds

### Requirement: Host actions from recordings
A recording's `!<action>` steps SHALL fire only actions marked pad-fireable. An imported or bundled file SHALL fire none unless it is a setup shipped beside the executable or the player has confirmed the list of actions it names. A refused step SHALL be skipped and logged. A setup's `requires` keys SHALL be on before Play starts it.

#### Scenario: Imported file names the menu
- **WHEN** an imported recording holds `g10:!menu.open`
- **THEN** the step is skipped, the log names it once, and the rest plays

#### Scenario: Unmet requirement
- **WHEN** the player plays a setup that requires `mods.debug_menu.enable` with that mod off
- **THEN** Play refuses and names the key

#### Scenario: Requirement that is not a mod's switch
- **WHEN** a file requires a config key that is no installed mod's switch
- **THEN** the page shows it as needed and offers no Turn on

#### Scenario: File changed after the confirm
- **WHEN** the player confirmed a file's actions and the file then names another action
- **THEN** Play and Play again refuse it

### Requirement: Chains
A playback SHALL take an ordered list of recordings. Each segment SHALL start on the poll after the previous one's `@end` and run on its own clock and anchors. A `boot` file SHALL be allowed only as the first segment. `RECOMP_PAD_SCRIPT` SHALL take a chain as `@a.pad;@b.pad`.

#### Scenario: Setup then recording
- **WHEN** a flip-clock setup and a poll-clock recording are played as a chain
- **THEN** the recording's step `g0` reaches the title on the poll after the setup's `@end`

#### Scenario: Boot file second
- **WHEN** a chain names a `boot` file second
- **THEN** it is refused before anything plays
