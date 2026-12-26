## Context

The lockstep (`coop-p1-lockstep`) compares an info text at the handshake
and a hash of all guest RAM every 30 polls. A setting can differ between
peers only if nothing it changes reaches guest RAM, or the change is
declared render-only to the hash. `coop-pacing` owns pacing,
the delay and audio. This change owns the handshake keys, the hash
exclusions and the visibility results.

## Decisions

### D1. The session's scale is the larger of the two, in games that opt in

The detail bundle stays on (players like it) and follows one scale on
both peers. The larger one keeps detail at least at what each player
asked for. Per-player detail is not offered: the stored level aims shots.

- **Opt-in per game.** `RECOMP_NET_OWN_SCALE=1`, a game default (BLiNX 2,
  `src/env/recomp_env_game.h`), says every reader of the scale that reaches
  guest state reads `enhance_net_sim_scale()`. Other games compare
  `render.scale` (its asked value) until their readers are audited:
  BLiNX 1's soften wrapper is the known one (TASKS).
- **Info lines.** Each info text carries `~render.scale=<asked>` and
  `~render.scale_drawn=<after the device fit>`. A `~` line is shown but
  not compared. A pair where only one side opts in refuses, because one
  side then has `render.scale` and the other has not.
- **The scale.** Both peers compute `net_info_sim_scale(mine, theirs)`, a
  pure function: the larger asked scale, at most 8. A text without the
  line counts as 1 there. The cap keeps one player from making both keep
  top detail everywhere.

### D2. Mixed scales fix visibility (phase A)

- **When.** `net_info_scales_mixed` (pure, symmetric) says the two GPUs may
  answer differently: the asked scales differ, the drawn ones differ, or
  either side draws below what it asked (a fitted device may fit again).
  A missing line counts as mixed, the safe answer.
- **How.** Every result is visible on both. It is written at GET_REPORT
  (`nv2a_report_force`, the path of `zpass_fixed`), with no GPU query: both
  peers write it at the same point of the stream, the higher-scale peer
  no longer waits for its own GPU, and no guessed result can occur. The
  report hook holds the same value on any other path. `occ_amend` is
  skipped under a hook, so a late raw count cannot land on one peer.
- **Otherwise.** Equal scales keep the GPU's answer, as before.
- **Debug keys.** `RECOMP_DEBUG=occ_fixed=visible|hidden|off` forces a
  rule for tests and is compared at the handshake (`det.occ_fixed`).
  `occ_log=<path>` logs each result.
- **Cost.** Flares show through walls. The connect toast and the wiki say
  so.

### D2b. Settings stay as the session started

The handshake decides from the settings, so they cannot change while the
session runs:

- the menu shows `render.scale`, the compared keys and every mod row
  (switch and settings, e.g. the detail mod's switch and `lod.distance`)
  as locked: "Can't change during an online session";
- `nv2a_host_scale_lock` refuses a scale request from any other path
  (config reload, opts_at) with a line.

The device refit cannot be refused. If it lowers the drawn scale during
the session (the frame grew past the GPU's texture limit), the session
ends as a desync, and the message says to pick a scale the GPU takes and
connect again. Ending is the choice because:

- **No agreed frame.** Starting the fixed rule "at an agreed frame" would
  need both peers to know the frame, but each sees its own refit at its
  own time, and the partner learns of it only later.
- **Write-backs.** After the first flip, Metal and GLES write the targets
  dropped at the old scale back into guest memory on that peer only.

The one exception is a refit before the first flip while the fixed rule
is on: no target exists, and no result depends on the scale, so it is
only logged.

### D3. The host's results at a fixed lag (phase A2)

A result can only be shared after the host's GPU has made it, so both
peers use the host's results from K polls earlier. Changes from the
first draft, after the phase A review:

- **Key by poll, not flip.** The lockstep's own clock is the poll. Each
  push buffer kick is tagged with the guest's poll count when the guest
  wrote it, which is the same on both peers. A GET_REPORT takes its
  segment's tag, giving the key (poll, address). Flip counts are not
  used. A menu or loading screen that flips more than once per poll would
  break a flip-based K, and host-only flips (the own view, presents
  repeated by pacing) must never count.
- **The fixed rule's write point.** A2 writes at GET_REPORT, as D2 does.
  It is the host's GPU result that is delayed, not the write.
- **Record.** When every report tagged with poll P has its GPU result on
  the host, the host files one record for P: each address's last
  visibility bit that poll, at most 96 addresses, as bits only, about 45
  bytes for BLiNX 2. The record is the source of truth, guessed, late or
  overflowed results included. S1 (no amend under a hook) is a
  precondition, already done in A.
- **Fold.** Each peer keeps a map from address to bit. Before it answers a
  report tagged with poll P, it folds every record up to P-K into the map,
  in poll order. It answers with the map's bit, or visible when the
  address has none. The host folds its own records the same way.
- **Lag.** K = `net_session_delay_floor()` + the walker's lag budget (polls
  of push buffer in flight, measured, with margin). It is fixed at the
  handshake and never follows the live `net_session_delay()`. A wait
  longer than one frame logs a line, so K can be checked.
- **Transport.** The records go out in INPUT (protocol v3) as a reliable
  stream:
  - each packet carries the records the joiner has not acked, under a
    byte cap;
  - the host keeps at most a fixed number of unacked records (a ring) and
    treats an overflow as a desync event;
  - the joiner acks the count it holds;
  - a new record is sent at once, not at the next poll.
- **Waits.** The joiner's walker waits for a record it needs, at most 5 s.
  Then it is a desync event. A wait cannot deadlock, because the host
  needs only polls the joiner has already sent. The walker's lag is in K.
- **Alone.** Once the partner leaves, each peer uses its own GPU again.

The rule applies when `net_info_scales_mixed` says so. `occ_fixed=host`
forces it with equal scales, for tests. Goldens and stock play never
enable it.

### D4. Aspect and HUD (phase B)

A game opts in with `RECOMP_NET_OWN_ASPECT` (BLiNX 2 sets it as a game
default). Then `display.aspect`, `display.hud_aspect` and
`display.hud_margin` are sent as `~` lines, each player's own, and
`render.own_aspect=1` is compared, so a pair where only one side opts in
refuses.

**The guest follows the session's aspect, not the draw path.** The spike's
route widened only on the draw path and kept the guest's planes stock. The
det A/B (`own_aspect_ab=16:9`, picture 4:3 against 16:9, `occ_fixed=visible`,
stage 1-1, 4 437 polls) showed that this is not render-only: with the
draw path widened, 49 pages differ from poll 1011 on. The draw path stamps
the frame it drew a node in (`0x39A0000` and on), stores the chosen
levels and node matrices, and fills sprite queue 1 and the push buffer
by how much it drew. So every reader of the aspect that reaches guest
state reads `enhance_net_sim_aspect()` instead: the wider of the two
players' aspects (ties to the smaller numbers, 4:3 when neither says,
at most 21:9), the same on both. The cap keeps a 32:9 player from making
the partner prepare a scene that wide; the player past it gets some
pop-in at the edges, never a desync. In BLiNX 2 that is `lod_guest_aspect`, read by the
main view's Hor+ planes (sub_0003B180's wrapper, which also sizes the far
sea fan), the split detail restore and the split views' side planes. The
narrower player's game prepares a little more than its picture shows,
which costs some draws and nothing else. Outside a session
`enhance_net_sim_aspect()` is `display.aspect`, so single player is as
before.

**The HUD layer's output is declared.** The layer moves each player's
sprites to their own edges, and sub_00042190 copies the moved vertices
into sprite queue 0 or queue 1, records of 0x34 bytes. The add tests the
write pointer once per call (index <= 0x1F20, <= 0x2E60) and then writes
n + 2 records, so the declared ranges are the whole arrays: queue 0 is
0x8FB298 to 0x960B98 (0x1F40 records) and queue 1 0x9633B0 to 0x9FB930
(0x2EE0). Only the drains read them, to draw. The hud mod declares both
with `enhance_net_exclude_aspect()`. They are left out of the hash only
when the two HUD layers can differ: the aspects differ as ratios, or
`~display.hud_aspect` or `~display.hud_margin` differ as text. With equal
settings the hash still covers them. With the guest planes
on the session's aspect, the A/B differs in queue 0 alone (page
`0x8F0000`, from poll 3: the title movie's quad).

**Visibility.** Two aspects are two pictures, so the GPUs may count a
flare differently: aspects that differ as ratios set the fixed visible
results, as different scales do (D2). The two causes are kept apart in
`net_boot` (`aspect_mixed`, `scale_mixed`): the rule is
`aspect_mixed || scale_mixed`. When occ_grid lands (a visibility count
that does not depend on the scale, `feat/occ-grid`) it becomes
`aspect_mixed || (scale_mixed && !occ_grid)`, a one-line change: occ_grid
does not make two aspects agree, since the wider picture counts a flare
in its side pads that the narrower one clips. If A2 (the host's results)
comes back, `aspect_mixed` routes there instead.

Equal aspects with different HUD keys keep the GPU's answer. That holds
because BLiNX 2's 2D drains run after the frame's visibility reads and
write no depth the tests read; a game where the HUD draws before its
GET_REPORTs would have to count HUD keys as mixed.

Not in this phase: the hud mod's switch and the glow mod are still
compared (mod rows). Making a mod's rows a player's own needs a mod
flag, and glow's guest effect has not been measured (TASKS).

## Risks

- Metal and GLES write render targets back into guest memory at the
  drawn scale (`rt_sync`), and padded (wide) targets through
  `write_back_scaled` while 4:3 ones go raw; the reflection squares are
  padded too. A Metal-Metal or Metal-GLES pair at different scales, or at
  the same scale with different aspects, may part in a scene that evicts
  or decodes over a target. Render-only exclusions for target memory are a
  follow-up (TASKS).
- Another game may issue reports at addresses it reuses for different
  objects in one frame. The fold then mixes objects. That costs a wrong
  flare, never a desync. The record keeps each address's last bit.
- A host far behind (paused, a long hitch) makes the joiner wait in its
  GPU thread. The 5 s bound ends the session with a report rather than a
  hang.
