# Design: benchdb-disk

Code: `xboxrecomp-cli/src/xboxrecomp_cli/benchdb/` (`pending.py`,
`refs.py`, `clean.py`, `config.py`, `cli.py`). Tests:
`tests/test_benchdb_pending.py`, `test_benchdb_clean.py`,
`test_benchdb_config.py`.

## D1. Backlog does not pin, except in the task list

`pending.item` returns `backlog` for the state group `backlog` and the
state `Backlog`. `weigh` counts it as closed (the row reads
`closed: <id> Backlog`): a Backlog item is not work under way, and its
names come back when it starts. The exception is a game main checkout's
`TASKS.md` and `RESUME*.md` (`Pending.backlog_keeper`: the basename and
the dir's realpath equal to a `[games]` entry). There a Backlog citation
pins (`pending: <id> Backlog`): the task list keeps runs for later on
purpose (the review: `runs/b3-glare`, `runs/collision-overlay`,
`D:\bench\archive\ssx3-replay`). Specs, notes and worktree copies do not. The brief's 14-day
grace was dropped: the tracker states carry no timestamps, so the age of
a move to Backlog cannot be read.

## D2. Refs from the main checkouts

`refs.read_refs` reads every conventional file (TASKS, RESUME,
OPEN_QUESTIONS, the configured refs) in a game's main checkout. A
worktree adds what it wrote itself:

- `openspec/changes/` (its own new spec), the golden files, the seeds and
  `spin_waits`, which name runs the worktree's pipeline reads;
- the files changed since `git merge-base HEAD <main HEAD>` (committed or
  not; with no common commit, every tracked file) and its untracked files,
  gitignored ones included (`refs.own_files`), ref suffixes only, outside
  build trees; any git failure or a main checkout without a HEAD raises
  (fail closed);
- the `[bench.gc] refs` that leave the checkout (`../notes`, which is
  `wt/<name>/notes`: the agent's notes).

Its unchanged TASKS and RESUME are copies of main's at its base; once
main drops a name, they no longer keep it.

## D3. An empty worktree dir is not live

`pending.live_topic` counts `wt/<name>` as a live worktree only when it,
or one of its children, has a `.git`, or when it cannot be listed (fail
safe). A dir with no checkout keeps its topic live while it holds a
reference file (`.md`, `.json`, `.txt`) that no notes root holds a
byte-equal copy of under `notes/<name>/` (`pending.uncopied_notes`):
nothing reads it as refs there, and it may cite the topic for open work.
An empty dir, or one whose notes were copied, does not.

## D4. --release-failsafe

When the tracker is read but a name's verdict is a fail safe, the name
pins. `--release-failsafe NAME...` takes the names to release
(`runs/<topic>`, a stamp or the plain name). `Pins.cite` releases a
citation of a named one as `<where> (fail safe released: <why>)` only when
`Pending.releasable(why)`: the verdict is `fail-safe: no item` or
`fail-safe: only closed: ... (anywhere in the file)`. A verdict with
`pending:`, an item the tracker does not hold or a spec not on main keeps
the pin. The flag needs:

- `[clean] orchestrator = "<agent>"` in `benchdb.toml`;
- `BENCHDB_AGENT` equal to it (no `$USER` fallback: without it the flag
  is refused);
- the tracker states (`[pending]` or `--states`): an unread tracker keeps
  every pin.

The plan file stores `release_failsafe = {by, asked, names, kept}`, the
saved args carry the names (so `clean` re-plans the same way), the table
prints a `RELEASED by the fail safe's release` line and a `KEPT despite
--release-failsafe` line, and a warning names the kept ones.

## D5. Build trees in a worktree

Under a worktrees root, a dir at depth 2 or 3 (`<name>/<checkout>/<dir>`
or `<name>/<group>/<checkout>/<dir>`) whose name matches
`build*` or `*-ctest` and that holds `CMakeCache.txt` is a build tree. It
is planned as kind `tree` when:

- no `[never]` path or floor entry covers it;
- git tracks no file in it (`git ls-files`);
- no process has a file open in it, and the process list was read;
- its worktree `wt/<name>` passes `live_tree` (no process in it, no
  started item labelled `agent:<name>`): a live agent's build is not
  planned under it;
- it is not `wt/build-matrix` or under it (`REUSED_BUILDS`, matched on the
  realpath under every worktrees root, so an outputs root or a link
  pointed into it is caught too): the build-all matrix reuses those
  trees, saved exes (`*.d24*`) included, so `check_local` refuses them as
  reused on purpose;
- it is older than `--older-than`, else 1 day (an outputs root's `days`
  applies to its own outputs, D7).

It skips the pins and the merge check: it holds only what the build makes
from tracked sources.

## D6. One scratchpad item

Under the scratch root, `<entry>/scratchpad/<name>` is a plan item. The
session may still be live, so the open-file check is strict (no process
list, no item), then the usual age guard.

## D7. The outputs root kind

```toml
[roots.cat-out]
kind = "outputs"
path = "/abs/cat"
days = 1
```

An outputs root is local only. A plan takes its top-level CMake trees
(`build*`, `*-ctest`) and `dist/.stage-*` dirs; anything else under it is
refused (`not a build output`). The `[never]` entry and the floor entry
that equal the root's path are exempted for those outputs only. The
sweep lists only those names. When two roots share a path, a deletable
root sorts first.

## D8. Neutral host names

The benchdb docstrings and docs say "the Mac", "the run host", "the PC".
The real host names stay in the private audit list
(`notes/public/audit-private`), which `scripts/audit-public.sh` reads;
naming them in the public script would publish them.
