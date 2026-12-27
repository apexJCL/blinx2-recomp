## 1. Toolkit

- [x] 1.1 `enhance_net_asked()`: the session question without logs, shared with `enhance_net_configure` (`asked_role`, `bind_keys`).
- [x] 1.2 `mod.c`: `xbox_mod_net_holds_off`, `s_net_off` set before the inits (2 named, 1 locked only), init rule 0, `[MOD]` and `[ENHANCE]` lines; `xbox_mod_net_off`, `xbox_mod_net_off_reason`, `xbox_mod_net_off_list`.
- [x] 1.3 Held mods: `xbox_mod_switched` 0, `xbox_mod_set_enabled` and `xbox_mod_setting_set` change nothing.
- [x] 1.4 `enhance_net`: `[NET] switched off for the session: ...` log, toast at `net_boot`, `~mod.<id>=off for the session` in the handshake info.
- [x] 1.5 Menu: every slot of a held mod is locked with the reason, the state text, the "off online" hint.
- [x] 1.6 ctests: `enhance_mod` test 10 (the rule, which mods are held, 1 against 2, the list, locked switches, config bytes unchanged, the next normal start); `enhance_menu` `test_mods_net_off` (rows read Off and refuse with the reason, nothing pending or unsaved, config unchanged, normal start after). The test stub gains `enhance_net_stub_asked`.
- [x] 1.7 Toolkit docs: `docs/runtime/netplay.md` (Mods), `docs/runtime/mods.md` (the flag's row), the flag's comment in `mod.h`.

## 2. Game

- [x] 2.1 cat `docs/env.md`: the `RECOMP_NET` row says which mods a session holds off.
- [x] 2.2 No mod flag changes (design D5).

## 3. Checks

- [x] 3.1 posix ctests 0 FAIL; BLiNX 2 Mac build on the branch's toolkit.
- [ ] 3.2 Live Mac and Deck session (after the user's current session): `camera.free` on, Host and Join start with it off, the toast and the `[NET]` line, the Mods page locked, the config file unchanged, free camera back after the relaunch into normal play.
- [ ] 3.3 Goldens (Metal, D3D11): not run on the branch, because the user was playing on both machines. A run without a session takes no new path (`s_net_session` is 0, so every mod line and log is as before), but the change is in the runtime's enhancement layer, so the merge runs them.
- [ ] 3.4 Netplay wiki (held in `notes/netplay-wiki/`): the Mods section still says the session refuses.
