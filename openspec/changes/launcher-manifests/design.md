# Design: launcher manifests

The sources were read on 2026-12-02:
- the RecompLauncher guide for developers;
- its JSON schema (`format: 1`, `https://recomplauncher.com/schema/recomplauncher.json`);
- DecompBuddy's rules for `.decompbuddy.json`.

Both files are written by one CLI module, `launcher.py`, with stdlib
validators, in the same pattern as `recomp_json.py`.

## D1. Where the values live

- **`[wizard.launcher]`**: the RecompLauncher file ships in the wizard's
  release archives. A game without `[wizard]` has no archive and no file.
- **`[public.decompbuddy]`**: the DecompBuddy file belongs to the public
  repo.
- **Both tables are optional**, and every key has a default made from the
  rest of game.toml. So a game gets correct files with no per-game edit, and
  the tables hold only what a game adds: its Redump dumps, its blurb, art
  and links.
- **The tables are read at the release tag** (`wizard.resolve` reads the
  tag's tree). A manifest therefore says what that release's game.toml
  said.

## D2. RecompLauncher: the player's copy

```json
"inputs": [{
  "id": "game",
  "label": "Your <name> disc: an Xbox disc image (.iso) or its extracted folder",
  "formats": [{"type": "file", "extensions": ["iso", "xiso"]}, {"type": "folder"}],
  "check": {"xdvdfs": "default.xbe", "file": "default.xbe"}
}]
```

- **Formats:** an XISO or an extracted folder, the formats `<slug> import`
  takes. The guide's standards table says "Xbox | ISO (XISO), or an
  extracted folder".
- **Check:** `xdvdfs` is the original Xbox's disc format too, although the
  schema documents it for Xbox 360 images. `default.xbe` tells an Xbox disc
  from another file, but not one Xbox game from another. The prepare step
  refuses a disc with the wrong certificate title ID through `wrong-input`
  (D4), as `import` already does.
- **Why not `ids`:** `ids` reads an Xbox 360 title ID from `default.xex`,
  and the schema documents no OG `default.xbe` reading. The `title_id` from
  `[xbe]` is therefore not emitted. That is an open question for the
  RecompLauncher maintainers. If they read XBE certificates, the check
  becomes `{"ids": ["<title_id as 8 hex digits>"]}` with no game.toml
  change.
- **Dumps:** `dumps` is emitted only from `[[wizard.launcher.dumps]]`, after
  checks:
  - `name` is required;
  - `size` is a non-negative integer;
  - `crc32` is 8 hex digits.

  Empty means no badge, and the copy still works.

## D3. RecompLauncher: one program that builds, then runs

The guide asks for one shipped program that builds the game from the copy
and then runs it, with `start.program` never changing. It also asks for no
installer and nothing named builder or compiler.

- **The wizard is that program.** It is named `<slug>-wizard`, and "wizard"
  is not one of the words the launcher sets aside (debug, symbols, pdb,
  source).
- **The file names it in each archive's terms**, in this order:

  ```json
  "program": ["<slug>-wizard.exe", "<slug>-wizard.app", "<slug>-wizard"]
  ```

  - The launcher runs the first entry that exists. Each archive has exactly
    one.
  - On Linux the Windows archive is never installed, because the tarball
    carries the OS word.
- **The shape of the file:**

  ```json
  "prepare": {
    "program": [...],
    "args": ["--prepare", "--game={input:game}", "--data", "{data}"],
    "label": "Build <name> from your disc",
    "done": ["{data}/build.json"]
  },
  "start": { "program": [...], "args": ["--play", "--data", "{data}", "--no-update-check"] },
  "saves": ["{data}/saves"]
  ```

- **`--game={input:game}`** is one argument, as `keeps_copy` requires.
  `keeps_copy` stays off until phase 2 shows that a rebuild works from the
  imported `game_files/`.
- **`done`** is the build stamp. Phase 2 writes it last and removes it first
  (the guide's rule for a build that was cut short).
- **`saves`** follows phase 2's data layout: the game's data dir is
  `{data}/saves`, set through the `[data] dir_env` the game already reads.
- **`repo`** is the `[wizard] repo` as `owner/name`, with its case kept.
- **`name`** is `[game] name`.
- **`system` is left out.** The oldest OS and graphics versions are not
  measured yet ("a key left out is no known need").

## D4. Phase 2: the wizard's headless mode (specified here, built later)

- **`--prepare`** runs with no Fyne window. In order, it:
  - calls `screens.Prepare` (uv, git, the clone at the release tag) under
    `{data}/cache/work`, then `Runner.Doctor`. RecompLauncher's guide puts
    caches under `{data}/cache`, which its backups and cloud saves leave
    out, so the tools, the clone and the build tree never reach a backup;
  - runs the host's native target steps from `model.StepTargets` with the
    copy as the import source;
  - prints `progress <fraction> <stage>`, mapped from
    `runner.Progress.Fraction`, at least once a minute;
  - removes `{data}/build.json` once the disc passed `import --check`,
    before the first build step;
  - unpacks the package bundle into `{data}/game/`;
  - writes `{data}/build.json` (release tag, CLI and toolkit pins, the
    copy's sha256, the options) last.

  A rerun that finds the same stamp prints `progress 1 Already built` and
  exits 0. When `import --check` refuses the copy (another title ID, or not
  an Xbox disc), it prints `wrong-input game <reason>` and exits 1; the
  last build and its stamp stay as they were.
- **Windows paths.** Before anything is fetched, `--prepare` on Windows
  measures the clone's path (`{data}/cache/work/src`) plus 160
  characters for the build below it (the toolkit clone, its CMake trees,
  the llvm-mingw headers) against the 259 a tool opens without long
  paths. Past that it prints an `error:` line that asks the player to move
  the game's folder to a shorter path, and exits 1.
- **Other failures** end with `error: <message>` and exit 1. On macOS
  without the Command Line Tools, that is screens' `NeedError` text (git
  comes with them) with its fix, `Run: xcode-select --install`.
- **The refusal's wording.** `cliRefusal` reads `import --check`'s last
  stderr line (`<slug>: <message>`) and tells a disc refusal from the
  other failures by dump.py's wording: `differences`, `to check against`
  and a `refused:` line are not about the disc. A change to those
  messages in dump.py changes what the wizard reports. A machine-readable
  verdict (an exit code or `--json` for `import --check`) is a follow-up:
  the wizard runs the CLI at the game's pin, so it must keep the text
  reading for older pins, and a `Refusal` code line would today read as
  "not about the disc".
- **`--play`** starts `{data}/game/<exe>` with the game's data dir set to
  `{data}/saves`. On macOS it `exec`s the game, so the game's exit code
  and the signals RecompLauncher sends reach it as they are. On Windows
  the wizard joins a job with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` before
  it starts the game (stdlib `syscall` and kernel32, no new module), so
  the game and what its launcher starts end with the wizard. A game
  killed by a signal without the exec gives 128 plus the signal, not 255.
- **Updates:** when `RECOMPLAUNCHER=1`, the update check is skipped, as
  with `--no-update-check`.
- **Open for Linux:** the Linux wizard builds the `steamos` (Proton)
  target. `--play` on Linux needs either a native Linux target (the
  dxvk-native work) or a Proton it can find. Until then, phase 2
  ships the manifest only in the Windows and macOS archives. The Linux
  wizard keeps its plain `{slug}-wizard` program entry, and there both
  `--prepare` and `--play` fail cleanly with an `error:` line.
- **The gate:** `launcher.WIZARD_HEADLESS` stays `False` when the flags
  land. The flip is its own later step, after the disc check
  below and a release-candidate run under RecompLauncher's developer
  tools on Windows and macOS: until then no wizard asset carries the
  manifest, so no launcher runs steps nobody has run under it. Two
  questions must be settled before it flips:
  - **Tar bytes.** `add_to_tar_gz` (wizard_build.py) recompresses the
    Linux archive with the host's zlib. The pinned builder image uses
    `gzip -n -9`. So a CI build and a Mac build may not give identical
    bytes. Pick one: write the json inside the builder image, or accept
    that the Linux asset's sha256 depends on the host and say so in the
    double-build check.

    **Settled: the builder makes every Linux byte.** The
    Linux archive does not carry the manifest in phase 2 (see "Open for
    Linux"), so `add_to_tar_gz` is removed and the host never rewrites
    that archive. `launcher.RL_ASSETS` names the archives that carry the
    file (`macos`, `windows`); both are zips the host writes with fixed
    dates, so the double build still compares equal sha256s. When the
    Linux target can be started by `--play`, the json goes into the
    archive inside the builder image (the Dockerfile writes it before
    `gzip -n -9`), never by recompressing on the host. Accepting a
    host-dependent sha256 was rejected: the double-build check is the
    wizard's reproducibility gate, and an exception for one asset would
    hide a real drift there.
  - **The disc check.** RecompLauncher's developer tools must confirm that
    an input check declaring both `xdvdfs` and `file` accepts:
    - a Redump OG Xbox ISO, whose game partition starts at 0x18300000
      behind a video partition;
    - a trimmed XISO;
    - an extracted folder.
    Do this on Windows and macOS. If it fails, drop `xdvdfs`, or ask the
    maintainers for an offset-aware check.

## D5. DecompBuddy

| Field | From | Rule |
|---|---|---|
| `title` | `[public.decompbuddy] title`, else `[game] name` | 80 characters at most |
| `description` | `description`, else "A native port of <name> (original Xbox) for <targets>, made by static recompilation." | 600 characters at most |
| `install_notes` | `install_notes`, else the default text below | 1500 characters at most |
| `art` | `art`, a repo path, left out when empty | relative, no `..`, an image, present in the export tree |
| `discord` | `discord`, left out when empty | `https://discord.gg/...` or `https://discord.com/invite/...` |
| `video` | `video`, left out when empty | `https://` on youtube.com or youtu.be |

- **Targets** come from `[wizard] targets` (windows: Windows, steamos: the
  Steam Deck, macos: macOS, linux: Linux).
- **All text is plain:** no `<` or `>`, and no markdown link `[..](..)`.
- **The default `install_notes`** says the build wizard on the releases
  page builds the game on the player's computer from their own Xbox disc
  (an image or its extracted folder), and that no game files are included
  or downloaded.
- **Why the checks matter:** DecompBuddy ignores a file that breaks any rule
  as a whole. So the CLI refuses at load (game.toml), at export and in
  doctor, never silently.
- **Export mode:**
  - `public export` adds the blob, like `.recomp.json`.
  - A tracked copy is refused, so there is one source.
  - The export's pattern and `!fail` checks run over the text.
- **History mode:** `public decompbuddy --write`, and doctor compares the
  file once `[public.decompbuddy]` exists. Without the table a history-mode
  game keeps no file and gets only the note, so a CLI update does not fail
  its audit.

## D6. The macOS asset name

- **The rename:** `-macos.zip` becomes `-macos-arm64.zip`.
  - The archive holds a universal app, but the games are built for Apple
    silicon only, and the launcher picks a file by OS and CPU words.
  - Windows (`-windows-x64.zip`) and Linux (`-linux-x64.tar.gz`) already
    carry both words.
- **The update check is unaffected.** `wizard/internal/update` compares the
  latest release's tag and opens its page. It never matches asset names.
- **The release workflow uploads `assets/*`**, so it needs no change.
- **The game READMEs** name the archive from the CLI's README template.
  Each game picks up the new name the next time its README is made. Until
  then, a README names the old file for releases cut after the rename.
  That is a per-game follow-up.
- **Why not an alias:** a second, identical asset doubles every download
  list and the SHA256SUMS.

## D7. The missing-key report

`layout.problems` (doctor and `public audit`) gains notes:

- `[public]` with no `[public.decompbuddy]`: the file has only the default
  title, description and install notes;
- a public `[wizard]` with no `[[wizard.launcher.dumps]]`: no verified-disc
  badge.

They are notes, not problems, because the defaults are valid.
