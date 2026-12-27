## 1. Toolkit

- [x] 1.1 `src/net/net_discover.{h,c}`: wire encode/decode, `net_disc_compat`, default name, responder thread (rate limit, quiet), non-blocking browser (broadcast, directed broadcasts, loopback; dedupe by instance; expiry).
- [x] 1.2 `NET_EV_PEER`: the host's session tells, once, outside its lock, that it pinned a joiner.
- [x] 1.3 `enhance_net`: responder around `net_session_open` (quiet on `NET_EV_PEER`), `enhance_net_browse` / `_browse_stop`, `net.discover` and `net.name` keys bound to `RECOMP_NET_DISCOVER` and `RECOMP_NET_NAME`.
- [x] 1.4 Netplay page: Games on this network rows (one press joins; greyed with the reason), Find games on this network toggle; the pad hook stops the browser off the page.
- [x] 1.5 `recomp_env.h` rows; `docs/runtime/netplay.md`; `docs/reset-statics.md` rows for the new statics; the enhance tests' net stub.
- [x] 1.6 ctest `tests/net_discover`: encode/decode, malformed input and random junk, the join check's reasons, a responder and browser round trip on loopback, junk to the responder unanswered, a burst rate-limited to one reply, quiet and expiry, a shared port. `tests/net_session`: `NET_EV_PEER` once, to the host only.

- [x] 1.7 Review round 1: non-blocking sockets; the nonce window; no responder when `net.port` is the discovery port (`net_disc_host_responder`, ctest); the Netplay page's selection by identity; a found join leaves `net.peer`; `net.discover` defaults off.
- [x] 1.8 Review round 2: Host/Join carry the page's Find games toggle into the relaunch (`net.discover` patched with the page's other picks, and `RECOMP_NET_DISCOVER` in the relaunch env), so a host need not Save first; `enhance_net_browse` clears `out[0].why` on every -1.
- [x] 1.9 Default on (the user, 2026-12-25; D7): `net.discover` defaults `true` (enhance_net.c, the menu `.def`, recomp_env, netplay.md; the enhance_menu Netplay sum back to 0x3E169088).
- [x] 1.10 Review round 3: the responder answers only LAN sources (`net_disc_lan_source`, ctest of each range's edges); `relaunch_normal` unsets `RECOMP_NET_DELAY` and `RECOMP_NET_DISCOVER`; the instance is never 0 and set once (CAS); a comment on why the `NET_EV_PEER` load of `s_resp` cannot race; `INTERFACE_INFO` holds 64; a 10 ms sleep after a receive error.

## 2. Game

- [x] 2.1 cat `docs/env.md`: `RECOMP_NET_DISCOVER`, `RECOMP_NET_NAME` rows, the config keys `net.discover` and `net.name`, the Config count.

## 3. Checks

- [x] 3.1 posix ctests 0 FAIL on the branch's toolkit.
- [x] 3.2 BLiNX 2 Mac build against the branch's toolkit.
- [x] 3.3 Windows cross-compile of `src/net` (llvm-mingw) with no warnings, and a test exe linked against ws2_32.
- [ ] 3.4 Live LAN test, Mac hosts and Deck (Proton) joins: the Deck's page lists the Mac by name, one press joins, and the row goes when the session starts.
- [ ] 3.4b The host turns Find games on this network on and presses Host without Save: the joiner's page lists it.
- [ ] 3.5 The reverse: the Deck hosts and the Mac browses; a build mismatch shows greyed with the reason.
- [ ] 3.6 Native Windows host: the firewall prompt's program rule lets UDP 47961 in, and the directed broadcast reaches a second interface.
- [ ] 3.7 Goldens (Metal, Deck, Windows) at the merge, since the change is in the runtime's enhancements layer. Expected unchanged: nothing is sent or drawn unless the Netplay page is open or a host waits, and goldens run with `RECOMP_MENU=0` and no session. Not run on the branch: the user was playing on the Mac and the Deck.
