## Context

`resources.check_disk` already refuses a build or package whose stages
would not fit on a volume (`refused: disk`). That protects one command; it
does not stop a workstation from being filled one fitting command at a
time. The new check is a floor on the machine's free space, independent of
what the command needs.

## Decisions

### D1. Where the floor lives: the workspace config, not game.toml

The floor is a property of a machine and its disk, not of a game: BLiNX 2
and Burnout 3 built on the same Mac share one disk. `game.toml` is
per-game and public, so it is the wrong home. The CLI has no user config
of its own; the one per-machine private config it already reads is
`benchdb.toml` (`$BENCHDB_CONFIG`, else found walking up from the game),
which "never lives in a repository" and is one file per machine (the PC
keeps its own above its checkouts). So `[disk]` goes there.

benchdb rejects unknown top-level keys, so its known set gains `disk`. The
table is read by `disk.py` with its own validation (unknown key, a number
of 0 or more); benchdb never reads it. That is the only edit to benchdb,
and it does not touch the work on `feat/benchdb-disk`.

Rejected: an environment variable (a floor that differs per shell is no
floor); a new `xbr.toml` (a second private workspace file for one key);
host-OS defaults such as 80 GB on macOS (a player's Mac would get them).

### D2. Defaults: 20 GB heavy, 2 GB light, no floor without a config

A player has no `benchdb.toml`, so the CLI never adds a floor on a
player's machine (the wizard runs `package`; the per-build check stays).
A developer workspace with a `benchdb.toml` and no `[disk]` gets 20 GB:
above one build tree, package stage and bundle together, low enough not
to surprise a new workspace. The Mac sets 80 (the 2026-11-08 rule). A host
may set 0 to turn a tier off (a PC whose build drive is separate and large
can keep the defaults or set 0).

### D3. The check reads the machine whose disk the command writes

`disk.check` runs in the process that writes, against `shutil.disk_usage`
of the game root (the nearest existing folder), with the config found from
there. Consequences:

- `bench build`/`all`/`integrate` with `BENCH_BUILD_HOST` set: the PC
  compiles; this machine pulls an exe (tens of MB) and logs. They are
  light, so a Mac under 80 GB still drives a PC build; the refusal only
  comes under 2 GB, where even logs could fail.
- `BENCH_BUILD=host`: the bench host compiles a synced tree: light.
- `bench buildhost run package ...`: the package is made on the PC and
  pulled: light here. On the PC, `xbr package` runs in its own tree and
  checks the PC's own config (or none).
- `notes/build-all.sh` with `WIN_BUILD_HOST` runs `bench buildhost build`
  for the Windows leg (light) and `<game> build macos` locally (heavy):
  each leg is judged where it writes.
- `bench run`, `golden`, `pacing`, `logs`, `sync` never build (they ship
  the exe built here, or pull): light.

The check needs no ssh and never asks the remote host for its free space;
a remote host's own floor is its own CLI's business when it runs one, and
the bench host scripts keep their own tmpfs and disk handling.

### D4. Which commands are checked

Heavy: `build`, `all`, `package` (not `--plan`), `extract` (not `--list`
or `--scan`), `golden run`, `golden play`. Light: `frames compact` (it
frees space but writes each PNG before its BMP goes) and the bench verbs
above. Not checked: `-h`/`--help`, `clean` (it frees space), `doctor`,
`import` (its own check), the read-only golden verbs (`check`, `plan`,
`frames`, `dumpat`, ...: bench golden runs some of them as helpers), the
benchdb verbs (`plan`/`clean` are the remedy; a floor in benchdb's own
writing verbs is benchdb's work, out of scope here), `analyze` and the
pipeline stages (gen/ is small; `build`/`all` cover the heavy part).

### D5. The refusal text

The free space and the floor with the key and the file that set it; the
five largest entries two levels under the config's folder (so `wt/<name>`,
`runs/<topic>`, `cat/dist` rather than `wt` and `runs`), with top-level
files and links as themselves; then

    cd <ws> && BENCHDB_CONFIG=<cfg> benchdb plan ./<e1> ./<e2> ...

The `./` keeps a bare name from being read as a root name. benchdb's
guards decide what may go; an entry outside its roots is listed as
refused with the reason, which is the information the user needs. Sizing
uses `du -sk` over the listed entries in chunks (BSD du takes no `-a`
with `-d`), falls back to os.walk where there is no du (Windows), and
gives up after 120 s with a line naming the `du` to run. Measured on the
Mac workspace: about 10 s. It runs only on a refusal.

### D6. `--low-disk-ok`

An argparse flag on `build`, `all`, `package` and `extract` (shown in
their help); taken off argv by `main` for `bench`, `golden` and `frames`
(their own parsers never see it), up to a `--`. It turns the refusal into
one warning line for that run only; there is no persistent override.

### D7. Agent dispatch

The report's `df -h` at the start of every agent brief is the
orchestrator's dispatch text, not CLI code; it is listed as a task for the
orchestrator.
