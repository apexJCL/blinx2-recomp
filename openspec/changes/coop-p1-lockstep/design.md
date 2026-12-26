## Context

The spike (`blinx2-online-coop`, branch `spike/blinx2-online-coop`, D3-D6)
fixes the protocol. P0 (`coop-p0-determinism`) proved the det profile
cross-host and lists, in its "Handoff to P1", what P1 must add. This change
builds P1 and leaves the seams P2 (handshake server, codes, hole punching),
P3 (relay) and P4 (per-player view) plug into. User decisions in force:
input lockstep, cross-play (Mac arm64, Windows x64, Linux), visible/hidden
occlusion in co-op, a hosted server later.

## Decisions

### D1. Where it lives

- `src/net/` in the toolkit, library `xbox_net` (links `platform` only):
  - `net_proto.{c,h}`: packet layout, encode and decode. Pure; the ctest
    and the P2 server's tests read it.
  - `net_sock.{c,h}`: one UDP socket, BSD or Winsock, non-blocking, with a
    timed wait. Addresses are `struct net_addr` (IPv4 and IPv6).
  - `net_session.{c,h}`: the engine. A session object with its own
    receive thread, the input rings, the hash windows, the disconnect
    clock, the desync freeze. No toolkit globals, so the ctest runs two in
    one process.
  - `net_hash.{c,h}`: the spread RAM hash (D6) over any byte range.
- `src/enhance/enhance_net.{c,h}` is the glue for a run: it reads the keys,
  starts the session, installs the hooks below, writes the reports and
  owns the Netplay page. It is in the enhance layer because the page and
  the mod list are; every game builds the layer (ENHANCE=ON).
- Hooks the net layer installs, so `xbox_usb` and `xbox_kernel` never link
  it:
  - `usb_gamepad_set_lockstep()`: one call per pad per poll with the
    20-byte report the title is about to get (D4);
  - `g_xbox_path_ready_hook` at the end of `xbox_path_init` (D3);
  - the kernel's det pacer mode and the occlusion guess counter (D7, D8).
- BLiNX 2 has no netcode. Its mods declare lockstep safety (D9).

### D2. Starting a session: at boot, before any guest code

A session starts with the run, never mid-game (spike D3). Asked for by:

- `RECOMP_NET=host[:port]` or `RECOMP_NET=join:<ip>[:port]` (config
  tier), or
- `net.mode = "host"|"join"` with `net.peer` in the config (scripts), or
- the Netplay page (D11): Start keeps the role, the address and the delay
  (`net.role`, `net.peer`, `net.delay`; never `net.mode`) and relaunches
  the game straight into the session (the user, 2026-12-24). In-window
  restart (game-reset phases 2-5) is not built.

**Relaunch** (toolkit `recomp_relaunch`): the same executable, arguments
and working directory, with `RECOMP_NET=<role>:<addr>`,
`RECOMP_NET_DELAY` and the marker `RECOMP_NET_RELAUNCH=1` added to the
environment. macOS and Linux `execv` over the process (the PID stays, so
Steam and gamescope keep tracking it; a `.app` relaunches its inner binary
inside the bundle), after the exit hooks run and every descriptor above
stderr is marked close-on-exec. Windows (Proton too) starts the same
command line with `CreateProcess` and exits. Only a marked session
relaunches again at its end (Leave, BYE, lost link, desync after its
report, or a failed handshake): back into normal play, with `RECOMP_NET=off`
and the marker removed. A session started by env or config ends as before:
the run goes on alone.

At `xbox_enhance_init`, before the memory layout, a requested session:

1. sets the det profile in code (`recomp_env_set`): `deterministic`,
   `portable_fp=1`, `occ_bool=1` (the user's co-op rule), `det_pace=net`
   (D7), and clears the per-player debug keys that touch guest state
   (pad scripts stay: they press on the local pad only, D4). No DEBUG key
   is needed by a player;
2. refuses to start (one log line and a toast, the run goes on alone and
   stock) when a key that cannot be forced is set: `RECOMP_DEBUG=lod_split`,
   `run_ahead` forced on, `occ_bool=0`;
3. registers the hooks.

The network handshake itself runs at the end of `xbox_path_init` (D3),
which every game calls before the title's entry: the window is up on SDL
hosts, the save root and title id are known, and no guest code has run.

### D3. Handshake, settings and saves

Transport: UDP, the host listens on `net.port` (default 47960), the joiner
sends `HELLO` every 250 ms until `WELCOME` or `REFUSE`, 60 s at most
(`net.timeout`). Then:

0. **Return routability.** The host answers every HELLO with HELLO_ACK
   carrying a session id of that candidate's own, but pins no partner yet:
   it keeps the source as a candidate (8 slots, the oldest replaced, each
   dropped after 3 s without a reply) and pins the first candidate whose
   next packet echoes the id sent to that candidate's address; the pinned
   candidate's id becomes the session's. Ids come from the OS's CSPRNG
   (`BCryptGenRandom`, `getentropy`, `/dev/urandom`). A spoofed source
   never sees its id, so it can neither take the slot nor bounce the save
   pack at a third party (only the small HELLO_ACK answers it). One id
   for every candidate would not do: a third machine learns it from the
   ACK to its own HELLO, then sends a HELLO and the id "from" a victim's
   address, and the victim is pinned (the net_session ctest plays this
   attack). Once pinned, the receive thread drops any other source's
   packet before it takes the session lock.

1. **HELLO** (joiner) and **WELCOME** (host) each carry:
   - the protocol version;
   - the build identity: the toolkit's git sha and the game's (configure
     time, `XBOXRECOMP_GIT_SHA`, `XBOXRECOMP_GAME_GIT_SHA`), the XBE's
     content hash (taken at `xbox_MemoryLayoutInit`) and the title id. Exe
     bytes are not compared: a Mac and a Windows exe of one commit differ;
   - the session settings as `key=value` lines, sorted, and their hash:
     - toolkit keys that reach guest state: `render.scale`,
       `display.aspect`, `display.hud_aspect`, `display.hud_margin`,
       `input.pad_square_left`, `fps.mode`, `language`, the det profile
       as resolved (`deterministic`, `portable_fp`, `occ_bool`);
     - every mod in the table: id, version text, enabled or not, and each
       setting's resolved value (`mods."lod.enable"`, `follow_scale`,
       `distance`, `fdm.enable`, ...). Equal mod settings cover detail
       bundle D5 (LOD, draw distance and the dome follow `render.scale`,
       `display.aspect` and the lod keys) and the FDM constraint of the
       the tracker item comment (`fdm.enable`, `input.pad_square_left`);
     - the input delay `D` the host picked (D5);
     - `render.backend_class`: `gpu` (Metal, D3D11, GLES) or `cpu` (the
       CPU rasteriser, and a headless run, which D3D11 demotes to it). The
       two classes do not compute the same guest RAM (a headless joiner
       against a Metal host desynced at hash window 124), so the pair is
       refused with a message that says so.
   The joiner compares and refuses on the first difference, naming it
   ("render.scale: host 2, you 1"). Forcing the host's values on the
   joiner is left out: most of them are read at enhance init, before the
   handshake, so a forced value would apply to half the run.
2. **Saves.** The host reads its title's saves (`UDATA/<tid>/`,
   `TDATA/<tid>/` under `xbox_path_save_root`), packs them (path, size,
   bytes; 16 MB cap) and sends them in 1 KB chunks with acks (a window of
   32, resent after 200 ms). Both peers then switch to a scratch hard disk
   `<hdd root>/netplay/` (emptied at session start; `net.dir` overrides),
   write the pack there and re-run `xbox_path_init` on it, so both boot
   from the same saves on fresh cache partitions, and a session never
   writes into a player's own saves. Copying the session's progress back
   is left to the user's call (Open questions).
3. **START** carries the session id (the pinned candidate's) and the
   poll from which inputs count (0). Both leave the hook and boot.

Any failure (timeout, refusal, a socket error) logs one `[NET]` line,
shows a toast and lets the run go on alone with the det profile still set
(it was set before the handshake; the run is correct, only paced).

### D4. Input exchange

- **The frame is the port-0 poll** (`g`). The lockstep hook runs at the
  end of `usb_gamepad_game_press` (the game tap) and in
  `usb_gamepad_report` (the USB path), after the pad script, the live file
  and the synthetic press, so a scripted peer's presses are its local
  input. `usb_gamepad_game_pads()` and `usb_gamepad_present()` include the
  session's ports, so both are polled and reported connected.
- At port 0's call for poll `g` the hook:
  1. takes the local state (that port-0 report: the peer's own pad,
     keyboard, script) and queues it for poll `g + D`;
  2. sends one INPUT packet: the last 8 local states (each 18 report
     bytes and a connected bit), the newest remote poll seen (the ack),
     and the hash slot (D6);
  3. blocks until the remote state for `g` is in (D5);
  4. latches the pair for `g`: port `role` gets the local state for `g`,
     port `1 - role` the remote one. The host is port 0, the joiner
     port 1.
  Port 1's call in the same poll (and ports 2-3) read the latch; a poll
  the title makes of port 1 alone reads the last latch, which both peers
  see the same since both run the same guest.
- The first `D` polls have no input on either side: both use the
  released state.
- The overlay menu stays local: while it is open the local state is
  neutral, as now, and that is what crosses.
- The pad record (`pad_record`, `pad_clock=poll`) on either peer records
  both ports as the title got them: a session record replays offline with
  `<game> det replay`.

### D5. Input delay, blocking and the waiting note

- `D` is set by the host (`net.delay`, default 2, 1-8) and carried in
  WELCOME. P1 measures the RTT during the handshake (HELLO echoes) and
  logs the `D` the spike's formula gives, but does not pick `D` itself:
  on a LAN it is 1, and the default 2 leaves room for the 5% of frames
  over 33 ms (P0 D3). Auto `D` comes with P2's internet paths.
- The blocked poll waits on a condition variable fed by the receive
  thread. Guest time is virtual, so a blocked poll changes nothing. After
  250 ms the toast "Waiting for <partner>..." shows and repeats every 2 s.
  On Metal and the SDL presenter the toast draws while the guest waits
  (the window thread presents on an overlay wake). The D3D11 swap chain
  presents from the walker, so the backend gets an `on_idle` op: when the
  deterministic ring grants the ack thread no pass for 100 ms, D3D11
  copies the last frame into the back buffer (the last flip's presented
  back buffer, kept per flip only while the det ring and the overlay are
  both on: the flipped target may already hold the next frame's first
  draws), draws the overlay and presents, with the open visibility test paused (as the AO passes) and
  the state generation bumped so the next draw rebinds. Copies and the
  overlay only: nothing the guest reads changes.

### D6. Desync detection

- **The hash.** Guest RAM (the run's RAM size, 128 MB on BLiNX 2) in 64 KB
  pages. At poll `g`, the pages `p` with `p % 30 == g % 30` are hashed
  (the state hash's page function, so skips and results agree with
  `state_hash`); window `W = g / 30` combines its 30 polls' page hashes in
  page order. About 4 MB a poll (0.3 ms on the Mac), instead of a 128 MB
  spike every 30 polls. Hashed at the port-0 call, before the exchange,
  so both peers hash the state after the same inputs.
- **Exchange.** INPUT packets carry the newest finished window and its
  hash. Each peer keeps the last 16 windows' hashes and page vectors.
- **A mismatch, or an occlusion guess** (D8), freezes the session: the
  peer that sees it sends DESYNC (the window) and stops at its next poll;
  the other stops on receipt. Both exchange the window's page vector, then
  each writes `<net dir>/reports/desync-<session>-<role>.txt`: the first
  differing window and poll range, the pages that differ, both peers'
  build identity and settings, and `inputs.pad` (every poll's two pad
  states, the pad-script format on the poll clock) for an offline replay
  on each host. Nothing is sent anywhere. The toast says where the report
  is, and the session ends: the guest stays frozen until the window is
  closed (the state has parted, playing on would show two different
  games).
- **Resync** by state transfer is designed but not built in P1 (Open
  questions): the page vectors already say which pages differ; the host
  would send those pages as of an agreed freeze poll and both would
  resume. It needs host-side state (the walker's caches, thread contexts,
  kernel objects) to have stayed equal, which a RAM difference does not
  prove. Hooks: the DESYNC and PAGES messages (a PAGES that arrives
  before this peer froze, because the partner saw the window first, is
  kept and taken at the freeze), the freeze at a poll, and
  `net_session_freeze_poll()`.

### D7. Pacing with catch-up

`det_pace` holds each vblank step to the host's 60 Hz and, more than 6
periods behind, restarts its schedule from now. In a session
(`det_pace=net`) the slip limit is 60 periods (1 s): after a load or a
shader compile (about 5% of frames over 33 ms, up to 270 ms, P0 D3) the
late peer runs unpaced until it is back on schedule, instead of resetting
and leaving its partner blocked a frame at a time. The peer that was not
late blocks at its poll meanwhile and catches up the same way.

### D8. The occlusion settle timeout is a desync event

In the det profile the tracker waits up to 2 s for every result
(`NV2A_OCC_EXACT_US`, P0 D4 item 3), then guesses. Under `det_pace=net`
(a session) the bound is 15 s (`NV2A_OCC_NET_EXACT_US`,
`nv2a_occ_set_pace`): a first-run shader compile can stall the GPU past
2 s, and a guess ends the session, so the bound is a lost GPU's. A guess can differ
between peers, so the backend counts it (`nv2a_occ_guesses`) and the
session treats a new count as a desync (D6) with the reason
"occlusion result guessed".

### D9. Mods in a session

- `struct xbox_mod.flags` gains `XBOX_MOD_LOCKSTEP_SAFE` (mod API v18): the
  mod writes guest memory only from its settings and guest state, never
  from local input, host time or host state that differs between peers.
- At the handshake an enabled mod without the flag refuses the session,
  named ("turn off camera.free for netplay"). The mod list and every
  setting is part of the settings hash anyway (D3).
- BLiNX 2: safe: `lod`, `lod_far`, `fdm`, `hud`, `glow`, `collision`,
  `walls`, `speed`. Not safe (interactive or debug): `camera.free`,
  `crystals`, `entities`, `shop`, `stage_edit`, `debug_menu`, `player_warp`.
- Mod code that computes guest state with transcendentals goes through the
  portable helpers (P0 handoff); FDM squares in double precision inside
  the simulation and is built with contraction off (P0 D4 item 1).

### D10. Pause, disconnect, audio

- **Pause.** Netplay page "Pause": the local peer stops advancing at its
  next poll and sends PAUSE in its keepalives; the partner blocks with
  "<partner> paused". "Resume" on the pausing peer ends it. The game's own
  pause is a pad press and needs nothing.
- **Disconnect.** The receive thread keeps the time of the last packet.
  Keepalives go out every 100 ms while a peer waits.
  - 5 s without a packet: the toast "Connection lost, waiting..." repeats.
  - 20 s: the session ends for that peer. Its partner's port is
    unplugged (the title's own controller-removed handling), its own pad
    stays on its port, and the run goes on alone.
  - A BYE (the window closed, Leave, SIGTERM or SIGINT, Ctrl-C on a
    Windows console) ends it at once. The signal path sends a BYE built
    when the session started, from the handler, with no lock, then runs
    the old handler.
  - The status carries how it ended (`end_kind`: left, BYE, lost), which
    the copy back reads (D13).
- **Audio.** After 100 ms blocked, the host output fades to silence over
  one 20 ms ramp (`apu_output_fade`) instead of crackling on an empty
  ring, and fades back when the poll moves.

### D11. The Netplay page

A toolkit section "Netplay" in the overlay menu, in the existing style
(rows from the item table, help pane):

- Status (info): off / waiting for a player / connected to `<ip>`, role,
  `D`, ping on both sides (a PING every second while running), checks in
  step.
- Out of a session: Play as (choice: host, join), Host address (a text
  row, typed with the keyboard or the on-screen keyboard; P2's connection
  code goes in the same row), Input delay (range 1-8), then Host or Join,
  which relaunches into the session (D2). Refused with "saving, try
  again" while `xbox_saves_busy` (the relaunch ends the process, as the
  Saves page refuses its own jobs then).
- The relaunch resolves the executable and its arguments first; only then
  do the exit hooks run (the shutdown), right before `execv`, or on
  Windows right after `CreateProcessW` starts the new game. A failure
  found before that shuts nothing down: the game carries on with a note.
  On Windows the child is not started suspended (it would be orphaned,
  held for good, if the parent died before resuming it): the parent puts
  its pid and start time in `RECOMP_NET_RELAUNCH_PARENT`, and the child,
  first thing in `xbox_enhance_init` (before the config and the mods),
  opens that process (start time
  checked, so a reused pid is not waited on) and waits for it to end, 15 s
  at most, before it binds the port or touches the saves. The child's
  `RECOMP_STDIO_LOG` alternates between `<log>` and `<log>.relaunch.log`,
  since a game truncates its log at start. Session ids are never weak: a
  failed OS random source leaves a HELLO unanswered (logged once) and a
  joiner's open refused.
  Before `execv`, every descriptor above 2 is marked close-on-exec:
  `close_range(CLOSE_RANGE_CLOEXEC)` on Linux 5.11+, a `/dev/fd` walk on
  macOS, the capped loop to `RLIMIT_NOFILE` otherwise.
- In a session: Pause / Resume and Leave (which relaunches into normal
  play for a page-started session).

### D12. P0 handoff items

- **Division by zero.** The lifter emits `div`/`idiv` through
  `recomp_udiv32` and siblings (`templates/runtime/recomp_types.h`): a
  zero divisor gives quotient 0 and remainder the dividend, and `idiv` of
  the most negative value by -1 gives the wrapped quotient and remainder
  0. That is what arm64 computes already; x86-64 hosts used to die on
  SIGFPE. A guest that relies on its own #DE handler would not see it on
  any host, as before. Gen regenerates; the diff is only the division
  sites. One counter, logged at exit when non-zero.
  - This departs from the hardware, where a zero divisor raises #DE
    (vector 0) and the title's SEH handler, or the kernel's bugcheck,
    runs. It is global, not netplay-only: one rule on every host keeps
    the det profile a no-op for division, and no title we run is known
    to rely on #DE (the exit counter names any run that divided by
    zero). Follow-up row in TASKS: a title whose SEH
    handler catches #DE gets a game-level switch back to a raised
    exception (the lifter keeps both paths).
- **GPU writes into guest RAM.** Audit list in `notes/` and the summary
  below; anything backend-dependent goes behind the det profile.
- **Host libm.** Grep of toolkit and game code for direct libm calls that
  feed guest state; each goes through the portable helpers.
- **The det profile in a player build.** Set in code at session start
  (D2); the DEBUG rows stay for replays.

### D13. Saves at the end: always copy back (the user, 2026-12-24)

- At a clean end, Leave on either side or a BYE from the partner
  (`end_kind` LEFT or BYE), the host's own saves take the session's: first
  a zip of the old saves goes to `<hdd>/netplay-backups/saves-<date>-<time>.zip`
  (the newest 3 kept), then the scratch disk's saves are exported and
  imported into the host's save roots (`saves_import`, staged renames with
  undo), once `xbox_saves_busy` is clear. This runs on a thread of its
  own, never the receive thread.
- **The guest is held for the copy.** The end thread sets a hold flag; the
  guest stops at its next pad poll (port 0's call, before any exchange)
  and waits there until the copy is done, or until the relaunch when one
  follows. The end thread waits up to 2 s for it (a load with no pad
  read): past that the copy leans on the busy checks alone. The held
  guest calls the backend's idle hook every 100 ms, as the det ring's
  wait does: D3D11 pumps its window messages there (whatever the overlay)
  and redraws the kept frame with the end note, so a hold of 6-20 s never
  turns the window "Not Responding". The det token stays with the held
  thread; the det watchdog only prints a line after 10 s, it never acts. The copy waits
  up to 5 s for `xbox_saves_busy` to clear and gives up ("the game was
  still saving") if it does not, reads `xbox_saves_gen` before the scratch
  export, refuses a read the guest saved under, and passes the same busy
  check to `saves_import`, which aborts and undoes on it.
- **Closing the window is a clean end.** The netplay hook is a begin
  hook (`recomp_exit_begin_add`): the SDL window runs it as soon as it
  sees its close, before it stops presenting (a stalled present changes
  guest RAM, which the partner would take for a desync), and the Win32
  windows run it first in `recomp_exit_hook_run`. It leaves the session
  (BYE), which starts the end thread, then waits up to 10 s for it to
  finish the copy before the process goes. The begin stage runs once; a
  second caller (the end thread's relaunch shutdown racing the window's
  close) waits for the first to finish, 15 s at most, and
  `recomp_exit_hook_run`'s own hooks run once too, so the two exits never
  overlap. A copy that hangs past that is
  left to the next session (below).
- **Nothing is dropped.** Once the host's session saves are on the
  scratch disk, `<scratch>/.xbr-netplay-pending` names their two roots;
  a finished copy (or a session with no saves) removes it. The next
  session's `scratch_prepare` finds it left over (a lost link, a desync, a
  crash, a refused copy, a window closed mid-copy), zips those saves into
  `<hdd>/netplay-backups/session-<date>-<time>.zip` (its own newest 3)
  before it empties the disk, and says so. The end notes say where the
  saves go ("the next session keeps them in netplay-backups").
- A desync or a lost link never copies: the scratch saves stay under the
  session's folder for the report, and the end note and the log say so.
- The joiner's own saves are never touched.

### D14. Resync is P2

A desync ends the session with its report (D6). Hooks left for P2's
resync: the page vector and the per-page hashes are already exchanged
(DESYNC, PAGES), the session keeps both rings, and the freeze is one
place (`freeze_forever` in `enhance_net.c`) a transfer could replace.

### D15. The tracker item hooks: each player's own view

The long-term aim is that each player keeps their own render scale,
aspect and tweaks, with a full-screen view of their own character. P1
builds none of it, but its interfaces leave room:

- **Declared exclusions.** The state hash takes render-only ranges a mod
  declares through mod API v18 `state_exclude(lo, hi)` (BLiNX 2's LOD
  table at 0x450B08, scaled by `render.scale`, is the first candidate, though alone not
  enough: the levels it and the split-screen cap lift give reach entity
  state, node matrices, effects and the hand point that aims shots and the
  vacuum, so a session must force them canonical (decoupling the drawn
  level is not enough: the same skeleton build makes the shot origin;
  detail-bundle D5 and D6),
  carried in the handshake info (`exclude.N`) so both peers skip the same
  ranges, then passed to `xbox_GuestStateHashExclude`. No hard-coded pages.
- **One occlusion result path.** Every visibility result the guest gets
  passes `nv2a_report_hook(va, count)` in `nv2a_report_write`. NULL today;
  later the host's results sent with the inputs, or a CPU visibility test,
  replace the local GPU's count.
- **Sim and render keys.** The handshake splits its keys into `sim.*`
  (must match: `input.pad_square_left`, `fps.mode`, `system.language`)
  and `render.*` (`render.scale`, `display.aspect`, `display.hud_aspect`,
  `display.hud_margin`), which must match today and may be relaxed once
  their guest effects are excluded or made canonical.

## Risks

- A hidden door that P0's records did not exercise (simultaneous 2P play,
  real audio output, non-default settings) shows as a desync in the 30
  minute gate. The report's `inputs.pad` makes it a P0-style replay hunt.
- Windows message pump: on Windows the guest thread may own the window's
  messages; a long block could show "not responding". The 20 s end bounds
  it.
- A peer that is much slower (the Deck) paces both.

## Decided questions (the user, 2026-12-24)

1. Start flow: the page relaunches (D2, D11).
2. Saves: always copy back on a clean end (D13).
3. Resync: P2 (D14).
