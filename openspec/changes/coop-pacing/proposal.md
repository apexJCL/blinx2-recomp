## Why

Online co-op (`coop-p1-lockstep`) plays, but the user felt
it stutter while one side waits for the other's inputs (
2026-12-24): a Mac host (Metal, scale 2) against a Steam Deck joiner
(Windows exe under Proton, D3D11) blocked 17.8 s of a 180 s VS session,
with 7 stalls over 250 ms; the Deck blocked 9.6 s. The round trip was
12-32 ms, so the link is not the cause. The logs show three host-side
faults:

1. **The waiting peer never gets back on its own clock.** Under
   `det_pace=net` a peer that falls behind its vblank schedule (because it
   waited at a pad poll) runs unpaced until it is back on schedule, for up
   to a second. The schedule includes the time it waited, and the partner
   never runs ahead to give it back, so it stays "behind" for good: it runs
   to every poll as fast as it can and blocks there until the partner's
   packet comes. Its frames then go out when Wi-Fi delivers packets, not
   at 30 fps. Between polls 1800 and 3600 the Mac's long waits add up to
   1.1 s but its blocked time grows by 5.3 s: about 7% of the session in
   short waits, which is the stutter the user sees on the Mac.
2. **Every session starts with a cold shader cache.** The session switches
   the hard disk to the scratch `netplay/hdd` and empties it, and the D3D11
   shader cache lives under the hard disk root. So the Deck compiles every
   shader again in every session (19 compiles, 510 ms, in the first minute).
   Each compile is a 20-50 ms hitch that the Mac then waits out.
3. **Audio has no cushion for any of this.** In det mode the APU makes its
   samples at the det pacer's vblank rate and hands them to a 21-64 ms
   device queue with no rate control. A wait longer than the queue
   underruns: SDL pads with silence and XAudio2 stops on a hard edge, both
   with a click. The existing 100 ms fade comes too late, and it fades the
   samples made after the wait, not the edge. Both logs count underruns
   every few seconds.

## What Changes

- **Measure** (toolkit `net_pace`, pure): per-poll interval, wait and slack
  statistics on each peer, a summary line every minute and at the end
  (intervals p50/p95/p99/max, stalls over 50/100/250 ms, audio underruns
  and starved ms), and a per-poll trace under `RECOMP_TRACE=net_pace`.
  A scripted two-peer harness (pad scripts on both sides) and a log
  parser (`cat/scripts/coop_pace_report.py`) make before/after A/B runs
  repeatable on Mac↔Deck and PC↔Deck.
- **Time sync**: each peer measures its slack (how early the partner's
  input for a poll arrived before it was needed) and sends it in every
  INPUT packet. The peer with less slack slows its det pacer and the other
  speeds up (at most 5%, about 2.5% for a poll of offset), until the two
  slacks are equal.
  No wall-clock catch-up in a session: a hitch costs both peers the time
  once, instead of turning into a permanent race.
- **Adaptive input delay**: each peer sizes the delay of its *own* inputs
  from the round trip and the spread of the partner's slack. It steps up
  fast and steps down slowly. The host's `net.delay` is the floor, and
  `net.delay_auto=0` pins it. No negotiation or switch poll is needed: an
  input is filed under the poll it is for, so the two peers may use
  different delays and still feed the guest the same pair.
- **Loss recovery while waiting**: a waiting peer re-sends its INPUT (with
  its ack) every 10 ms instead of every 50 ms. A peer that sees an ack
  behind its newest input re-sends at once, so a lost packet costs about
  one round trip instead of a poll.
- **Hitches**: the D3D11 shader cache stays on the player's own disk for a
  session. The presenters keep showing the last frame during a wait, as
  they do now.
- **Audio**: in a session, a rate controller holds the device queue at a
  target, within ±5%, through `SDL_SetAudioStreamFrequencyRatio` and
  `IXAudio2SourceVoice_SetFrequencyRatio`. A starvation guard on the device
  side replays the last moment of sound with a fade-out (Dolphin's gap
  fill) when the queue runs dry, and fades the next samples in over 8 ms,
  so a wait fades instead of clicking. Counters: underruns, starved ms, tails and refused
  periods.
- The connection line reads the same counters (round trip, delay, which
  may now change, and stall share).

## Impact

- Only inside a session (`det_pace=net` or a running `net_session`).
  Single-player, replays and goldens are unchanged: det_pace without `net`
  keeps its 6-period reset, and the audio rate controller and the guard
  are off outside a session.
- Guest state is untouched. The pacer only moves *when* a vblank step
  runs, and the delay only moves *which local poll* an input is taken at,
  as a pad press made a frame earlier or later would. Both peers still
  latch the same pair for every poll, and the hash windows prove it.
- Wire format: `NET_PROTO_VERSION` 2 (INPUT gains the sender's poll,
  slack, delay and slack spread). Both peers must run the same build
  anyway, since the build identity is compared at the handshake.
- Backends: Metal and D3D11 both present during waits already. The audio
  changes are in both host audio backends (SDL3 on macOS and Linux,
  XAudio2 on Windows and Proton). GLES uses the SDL path, so it gets them
  too.
