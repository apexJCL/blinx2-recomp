# Design: CRI ADX detection

## D1. What counts as ADX

`adx.scan` reads the XBE headers (`xbe.headers`: 64 KiB, then up to
`header_size`, capped at 16 MiB) and every section's raw bytes. It reports
the sorted `adxm_[a-z_]+` matches, the sections named `PSGSFD*` or `PSFD*`,
and any section shorter on disk than its header says (scanned as far as it
goes, named in `truncated_sections`). Either kind of evidence is enough:
JSRF links ADX with no Sofdec section, and the Sofdec sections alone mean
ADX since Sofdec plays its audio through it. Only the manager's own prefix counts:
`adxt_` alone does not, nor `PSXSFD`.

Measured on the user's dumps (read only, nothing copied):

| Game | adxm_ strings | Sofdec sections | ADX |
|---|---|---|---|
| BLiNX 2 | adxm_destroy_thrd, adxm_goto_mwidle_border | PSFD_I, PSFD_B, PSFD_P, PSFD00 | yes |
| BLiNX 1 | adxm_goto_mwidle_border | PSGSFD00, _I, _B, _P | yes |
| JSRF | adxm_goto_mwidle_border | none | yes |
| Auto Modellista | adxm_destroy_thrd, adxm_goto_mwidle_border | PSGSFD00, _I, _B, _P | yes |
| KUF | none | none | no |
| SSX 3 | none | none | no |
| Spartan | none | none | no |
| Burnout 3 | none | none | no |

## D2. `new`

The scaffold gains `@ENV_HEADER_LINE@` in `game.toml` and a template patch
that replaces the toolkit `add_subdirectory` line with itself plus
`target_compile_definitions(recomp_env PUBLIC RECOMP_ENV_HAVE_GAME_KEYS)`
and the include dir, the way cat wires its own header. On ADX, `new` writes
the header and `docs/env.md` (the layout check wants an env_doc beside an
env_header), and its summary says so. `finish` reads the toolkit's
`recomp_env.h`: a missing table or a missing `X(GUEST_LOCK, ...)` /
`X(GUEST_SCHED, ...)` row becomes a note, since the build would fail at
that pin.

## D3. `analyze`

`stage_parse` calls `middleware()` after its tools: the scan is not a tool
run, so it stays out of the generation key, and an unreadable XBE is a
line, never a failed analyze. The rows a game has are the `D(KEY,` matches
in its `env_header`, by plain text (a row commented out or under `#if 0`
counts: the game wrote the choice down). The notice prints only when the
game has neither row: a game with either one (`D(GUEST_LOCK, "0")`, or the
lock alone, BLiNX 2's measured choice) has chosen, and is told nothing but
the one-line finding. That is the tracker item's rule: suggest only for a game with
no default of its own, never override its choice. A game that sets the
lock in code (BLiNX 2's `main.c`) has no row, so it gets the notice until
it sets `adx_notice = false`, the opt-out a game records its choice with.

## D4. The notice

The tracker item's text, wrapped at 76 columns under the finding (itself wrapped at
78, so BLiNX 2's 120-column line fits), then a tail naming both rows, the
header to put them in and the opt-out. The test pins the text.

## D6. Reading the sections

Each section is read in 4 MiB pieces, each starting 256 bytes back so a
name split across two is read whole. A corrupt raw size then reads no more
than the file holds; the section is named in `truncated_sections`.

## D5. Existing games

BLiNX 1, BLiNX 2 and JSRF keep their choices (lock off, lock on with sched
off, lock off). Their pinned CLI does not know `adx_notice`; once their
pin moves they print the notice until they set it. That is a follow-up at
the pin move, not part of this change.
