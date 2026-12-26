## Context

`coop-p1-lockstep` D4-D7 set up the lockstep:

- the port-0 poll is the frame;
- each peer files its input for poll `g + D`, then blocks at `g` until the
  partner's input for `g` is in;
- `det_pace=net` paces vblank steps to the host's 60 Hz, with a 60-period
  catch-up.

The 2026-12-24 Mac↔Deck session (see the proposal) showed that the pacing,
the shader cache and audio turn normal jitter into stutter. This change
fixes the host-side timing. The protocol's guarantees stay as they are:
the same pair for every poll, and the hash windows.

The handshake keys and the state-hash exclusions belong to `coop-indep`,
and this change does not touch them.

`notes/coop-pacing/netplay-research.md` surveys how GGPO, GGRS, Slippi,
Dolphin, RetroArch and the RTS games handle the same problem. Its
diagnosis is the one the logs give: after a stall nothing restores the
slack, and the drift between hosts eats it. The decisions below cite it
where they take from it. The table at the end lists what this change
takes now and what becomes a follow-up.

## Decisions

### D1. Measure first: `net_pace` and the harness

**Per-poll samples.** `src/net/net_pace.{c,h}` is pure and has its own
ctest (`tests/net_pace`). It keeps a ring of samples, one per poll:

- `interval_us`: the host time between this peer's port-0 polls. The
  title polls once per frame, so this is the presented cadence.
- `wait_us`: how long the poll blocked.
- `slack_us`: how far ahead of the poll the partner's input for it
  arrived. It is negative when the poll waited (minus the wait). The
  receive thread stamps each remote poll's arrival time.

Over the ring it gives percentiles (p50, p95, p99, max), stall counts
over 50, 100 and 250 ms, and the slack's median and spread.

**Summary line.** Each peer logs one `[NETPACE]` line every 1800 polls and
one at the end:

    [NETPACE] polls 5400: interval p50 33.3 p95 35.1 p99 41.0 max 312 ms;
      waits 812 (2.1 s), >50 ms 6, >100 ms 4, >250 ms 1; slack 18.2 ms
      (spread 6.1), partner 17.9; delay 2 (2-3); rate +0.4%;
      audio underruns 0, starved 0 ms, tails 0, refused 0

**Per-poll trace.** `RECOMP_TRACE=net_pace` (trace tier) adds one line per
poll: the poll, host ms, interval, wait, slack, partner slack, rate, delay
and the audio queue.

**Harness.** It lives in `runs/coop-pacing/` and is not shipped. It reuses
the coop-demo2 pad scripts: the intro, the menus into a 2P game, then
seeded random play on both pads up to poll 8500. There are three launch
scripts:

- Mac host: Metal, `SDL_AUDIODRIVER=dummy`, a scratch hdd,
  `RECOMP_CONFIG=none`, scale 2 and 16:9 set by env.
- Deck joiner: Proton D3D11, under `~/.recomp-run.lock`, in Desktop Mode,
  with dpms on and an idle inhibit.
- PC host: a scheduled task, D3D11.

`cat/scripts/coop_pace_report.py` turns the two stdio logs into one table:
each peer's `[NETPACE]` and `[NET]` lines and the desync status. It has
pytest cases.

**Audio capture.** The Deck's real audio output can be checked without
listening. During the run, `pw-record` records the default sink's monitor.
The report then counts discontinuities in the capture: sample-to-sample
steps far above the local signal's, and runs of digital zero inside
sound.

### D2. Why the waiting peer stutters, and catch-up that gives slack back

`pace_step` holds each vblank step until `due`, then adds one period to
`due`. Under `det_pace=net`, a peer up to 60 periods behind runs unpaced
until `due` catches up with now.

That catch-up has two faults:

- **It burns the waiting peer's slack.** Time spent blocked at a pad poll
  counts as "behind". So the waiting peer runs straight to the next poll
  and blocks again, and its frames follow packet arrival. It never gets
  its headroom back (research §0.2). On the Mac this was about 7% of the
  session, spent in waits under 250 ms.
- **The hitching peer fast-forwards.** After a hitch, the peer that
  hitched replays up to a second of frames at full speed.

The new rule in a session:

- **No wall-clock schedule after a wait.** A wait at a pad poll drops the
  schedule's debt: a due time already past moves up to now, so the waited
  time is lost once and the peer that waited does not race afterwards. A
  step still due later keeps its time; restarting at now dropped the rest
  of the period too, and a peer that waited at most polls lost a period at
  each, so D3's slowdown never held (the fifth PC-Deck run).
- **A host's own slowness is still caught up**, for up to 60 periods (a
  second), as a lone game would: a heavy scene on a slower machine (the
  Steam Deck at render scale 2 in split screen) keeps the console's speed
  and its sound fed. Later than that (a load) the schedule restarts. A
  4-period limit, tried first, cost the Deck 6% of the game's speed on
  the first PC-Deck runs and starved its sound for 4 s; the
  fast-forward after a hitch it was meant to stop is what that machine
  needs to keep up.
- **Catch-up comes from the partner's slack, not the clock.** D3's rate
  control lets the peer that is behind run faster (at most 5%) and the
  ahead one slower, until the two peers' slacks are even again. The
  research's catch-up takes 2-4 frames per present; ours is bounded
  because audio has to follow the rate (D7). After a hitch, the slack
  comes back within about three seconds (the ctest's simulation).

`det_pace` without `net` (replays) keeps its 6 periods.

### D3. Time sync by slack (GGPO's frame advantage, measured directly)

Each peer measures its slack for every poll (D1). At balance both peers
have the same slack: half of what the input delays leave after the round
trip, so each can absorb as much jitter as the other.

**This peer's slack.** `S_me` is a trimmed mean of the last 12 polls'
slack. The top and bottom quarters are dropped, so a single hitch or a
late burst does not steer (Slippi trims). The window is short on purpose.
GGPO averages 40 frames but acts only every 4 s, while this loop acts
every poll, so a long window's lag would make it overshoot. The ctest's
two-peer simulation oscillated at 40. Every INPUT carries the sender's
`S`.

**The error.** `E = (S_partner' - S_me') / 2`, where each slack first
loses its sender's delay times `P` (`S_me' = S_me - D_partner * P`,
`S_partner' = S_partner - D_me * P`). An input sent `D` polls ahead
arrives `D` polls early, so without this a peer whose partner raised its
own delay (D4) would read itself as behind.

- If this peer is ahead, the partner's inputs reach it just in time (small
  `S_me`) while the partner has plenty (large `S_partner`). Then `E > 0`,
  and this peer slows down.
- The partner sees `-E` and speeds up.
- With equal delays, `E` equals the time offset between the two peers'
  polls, and the one-way latency cancels. This is GGPO's
  `(remote_adv - local_adv) / 2`, but measured where it matters, at the
  input's arrival. No estimate of the remote frame from the RTT is
  needed.

**The rate.** A PI controller: `ppm = clamp(E_us + I, -5%, +25%)`, with
a 1 ms dead band on both parts.

- Proportional, 1 ppm per us: with both peers steering an offset shrinks
  with a time constant of about a second, clear of the lag of the 12-poll
  window and the round trip. A full poll of offset (33 ms) gives 1.7% on
  each side; the cap is reached at 50 ms.
- Integral `I += E_us / 150` per poll while this peer is ahead (`E > 0`),
  `E_us / 30` while it is behind, held within `[0, 25%]`: it learns a
  lasting speed gap (a partner that cannot hold the speed in a heavy
  scene) so the faster peer matches it instead of waiting at every other
  poll. Only the peer that is ahead builds it; a peer that is behind lets
  its own go to 0, five times faster than it built it, so the pair cannot
  drift slower together and a recovered partner is not kept waiting.
  Its zero sits at a fifth of the proportional crossover, so the loop
  does not ring.
- Speeding up stays within 5%, and so does the sound's rate (D7). In det
  mode the APU makes its samples per vblank step, so a peer slowed by 15%
  makes 15% less sound, and the sound runs short past 5%. It runs short
  just as much if the faster peer waits instead (a wait stops the APU
  too), so the slow side's cap is set for the frames: matched evenly up
  to 25%, waited for past it. A 5% cap was tried (third and fourth
  PC-Deck runs) and left the PC waiting at a fifth of its polls.
- GGRS stretches by 10% per frame ahead, capped at 30%; the dead band
  keeps the rate at zero in steady play.
- History. The first version (0.75 ppm/us, an integral of `E/30` that
  any peer could build, a +50% slow cap) passed the simulation but on the
  first PC-Deck run both integrals wound up together to +15% and +18%: the
  pair ran 15% slow, the sound starved for 5.6 s of a 340 s session, and
  the slack's swings, counted as jitter, raised the delay to its cap. The
  simulation now checks that a balanced pair holds no lasting rate, that
  a 15% slow partner is matched, and that a 40% slow one is matched to
  the cap and waited for past it.
- The simulation checks it: two peers start 40 ms apart, with ±4 ms
  jitter. They balance, and then the ahead peer never waits. After a
  250 ms hitch, it waits the hitch out once and has no waits again within
  three seconds.

The kernel takes the rate through `xbox_GuestDetPaceRate(ppm)` (positive
means a longer period) and applies it to every vblank step. A peer that
cannot run faster (GPU-bound) simply does not, and the partner's slowdown
closes the gap alone, up to 25%. That is the research's "speed of the
slowest machine" (§3, item 9), reached without a protocol message; the
sound past 5% wants time-stretching, a follow-up.

**Clearing.** The partner's `S` is cleared when the partner pauses, and
when the link goes quiet for 1 s. Both `S` windows restart after a wait
over 250 ms, so a load screen does not steer the next seconds.

**Guest state.** The rate only changes how long the host sleeps before a
vblank step, and every guest thread is parked at a step. Both peers
compute the same frames.

### D4. Adaptive input delay, per peer

**Each peer owns its delay.** An input is filed under the poll it is for
(`local[(g + D) % RING]`), and the partner reads it under that poll. The
local poll the input was taken at is the owner's business, like a pad
press made a frame earlier or later. So each peer may choose the delay of
its own inputs, and change it at any poll, and both peers still latch the
same pair, which the hash checks. Unlike Dolphin's host-set buffer, which
the research's "switch at an agreed frame" describes, this needs nothing
negotiated and no agreed poll.

**What the target uses.**

- `P`: this peer's poll interval, an EMA over 32 polls, clamped to
  15-70 ms.
- `rtt`: the session's round trip. Both peers ping every second. This
  change keeps a window of the last 16 round trips and uses its p95, not
  the last ping (research §4).
- `j`: the larger of this peer's and the partner's slack spread, that is
  p50 - p5, over the last 300 polls, of each slack's distance from the
  mean of the 12 slacks up to it. The time sync and a delay step move the
  slack slowly by design; taken from the raw slacks, those moves counted
  as jitter and fed back into the delay. The partner sends its own as `spread`
  in INPUT. `j` covers the link's jitter and both machines' frame-time
  noise. It does not cover rare hitches: only a delay too long to play
  with would do that.

**The target.** `D* = clamp(ceil((j + 4 ms + rtt95 / 2) / P), floor, 6)`.
The floor is the host's `net.delay`, sent in START as now. On the user's
Wi-Fi (p95 RTT 33 ms, about 10 ms spread) this gives 1, so the floor of 2
holds. A link with 30 ms of spread gives 2-3.

**Not the partner's slack.** A rule that also raised the slower peer's
delay until its partner's slack had its margin back was tried (the
fourth PC-Deck run) and reverted: beside a Deck that cannot hold the
speed, the PC eats any extra slack by running ahead again and waits as
often (1349 waits against 1416), while the delays went to 5-6 polls
(200 ms of input lag). A speed gap is the time sync's to close (D3);
the delay covers the link.

**Steps.** It rises fast and falls slowly (AoE):

- up by one when `D* > D` for 30 polls;
- down by one when `D* < D` for 300 polls, and only at a poll whose local
  state equals the last one queued, so no press is lost.

**Applying a change at poll `g`.**

- A step up queues the current local state for both `g + D` and
  `g + D + 1`: a held state, repeated. This is Dolphin's
  "push the current pad again".
- A step down queues nothing at this poll. The slot `g + D - 1` is already
  filled with the same state.
- `local_newest > g` always holds.

**Switch.** `net.delay_auto` (config, default on; `RECOMP_NET_DELAY_AUTO`)
set to off keeps the delay at `net.delay`. The host's choice goes in
START's spare bits, so one switch governs both peers. `net_pace_legacy`
turns it off on its own side too, whatever the host sends.

Default on is an exception to "opt-in features default off". It only
acts inside a netplay session, which is itself opt-in, and stock play is
untouched. The user approved default on for this switch on 2026-12-25
(the review's N5).

**Not for guest state.** `net_session_delay()` and `net_status.delay`
are the live delay of this peer's own inputs: they move during play and
differ between the two machines. They are host timing only. A lag that
reaches guest state (the planned fixed-lag feed of one peer's occlusion
results) counts from `net_session_delay_floor()`, the host's
`net.delay`. That value is agreed in HELLO_ACK and constant for the
session.

The 15 s occlusion bound of a session (P1 D8) is unchanged: neither the
delay nor the rate changes how long the occlusion tracker waits.

### D5. Packets: redundancy, acks and recovery while waiting

**What already matches the research.** INPUT carries every unacked state
from the partner's ack, up to 8 (GGPO, Gaffer). With a delay of at most 6
and one packet per poll, the unacked run fits in 8. The ack rides on every
packet, a frame tag makes reordering harmless, and the receive thread
drains the socket and stamps each arrival (research item 7).

**What changes.**

- **Faster keepalive while waiting.** A waiting peer sends its newest
  INPUT every 10 ms, instead of the 50 ms keepalive. Its `ack` tells the
  partner exactly what is missing.
- **Resend on a stale ack.** When an INPUT arrives whose `ack` is behind
  this peer's newest queued input, and nothing has gone out for 5 ms, the
  receive thread sends this peer's INPUT again at once. AoE's rule: "a
  late ack triggers a resend".
- **A wider unacked run.** `NET_HISTORY` goes from 8 to 16, so a burst of
  loss (Wi-Fi retries, an AWDL off-channel period of 80-90 ms, about 3
  polls) is still covered by one packet. 16 × 19 bytes stays under the
  datagram cap.

A lost packet then costs about one round trip (12-30 ms on the user's
Wi-Fi) instead of up to 50 ms.

**Windows timing.** The poll wait and the pacer's sleep go through
`xbox_HostSleepNs` and condition variables. The check list confirms that
the Windows build uses a high-resolution waitable timer, so a 1 ms rate
step is not rounded to 15.6 ms (research item 7).

### D6. Hitches

- **The shader cache stays on the player's disk.** Today
  `xbox_path_shader_cache` builds its path on the current hdd root, which
  a session switches to the emptied scratch disk. So every session
  compiled every D3D11 shader again: 19 compiles, 510 ms, on the Deck.
  The cache keeps the root from the first `xbox_path_init`, the player's
  own. It is host state: blobs keyed by compiler, flags and source, which
  the guest never reads.
- **A waiting peer keeps presenting.** Metal and the SDL presenter present
  on their own thread. D3D11 redraws the kept frame from `on_idle` after
  100 ms (P1 D5), and a shorter wait leaves the last frame on screen
  through the swap chain. No change here.
- **No catch-up burst** (D2).
- **The Mac's AWDL.** On macOS, a session logs one line when the route to
  the partner is Wi-Fi and `awdl0` is up: "AirDrop/Handoff Wi-Fi (awdl0)
  is on; it can pause Wi-Fi for ~80 ms every second or two". The Netplay
  page help says the same. During the user's Mac→Deck tests awdl0 was up
  and on Wi-Fi, and an idle ping showed p95 33 ms with one 84 ms spike in
  30 s.

### D7. Audio during a session

**Rate control.** The pure module `apu_drc` steers the playback rate. Once
per period (5.3 ms) it reads the queue level `q` and sets
`ratio = 1 + clamp(k * (q - T) / T, ±0.05)`, smoothed by an EMA over
about 0.5 s.

- The target `T` starts at 2304 frames (48 ms) on both backends, in line
  with Dolphin's 40-60 ms. Each starvation the device reports raises it
  by 10 ms, to 128 ms at most, and every 20 s without one lowers it by
  10 ms. A host whose frames bunch (the Steam Deck at render scale 2 in
  split screen makes no sound for 50-70 ms at its heavy frames, and
  starved about 2000 times a session at a fixed 48 ms) gets the cushion
  it needs; a steady one keeps 48 ms of latency.
- In a session the XAudio2 voice may hold 32 buffers of 512 frames
  (341 ms), so a catch-up has room above `T` up to the ceiling below. At
  8 buffers a Deck dropped 200-300 periods a session (each a click) when
  one overfilled it. At 16 the ceiling sat at the ring's end once `T` had
  grown, and the Deck cut about 2000 periods a session (run pd-rev-1). Outside a
  session `RECOMP_AUDIO_BUF_COUNT` keeps its stock clamp of 8. After a
  session the limit returns to the stock count once the voice holds no
  more than that. The ring keeps its slots, since one may still be in
  flight.
- A queue above `T` plays a little faster, one below a little slower.
- D3's rate moves the APU's sample production, and the controller follows,
  so the cushion stays full.
- The ratio goes to `SDL_SetAudioStreamFrequencyRatio` or
  `IXAudio2SourceVoice_SetFrequencyRatio`. Both resample in the device's
  path, and the XAudio2 voice's max ratio is 2.
- **The ceiling.** The +5% side drains a 67 ms catch-up in about a
  second. But D2 lets a host catch up to a second of its own lateness
  unpaced, and the device plays silence during the hitch, so a 500 ms
  hitch left the queue about 450 ms over `T`, which takes 18 s to drain at
  5% (the review's R2). On the Deck it also showed as 450-600
  hard refusals a session on the full XAudio2 voice.

  So in a session, a queue above `T` + 150 ms makes the period in hand
  fade out (a linear ramp to zero), and the guard marks the output dry.
  The next periods are dropped until the queue is a third of the way back
  to `T`, and the first period kept fades in over 8 ms (the guard).
  - On XAudio2 the ceiling is also capped so that one buffer stays free
    after the period. With 32 buffers the cap stays above `T` + 150 ms.
    A session never refuses a buffer.
  - The dropped periods are the catch-up's: sound the game made while the
    device was silent.
  - The math is pure (`apu_drc_ceiling`, `apu_guard_ramp_out`). The ctest
    runs a 500 ms hitch and its catch-up through it, checks that the queue
    stays under the ceiling plus two periods, and checks that the stream
    has no step above the signal's own.
- **Threads.** The APU frame thread owns the drc state, the ratio and
  the voice's size. `xa2_session(on)` comes from the netplay receive or
  menu thread. It only sets the flag and clears the guard under the
  device lock. At each submit the frame thread compares the flag with
  the one it last saw (`apu_drc_follow`). On a change it starts the drc
  over and puts the ratio back to 1. Resetting from the other thread
  could land in the middle of a step and leave solo play pitched off by
  up to 5% after the session (the review's R1).

**Starvation tail (Dolphin's gap fill).** This runs on the device side:
SDL's stream get callback, and XAudio2's `OnVoiceProcessingPassStart`.

- The guard keeps the last 64 ms submitted.
- When the device needs more than is queued, it queues a tail of up to
  32 ms, then marks the output dry. The tail replays the history from the
  point in its older half whose value and slope best match the last
  sample, so a pitched sound carries on in phase. It is crossfaded from
  the last sample over 2 ms and faded to zero across its length.
- The next real submit fades in over 8 ms.
- A short wait thus sounds like the sound carrying on and fading, and a
  long one fades out. It never clicks and never loops.
- The math is pure (`apu_guard`). Its ctest plays a stream with gaps
  through it and checks that no sample step exceeds the signal's own.

The 100 ms fade of P1 D10 is no longer needed, since the tail takes its
place. It goes.

**Counters.** `xa2_stats`, in both backends, counts:
- underruns;
- starved ms (frames the device asked for and did not get);
- tails;
- buffers a full XAudio2 queue refused (outside a session only, since the
  ceiling);
- periods the ceiling dropped;
- the session's highest queue level.

The `[NETPACE]` summary prints them. The per-poll trace adds `hw`, the
highest level since the last line (`xa2_queue_peak`).

**Outside a session.** `xa2_session(0)` keeps the ratio at 1.0 and the
guard off.

### D8. The connection line

`net_status` gains `slack_ms` and `rate_ppm`, and its `delay` becomes the
live local value. The line keeps its form:

    co-op · 34 ms · delay 2 · stall 3%

The "needs a larger delay" check compares against the live delay. With
auto delay on, it shows fair only when the target is held at the cap of 6.

## Research items: now and later

| Research item | Here |
|---|---|
| 1 catch-up for the late peer | now: up to 5% faster by the time sync (D3); a host's own lateness still caught up for a second (D2), a wait never |
| 2 frame-advantage time sync | now, by measured slack, trimmed mean over 12 polls (D3) |
| 3 all unacked inputs + ack in every packet | already so; history 8 → 16, faster resend (D5) |
| 4 adaptive delay, rise fast / fall slow | now, per peer, so no agreed frame needed (D4) |
| 5 shader warm-up, async loads | now: cache on the player's disk (D6). Follow-up: warm-up pass from a key list, D3D11 and Metal |
| 6 Dolphin-style audio in stalls | now (D7) |
| 7 receive thread, timestamps, precise waits | already so; the Windows timer check is in tasks (D5) |
| 8 waiting note, stats, AWDL warning | note exists; stats now (D1); AWDL line now (D6) |
| 9 speed of the slowest machine | emerges from D3. Follow-up: a deliberate lower game speed for a peer that cannot hold 30 fps (scale 3 on the Deck) |

## Risks

- A peer that is slow all the time (the Deck at scale 3) still sets the
  pace for both. Time sync shares the slack but cannot add speed, so the
  fast peer shows a steady positive rate in the summary.
- Pitch: a 5% rate is under one semitone. It lasts a fraction of a second
  after a hitch, and the dead band keeps steady play at 1.0.
- Two peers with different delays differ only in latency, never in
  outcome. The hash windows and the 0-desync gate prove it.
