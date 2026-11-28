# One in-game menu setup for every game

## Why

Every game ships the in-game menu, but each game wrote its own setup in
`packaging/config.default.toml`, and the copies drifted.
BLiNX 2, BLiNX 1 and JSRF opened the menu with Back+L3 held 0.4 s and gave
F3 to the stats strip. Burnout 3 had Back+L3 but no F3. Auto Modellista and
QRS had neither. SSX 3 had no `[menu]` table, so its menu was off. The docs
of Auto Modellista, QRS and SSX 3 already said Back+L3 opens the menu. On
the Steam Deck and under Proton the host takes Guide, so in those games
there was no pad way into the menu.

## What changes

- **Toolkit.** `menu.open` defaults to F10, Guide+A, paddle1 and
  `back+left_thumb@400`, and `overlay.stats` defaults to F3 (it had no
  default). `menu.enabled` stays off in code (the opt-in rule): a game turns
  it on in its shipped file.
- **CLI template.** `templates/new-game/packaging/config.default.toml`
  carries the canonical `[menu]` block (the comment and `enabled = true`)
  and an `[input.actions]` block with both lines written out.
- **CLI doctor.** Under `defaults:`, `xbr doctor` warns (`menu:`) when a
  game turns the menu off by leaving it out, lacks a source that the
  toolkit beside it does not cover either, drops a template binding in an
  override, or words the menu comments differently from the template.
- **Games.** All seven active games (BLiNX 2, BLiNX 1, Auto Modellista,
  Burnout 3, JSRF, SSX 3, QRS) ship the template's lines word for word.
  Spartan is parked and left alone.

## Impact

Stock behaviour is unchanged. A closed menu changes no frame. Goldens run
with `RECOMP_CONFIG=none` or `RECOMP_MENU=0`. With the menu off, the
Back+L3 pair still reaches the game only while nothing else arms the
actions hook; the stats strip on at start (`overlay.stats = true`) or a
mod's key arms it, and then the pair is masked and shows a "Menu is off"
toast. A lone Back or L3 press always reaches the game, and so does the
first of the two until the second is down; while both are down the game
sees neither. No in-play use of Back+L3 was found in the configs and docs
of Auto Modellista, SSX 3 and QRS; it was not checked in play. A mod
control can no longer bind Back+L3, because menu.open owns it. That was
already true in the games that carried the line.
