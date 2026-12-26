## Context

The stats strip (`overlay.stats`, F3) is the overlay's STATS layer:
composed on the presenting thread at 2 Hz by `nv2a_overlay_poll`, drawn by
every presenter from the same draw list. Netplay's session already keeps a
round trip (host and joiner, PING every second), the delay, the count of
polls that waited past 250 ms and the total time blocked.

## Decisions

### D1 One line, from a pure function

`net_stats_line(cur, old, dt, frame_ms)` gives the text and the level, so
a ctest pins both without sockets. Running:

    co-op · 34 ms · delay 2 · stall 3%

`-- ms` until the first round trip is known and after a second with no
datagram (the last value is stale then), `<1 ms` under a millisecond; no
stall share before a second sample exists, nor for 2 s after a pause
(its blocked time is no stall). Other states: `co-op ·
paused` / `partner paused`, `co-op · connection lost (7 s)`, `co-op ·
desync, game held: <why>`, `co-op · failed: <why>`, `co-op ended: <why>`.

### D2 Levels

- good: none of the below.
- fair: the round trip needs a larger delay than the session's
  (`net_delay_for_rtt` at 33 ms frames: from 68 ms at delay 2), a stall
  share of 5%, one poll that waited past the 250 ms note in the span, a
  round trip of 120 ms; also paused and a clean end.
- poor: a stall share of 20%, two long waits, 250 ms round trip, or a
  second with no datagram from the partner.
- alert (the text turns the bad colour too): five quiet seconds (the
  session's own lost note), a desync freeze, a failed start, or an end by
  a lost link.

The dot carries good/fair/poor (theme `good`, `warn`, `bad`; each is
contrast-guarded on the panel by the overlay ctest), so the text stays the
strip's colour.

### D3 Stall share over two seconds

The meter keeps eight samples (one per compose) and measures against the
oldest one at most 2 s old. The poll in flight counts as it goes
(`net_status.wait_now_ms`): a poll blocked on a silent partner adds to
`wait_ms` only when it returns, and the line must show the stall while it
lasts. Measuring over the span keeps an old hitch from colouring the line
for the rest of the session. A long gap between composes (a presenter idle)
falls back to the newest older sample.

### D4 Placement

Same corner, same panel and font as the stats strip (small role, theme
surface). With the strip on, the line's panel sits under it, right edges
aligned; with it off, the line takes the strip's place. The panel is the
theme's surface (alpha >= 235, the overlay's contrast floor), as the strip
is; "unobtrusive" comes from the small font and the corner.

### D5 Lifetime

The line is handed to the overlay once the session is RUNNING. A clean
end's line stays 10 s and then clears (the layer hides when the strip is
off); a desync or a failure stays, since the game is held or the player
must read why. The session is never freed while the process runs, so the
presenting thread's status read cannot outlive it.

### D6 Thread safety

`net_session_status` copies the counters under the session's lock, held
only for the copy; the lockstep poll's wait releases it (cv wait). The
meter is the presenting thread's alone. `quiet_ms` and `wait_now_ms` are
computed in the status call from `last_rx` and the poll's wait start,
both written under the same lock.

### D7 Key and toggle

`overlay.net_stats` (bool, default true; `RECOMP_OVERLAY_NET_STATS`),
bound by `enhance_net_configure`. The Netplay page's "Connection strip"
toggle sets it live (before and during a session).

## Gaps

- GLES: drawn through the shared overlay path like the stats strip; not
  checked on a phone (GLES is an opt-in subset until gles-backend P3).
- The frame time for the delay advice is the det profile's 33 ms, as
  `net_session`'s own advice line assumes; a 60 fps netplay profile would
  pass its own.
