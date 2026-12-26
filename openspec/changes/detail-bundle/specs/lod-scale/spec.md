## ADDED Requirements

### Requirement: Split screen above stock draws like single player
The `lod` mod SHALL be the one menu entry of the detail bundle. With two or
more views (1 when `[0xB8BBAC]` or `[0xEC4B6C]` is set, else the player
count `[0xAE7408]`), a render scale above 1 and `display.aspect` wider than
4:3, the bundle SHALL, whether `mods."lod.enable"` is on or off:
- write thresholds 1..4 as `max(1, lround(stock * f^r / (s * d)))`, `f` the
  game's split factor (`[0x3DF020]`, times `[0x3DEE14]` in scene 10 with
  three or four views), `r = min(1, scale - 1)`, `s` and `d` the lod
  switch's scale and distance (1 and 1 while it is off), never writing
  threshold 0;
- lift the `cam_far` test of `sub_0003B2D0` only on its call from
  `sub_0003B5C0` (return `0x3B711`): no far test at `r = 1`;
- lift the level cap `gfx_lod_select` applies in scene 10 with two to four
  views (3, or 4 in versus) to `cap + floor(r * (5 - cap))`, raising only a
  level the cap held, from the radius and table the game looked up, and
  only when redoing the game's own lookup gives the level it returned;
- while `cam_far_cull` is set, scale the x and z arguments of the sky
  dome's `sub_0003FF50` call from `sub_000E58D0` (return `0xE5A4B`) by
  `(cam_far + r * (0.98 * proj_far - cam_far)) / cam_far`, so the dome sits
  out at the far limit (just inside the projection's far plane at `r = 1`);
  without that hook the
  far test stays the game's.
It SHALL NOT write `cam_far` (`0xA88498`), `cam_far_cull` (`0x881080`) or
the view counts, nor change `sub_0003B750` or `sub_0003B5C0`; it writes
only the dome call's own argument slots.
At render scale 1, at 4:3, or in single player, the table and the draw
culls SHALL be the game's (with the switch off) and nothing is listed.

#### Scenario: Two players at 2x 16:9
- **WHEN** stage 1-1 runs with two players at render scale 2 and
  `display.aspect` 16:9, the lod switch off
- **THEN** the log shows `[MOD lod] views 2: split factor 0.6, restore 1`
  and `thresholds 8/14/29/48/96 (scale 1, distance 1, split x0.600)`,
  `split level cap 3 lifted to 5 (restore 1)`,
  `[ENHANCE] mods=` lists `lod_far`, the cats near the camera show their
  top level (whiskers, finer hands and feet), and the split views draw finer far
  detail, the scenery at their Hor+ edges and the far scenery (the
  lighthouse island, the far cliff) inside the sky

#### Scenario: Stock
- **WHEN** the same route runs at render scale 1 and 4:3
- **THEN** no `[MOD lod]` thresholds line is logged and `lod_far` is not in
  `[ENHANCE] mods=`

#### Scenario: Forced off for A/B
- **WHEN** `RECOMP_DEBUG=lod_split=off` is set
- **THEN** split screen keeps the game's factor, level cap, far cull, dome size and
  4:3 side planes at any scale

### Requirement: Split views get the Hor+ side planes for drawing
With a render scale above 1, `display.aspect` wider than 4:3 and two or
more views (the bundle's gate), the draw path's
model test SHALL use the split views' side planes widened by `A / (4/3)`
while their build (aspect argument -0.375) is current; the planes in guest
memory, read by `sub_0003B750`, SHALL stay the game's.

#### Scenario: Split views at 16:9
- **WHEN** two players run at render scale 2 and 16:9
- **THEN** models in the padded side strips of each view are drawn rather
  than culled at the 4:3 edge

#### Scenario: 1x on a wide screen
- **WHEN** two players run at render scale 1 and 16:9
- **THEN** the split views keep their 4:3 side planes and `lod_far` is not
  listed in `[ENHANCE] mods=`

## Follow-ups (not requirements of this change)

- Steam Deck: one 2-player run at 2x 16:9 (native build) for the frame cost
  on the weakest host.
- Native Windows: the D3D11 stock goldens and the 2-player frame cost (auto
  against `lod_split=off`) at the PC's next Windows boot; this change ran
  them under Proton on the Linux/Proton host.
- BLiNX 1 and Auto Modellista: the same detail, draw-distance and culling
  trio.
- Versus (team mode 3) keeps `sub_0003B5C0`'s own spherical far test, and
  sprites keep `sub_0003B3A0`'s (design D3).
- A 1x-wide split-screen Hor+ widening as a separate opt-in (design D4).
