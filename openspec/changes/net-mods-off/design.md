## Context

`xbox_enhance_init` runs `xbox_mod_init` and then `enhance_net_configure`.
The mods read their keys over every config file, so they come last but one.
The session's handshake (`net_boot`, from the path layer's ready hook)
refused for any mod in state `on` without `XBOX_MOD_LOCKSTEP_SAFE`
(`unsafe_mod`). It also compared every mod's state, version and settings
(`enhance_net_info`), unsafe mods included.

The Mods page's toggle and settings rows are slots. `slot_off` gives a
slot its read-only reason. While a session runs, `enhance_net_locked`
already locks every mod row ("Can't change during an online session").

## Decisions

### D1 The rule: the flags decide, the process holds

`xbox_mod_net_holds_off(flags)` is 1 when a table entry has neither
`XBOX_MOD_LOCKSTEP_SAFE` nor `XBOX_MOD_HIDDEN`. In a run that asks for a
session, each such mod gets `s_net_off[i]`:

- 2 when it would have run (its init rule said init). It is named to the
  player.
- 1 when it was off anyway (by `mods.<id>`, by its enable setting, or
  dormant and waiting for a live switch). It is only locked.

The mod is not inited: its init rule goes to 0, exactly as for
`mods.<id> = false`. Nothing it registers (hooks, frame callbacks, filters,
HUD tables, actions) exists in that process, so a mod that cannot switch
off live is covered as well. `s_want` and the descriptor's settings keep
the config's values. The process writes no key: the next normal start reads
the same file and runs the mods as before.

Hidden mods are the game's own glue and run whatever their key says (v16).
Holding one off could break the game. A hidden mod without the flag
therefore still refuses the session at the handshake (`unsafe_mod`, now
reachable only for that case). BLiNX 2's only hidden mod, `lod_far`, is
safe.

Failed mods (a refused descriptor) stay failed. Their `failed` line is the
same on both peers of one build.

### D2 Asked before the inits

`enhance_net_asked()` resolves the session as `enhance_net_configure`
does, without logs or toasts: `RECOMP_NET` (a parse error means no session),
else `net.mode` with `net.peer` for join, and no session when `occ_bool=0`.
Both share one helper (`asked_role`), so the mods' answer and the session's
answer cannot drift apart. The `net.*` env rows are bound inside the
helper. Binding is idempotent, so `enhance_net_configure` binding them
again changes nothing.

`xbox_mod_init_describe` (the descriptor dump) does not ask: it describes
the player's config.

Scripted sessions (`net.mode` in the config, `RECOMP_NET` from a harness)
follow the same rule, because they come through the same question.

### D3 Telling the player

- Log: `[MOD] <id>: off for this netplay session (not lockstep-safe; the
  config is unchanged)` per named mod at init. Then
  `[NET] switched off for the session: <ids> (...)` from
  `enhance_net_configure`, after the session lines. A descriptor mod whose
  switch was on prints `[ENHANCE] <key>=off (held off by the netplay
  session)`, as `mods.<id> = false` does with its key.
- Toast: `Netplay: switched off for the session: <ids> (not co-op safe)`,
  8 s, from `net_boot`. It is not raised at init: a toast pushed before
  the overlay is armed is only its log line.
- Mods page: the row reads Off (`xbox_mod_switched` is 0 for a held mod),
  its hint reads "off online", the state text and every slot of the mod
  (toggle, settings on its page) give the reason "Off for the online session
  (not co-op safe)". This holds for the whole process, waiting and after a
  failed handshake too: the process is the session's. A change is refused
  with that reason, and Reset skips locked slots as it already does.
- API: `xbox_mod_set_enabled` and `xbox_mod_setting_set` change nothing for
  a held mod, so an action or a script cannot write the key either.

### D4 The handshake does not trip on them

`enhance_net_info` sends a held mod as `~mod.<id>=off for the session`,
with no version or setting lines. `net_info_diff` skips `~` lines. Both
peers of one build hold the same set (same table, same flags), and the
build id is compared anyway. Every other mod line is unchanged, so the
lockstep-safe mods' settings that touch guest state still refuse on a
mismatch. `net_session.c` is not touched (the LAN discovery change,
The tracker item, works there).

### D5 BLiNX 2: no flag changes

The orchestrator asked to justify any cat change. None is made:

- Safe and flagged: `glow`, `lod`, `lod_far` (hidden), `hud`, `walls`,
  `collision`, `fdm`, `speed`. These match coop-p1-lockstep D9.
- Not flagged: `camera.free` (local input drives a guest camera poke),
  `crystals`, `entities` and `shop` (interactive pokes and menus),
  `stage_edit` (local edits placed into the guest), `debug_menu` (guest
  pokes from local input). Nothing shows that any of them keeps two games
  in step, so none is marked safe. `player_warp`, listed in D9, is not in
  the table today.

## Risks

- A player who wants `camera.free` in a session cannot have it. That is
  the point: a free camera parts the two games.
- A third-party package mod without the flag is held off in a session too.
  It is off by default anyway (v14).
