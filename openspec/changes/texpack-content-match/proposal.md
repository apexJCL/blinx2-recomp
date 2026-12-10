# Texture packs keyed by level 0: packs from the disc alone

## Why

A pack entry is keyed by `nv2a_tex_hash` over every level the stage binds
(texture-pack.md, "Key"). A pack built from the game's files alone therefore
matches only an upload whose whole chain has the file's bytes. BLiNX 1 shows
that this is rarely the case. Its pack needed 39 per-stage dump runs, and 603
world textures were known only from those dumps.

The spike classified all of them against the decoded game files
(`runs/ITEM-texmatch/REPORT.md`):

- 602 of the 603 have a level 0 identical, texel for texel, to a game file's
  level 0. The game's load changes only the small levels:
  - 381 have every level with a side under 4 re-encoded;
  - 212 have the levels the file lacks generated (a one-level file gets a
    whole chain; a chain that stops at 4x4 gets its last levels);
  - 9 decode alike at every level, but their bytes differ under 4x4.
- 1 is a font atlas the game builds at run time.
- None comes from a resize, a palette change or a format change.

The draw also decides the key. The HUD binds the same texture with
`MAX_LOD 0`, so the runtime hashes level 0 alone. That is why 434 of the 436
textures the inventory did join match by their one-level prefix, and only 2
by the file's whole chain.

So the full hash and the files disagree in the levels that matter least,
and level 0 always agrees. If the runtime falls back to a hash of level 0
alone, a pack keyed by each file's level 0 matches all 602, and all 161
early per-stage misses (rd21, rd51, rd81), with no dump. Pre-baking every
mip prefix (the other candidate) matches only the 68 trimmed misses and none
of the 603: the re-encoded small levels cannot be reproduced without the
game's encoder.

## What changes

- **Toolkit, lookup.** `nv2a_stage_pack_find` tries the exact hash, then the
  recolour entry, then, for a swizzled or DXT upload of more than one level
  that is not a cube, the stage hash of level 0's bytes alone
  (`nv2a_tex_extent(..., 1)`, palette folded as for the full hash). The
  same aspect rule applies. The work runs only on an exact miss at upload,
  never on a texture-cache hit. A one-level upload already has this key as
  its full hash. `RECOMP_DEBUG=tex_pack_exact` turns the fallback off for
  A/B. The 600-flip hit line and `nv2a_stats` count level-0 hits apart from
  exact hits. The pack format is unchanged: a level-0 key is an ordinary
  entry hash.
- **Toolkit, dump.** The `.json` sidecar of a swizzled or DXT texture with
  more than one level gains `top_hash`: the key the fallback computes. An
  inventory can then join a dump to its file exactly, as `plane_hash` does
  for P8 planes.
- **CLI, inventory and pack.** Each file candidate gets a `top` key: its
  one-level prefix hash, which the inventory already computes. A file
  entry is keyed in the pack by `top`. A dump joins a file by its full
  hash, then by `top_hash`, then, for dumps without it, by decoded level 0
  (`by: top`). The 603 thereby get names, so name rules replace the
  config's `hash:` rules. Two files that share a level 0 but differ in
  treatment are reported in the build record, and one is chosen
  deterministically.
- **Docs.** texture-pack.md (Key, lookup order, the fallback's cost and
  rules), texture-dump.md (`top_hash`), the CLI's texture-pack.md and
  commands.md (the inventory's `top` join), and cat's env.md
  (`tex_pack_exact`).

## Not in scope

- A key over decoded texels (format conversion, DXT re-encode of level 0):
  no such case in BLiNX 1, BLiNX 2 or Auto Modellista (design D10).
- Burnout 3 (the user, 2026-12-04: BLiNX 1, BLiNX 2 and AM only).
- Resized NPOT files (the 26 `unhashed`; 1 seen in the dumps, a bilinear
  372x380 to 512x512): a bit-exact copy of the game's filter is needed. Dumps
  stay the route for these.
- Textures the game builds at run time (font atlases, procedural bump
  noise): the host-image hook is the route.
- Swapping the game's files: ruled out.
