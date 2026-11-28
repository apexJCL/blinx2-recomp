# Design: benchdb-slim

Code: `xboxrecomp-cli/src/xboxrecomp_cli/benchdb/` (`clean.py`,
`pending.py`, `config.py`, `cli.py`, `refs.py`). Tests:
`tests/test_benchdb_clean.py`, `test_benchdb_config.py`,
`test_benchdb_cli.py`.

## D1. plan --slim

`plan --slim TARGET...` plans only slim items, as `--frames` plans only
frames. A target is a runs root's name (every topic in it) or a local
path in a runs root (a topic, or a dir inside one, which bounds the
candidates). Any other root or path is refused with `--slim covers runs
roots only`.

Candidates, found by walking each topic dir without following links:

- a file whose suffix, case folded, is in `suffixes` (default `.bmp`,
  `.img`, `.f32`, `.bgra`, `.rec`);
- a dir whose name fullmatches a glob in `dirs` (default `dump-*`), taken
  whole and not walked;
- only if it holds at least `min_mb` MiB allocated (default 1): a small
  image or dump is evidence that costs nothing, and the 0 to 128 KB
  sparse hdd images of the det runs stay. The plan counts the small ones
  it skipped.

`[clean.slim]` in `benchdb.toml` overrides these four keys: `suffixes`,
`dirs`, `days` (at least 1, default 7) and `min_mb`.

The report's keep list (logs, json, png, verdict files) is the
complement: those suffixes are not in `suffixes`, so slim never names
them. A suffix list rather than a keep list means a file type nobody
thought of stays, which is the fail-closed choice.

Guards, in order:

1. The topic matches the root's pattern, and no never path or floor
   entry covers the topic or the candidate (`runs/save-states`,
   `runs/b3-fixtures`).
2. The topic is not live (`Pending.live_topic`: its worktree, uncopied
   notes, or a started item). The tracker is read, so this check is
   always on, not only under `guard_hours`.
3. No process has a file open in the topic. Without a process list, the
   topic is refused (strict).
4. A golden file (`refs.golden`) that names the topic or any path in it
   keeps the whole topic. A path counts in either spelling: from the
   workspace (`runs/T/...`) or from the topic down (`T/...`, matched as
   `T/` not preceded by a name character; a bare `T/` counts). One that cites a stamp in the candidate's path
   or a path to it or a parent keeps the candidate. Slim never overrides
   a golden reference, and a golden file is the strongest pin, so here
   it holds more than a note's sub-path citation does (guard 5).
5. A live citation of a path below the topic keeps that path and
   everything under it, such as `runs/T/b3/probe/saves` or the candidate
   itself. Such a citation names a sub-path on purpose, so the note needs
   that part. Citations of closed work do not count, as elsewhere. A
   `dump-*` dir taken whole is refused when any live citation names a
   path inside it: deleting the dir would delete the cited path.
5b. A topic pin or a stamp pin from started work (Ready, In Progress,
   Blocked, In Review) keeps the topic or the candidate. Started is read
   from the tracker states of the items the citation names (weigh lists
   started items first), not from the wording of the why. Slim overrides
   pins of work not yet started (Backlog, Todo) and of no item; started
   work may still read the bulk.
6. A run dir (with `run-info.txt`) and no `exit-code` is being written,
   and is refused.
7. Guard 1 (`resolve`) on each candidate. A link is never a candidate.
8. The candidate's newest mtime is older than the slim days
   (`--older-than` wins, and `--pressure` caps them at 1).

What slim overrides: a citation of the topic as a whole (`runs/T`) and a
bare stamp of a run inside it. Those are the pins that keep a topic for
its write-ups. The row's rule names the overridden pin, for example
`slim: a .img file of runs/T, older than 7 days (pins kept for the rest:
cat/TASKS.md:317 names runs/T (pending: the tracker item Backlog))`, or `(the
topic is not pinned)`. Item kind `slim`.

Who may slim: only the orchestrator (`[clean] orchestrator` equal to
`BENCHDB_AGENT`), with the tracker states read (`check_orchestrator`,
shared with `--release-failsafe`). Rationale: slim deletes files that
open work pins, and only the orchestrator knows which part of a topic the
work still needs. Without the tracker, the live check could not see the
started items.

The plan file stores `slim = {by, topics, candidates, small, bytes}`, and
the table prints a `SLIM:` line.

## D2. plan --pressure

Who: the orchestrator, with the tracker states (as D1). `clean` of a
slim or pressure plan re-plans, so it runs as the orchestrator too; the
plan's hint line prints `BENCHDB_AGENT=<orchestrator> benchdb clean <id>`.

Two passes over the same targets, refs and tracker states:

1. The normal plan.
2. A pressure plan:
   - every age is capped at 1 day (`Planner.days`, the build outputs'
     `OUTPUT_DAYS`, the hosts' entries). A failing run's store evidence
     keeps `max(guard age, min(its retention, 1 day))`, so `--guard-hours`
     cannot take it below a day. `--older-than` still wins when given;
   - the live-topic check runs even without `--guard-hours`: 1-day ages
     reach topics being written;
   - pins are released only by name. A Backlog citation in a main
     checkout's TASKS or RESUME is weighed as closed (reason
     `closed: BLX-n Backlog (released by --pressure)`) only for a name
     given to `--release-failsafe`; otherwise it holds as `pending: BLX-n
     Backlog; --pressure releases it only by name`. A fail-safe verdict
     that `Pending.releasable` accepts goes for a named name, as without
     pressure. Rationale (review): a sweep that lets every Backlog and
     fail-safe pin go deletes evidence no plan row names on purpose.

Still kept under pressure:

- golden references and citations of open work;
- unknown items and specs not on main. This narrows §3.4's "ignores the
  fail safe": such a citation may be work benchdb cannot see (an item in
  another project, a branch's spec under way). The orchestrator can still
  release a single name with `--release-failsafe`, and that keeps the
  same limits;
- live topics, guard 4 (a worktree's unmerged or untracked work), never
  paths, the floor, the store's own dirs and the D10 retention, which
  `--pressure` does not change.

The plan is the normal plan's items, plus each pressure-only item. A
pressure-only item is one the normal plan did not hold. Its rule reads
`pressure (normally refused: <why>); <rule>`. When a pressure item covers
normal items (a topic taken whole that the normal plan split), it replaces
them.

Budgets: only a local root with `budget_gb` takes pressure-only items,
oldest first while the root, after the normal plan's removals, is over
its budget. The rest are refused with `pressure: not needed: <root> would
be at <after> of its <budget> budget`. In a root with no budget, or on a
remote host, the normal plan stands: each pressure-only item is refused
with `pressure: no budget_gb on the <root> root; normally refused:
<why>`, and the plan warns which roots those are. Rationale: pressure is
for getting back under a budget, not for deleting all it can; with no
budget there is no target, so it fails closed (review).

`clean` re-plans with the saved args, so the budgets are sized again at
clean time. When the root shrank since the plan, the re-plan needs fewer
pressure items and clean deletes only those both plans hold.

The plan file stores
`pressure = {by, extra, extra_bytes, trimmed, trimmed_bytes, released}`
and, beside it, `budgets = {root: {used, budget, planned, after}}`. The
table prints a `PRESSURE:` line and a `BUDGET:` line for each budgeted
root.

## D3. Budgets

```toml
[roots.runs]
budget_gb = 40

[roots.wt]
budget_gb = 40
budget_exclude = ["build-matrix"]

[roots.scratch]
budget_gb = 10
```

`budget_gb` is decimal GB (as `[disk]` counts), above 0, on a local
root. `budget_exclude` is top-level entry names. Use counts allocated
bytes (`refs.allocated`, so sparse images count small).

Every plan sizes the budgeted roots it touches for the `BUDGET:` line,
pressure or not; a root with no budget is never walked.

A budget alone does not change what a plan selects. §3.4 had an
over-budget root add its oldest unpinned items to every plan. That would
change what a default plan deletes, which is the user's call, so budgets
bound only `--pressure` (D2). Without the flag, a budgeted root only
shows in the `BUDGET:` line and in `status`. Worktrees and scratch roots
stay explicit-path only, even under pressure: a sweep would weigh every
agent's tree.

## D4. benchdb status

`benchdb status [--json]`, read-only. It opens no db and writes no plan.
For each local deletable root it shows:

- used, with `budget_exclude` left out;
- the budget and whether the root is over it;
- the disk's free and total space, and the `[disk]` heavy floor;
- the five largest top-level entries.

For a root over its budget, it lists the next steps: `benchdb plan
<root>` (store and runs), `plan --slim <root>` (runs), and `plan
--pressure`. It weighs no pins: it is a size report, so it stays quick
and needs no tracker.

## D5. Saved tables stay listings

The new table lines (`SLIM: `, `PRESSURE: `, `BUDGET: `) join
`refs.LISTING_ROW`. A saved plan table still reads as a listing, not as
refs that would pin every name it lists.

## D6. Never paths

A `[never]` entry holds under `--slim` and `--pressure` as in every plan
(guards 1 and 7 of D1; the never check in both passes of D2). To keep a
topic out of every plan, add its workspace path to `[never] local`.
