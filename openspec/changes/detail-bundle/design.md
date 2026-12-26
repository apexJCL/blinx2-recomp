## Context

The tracker item (`lod-scale`) made the `lod` mod rewrite thresholds 1..4 of the
detail table at `0x450B08` so character detail follows the render scale; it
left the game's split-screen factors alone. The Hor+ layer widens the main
view's side planes in the `sub_0003B180` wrapper (`src/recomp_manual.c`,
free-camera D6). The tracker item's review (`notes/ITEM/findings.md`) named the
split-screen cuts and their coupling to logic. This change follows the
user's decisions of 2026-12-23 (trail).

## Goals / Non-Goals

**Goals:** split screen draws like single player when the player already
runs above stock; one menu entry; detail, draw distance and side planes
derived from the same inputs; game logic and stock unchanged.

**Non-Goals:** a logic-changing mode (writing `cam_far`, `cam_far_cull`);
BLiNX 1 and Auto Modellista (follow-ups); netplay code. (The
first version also left the level cap of scene 10 alone, read as applying
only to three or four views; it applies from two, see D6.)

## Decisions

### D1. One visible mod and one hidden part, no toolkit bundle

The toolkit's mod API v16 already covers a bundle: a hidden mod
(`XBOX_MOD_HIDDEN`) runs as game glue with no menu row, and
`api->setting` reads any registered descriptor. So the bundle is:

| Part | Where | Switch |
|---|---|---|
| Character detail (single player) | `lod` mod, table writes | `mods."lod.enable"` (menu) |
| Split-screen detail | same table writes | render.scale and display.aspect |
| Split-screen draw distance | `lod_far` hook on `sub_0003B2D0` | render.scale and display.aspect |
| Split views' side planes | same hook | display.aspect |
| Main view's side planes | `sub_0003B180` wrapper (existing) | display.aspect |

All of them take their values from `src/lod_table.c` (`lod_split_restore`,
`lod_split_factor`, `lod_side_scale`, `lod_far_limit`), so they stay
consistent. The automatic parts are in a hidden mod because a mod's hooks
run only while the mod is on, and the `lod` switch defaults off; and because
an off descriptor mod is not inited at all when the menu is disabled
(`menu.enabled = false`, the goldens' `RECOMP_MENU=0`), while a hidden mod
always is. `lod_far` therefore runs the bundle's frame (the only writer of
the table, `bundle_frame`), reading the `lod` switch from the shared state
`lod`'s init and `on_enable` set; `lod`'s own init registers the frame only
in a build without the hidden part (mod API before v16), as before.

A generic toolkit "bundle" (one descriptor over several parts) is not needed
for BLiNX 2. It may help when BLiNX 1 (hor-cull) and Auto Modellista (draw
distance) get the same trio; that is a follow-up, decided then.

### D2. The restore fraction

`restore = 0` unless the render scale is above 1 and `display.aspect` is
wider than 4:3; then `min(1, scale - 1)`. A split view is half the frame's
height: at scale `s` it has `240 s` rows against the console's single view's
480, so from 2x every split view has at least the pixels the game's
single-player detail and distance were made for, and its cuts for the small
view go entirely. The render scale is an integer today, so the fraction is 0
or 1; the formula keeps a fractional scale meaningful. The aspect is the
gate (the user's rule) and drives the side planes (D4).

Detail: thresholds 1..4 become `stock * factor^restore / (s_lod * d_lod)`,
`factor` the game's split factor read from its rdata (0.6, or 0.45 in scene
10 with three or four views), `s_lod` and `d_lod` the `lod` switch's scale
and distance (1 and 1 while it is off). With `restore` 1 a character reaches
each level exactly where single player at the same settings does (the
game's radius is `0.6 r`, and `0.6 r > 0.6 t` iff `r > t`). Threshold 0
stays 8, so the level-0 decision, the one the off-screen counter reads, sees
the game's own scaled radius.

The view count is worked out as `stage_render` does (0x67EF9-0x67F1E): 1
when `[0xB8BBAC]` or `[0xEC4B6C]` is set, else the player count
`[0xAE7408]`. The mod frame runs outside `stage_render`, where
`[0x4B2728]` and `[0xAF0EE0]` may hold another pass's 1 (seen in the first
A/B run: the split state flickered off).

### D3. Draw distance: the draw path only

`sub_0003B2D0` has two callers:

- `sub_0003B5C0` (call at 0x3B70C, return 0x3B711): the world x view
  compose for `nj_draw_model` (98 callers) and the skinned draw at
  0xBAD0E. `nj_draw_model` returns the visibility, but 95 of its call
  sites discard `eax` and the other three are draw callbacks reached only by
  pointer (`sub_00284F80`, `sub_00290930`, `sub_002915F0`). The visible
  branch calls `sub_00037DA0`, which picks lights for the draw
  (`gfx_light_count_visible`). Render only.
- `sub_0003B750` (return 0x3B7E2), whose results the update phase stores at
  +0x2B4 for the off-screen counter: logic. Untouched.

The hook (pre, `XBOX_MOD_HOOK_MAY_SKIP`) returns at once unless the return
address is 0x3B711 and the far test is on and to be lifted, or the split
side planes are to be widened. Then it computes the test in C
(`lod_cull_test`: near, far limit, the four planes, the game's comparisons)
and skips the body. The far limit is `cam_far + restore * (3500 - cam_far)`
below a restore of 1 and no far test at 1, as single player (the
projection's far plane, `[0x9FD95C]`, still clips). `cam_far`,
`cam_far_cull`, `sub_0003B5C0` and `sub_0003B750` are never written or
wrapped; the dome follows the far limit through its scale call only (D3a).

Open trace items from the review:

- `sub_000E61A0` and `sub_000E7950` (stage passes) toggle `cam_far_cull`
  per draw group and restore it from `[0xAAF408]`; they only change whether
  the draw test runs, which the hook reads at each call. `sub_000E47A0`
  reads the view count (`[0xAF0EE0]`, 16 reads) and neither `cam_far` nor
  `cam_far_cull`; the bundle writes neither the count nor the globals, so
  its view-count branches (some with `rand_002D4FF2` calls) are as stock.
  No change needed in any of the three.
- Versus (team mode 3): `sub_0003B5C0` also has its own spherical far test
  (0x3B674-0x3B6AF) before it calls `sub_0003B2D0`. Lifting it would need a
  write of `cam_far` around the call or a rewrite of the function; both are
  outside the user's render-only rule as stated, so VS keeps that cut
  (follow-up).
- `sub_0003B3A0` (the sprite and flare cull, code 6 past `cam_far`) is not
  lifted. Its one caller, `sub_00040BF0` (reached from `sub_0015C4A0`, the
  effect and flare pass), skips the sprite on any non-zero code. Lifting it
  would add flares and billboards past 400 in split screen, and the flares'
  occlusion queries feed the game's flare fade in guest RAM: more game-read
  state changed for small sprites that sit against the moved dome anyway.
  The model draw path (`sub_0003B2D0`) carries the scenery; the sprites stay
  at the game's split-screen distance (follow-up if a stage shows a gap).

### D3a. The dome follows the far limit (decided 2026-12-24)

The A/B at the lighthouse view (2x 16:9, deterministic) showed almost no
change from D3 alone: 157 px differ while batches per flip rise 39%. Two
debug-only probes (removed before commit) found why:

- With the lift on, about 10% of the draw-path model tests now pass on
  models with z in 420-860 (beyond the 400 `cam_far`): they are drawn.
- `sub_000E58D0` draws the split-screen sky dome scaled by
  `cam_far * [0x3DF434] * [0x3DFE8C]` (0.0025 * 1.333) around the camera
  (0xE5A27, `sub_0003FF50`). At 400 the dome sits about 400 units out and
  depth-occludes every model past it. A probe that let the dome see 3500
  while the lift was on showed the lighthouse island and the far cliff in
  both views; nothing else changed in the frame.
- The logic test in `sub_0003B750` (untouched) far-culls only small
  entities (radius at most 10.6, from `stage_render` 0x681B9 and
  `ent_item_draw` 0x91853); stage geometry does not pass through it.

So restoring the distant scenery needs the dome to follow the far limit.
Measured on the same frames, the lift alone cost 8425 to 10122 batches a
flip (+20%) and changed no frame by more than a pixel.

Decision (the user, 2026-12-24): a render-only pre hook on the dome's scale
call joins the auto bundle, and the lift with it. `sub_0003FF50` (nj_scale:
edx the matrix or 0 for the current one, then sx, sy, sz on the stack; 281
callers) gets a pre that returns at once unless the return address is
0xE5A4B, the restore is above 0 and `cam_far_cull` is set (as the lift).
Then it multiplies the call's sx and sz argument slots by
`lod_dome_scale = (cam_far + restore * (0.98 * 3500 - cam_far)) / cam_far`
(just inside the projection's far plane at a restore of 1, so depth
precision there never clips or flickers it; sy stays 1, as the game passes
it, so the dome flattens about 8.6x at 2x). It writes only those caller-pushed argument slots, which no other code
reads, so `cam_far`, `cam_far_cull` and game logic are untouched. The lift
runs only when that slot is hooked, so it never draws behind the dome.

**Per view, only where the dome draws.** On interiors (2-1's temple, 3-1's
cave) no dome is in view and the lift only drew geometry behind walls: 3-1
cost +75% batches and -40% deterministic flips. `sub_000E58D0` is the
per-view stage draw; it reaches the dome call only on the stages that have
one (`stage_current` 0, 3, 5, 0xF, 0x11, 0x12, 0x28) and only with more than
one view. So the dome pre sets a bit for the current view (`[0xAE73B8]`,
which `stage_render` sets around each view's pass), the mod frame rolls the
bits over (`s_dome_now` into `s_dome_last`), and the draw-path pre lifts
only when that view's bit is set in either (`lod_lift_view`). Order: the
stage pass `sub_000E7950` (0xE596C) draws a view's groups *before* that
view's dome call (0xE5A4B), so those groups use the previous frame's bit;
models drawn later in the pass see this frame's. The first frame of a stage
therefore keeps the stock cull for the stage groups, and a frame where the
dome stops drawing lifts once more: neither shows. The split-screen detail
(D2) and the side planes (D4) stay on in interiors: they are cheap and add
detail there. The log shows the two-frame union on change: `[MOD lod]
split dome in views 0x3`.
`RECOMP_DEBUG=lod_split=off` turns both off with the rest of the bundle.

### D4. Side planes for the split views

The split views' build passes `h/w = 240/640` to `sub_0003B180`; the
wrapper widens only the main view's `-0.75`, so with Hor+ the split views
were culled at their 4:3 edges while the layer pads the whole frame. The
game's planes at `0xA0019C` also feed `sub_0003B750` (logic), so they stay;
the hook widens the copies it tests for the draw path: a plane through the
eye holding the edge `(hx, 0, zf)` has the normal `(zf, 0, -hx)`, so the
z component of each horizontal normal is scaled by `A / (4/3)` and the
normal made unit again. The wrapper records each build's argument
(`lod_note_cull_arg`), and the hook widens only while the split views'
`-0.375` is current (shadow and square targets keep theirs). The factor
comes from `display.aspect` alone, as the main view's Hor+ planes do, but
the widening is part of the bundle and follows its gate: only with a
restore above 0 (above 1x and wider than 4:3) and never under
`lod_split=off`. At 1x on a wide screen split screen therefore keeps its
4:3 side planes, so the Hor+ padding at its edges can show pop-in: that is
the user's rule (2026-12-23: the bundle turns on only above 1x and wider
than 4:3), and a 1x-wide widening could become a separate opt-in later.
(The main view's existing widening, from before this change, does reach
`sub_0003B750`; unchanged here, noted.)

### D5. Online co-op

The bundle writes no game variable it means the game to act on, but it is
not invisible to game state, so co-op must treat it as part of the lockstep
input:

- it changes what is drawn (more models, finer levels, a larger dome), and
  the game reads occlusion results back from guest RAM (the sun and lens
  flare fades). Counts change, and visible/hidden can flip too: the sun
  flare against the moved dome, a far model that now covers it;
- it writes the LOD table in guest .data at `0x450B08`, which a state hash
  sees.

So locking `render.scale`, `display.aspect` and the three `lod` keys equal
on every peer is **required for sync**, not only for an identical look: the
co-op session must force the bundle's inputs equal (and `RECOMP_DEBUG=
lod_split` unset, or equal) before the first frame. The effective values are
pure functions of those settings plus game state all peers share:

- `restore` from `render.scale` (the scale drawn; the device may fit it
  lower) and `display.aspect`;
- the split factor and the view count from guest memory (the same on both);
- the side factor from `display.aspect`;
- the single-player detail from `mods."lod.enable"`, `follow_scale` and
  `distance`.

With those locked, the bundle acts identically on every peer and the
occlusion results it changes change the same way everywhere (given the
co-op rule that occlusion reports are visible/hidden only). The Mac state
hash A/B (tasks 3.4) shows what differs between off and auto. No netplay
code in this change.

**Per-player render scale (coop-p1 D15).** The level-affecting
parts of the bundle, D2's thresholds and D6's lifted cap, change guest
state well beyond the table: the stored levels, `sub_00193CF0`'s per-player
state, the node matrices, the effects spawned at them and the hand point
that aims shots and the vacuum (D6). Declaring the table render-only
(`state_exclude(0x450B08)`) is not enough, and neither is decoupling the
level drawn from the level stored: the same skeleton build that draws the
model makes the shot origin. Before peers may run different scales, a
netplay session must force those parts canonical (the same thresholds and
cap on every peer, whatever the local scale).

### D6. The split-screen level cap (issue #14 follow-up, 2026-12-24)

After v2026.12.3 the reporter saw the draw distance fixed but the cats
still below single-player detail: no whiskers, plainer gloves and shoes, no
shadow, even with the camera close. `gfx_lod_select` caps the level after
the table lookup (0x19A412-0x19A44C): in scene 10 with two to four views
the cap is 3, or 4 in versus (team mode 3) unless `[0xEB3BF4]` is 6 or 7.
Every split-screen stage runs in scene 10 (a probe logged scene 10, team
mode 0 on 1-1 co-op), and the top levels (4, and 5 past the last
threshold) carry the whiskers, the finer hands and feet and the shadow. The
threshold writes of D2 move where levels 1..3 start but cannot get past the
cap. The first version read the cap as applying only to three or four
views; the code applies it from two (`cmp ecx, 2; je` straight to the cap,
skipping only the 0.75 factor).

The split views keep the single-player vertical field of view (a probe:
`P11` 2.08 in both, `P00` 0.78 in split screen against 1.56), so the
game's radius, `r * P11 / z * 240`, is what single player measures at the
same distance; only the 0.6 factor and the cap differ. D2 takes the factor
back, so lifting the cap gives single-player detail at the same settings.

Decision: a post hook on `gfx_lod_select` (a new hook slot, no skip, no
float) joins the bundle, on the same gate (`restore > 0`). When the game
returned exactly its cap, the hook reads the radius the game looked up from
its frame (`lod_radius_slot`: the entry esp less the pushed ebp, aligned
to 16, then 4 bytes below; the radius after the split factors) and the
table as it is in guest memory, redoes the game's lookup under the game's
cap, and only if that matches `eax` looks it up again under
`lod_lifted_cap = cap + floor(restore * (5 - cap))` and returns the higher
level. The cap comes from the game's own inputs, the view count it reads
(`[0x4B2728]`), scene, team mode and `[0xEB3BF4]`. The self-check is weak:
a wrong slot that still holds a float at or above the cap's threshold
passes it, so it only catches a slot holding less. The real guard on the
frame layout is the gen test (`test_gen_keeps_the_hooked_calls`), which
pins the frame lines of `sub_0019A2C0_gen` and the hook slot; a mismatch
still stops the lift for the run with one log line.
The log shows `[MOD lod] split level cap 3 lifted to 5 (restore 1)` the
first time.

What reads the level. It is stored as the highest of the frame's calls
in the entity's `+0x2B4` by every caller, logic ones included; player 0's
entity has it at `0xCD26F4` and player 1's at `0xCD3324` (records
0xC30 apart from 0xCD2440; `0xCD3F54` is slot 2, which `sub_001C2610`
writes). Its readers:
- `ent_offscreen_logic` (`sub_00143F80`): compares it with 0 only;
- `ent_character_draw` and `sub_00176150_gen` (`ent_player_update`): the
  `>= 2` and `>= 3` gates before `sub_001BBF20`, `>= 3` together with
  `+0x2B5`, and the level passed to `sub_00193CF0`, the model and skeleton
  build;
- the level stored to `0x3F33F8`, read by `sub_0003D440` at 0x3D484.
Only levels the cap held (3 or 4) are raised, so zero stays zero and the
off-screen counter sees the game's values, as with D2's threshold writes.

What a higher level writes downstream: `sub_00193CF0`'s per-player state
(`0xCEEDC8 + i * 0x5BE0`), the node matrices (`0xD8BEA0 + i * 0x24C0`,
64 bytes a node), draw scratch (`0x9FDxxx`, `0xA00210` on), the list at
`0xE815BC` and the push buffer. The node matrices are also read outside the
draw (tasks 6.5): `sub_00051BA0` points effect emitters (the `.eff`
records under `[0xADBBE8]`, `+0x48`) at them; `sub_001759D0` spawns
effects at nodes 61 and 84; `ent_player_gun_fire` (`sub_001A0260`) reads
node 30, `ent_player_update` node 0, `sub_001A47C0` nodes 0 and 10,
`sub_001A22D0` node 38, and `ent_player_update` writes a point on node 58
(the hand) into the player record at `+0x1B0..+0x1B8`, with a unit axis at
`+0x1BC..+0x1C4`.

That hand point is gameplay, and the lift changes it on purpose. Readers:
- `ent_player_gun_fire` (`sub_001A0260`): the aim from `+0x1B0` to the
  target (0x1A02BF), the shot's origin through `sub_00079D80(&+0x1B0)`
  (0x1A0DE5, into the projectile's `+0x14`/`+0x48` in the item pool
  0xB22E68) and its direction from `+0x1BC` (0x1A0FDC); the tails
  `sub_0019FF66` and `sub_001A00FF` pass both too;
- the vacuum hold logic `sub_0001B050`: the point `+0x1B0 + k * +0x1BC`
  feeds a radius-7 sphere query (`sub_0019D8E0`) over the entity array,
  which gates the held object's timer `+0x74` and state `+0x8C`/`+0xB4`;
- render only: `ent_player_update` at 0x18B39D (beam bytes `+0x5B`/`+0x5C`),
  the item draw `sub_00086A80` (the beam), and the 16-entry ring at 0xD28C08
  (0x30C0 per entity), the afterimages `sub_00190BE0` draws; nothing copies
  it back into a record.

Decided (the user, 2026-12-24): with the lift on, split-screen shots and the
vacuum use the higher-detail hand point, as single player does at every
scale. It is a deliberate gameplay effect, locked to the settings: it runs
only at a render scale above 1x on a wide screen, and `lod_far` stays
`CAT_MOD_LOCKSTEP_SAFE` because both peers of a session must match
`render.scale` and `display.aspect` (coop-p1 D9), so they compute the same
point. Measured (tasks 6.5): the point moves up to about 2 units, under a
sixth of a cat (about 13 units tall), and the axis up to 24 degrees.
Movement and the item pool matched in both A/B replays, but neither proved a
shot was fired, so a changed shot is possible, not yet seen. The tracker item must
force the canonical level (D5).

`RECOMP_DEBUG=lod_split=off` turns it off with the rest of the bundle, and
nothing runs at 1x, at 4:3 or in single player. For online co-op (D5) the
lift is a pure function of the same locked inputs.

## Risks / Trade-offs

- **Cost.** Full draw distance in two views draws more: measured in the A/B
  (tasks 3.3). The player opted into the cost by raising the scale.
- **Fog and the dome.** Split screen keeps its own fog; the dome is moved
  out to the far limit (D3a), so far scenery draws inside the sky as in
  single player. At a restore of 1 the dome sits at the projection's far
  plane, as the debug probe showed working.
- **Threshold order.** A threshold 1 below threshold 0 (8) makes level 1
  unreachable rather than breaking the lookup: the first threshold above
  the radius still wins, and level 0 is decided by threshold 0 alone.
- **Hook cost.** One hook dispatch per `sub_0003B2D0` call in every run; the
  pre returns after one load unless split screen needs it.
