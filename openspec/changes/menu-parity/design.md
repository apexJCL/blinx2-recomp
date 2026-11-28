# Design

## D1. The toolkit owns the sources, the games still write them out

Games build against the public toolkit pin, which moves only at push rounds.
If a game dropped its explicit `menu.open` line now, a build on the pinned
toolkit would lose Back+L3. So every game keeps the explicit lines,
identical to the template, and the template comment says they repeat the
toolkit's defaults for older toolkits. Once every pin is past this change,
a game may drop the lines. Doctor accepts a missing line when the toolkit
beside it covers it.

## D2. Back+L3 is a guest chord, held

Back and L3 are game inputs, so the chord follows rule 1 of the actions
layer: it needs a hold of at least 200 ms; we use 400 ms, the value games
already shipped. Until both buttons are down, each one reaches the game.
From the moment both are down, the game sees neither, until each is let
go (rule 3); held 0.4 s, they open the menu. No in-play use of Back+L3
was found in the configs and docs of Auto Modellista, SSX 3 and QRS
(their docs already name it as the menu's chord); it was not checked in
play. BLiNX 2's free camera uses Back+R3.

## D3. F3 for the stats strip

F3 is unused in every game's config and source code. F1, F2 and F5 belong
to padrec, F10 to the menu.

## D4. The menu stays off in code

The toolkit's `menu.enabled` default stays `false` (opt-in rule; scripted
runs and `RECOMP_CONFIG=none` stay stock). Doctor's PORT row,
`menu.enabled = (true, false)`, already treats `true` as the shipped
choice. The new warning makes a missing `[menu]` visible.

## D5. Comment text is part of the parity

Players read the shipped file, so doctor compares the comments of
`[menu] enabled`, the `[input.actions]` header, `menu.open` and
`overlay.stats` with the template. It compares the words only, so column
alignment doesn't count. A game-specific note belongs in the file header.
