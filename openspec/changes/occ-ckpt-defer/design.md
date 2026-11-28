# Design: checkpoint defer

## The settle points

The executor owes a settle for each GET_REPORT the backend took and has
not polled for (`s_report_owed`). It settles at these points:
- the walk end;
- a run-ahead checkpoint;
- before a BACK_END_WRITE_SEMAPHORE_RELEASE;
- the notify raise (gr_raise_due checkpoints first);
- the flip.

Each settle waits at most `occ_settle_us` per frame. A report that is
still out after that budget is written stale, beside or visible, and is
amended later.

## What the checkpoint does with the key on

`run_ahead_checkpoint(va)` calls `nv2a_pb_exec_checkpoint_try(notify_due)`.

- **It returns 1 (settled)** in these cases:
  - the key is off;
  - nothing is owed;
  - a notify is due;
  - the backend has no hook;
  - the backend reports nothing pending.

  The checkpoint then goes on as before: GET to `va`, the fence tick, the
  notify, the ack.
- **It returns 0 when a report is still on the GPU.** The checkpoint then:
  1. stores GET at `nv2a_pb_exec_report_owed_va()` when
     `nv2a_ckpt_held_get` allows it, that is, when the address lies at or
     before `va` and past the GET last stored; otherwise GET stays;
  2. counts the held words;
  3. ticks the PGRAPH fence;
  4. polls the notify watch.

  If a notify became due in the meantime, the branch settles with
  `nv2a_pb_exec_checkpoint` and falls through to the normal path in the
  stock order: GET store, fence tick, then the raise and the ack.
  Otherwise it returns without acking.

`nv2a_pb_exec_report_owed_va` is the scan's top-level word at the moment
the first owed report was taken. That word is a method header or, inside a
call, the call itself. Everything before it has executed. The scan resets
that word to the walk's start at each walk, because a GET_REPORT carried
over from the last walk's method can run first; without the reset it would
latch the last walk's header, behind the GET that walk's end stored. As a
second guard, `nv2a_ckpt_held_get` never stores a GET at or behind the one
last stored, and holds GET when the owed address lies past `va` (a ring
wrap), so GET only moves forward.

## Why GET still moves

The first prototype held GET for the whole deferred stretch. A title whose
MakeSpace waits on GET then waits on the walk again: the KickOff lockstep
that removed, which cost BLiNX 1 2-4 fps on the Deck. Stopping GET
just short of the report keeps the title's room. It also keeps the old
guarantee that the title reads no report the walker has passed unwritten.

## Backends

- **D3D11:** `on_report_pending` signals the occlusion fence and flushes
  once per new batch of ends. It then polls without flush and returns the
  number still pending.
- **Metal:** the report's command buffer is already committed. It polls
  and returns the number pending.
- **CPU:** no hook. The CPU writes reports at once and never owes one.

## Measured (BLiNX 2 stage1)

| Host | Change with defer on |
|---|---|
| D3D11, Proton (toolkit a4aeeb94, GET to the oldest owed report) | settle 4.96 to 3.78 ms, walk 15.83 to 15.33 ms; early acks unchanged; goldens pass |
| Metal | neutral; results already land within the budget |

The remaining D3D11 settle sits in the semaphore-release settles. The
follow-up D2 would defer the release's memory write itself, and is not
part of this change.
