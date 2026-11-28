# benchdb-disk: fewer false pins, build outputs and scratchpad items

## Why

Three tracker items, one CLI branch:

- The tracker item: pins that keep data no live work needs. A Backlog item pins
  every name it carries, often for weeks. Each worktree's stale copies of
  `TASKS.md`, `RESUME.md` and `OPEN_QUESTIONS.md` cite names the main
  checkout has since released. An empty `wt/<name>` (notes only, or no
  checkout left) counts as a live worktree and keeps its topic. When the
  tracker cannot be read, the fail safe pins everything, and nobody can
  release it on purpose.
- The tracker item: the largest derived data on the Mac is build output, and
  benchdb cannot plan it. A `wt/<x>/<checkout>/build-win` tree goes only
  with its whole worktree, which waits for the merge check. A live
  session's scratchpad goes only as a whole. `dist/.stage-*` and the
  main checkouts' `build*` and `*-ctest` trees have no root at all.
- The tracker item: the benchdb comments named real hosts. The public CLI must not.

## What changes

- A Backlog item (state group or state named Backlog) no longer pins,
  except when a main checkout's TASKS.md or RESUME*.md cites it (design D1).
- Refs come from the main checkouts, plus what each worktree wrote: its
  `openspec/changes/`, pipeline and golden files, changed and untracked
  files, and `../notes` (D2).
- A `wt/<name>` with no `.git` in it or in a child dir is not a live
  worktree (D3).
- `benchdb plan --release-failsafe NAME...` lets the named ones the fail
  safe kept go, when they cite no item or only closed ones.
  Only the agent named by `[clean] orchestrator` may pass it, and the plan
  file and the warnings log who did and which names were freed (D4).
- A CMake build tree inside a worktree checkout (`wt/<x>/<checkout>/build*`)
  is its own plan item. It needs no merge check and no pins; it needs a day
  of quiet, no open file, no tracked file and a worktree that is not live;
  `wt/build-matrix` is never planned (D5).
- One `scratchpad/<name>` in a session scratch dir is its own item, with
  the same open-file check, while the session lives (D6).
- A new root kind, `outputs`, takes the top-level `build*` and `*-ctest`
  CMake trees and the `dist/.stage-*` dirs of one checkout (D7).
- The benchdb docs and comments use neutral host names (D8).

## What does not change

`clean` still re-plans and deletes only rows both plans hold.
`--force-dirty` and `--force-young` keep their meaning and their need for
the user's word. The `[never]` paths and the floor still hold for every
path outside an outputs root's own build trees. Without a process list,
an output or a scratchpad item is refused.
