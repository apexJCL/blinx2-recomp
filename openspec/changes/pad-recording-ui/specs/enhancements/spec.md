## ADDED Requirements

### Requirement: Recordings page
The in-game menu SHALL have a Recordings page, shown by default with no key to hide it (an exception to opt-in default off, as the menu is),  that shows the session state; starts and stops a record, with an optional start-point text; lists `<user dir>/recordings/*.pad` newest first; and plays, stops, plays again, renames, deletes, imports, exports and shows the header of a recording. With `padrec.start = menu_close` (default) a record or playback started from the page SHALL wait, ARMED, until the menu closes. A recording SHALL open its own page with Play, Rename, Export, Delete and its header as Info. While an env key drives the pad the page SHALL be read only: no record, play, import, rename or delete; a recording's Info and Export stay, since they change neither the pad nor `recordings/`.

#### Scenario: Record from the page
- **WHEN** the player picks Record and closes the menu
- **THEN** the record starts on the first poll after the menu closes, and a new file appears in the list when it stops

#### Scenario: Export
- **WHEN** the player exports a recording
- **THEN** it is written atomically to the Exports folder (or a folder the player picks) under its own name, with its header unchanged, and a taken name is replaced only after the player confirms

### Requirement: Recording actions
The toolkit SHALL register the host actions `padrec.record` (toggle), `padrec.play` (the selected or last recording) and `padrec.stop`, rebindable on the Controls page, with the defaults `F1`, `F2` and `F5` on every game and no pad chord. The defaults SHALL clash with no other default of the toolkit or a game: not the free camera's keys, the mouse release key, the walk key, the menu or the stats key, and not F12 (Steam's screenshot key). A chord that fires one SHALL be masked until released, so it does not reach the title or the record.

#### Scenario: Shortcut record
- **WHEN** the player presses `F1` twice in play
- **THEN** a record starts at the first press and ends at the second, and the keys are not in it

#### Scenario: No clash with the free camera
- **WHEN** the free camera is flying and the player presses `F1`, then `F7`
- **THEN** `F1` starts a record and leaves the free camera's HUD alone, and `F7` toggles the HUD and starts nothing

#### Scenario: Mouse release unchanged
- **WHEN** the player presses `F5` with no session, then `F9`
- **THEN** `F5` does nothing and the mouse stays captured, and `F9` releases it

### Requirement: Recording strip
A strip SHALL be drawn on its own overlay layer, between the status panels and the toasts, armed the first time a session starts. It SHALL show the state (REC, PLAY, ARMED, WAIT, ENDED, STOPPED), the name, the chain position, the elapsed and total count, the step, a progress bar, warnings and the bound action hints. It SHALL take no input, stay visible with the menu open, move to the top edge when the menu panel would cover it, and show ENDED for 5 s. `overlay.padrec_hud = auto` (default) SHALL hide it for sessions started by env keys, and `off` SHALL hide it always. An `on` value that also shows env-driven scripts is a later item (tasks section 5).

#### Scenario: Goldens draw nothing
- **WHEN** a golden scenario runs with an env pad script and default keys
- **THEN** no strip is drawn and the frames match those of the previous build

#### Scenario: Menu open during playback
- **WHEN** the menu opens over the bottom of the screen during a playback
- **THEN** the strip moves to the top edge and keeps counting

### Requirement: Shortcuts need an armed hook
The `padrec.*` actions SHALL arm nothing themselves: they fire only while another feature key arms the action hook, so with the menu and the stats strip off no padrec shortcut fires. A session starts from the menu's hook, so with the hook armed by another key and the menu off a shortcut SHALL only toast that recordings need the menu. While the menu is open the shortcuts SHALL be dropped (its page has the same commands, and `F5` is the menu's Save).

#### Scenario: Menu off
- **WHEN** the game runs with `RECOMP_MENU=0` and the player presses F1
- **THEN** nothing records and nothing is drawn

### Requirement: Bug-report bundle
The Recordings page SHALL export a bug report carrying all of the game's saves: a stored zip named `<game>-report-<stamp>.zip` holding `xbr-report.toml` (the game, title id, builds, host OS, the chain in order and the player's note), the chain's recordings under `pad/`, and the title's save trees as the saves zip writes them. The manifest SHALL carry the saves manifest's `keys`, `files` and `bytes`. Logs SHALL be left out (the runtime writes no session log file to add yet). An import SHALL check the manifest, that each chain entry matches exactly one `pad/` entry and every `pad/` entry is in the chain, and the save trees by the saves rules; a keys mismatch, on a bundle or on the Saves page, SHALL re-sign each save by the game's `[[saves.signed]]` recipes instead of refusing, and SHALL skip and name each save it cannot re-sign (no recipe, wrong size, not roamable), saying that the replay runs without it. Each re-signed or skipped save SHALL show its reason in plain words, the same in the import result and `report inspect`: "re-signed for this build; it may not load on the console it came from" (marked "re-signed (keys differed)") or "skipped: this game's non-roamable (console-locked) saves aren't supported yet". Recipes SHALL be bounds-checked when parsed, the file size SHALL equal the recipe's size before any write, and recipes SHALL be read only from beside the executable, never from a zip. A ctest SHALL pin the build's console keys at zero. Importing a bundle SHALL copy the recordings in and hand the saves to the Saves page's import, which SHALL back up the current saves before overwriting any. `<game> report replay` SHALL boot the game on a fresh hdd dir seeded from the bundle and SHALL never import into a user's saves.

#### Scenario: Keys mismatch
- **WHEN** a bundle whose `keys` differ from the build's is imported
- **THEN** saves with a roamable recipe are re-signed and imported, and the others are skipped and named, with the replay said to run without them

#### Scenario: Replay on a throwaway disk
- **WHEN** `<game> report replay` runs a bundle
- **THEN** the game boots on the bundle's saves in the run's own hdd dir, and the user's saves are not touched

#### Scenario: Round trip
- **WHEN** a bundle is exported on one host and imported on another
- **THEN** the recordings and the manifest are equal, and the saves import asks to confirm before replacing

#### Scenario: Stray entry
- **WHEN** a bundle holds `pad/extra.pad` that its chain does not name
- **THEN** it is refused and nothing is written

#### Scenario: Other game's bundle
- **WHEN** a bundle of another title is imported
- **THEN** it is refused and nothing is written

### Requirement: Stock unchanged
With no session started, the feature SHALL change no frame, no input and no file: the actions fire only on `F1`, `F2` and `F5`, the strip's layer unarmed, nothing written to `recordings/`.

#### Scenario: Golden run
- **WHEN** the BLiNX 2 and BLiNX 1 goldens run with `RECOMP_MENU=0`
- **THEN** they pass as before
