# benchdb-slim: slim pinned topics, plan under pressure, root budgets

## Why

The tracker item, from sections 3.1 and 3.4 of the disk assessment
(`notes/disk-assessment/report.md`):

- A pin keeps a whole runs topic, even when the work needs only its
  write-ups and small evidence. The `game-reset-p0` runs topic (5.9 GB,
  pinned until the tracker item) is mostly five save-partition images (5.2 GB); its
  notes, logs, json and frames are under 1 GB. benchdb can delete the
  topic whole or not at all. (This spec names topics without their
  `runs/` prefix, so it pins none of them.)
- When the Mac nears its floor, the orchestrator has no planned way to
  shorten the ages or to let go of the pins nobody can tie to live work.
  The only other way is a hand-made deletion, outside the journal.
- Nothing says how much each root uses against what it should use, so
  growth goes unseen until a build refuses to start.

## What changes

- `benchdb plan --slim TARGET...` plans only the bulk of the runs topics:
  the files with a bulk suffix (`.bmp .img .f32 .bgra .rec`) and the
  `dump-*` dirs, each at least 1 MiB and older than 7 days. The topic,
  its logs, json, png and verdict files stay. Each row names the pin it
  keeps for the rest of the topic. Golden references, path citations
  below the topic (a dump dir with one inside stays whole), pins from
  started work, live topics, never paths, runs being written and links
  still keep the files (design D1). This needs the orchestrator and the
  tracker states.
- `benchdb plan --pressure` plans as usual, and then again with every age
  capped at 1 day. Backlog pins in the task lists and fail-safe pins go
  only for the names given to `--release-failsafe`. Each row the normal
  plan refused says so and why. Only a local root with a budget takes
  those extra rows, oldest first, until the root is under its budget;
  elsewhere the normal plan stands. Golden references, open work, unknown items, specs not on main,
  live topics, guard 4, never paths and the floor still hold. This needs
  the orchestrator and the tracker states (D2).
- Two new root keys: `budget_gb` and `budget_exclude` (top-level names
  left out of the count, for example `build-matrix`). A plan prints a
  `BUDGET:` line for each budgeted root it touches. Budgets bound only
  `--pressure` (D3).
- `benchdb status`: each local deletable root's use against its budget,
  the disk's free space against the `[disk]` floor, and the five largest
  entries. It reads the disk and nothing else, and writes nothing (D4).

## What does not change

A plan with neither flag selects exactly what it selected before. A
budget alone deletes nothing. `plan` writes a plan and deletes nothing.
`clean` re-plans with the saved args (slim and pressure included),
deletes only the rows both plans hold, and journals each one. The pins
and the fail safe stay fail-closed: only the two orchestrator-only flags
release anything. Each released item has a plan row that names what it
overrides. `--force-dirty` and `--force-young` keep their meaning and
still need the user's word. Worktrees and scratch roots stay explicit-path
only.
