## Context

`coop-pacing` D7 gave a session's sound three parts:

- a rate control that resamples the playback within 5% to hold the device
  queue at a target (48 ms, growing to 128 ms on starvation);
- a starvation tail: Dolphin's gap fill, then an 8 ms fade-in;
- a queue ceiling at the target + 150 ms, which fades out and drops
  periods.

It assumed the det APU makes sound at about real time, give or take the
time sync's few percent. The measurements below show that it does not.

## Measurements (before)

All on main (toolkit 977f5a76, cat f3e26890), plus a trace that carries the
audio counters per poll. The harness lives in `runs/coop-audio/`:

- PC: native D3D11 with XAudio2, sound on, the APU WAV tap and
  `RECOMP_TRACE=audio_host`.
- Steam Deck: Proton D3D11 with XAudio2. `pw-record` records the game's
  PipeWire stream, which is the real output.
- Mac: Metal with SDL3. SDL's disk driver writes the device output, so
  nothing plays.

Each pair runs the scripted VS game for 330 s at render scale 2.
`coop_pace_report.py --skip 2000` takes the play part, and `wavscan.py`
counts dips (the 2 ms envelope 20 dB under its 200 ms median, back within
400 ms), digital-zero gaps and clicks in a capture.

| run | peer | in play: tails/min | starved ms/min | drops/min | ratio off 1 (p95) | capture dips/min |
|---|---|---|---|---|---|---|
| PC solo, stock (pc-solo-1) | PC | - | 0 (1 starve at boot) | - | - | - |
| PC solo, det (pc-det-1) | PC | - | 34 starves, 4.2 s (loads), 167 refused | - | - | - |
| PC↔Deck (pd-base-1) | PC | 308 | 816 | 0 | 5.0% | - |
| PC↔Deck (pd-base-1) | Deck | 373 | 602 | 33 | 5.0% | 315 |
| Mac↔Deck (md-base-1) | Mac | 202 | 768 | 41 | 5.0% | 232 (disk driver) |
| Mac↔Deck (md-base-1) | Deck | 373 | 605 | 17 | 5.0% | 303 |

The speed per 300 polls comes from the trace: 33.3 ms per poll divided by
the mean interval. In the race it sits at 66-98% on both peers, against
200% in the menus, which poll every vblank. The Deck at scale 2 cannot
hold the speed there, and the time sync slows the PC to match.

## Measurements (after)

Same harness and script. pd-new-1 is the stretch alone (toolkit 6a9eeb2f);
pd-new-3 adds D5 (691cb3e3). Tempo is p5-p95 in play.

| run | peer | tails/min | starved ms/min | drops/min | ratio off 1 | tempo | capture dips/min |
|---|---|---|---|---|---|---|---|
| PC↔Deck (pd-new-1) | PC | 6.7 | 622 | 45 | 0 | 0.57-1.05 | - |
| PC↔Deck (pd-new-1) | Deck | 197 | 438 | 219 | 0 | 0.64-1.12 | 4.7* |
| PC↔Deck (pd-new-3) | PC | 7.5 | 592 | 34 | 0 | 0.57-1.07 | 2.7 (out tap) |
| PC↔Deck (pd-new-3) | Deck | 13.2 | 505 | 59 | 0 | 0.58-1.06 | 3.6 |
| Mac↔Deck (md-new-3) | Mac | 10.9 | 669 | 46 | 0 | 0.65-1.13 | 7.0 (disk driver) |
| Mac↔Deck (md-new-3) | Deck | 22.2 | 688 | 110 | 0 | 0.59-1.05 | 6.6 |
| Mac↔Deck (md-new-4) | Mac | 6.3 | 580 | 43 | 0 | 0.63-1.13 | 4.9 (disk driver) |
| Mac↔Deck (md-new-4) | Deck | 18.4 | 651 | 50 | 0 | 0.59-1.06 | 4.4 |

Capture dips are counted from 80 s to 310 s (the play, before the quit);
the baselines over the same span: pd-base-1 Deck 330, md-base-1 Deck 324.
md-new-4 is the final toolkit (557405b7).

\* pd-new-1's Deck capture came out at about a third of the usual level
(the PipeWire stream's volume, not the game: the same build's solo run and
`audio_stretch=0` session captured at the usual level), so its dips are
not comparable.

In pd-new-3 every starvation in play (18 on the PC, 15 on the Deck) sits at
a stall of over 100 ms: the loads between races (1-2.3 s) and in-race
hitches of 200-450 ms that both peers see at the same poll. Between them
the device never ran dry. Every ceiling drop followed such a stall, with
the tempo at its 0.5 floor while the catch-up filled the queue; the stall
rule in D2 (toolkit 8dced6b5) answers that, measured in the ctest's
simulation (D2's table).

md-new-3 (toolkit 3d369c11, with the stall rule) keeps the Deck's
starvation at stalls only (17 of 18 events, 3286 of 3291 ms). Its drops
came in long runs with the queue at the ceiling and the tempo about 10%
under the game's speed: the integral, wound under the target during the
refill after a stall, could not shrink while the queue sat more than half
the target above it. It now always unwinds (557405b7): md-new-4 halves
the Deck's drops (110 → 50 a minute). The Mac's disk
driver is no clock: it took 301 s of sound over a 323 s run and ran dry
in its own bursts (7 starvations away from any stall), so its starved
figure is the driver's, while its dips (232 → 7 a minute) are the sound's.

## Decisions

### D1. Stretch the time, keep the pitch

The sound has to come out at the game's speed, whatever that speed is,
without gaps. Resampling over a range wide enough to cover 66% would drop
the pitch by seven semitones. A time stretch keeps the pitch.

`apu_stretch` is WSOLA (waveform-similarity overlap-add), as in
SoundTouch's TDStretch:

- The input is cut into sequences of 30 ms (1440 frames).
- Each sequence starts where, within 12 ms of its nominal position, it
  best matches the 6 ms the last one left. The match is the normalized
  correlation over that overlap.
- The two are crossfaded over the overlap.
- The nominal position moves by tempo × (sequence − overlap), and the
  output by sequence − overlap. So the output runs at 1/tempo of the
  input, with every piece at its own pitch.

A sequence that can continue the last one exactly does (the continuation
bias), unless another start matches 0.02 better. So:

- at tempo 1 the output is the input sample for sample, after a delay of
  the sequence (the ctest checks this);
- near tempo 1 a splice is rare;
- at 0.7 a splice comes about every 2.5 sequences, and every splice is a
  crossfade between two matched waves.

The search runs every 4th frame first, then refines around the best.
That is about 3.6 M multiply-adds a second at tempo 1, on the APU frame
thread.

The range is 0.5 to 1.5. Below 0.5 (a game at under half speed) the queue
runs short, and the D7 tail covers it as before.

Not SoundTouch itself: it is C++ and LGPL, and the toolkit's audio is C
with no such dependency. The part needed here is about 200 lines.

### D2. The tempo: the input's rate, fed forward, plus a PI on the level

`apu_drc_tempo` runs once per submitted period.

- **The rate.** It is the mean over the last five 100 ms windows (0.5 s) of
  the frames the APU handed over, per wall second. A burst (the pacer
  catching up after a heavy frame) and the stall before it cancel within
  the span. A lasting change shows within about 0.3 s.
- **Feed-forward.** Once the rate is 1% or more off 48 kHz (back under
  0.5% to stop), the tempo starts from rate / 48000. So a game at 70%
  plays at about 0.7 at once. Inside that band the start is 1. Where the
  windows fall against the vblank steps leaves the rate about 0.3% noisy,
  and the band keeps that noise out.
- **The level** is the device queue plus what the stretch holds. The
  stretch takes input in periods and gives output a sequence at a time,
  so each part alone saws by a sequence, and their sum does not. The
  target is D7's target (48-128 ms) plus 30 ms, the stretch's average
  hold, so the device keeps its queue. The level is an EMA over 32
  periods.
- **Stalls.** A gap over 100 ms between periods (a load, a wait for the
  partner) holds the rate at its value from before for 1 s. Left in, the
  gap reads as a slow game and the catch-up after it as a fast one, each
  for the next 0.5 s. In pd-new-3 every starvation and ceiling drop in
  play followed a stall this way: the tempo fell to 0.5 and the catch-up
  filled the queue to the ceiling. Held, the level's control plays the
  burst out, and what it brings past the ceiling is dropped.
- **PI.** The integral, `0.0005 × error` per period, is held within ±10%
  and grows only within half the target of it, so the empty queue after
  a stall and the full one after its catch-up don't wind it; it always
  shrinks back. It learns a
  lasting clock drift or a bias in the fed-forward rate. The proportional part is 0.1 above the
  target and 0.4 below it, because below the target the device is closer
  to running dry than it is to the ceiling above.
- A tempo within 0.3% of 1 is 1.

In the ctest's simulation (a det producer: 800 frames per vblank step,
256-frame periods, a 512-frame device every 10.67 ms, D7's target growth
and ceiling):

| case | starved | dropped | tempo |
|---|---|---|---|
| full speed | 0 | 0 | 1.000 for 95% of periods |
| 70% | 0 | 0 | 0.69-0.72 |
| 70%, every 4th frame 50 ms late | 0 | 0 | 0.66-0.75 |
| full, every 6th frame 50 ms late | 0 | 0 | 0.93-1.11 |
| 100→70→100%, 1 s ramps | 0 | 0 | 0.64-1.09 |
| 100→70→100% at once | 21 ms, once | 0 | 0.55-1.11 |
| full, 300 ms hitch, caught up at once | 261 ms (in the hitch) | 192 ms | 0.94-1.12 |
| full, 1 s stall, 2.5× catch-up | 965 ms (in the stall) | 723 ms | 0.93-1.13 |
| 70%, 300 ms hitch, 2.5× catch-up | 245 ms (in the hitch) | 171 ms | 0.62-0.79 |
| 70%, 1 s stall, 2.5× catch-up | 949 ms (in the stall) | 744 ms | 0.62-0.82 |

A stronger proportional part above the target (0.2, 0.3) drops a little
less of a catch-up but moves the tempo off 1 at full speed (64% and 40%
of periods at 1, against 95%), so it stays 0.1.

### D3. In both backends, in place of the ratio

In a session, `xa2_submit_samples`:

- reads the tempo for this period;
- puts the period into the stretch;
- sends what comes out, in pieces of up to 256 frames, through the
  session's existing path: D7's ceiling, the guard and the device.

The ratio stays 1. The tail, the ceiling, the 32-buffer XAudio2 voice and
the counters are D7's and unchanged. The ceiling now acts on the stretch's
output, which is what fills the queue.

- **Session end.** The frame thread sees the flag drop (`apu_drc_follow`),
  and the stretch's held input goes out unstretched (`apu_stretch_flush`):
  the held crossfade, then the input after it. So the sound carries on
  from the last sequence. The flush is skipped if the ceiling was
  dropping; D7's fade-in covers that case.
- **Threads.** The stretch is the frame thread's, like the drc. Nothing
  new crosses threads; `xa2_stats` gains `tempo` and `splices`.
- **`audio_stretch=0`** (debug tier) keeps D7's rate control, for the A/B.
- **Counters.** The per-poll trace (`RECOMP_TRACE=net_pace`) gains
  `ar` (ratio), `tails`, `starved`, `drop`, `tempo` and `spl`. The
  `[NETPACE]` summary gains the tempo and the splices.

GLES and the other SDL hosts take the SDL path, so they get this too.
SDL's dummy driver still runs the virtual clock with no session path, as
before.

### D5. Wine's XAudio2 asks for bytes it does not need

D7's tail runs from the voice's pass-start callback when it asks for
more bytes than are queued. Under Wine (FAudio) the callback reports bytes
required at passes where the voice still holds about 20 buffers. In
pd-new-1 the Deck queued a tail at each, 196 a minute in play with the
queue at 224 ms; each tail lands after the queued buffers, so the sound
fades out and back in mid-phrase. The backend now counts its own buffers
on the voice (+1 at submit, −1 in `OnBufferEnd`), and a pass starves
(`apu_guard_starving`, ctest in `apu_pace`) only when what is queued
behind the playing buffer does not cover its request. Counting frames,
not buffers, keeps buffers shorter than a pass (`RECOMP_AUDIO_BUF_SAMPLES`
under 480, where native XAudio2 rightly asks with two or three queued) a
starvation. The session on/off line prints the own count beside the
voice's, so a drift shows. The session-end flush takes only the voice's
room and fades a cut end (review F1).

`audio_out_raw=<path>` (debug tier) writes what the backend hands the
voice, tails included, so a capture shows what the game sent apart from
the device and the host's mixer.

### D4. What stays as it was

- Single-player stock: `xa2_session(0)` keeps every old path. Det mode
  outside a session (replays) is unchanged too. It starves at loads and
  refuses buffers in catch-ups (pc-det-1), but no player hears it.
- A wait or a hitch longer than the queue still starves. The D7 tail
  fades it out and in. The stretch only helps when the sound comes slower
  than real time, not when none comes.

## Risks

- A tempo far from 1 is audible as a tempo, not as a pitch: music at 0.7
  is slower. That is the game's speed, and it is how the frames already
  run.
- WSOLA on a dense mix can smear transients a little at splices. At
  tempo 1, the common case in a balanced session, it is exact.
- The stretch adds 18-42 ms of latency to the sound in a session. The
  tempo's target counts it, so the device holds what it held before.
