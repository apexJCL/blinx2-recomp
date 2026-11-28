# `xbr wt new`: one command for an agent's worktree set

## Why

Every writing agent gets its own worktrees under `wt/<name>/`, one per repo,
each on its own branch (CLAUDE.md, Layout). Today the orchestrator makes
them by hand: `git worktree add` per repo, then the untracked state that
WORKTREES.md asks for (`game_files/`, `third_party/` and `.venv*` as links
to the main checkout's copies, `analysis/` and `src/recomp/gen/` as APFS
clones). Doing it by hand goes wrong. Three times on 2026-11-08 a relative
`git -C repo worktree add wt/...` put the worktree inside the main checkout.
Agents have also copied 3 GB of `game_files` by hand (disk assessment
The tracker item, report §3.3).

## What changes

- **CLI (`xbr wt new NAME REPO...`)**, a workspace command that needs no
  game, like `frames`. It finds the workspace from `benchdb.toml` (the file
  that already holds the machine's `[disk]` floor and the `wt` root) or
  from `--workspace DIR`. For each named repo it makes
  `<wt root>/NAME/<repo path>` on a new branch off the repo's base, using
  absolute paths only. Then it links and clones the untracked state the
  repo's rules name and prints what it did.
- **Rules from the repos, not the CLI.** A game repo (one with `game.toml`)
  links `data.game_files`, `third_party` and `.venv*`, and clones
  `pipeline.out` and `pipeline.gen`. Any repo re-makes its untracked
  top-level symlinks (`cat/bench-logs`) with absolute targets. A new
  `[wt]` table in `benchdb.toml` can add links and clones per repo, a base
  branch and the wt dir. The repo names come from what is on disk: the git
  checkouts one or two levels under the workspace.
- **Refusals before any write:** the target dir exists, the branch is
  checked out in another worktree, the base does not resolve, the repo is
  unknown, the disk is under the `[disk]` floor. A dirty main checkout is
  not a refusal, since the new branch starts from the base ref and not
  from the working tree.
- **`--dry-run`** runs every check and prints the plan (each git command,
  link and clone, with absolute paths). It writes nothing.

Not in scope: removal. `wt rm` is not added. Removing a set stays with
`git worktree remove` plus `benchdb plan`/`clean` (CLAUDE.md step 5),
because benchdb's guards (live processes, uncommitted changes, pins) are
the point of that step. `wt new` prints that recipe at the end. It also
does not make ctest or build dirs: those are outputs the build makes.
