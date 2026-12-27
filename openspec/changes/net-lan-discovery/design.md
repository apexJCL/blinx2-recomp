## Context

A netplay session starts with the run (`coop-p1-lockstep` D11): the
Netplay page's Host or Join restarts the game into the session. A host
then waits in `net_session_open`, called from the path layer's ready hook
before any guest code, until a joiner's HELLO arrives or `net.timeout`
passes. The joiner needs the host's address (`net.peer`, typed on the
page). The handshake compares an info text whose first lines are the
build's identity (`proto`, `toolkit`, `game`, `xbe`, `title`), then the
settings and mods, and refuses on the first difference.

## Decisions (made by the orchestrator, 2026-12-25)

### D1 When a host answers

Only while it waits. `net_boot` starts the responder just before
`net_session_open` and stops it as soon as that call returns, whether the
session started or the handshake failed. Between the two, the session
emits a new event `NET_EV_PEER` once, on its receive thread and outside
its lock, when it pins a joiner. `enhance_net` then makes the responder
quiet with an atomic store and no join, so the receive thread never
waits. A probe changes nothing on the host except the rate limiter's
table.

### D2 Transport: IPv4 broadcast on a port of its own

- Probes go to `255.255.255.255`, to each up, non-loopback interface's
  directed broadcast (`getifaddrs` on POSIX; `SIO_GET_INTERFACE_LIST` on
  Winsock, the address OR the inverted mask, because Windows reports
  `iiBroadcastAddress` as all ones), and to `127.0.0.1` (a second game on
  the same machine). The directed broadcasts are needed because Windows
  sends the limited broadcast out of one interface only, and a Mac on
  Wi-Fi and Ethernet reaches the second LAN only this way.
- IPv6 link-local multicast: not done. It would need a group joined on
  every interface and per-interface sends with scope ids for the same LAN
  that IPv4 broadcast already reaches. Every host we play on has IPv4 on
  its LAN.
- Port 47961 (`NET_DISC_PORT`), with its own magic (`XBRD`), rather than
  the session port:
  - a host on a non-default `net.port` is still found, because the
    browser cannot know which port to probe;
  - the lockstep's socket and receive path stay as they are (that path is
    timing-sensitive, and a flood of probes there would take the
    session's lock);
  - demuxing on the session socket would be safe (the magics differ), but
    it would need a hook in `net_session` for each of the two reasons
    above.
- The responder binds with `SO_REUSEADDR`, plus `SO_REUSEPORT` where it
  exists (the BSDs share a port only with it). Two games hosting on one
  machine for a test both bind, and each gets the broadcasts.
- The browser binds an ephemeral port with `SO_BROADCAST`. Replies come
  back by unicast to it. The Windows firewall lets a unicast reply to a
  broadcast through for a few seconds by default.

### D3 The wire (version 1, little-endian)

    probe: magic "XBRD" | ver 1 | type 1 | flags 0 | pad | nonce u32 | zeros to 64 bytes
    reply: magic | ver | type 2 | flags | pad | nonce u32 | instance u32 |
           proto u8 | open u8 | slots u8 | pad | port u16 | title u32 | xbe u64 |
           slug, toolkit, game, name: each u8 length + bytes (31, 47, 47, 63 at most)

- A decoder drops what is short, has a foreign magic, version 0, the
  wrong type, a string past the datagram or its field, a NUL inside a
  string, port 0, or more open slots than slots. Control bytes in a
  string become `?`. A later version only appends fields, so a decoder
  reads any version from 1 on and ignores the trailing bytes.
- A probe must be padded to 64 bytes. A reply is at most 256 bytes
  (usually about 100), so a forged source gains little for its bytes.
- Rate limit: one reply per source address and port per 250 ms (one probe
  burst reaches a host up to three ways), and a token bucket of 16 replies
  that refills at 8 per second for all sources together.
- The browser lists a reply only when its nonce is one of its last four
  probes'. A datagram nobody asked for lists nothing, and a forged reply
  that reuses a real host's instance cannot move that host's row.
- Both sockets are non-blocking. A poll can report a datagram that
  recvfrom then drops (Linux, bad checksum), and a blocking read would
  freeze the menu thread or hang the responder's stop.
- `instance` is a random number per process. One host reached by loopback
  and by its LAN address is one row, and the LAN address is kept, since
  that is the address a player could type on another machine.

### D4 What "compatible" means

`net_disc_compat` compares the first identity lines of the handshake, in
this order: title id and slug ("another game: burnout-3"), the netplay
protocol ("another netplay version: host 3, you 2"), the XBE hash
("another copy of the game"), the game commit and the toolkit commit
("another build: host 1a2b, you 3c4d"), then the open slot ("full").
Settings and mods are not in the reply. A browsing game is not in the det
profile (the profile is set only in a session run), so its own settings
text would differ from the host's. The handshake still names the first
setting that differs, as before.

### D5 Name

`net.name` (`RECOMP_NET_NAME`) is the host's display name. It defaults to
`gethostname()` cut at the first dot ("Carloss-MacBook-Pro.local" gives
"Carloss-MacBook-Pro"; the Deck gives "steamdeck", Proton included). It is
sent only in LAN replies.

### D6 The page

- While the Netplay page shows and no session is live, each draw (every
  250 ms, `LIVE_DRAW_MS`) calls `enhance_net_browse`. That ticks the
  browser without blocking: a probe every 1000 ms (the first at once), it
  drains the replies, and it drops a host 3.5 s after its last reply. It
  returns the rows with the join check done.
- The rows come under a **Games on this network** header after the status
  row: the name, then the address (or the reason, greyed). "looking for
  hosts..." shows while the list is empty, and the socket's error shows if
  it failed. A press on a joinable row calls `enhance_net_join_found(addr,
  delay)`: the same restart as Join with a typed address, but `net.peer`
  keeps the typed address. A press on
  a greyed row puts the reason in the status line.
- The page keeps its selection by identity, as a split paragraph's page
  does: a found row by the host's instance, the rest by type, ref and
  label. A host that comes or goes above the cursor moves no press onto
  another row. When the selected host itself leaves, the selection goes to
  Host address, whose press only starts typing.
- **Find games on this network** (`net.discover`) toggles both sides live.
- The pad hook stops the browser (closes its socket) once the menu is not
  open on the Netplay page. The check is one atomic load when idle.

### D7 Off switch

`net.discover = false` (`RECOMP_NET_DISCOVER=0`): no responder on a
host and no browser on the page. Typing an address works as before.

Default: **on**, by the user's decision (2026-12-25), an explicit
exception to CLAUDE.md's opt-in rule, as for `net.delay_auto`. Round 1
had turned it off under that rule while the question was open; the user
asked for discovery that works without a step. The default sits in the
enhance_net.c read and initial value, the menu item's `.def`, the
recomp_env row and the docs.

On by default still opens no socket in normal play:
- the responder starts only in `net_boot`, for a host (`g.role ==
  NET_HOST`), from just before `net_session_open` to just after it;
- the browser opens only from `enhance_net_browse`, which only the Netplay
  page's rows call while no session is live, and the pad hook closes it
  once the menu leaves that page.
A run with no session that never opens the Netplay page (the goldens run
with `RECOMP_MENU=0` and no session) binds and sends nothing.

The responder answers only LAN sources (`net_disc_lan_source`): private
(10/8, 172.16/12, 192.168/16), link-local (169.254/16), loopback (127/8)
and CGNAT (100.64/10). Others are dropped with no reply, so a host with a
public address or a forwarded UDP 47961 never gives the internet its
name and build commits (review round 3, m1).

A host whose session port is the discovery port (`net.port = 47961`)
starts no responder (`net_disc_host_responder`). Its shared bind would
make the session socket's plain bind fail with EADDRINUSE, and hosting
matters more than being found.

## Risks

- macOS's local network privacy may refuse sends to the LAN for an app
  the user has not allowed. Unicast session traffic already needs the same
  permission, and sends that fail are ignored (the next probe tries again).
- Wi-Fi access points with client isolation, or guest networks, drop
  broadcasts. The page then shows nothing, and the player types the
  address.
- Proton: Wine maps `SO_BROADCAST`, `SIO_GET_INTERFACE_LIST` and
  `SO_REUSEADDR` to Linux sockets. A live Deck test confirms it (tasks
  3.x).
