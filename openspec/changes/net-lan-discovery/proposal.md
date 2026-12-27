## Why

Joining a netplay session means typing the host's IP
address on the joiner, often with a pad and the on-screen keyboard, after
reading it off the other machine. During the first Mac and Steam Deck
session (2026-12-25) the user asked for the games to find each other on
the same network instead.

## What Changes

- Toolkit `src/net/net_discover.{h,c}`: a small, versioned UDP protocol
  of its own (magic `XBRD`, port 47961). Pure encoders and decoders for a
  probe and a reply, a join check that names why a host cannot be joined,
  a responder thread for a host and a non-blocking browser for the page.
- A host answers probes only while it waits for a player. It goes quiet as
  soon as the session pins a joiner (a new session event, `NET_EV_PEER`)
  and stops when the handshake returns.
- The reply carries the session's netplay protocol version, the game's
  slug and title id, its XBE hash, the toolkit and game commits (the
  first lines the session's handshake compares), the host's display name,
  the session port and the open slot.
- The Netplay page lists **Games on this network** while it is open. Its
  rows refresh about once a second and each joins with one press. A host
  with another game, XBE, netplay version or build is greyed, and the row
  gives the reason. Manual address entry stays.
- New keys, through the `recomp_env` table: `net.discover`
  (`RECOMP_NET_DISCOVER`, default on: the user's exception to opt-in, 2026-12-25;
  also a toggle on the page) and
  `net.name` (`RECOMP_NET_NAME`, default the computer's name).

## Impact

- Shared layer only: no game code. Every game that builds the
  enhancements layer gets it. Builds for Windows (Winsock, which Proton
  also uses), macOS, Linux and Android (getifaddrs from API 24).
- Off the game's path: nothing is sent unless the Netplay page is open or
  a host waits in its handshake, both before or outside guest frames.
  Goldens and stock runs send nothing and draw nothing new.
- The host's firewall must let UDP 47961 in. A rule made per program (the
  Windows prompt when hosting) already covers it; a rule made per port
  needs it added.
- LAN only: probes are broadcasts and do not cross routers. A host on
  another network is still joined by address.
