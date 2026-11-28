# Design: `xbr disc run`

## D1. One verb that owns the image's whole life

`disc run` is a context, not a fetch: it makes the temp dir, unpacks,
checks, runs the consumer and removes the dir in one `finally`. A separate
`fetch` and `rm` pair would leave images behind whenever a session dies
between the two, which is the state the 2026-11-08 rule ends. The consumer
is either the game's own import (`--import check|replace`, called in
process: `dump.run_import`, so no second CLI start) or any command after
`--`, which gets the path as `{disc}` in its arguments and as `$XBR_DISC`
in its environment, plus any variable the game lists in `game.toml`
`[data] disc_env` (a game key, so the CLI names no game's script; cat's
`xemu_ref.py` takes `--iso {disc}` and needs none). The names are checked
when game.toml loads: variable names only, never the system's (`PATH`,
`HOME`, ...) or the CLI's (`XBR_*`, `XBOXRECOMP_*`). The consumer runs in
a session of its own, so a Ctrl-C or Ctrl-Z typed at the terminal reaches
the CLI, which stops the consumer's group; an interactive consumer has no
job control. The run's exit code is the consumer's.

The `finally` runs on Ctrl-C, and SIGTERM and SIGHUP are turned into the
same unwind (`SystemExit(128 + signal)`, bench_matrix's pattern): the
consumer's group gets SIGTERM, then SIGKILL after 10 s, and the run's own
dir goes. `mkdtemp` sits inside the `try`, so a signal right after it
still removes the dir. Once the cleanup has begun, a second signal
(SIGINT included) waits for it.

Each run writes `xbr-disc-owner.json` (pid, the process's start time,
host) in its temp dir. A later run, and `disc list`, skip the dir of a
live owner (same host, same pid and start time; a `ps` that fails with
output on stderr counts as "cannot tell", never as dead). Every other
leftover, dead or unknown, is named with `benchdb plan <dir>` and never
removed by the CLI: the workspace deletes derived data only through
benchdb, which journals it. A run removes only the dir it made itself.
The scratch parents are resolved before the scan, so `$TMPDIR` and its
real path are one folder.

Not added: `--keep`. A wizard E2E driven by hand runs as the CMD (a script
that waits for the driver to finish), so the image still goes at the end.

## D2. The source is a folder

The CLI reads the backups as a folder of files: a mounted share on the Mac
(`/Volumes/...`), a UNC path on the PC (`\\host\share\games\xbox`), or a
local folder for tests. No SMB client in the CLI, no credentials: the OS
mounts it. The folder holds `*.7z` archives (the backups) and may hold
plain `*.iso`/`*.xiso` images, which are copied instead of unpacked (the
test path without 7-Zip, and any image the user keeps unpacked).

Archive choice, first that applies: `--archive NAME`;
`[disc.archives] <slug> = "NAME"`; else the files whose name, lowercased
with only letters and digits kept, contains the game's name or slug
(`game.toml` `[game]`) the same way. None or several refuse, listing the
candidates and naming the `[disc.archives]` key. A wrong pick is still
caught by the title check (D4).

## D3. Config: `[disc]` in the workspace's `benchdb.toml`

The workspace config is already the machine's private file (the `[disk]`
floor, `[wt]`, the hosts); it never sits in a repository. The CLI owns the
new table, as it owns `[disk]` and `[wt]`; benchdb's loader lists it as
known.

```toml
[disc]
source = "/Volumes/<share>/games/xbox"  # this machine's view of the backups
on = "pc"                               # default --on (pc unless set)
dir = ""                                # scratch parent (default: the temp dir)
seven_zip = ""                          # 7-Zip binary (default: 7zz, 7z, 7za)
min_free_gb = 80                        # local runs: floor after unpacking

[disc.archives]
blinx2 = "<file>.7z"                    # when the name match is not enough

[disc.pc]
ssh = "<alias>"                         # the PC's ssh target
root = "D:/.../{slug}"                  # holds game/ and xboxrecomp-cli/
source = '\\<host>\<share>\games\xbox'  # the PC's view of the backups
dir = "D:/.../disc-bench"               # required: the PC's scratch, a *-bench folder
seven_zip = ""                          # the PC's 7-Zip
```

`$XBR_DISC_SOURCE` and `--source` override `source`; `--dir`,
`--seven-zip` and `--min-free-gb` the others. A relative `[disc] dir`
refuses (which folder it is relative to is a guess either way); `disc
list` reports it rather than failing. A relative `--dir` is the current
folder's. The scratch parent is resolved, then refused when it is
inside the game, its `game_files/`, the workspace (the folder holding
`benchdb.toml`) or any git work tree, where an image could be committed,
imported or cleaned as that tree's own. Unknown keys are errors. No key has a host or
share default: an unset `source` or `disc.pc.ssh` refuses with the key to
set. The public CLI therefore names no host, share or user path.

## D4. Checks

1. **Integrity**: `7z x` checks every member's CRC and exits non-zero on a
   bad one; the run stops there. A copied `.iso` has no CRC, so it relies
   on step 3.
2. **One image**, judged from the listing (`7z l -slt`) before anything is
   unpacked: exactly one `.iso`/`.xiso` member, in any folder, of at least
   an XDVDFS header's size (`disc-not-one-image` for none at all or
   several). A backup with an archive inside it, or with no image, is
   `disc-not-image`. Only that member is unpacked.
3. **Identity**: the image is opened with import's reader (`dump.Source`;
   a file it does not read as an image is `disc-not-image`)
   and the XBE's title ID checked by `dump.verify_title` (another title
   refuses; another release of this game warns, as import does). Then
   `fingerprint.of_path` gives the verdict against `[xbe] sha256` and
   `[xbe.sections]`: `known` and `header` pass quietly, the rest print
   fingerprint's warning and go on (the consumer, import `--check` say,
   is what decides).

No whole-image sha256 list is added to `game.toml`: no game records one,
the xiso rebuilds of one disc differ, and the XBE hash is the identity
every other command uses.

## D5. Where it runs

`--on pc` (the default) does not stream an image over ssh. It runs, over
`ssh <disc.pc.ssh> powershell -NoProfile -NonInteractive -EncodedCommand`,
the same `disc run --on local` inside the PC's game tree
(`disc.pc.root`/game, with that tree's CLI in `xboxrecomp-cli/`) and with
`--source`, `--dir` and `--seven-zip` from `[disc.pc]`. The encoded
command (base64 UTF-16LE) avoids cmd.exe's and PowerShell's quoting of the
share path and of CMD; every word is single-quoted by the CLI's one
PowerShell helper (`pwsh.py`, which also doubles U+2018 to U+201B), and an
empty word, a double quote or a trailing backslash refuses, since Windows
PowerShell 5.1 would not pass it to `uv` intact. `--archive` goes along
when the controller's `[disc.archives]` names one, and so does the
controller's floor (`--min-free-gb`). `[disc.pc] dir` is required and
must be a `<name>-bench` folder (benchdb's PC scratch pattern; no
`%TEMP%` fallback), a name benchdb's PC scratch root matches, so
`benchdb plan` finds a leftover there.

Which `game_files/`: `--on local` checks or replaces the game's own;
`--on pc --import check` checks the PC tree's. `--on pc --import replace`
refuses (`disc-pc-replace`): that tree's `game_files/` is the bench build
host's, read by its builds under `D:/bench/.bench-lock`, and taking that
lock from here would duplicate build.ps1's lock code. Replace runs
`--on local`.

The limit: a Ctrl-C or a dropped ssh link ends the local ssh, and the PC's
run may go on to its own cleanup or be killed with its session. A killed
one leaves its dir (several GB) until `benchdb plan` and `benchdb clean`
remove it; the next `disc run` on the PC names it. The same holds for a
SIGKILL or a crash anywhere.

`disc.pc.root` is meant to be the build host's tree
(`<BENCH_BUILD_DIR>/<slug>`), which `bench build` keeps at the
controller's commits. It needs a CLI with this command, so the first PC
run follows a build-host call after the merge.

`--on local` checks before unpacking: free bytes on the scratch parent's
disk minus the unpacked size (from the listing; the file size for an
`.iso`), and minus it again for `--import replace` when `game_files/` is
on the same disk, must stay at or above `--min-free-gb`, else `[disc]
min_free_gb`, else `[disk] min_free_gb`, else 80 GB. Free space that
cannot be read refuses. The Mac's rule is 80 GB (CLAUDE.md, Disk).

## D6. What stays untested

The real share (not mounted on the Mac), the PC leg (PC off), Windows
7-Zip's exit codes on a CRC error, a UNC source path through
`os.listdir` on Windows, the Windows owner-file check (`OpenProcess`,
`GetProcessTimes`) and `taskkill /T` on unwind, and the PowerShell parse
test (no `pwsh` on the Mac: it skips). The tests cover the PC leg's
command line only. What a Ctrl-C or a dropped link leaves on the PC
(D5) stays until benchdb cleans it.
