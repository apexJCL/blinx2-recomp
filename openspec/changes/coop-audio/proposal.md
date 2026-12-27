## Why

The user heard the sound stutter on both peers in online co-op (
2026-12-25): a Mac host (Metal, SDL audio) and a Steam Deck joiner (Proton,
XAudio2), VS mode, render scale 2. That session ran a build from before
`coop-pacing`, but the merged design stutters too. In the
review run pd-rev-2 (PC host, Deck joiner, 5.5 min), the device of each peer
ran dry about five times a second in play: 1487 starvation tails and 5.4 s
starved on the PC, 1804 tails and 3.4 s on the Deck. Each tail is the
`coop-pacing` D7 gap fill: the sound fades out and fades back in. Heard
every 200 ms, that is the stutter.

The cause is in the traces. In det mode the APU makes its samples per
vblank step, and in a session the vblank steps follow the slower machine:

- The Deck at render scale 2 holds 66-98% of the game's speed in the
  split-screen race (polls 33.3 ms apart at full speed, 37-50 ms there).
- The time sync (D3) slows the faster peer to match, by up to 25%.

So both peers make sound at 66-98% of real time. D7's rate control could
only play it up to 5% slower, by resampling, which also lowers the pitch.
Past that the queue drains, the device starves, the target grows to its
128 ms cap, and it starves again. `coop-pacing` listed this as follow-up 7.1
("time-stretch audio for a peer slowed >5%").

The single-player game is not affected. Stock play paces the APU by the
device's queue, and the PC baseline played 196 s with no starvation after
boot.

## What Changes

- **Time stretch** (toolkit `apu_stretch`, pure): WSOLA, the method of
  SoundTouch's TDStretch, which Dolphin and PCSX2 use for the same job.
  It plays the sound slower or faster at the same pitch, at tempos from
  0.5 to 1.5. At tempo 1 the output is the input, sample for sample.
- **Tempo control** (`apu_drc_tempo`): the input's own rate is fed
  forward, so a game at 70% plays at tempo 0.7 at once. A PI on the
  level (device queue plus what the stretch holds) brings the level back
  after a wait or a burst.
- **Both backends** (SDL3 and XAudio2) run the stretch in a session in
  place of the ratio. The playback ratio stays 1, so the pitch never
  moves. D7's queue ceiling, its starvation tail and the 32-buffer XAudio2
  voice stay: they still cover the waits and hitches longer than the
  queue.
- `audio_stretch=0` (debug key) keeps D7's rate control, for A/B.
- **Measurements**: the per-poll trace carries the ratio, tails, starved
  frames, drops, tempo and splices. `coop_pace_report.py` gives each
  peer's audio change over play. The harness in `runs/coop-audio/`
  records the Deck's real output (`pw-record` of the game's PipeWire
  stream) and the Mac's (SDL's disk driver). `wavscan.py` counts dips,
  gaps and clicks.

## Impact

- Only inside a netplay session. Single-player stock, replays and goldens
  are unchanged, since `xa2_session(0)` keeps the old paths.
- Host-side audio only. Guest state and the APU's samples are the same.
- Latency: the stretch holds 18-42 ms of input. The tempo's target adds
  its 30 ms average, so the device keeps the queue it had.
- GLES and every other SDL host take the SDL path, so they get the change
  too.
