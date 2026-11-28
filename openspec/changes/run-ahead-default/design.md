## Context

The run-ahead walker (`openspec/changes/archive/2026-11-03-nv2a-run-ahead`)
is unchanged: GET at ~4 KB checkpoints, early flush acks up to N segments
past the walk, none while a flip is held, and D3D's software method 5
raised as the PGRAPH notify. This change only flips its default.

## Decisions

**D1. Depth 64, not 1.** On BLiNX 1 1-3 (Deck, stock, heavy section):

| mode | fps | kickwait (ms per flip) | walk (ms per flip) |
|---|---|---|---|
| lockstep | 26.3-27.8 | 24-25 | 28-30 |
| run_ahead=1 | 29.0-30.1 | 19-21 | 30-31.5 |
| run_ahead=64 | 30.0 | 2.8-3.2 | 28.3-29.4 |

The lockstep row is the tracker item's runs on main (100-flip windows from flip 1666
to the end). This change's own A/B on the branch exe, with run_ahead=0
against the default, put the lockstep at 27.6 and 29.5 fps (runs bs0off
and bs1off, the 150-flip window 1666-1815) against 30.0 at 64, kick wait
19-24 ms against 3. Lockstep fps varies run to run in this section; the
kick wait is the steady measure.

At depth 1 the title fills one segment while the walker draws another,
which hides little at about 30 kicks a frame. At 64 D3D's own bounds hold
the title, as on the console. The notify cost is about 0.5 ms a flip there
(stall 274 ms over 600 flips).

**D2. Off in the deterministic mode unless asked for.** The mode is decided
at the first guest join, after the ack thread starts, so the default reads
the `deterministic` key itself. Asked for explicitly (`run_ahead=N`), it
runs as before.

**D3. A game-level off uses the existing hook.**
`RECOMP_ENV_GAME_DEFAULTS(D)` gives a toolkit key a default when neither
its spelling nor its alias is set, so `D(RUN_AHEAD, "0")` is the whole
opt-out. The user's `RECOMP_DEBUG=run_ahead=N` still wins.

## Risks

- Timing changes for every game. A title whose D3D numbers its software
  methods differently from XDK 5849 would sleep in BlockOnTime on an event
  nothing sets. The goldens over the active pool (several XDK builds) are
  the check. A game that hangs or diffs gets the game-level off.
- The tracker item: the vblank gap. The 13.3-20.0 ms figure is one 600-flip window
  of a run at 64 (sr64, third window; its other two were 15.6-17.7). The
  branch A/B shows the same single wide window with run-ahead off (bs0off:
  14.1-19.2 in its third window) as on (bs0: 14.1-19.3 in its first); every
  other window of the four runs is 15.6-17.8. So the occasional wide window
  is not run-ahead's. The notify stalls the walk about 0.5 ms a flip on
  BLiNX 1 (2 ms in the tracker item's runs); SSX 3's 15 ms is the tracker item.
- The enhanced config (render scale 2, pack, mods) stays below 30 fps
  (22 fps to 25-26 fps): the walker alone takes 38 ms there. That is
  the tracker item's candidates 1 and 2, not this change.
