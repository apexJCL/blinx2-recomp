# Design: `xbr wt new`

```
xbr wt new NAME REPO... [--base [REPO=]BRANCH]... [--branch [REPO=]BRANCH]...
           [--add] [--dry-run] [--workspace DIR] [--low-disk-ok]
xbr wt repos [--workspace DIR]
```

## D1. The workspace and the wt root

The workspace is the directory of `benchdb.toml`, found the way benchdb
and the disk floor find it: `$BENCHDB_CONFIG`, else walking up from the
cwd. `--workspace DIR` overrides both. With no config and no
`--workspace`, the command refuses: a player's machine has no worktree
sets. The wt root is `[wt] dir`, else the one `kind = "worktrees"` root,
else `<workspace>/wt`. Every path the command prints or passes to git is
absolute (`git -C <abs main> worktree add <abs target>`), so the cwd
cannot move a worktree into a main checkout.

## D2. Repos are found, not named in the CLI

A repo is a main checkout: a directory with a `.git` *directory* (a
worktree has a `.git` file) one or two levels under the workspace, outside
the wt root and hidden dirs, plus any `[wt.repos.<key>] path`. Its name is
its path from the workspace (`cat`, `xboxrecomp`, `jsrf/skates`), and so is
its place in the set: `wt/NAME/jsrf/skates`. Keeping the depth keeps
relative sibling paths such as `../xboxrecomp` working inside the set.
`xbr wt repos` lists the repos with their bases and rules.

## D3. Base and branch

- **Base**, per repo: `--base REPO=BRANCH`, then a bare `--base BRANCH`,
  then `[wt.repos.<repo>] base`, then `[clean.integration] <repo>`
  (already `posix-host/portability` for the toolkit), then the branch the
  main checkout has checked out. A detached main checkout with no other
  source refuses, asking for `--base`. The base must resolve to a commit.
- **A bare `--base` never overrides a configured base.** `xbr wt new ok
  cat xboxrecomp --base main` means main for cat; taking it for the
  toolkit too would start it off `main` instead of
  `posix-host/portability` without a word. So a bare base that differs
  from a repo's `[wt.repos] base` or `[clean.integration]` entry refuses
  (`base-conflict`) and names the `--base REPO=BRANCH` that would mean it.
  We refuse rather than apply the bare base only where nothing is
  configured, because a silent skip would hide the same mistake from the
  other side. An explicit `REPO=BRANCH` is the override, and the plan line
  shows it: `off main (--base xboxrecomp=main, overriding
  [clean.integration] xboxrecomp posix-host/portability, ...)`.
- **Branch:** `--branch REPO=BRANCH`, then a bare `--branch BRANCH`, then
  NAME. Every branch, the one NAME gives included, must pass `git
  check-ref-format --branch` (NAME's own pattern allows `a..b`, `x.lock`
  and `q.`), checked for every repo before any write; else `bad-name`. A
  branch that exists and no worktree holds is checked out as it is
  (resuming work); the plan says that the base is not used. An explicit
  `--base` for such a repo refuses (`base-unused`): we refuse instead of
  only warning, because the user asked for a start point the branch will
  not have. A branch that a worktree holds, the main checkout included,
  refuses and names that worktree.

## D4. Untracked state: links and clones

The rules per repo:

| Source | Links | Clones |
|---|---|---|
| `game.toml` at the repo's root | `data.game_files` (default `game_files`), `third_party`, `.venv*` | `pipeline.out` (default `analysis`), `pipeline.gen` |
| any repo | its untracked top-level symlinks (`bench-logs`) | |
| `[wt.repos.<repo>]` | `link = [...]` | `clone = [...]` |

Entries are paths from the repo root, and a name may be a glob (`.venv*`).
Only entries the main checkout has are used.

- A **link** points at the main checkout entry's real path, absolute.
  The main's `bench-logs -> ../bench-logs` becomes
  `bench-logs -> <ws>/bench-logs`, because a relative copy would resolve
  under `wt/NAME/`.
- A **clone** is one `clonefile(2)` per directory or file entry (APFS: a
  folder in one call, no space), falling back to a plain copy on another
  filesystem or OS (copytree with the package stage's `copy_file`).
  Symlinks inside stay symlinks, as they are. An entry that is itself a
  symlink becomes a link to its real path, since its target may be
  relative to the main checkout's folder.
- A rule inside another rule's whole link or clone (`third_party/tool`
  under a linked `third_party`) is skipped and the plan warns: the entry
  is already there through the link, and writing it would write into the
  main checkout.
- When the checkout already has the path, because part of it is tracked
  (`analysis/golden/golden.json`, the toolkit's `third_party/fonts`), the
  command recurses: missing children are linked or cloned, and files that
  are there are never replaced. A tracked file always wins over the main
  checkout's copy.
- **`.venv*` only for game repos.** A repo that installs itself
  (xboxrecomp-cli's editable install) would share a venv whose `.pth`
  points at the main checkout's source, so tests in the worktree would run
  main's code, and `uv sync` there would repoint main's venv. A game repo's
  tools environment is `package = false`, so sharing it is safe. A config
  `link` can still add it on purpose.
- No default rule names `build*/`. CMake caches hold absolute source
  paths, so a clone would build the main checkout. The ctest tree
  (`build/posix-ctest`) is made by the first test run, inside the
  worktree. A game's `pipeline.out` may still name one (Burnout 3's
  `build/xr`), and it is cloned like any other rule.

## D5. The disk check

Before any write, `disk.check(HEAVY, ws)`: the workspace's `[disk]
min_free_gb` floor (disk 7136648) with `--low-disk-ok`, and the same
refusal text that lists the largest entries. A checkout and clones on
APFS cost little, but a set is the start of a task that builds. When a
clone cannot be a clonefile (not macOS, or the main checkout is on
another device than the wt root), the plan sizes the clone sources and
also refuses when the free space minus that size falls under the floor.

## D6. Refusals and partial failure

All checks run before the first write, for every repo of the set: an
unknown repo (the message lists the known ones), a bad NAME (it must match
the wt root's `[A-Za-z0-9_.-]+` and not be `.` or `..`) or branch (D3),
an existing `wt/NAME` (unless `--add`, which adds repos to a set) or an
existing `wt/NAME/<repo>` (always refused, even when empty), a worktree
whose real path is inside a main checkout (a `[wt] dir` there, or a
symlinked `wt/NAME` with `--add`), a base that does not resolve, conflicts
or would go unused (D3), a branch held by a worktree, and the disk. Each
one exits 1 with `refused: <code>` (`wt-exists`, `wt-in-repo`,
`branch-in-use`, `no-base`, `base-conflict`, `base-unused`, `bad-name`,
`unknown-repo`, `low-disk`). The main checkout's dirt is not checked (D3:
the base is a ref). `[wt.repos]` keys, `path` and rules are relative
paths with no `..`; the config is refused otherwise.

If git fails half way (another process took the branch), the command
stops, keeps the worktrees it made, and prints the `git worktree remove`
line for each. It removes no worktree itself: deletions in the workspace
go through benchdb or the user. It does `rmdir` the folders this run made
(`wt/`, `wt/NAME`, a nested repo's parent) that are still empty, so no
empty `wt/NAME` is left (CLAUDE.md), and names any it kept.

## D7. `--dry-run`

`--dry-run` runs D5 and D6 and prints the same plan, writing nothing: per
repo the `git worktree add` line, each link (`link  <dst> -> <src>`) and
each clone (`clone <dst> <- <src>`, with "clonefile" or "copy, N GB").
It exits 1 when a check refuses, after the plan.

## D8. Removal

No `wt rm`. After a merge the orchestrator runs `git worktree remove
--force`, then `benchdb plan wt/NAME runs/<topic>` and `benchdb clean`
(CLAUDE.md step 5). benchdb checks for uncommitted changes, open files and
pins. A second remover in the CLI would have to copy those checks or skip
them. `wt new` ends by printing that recipe.

## Config

```toml
[wt]
dir = "wt"                         # default: the worktrees root, else wt

[wt.repos.xboxrecomp]              # key: the repo's path from the workspace
base = "posix-host/portability"
link = ["third_party/llvm-mingw"]
clone = []
path = "xboxrecomp"                # a repo outside the scan (default: the key)
```

benchdb's config loader accepts `wt` as a known table, as it does `disk`.
