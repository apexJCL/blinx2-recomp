# Design: level-0 keys

## D1. Fallback key = the stage hash of level 0 alone

The key is `nv2a_stage_hash(mem, t, nv2a_tex_extent(color, w, h, pitch, 1))`.
It is the same function and seed as the full hash, so:

- a one-level upload's full hash is already its level-0 key, and needs no
  second lookup;
- the CLI already computes this key for every file: the inventory's first
  `prefixes` entry (`_prefix_hashes`);
- no decoder enters the key. A decoded-texel key would make the CLI match
  the runtime's decoder bit for bit. The spike's numpy decoder does (433 of
  433 joined dumps), but a byte key needs no such contract.

Rejected: a separate index or a pack flag for level-0 entries. The key
space is the one `nv2a_tex_hash` already has. The aspect check in `lookup`
already rejects a same-bytes texture of another shape, and a P8 key folds
its palette in the same way.

## D2. When it runs

The fallback runs on an exact miss (after recolour), for a swizzled or DXT
upload with `levels > 1` that is not a cube. Linear, YUV and render-target
binds never reach it. Its cost is one `nv2a_tex_hash` over level 0, at
most 3/4 of the bytes the full hash has just read, plus one binary search.
At about 30 GB/s on the Mac, warm, that is about 1 µs for a 256x256 DXT1
and about 17 µs for a 512 KB level 0. The guest decode that a miss pays
anyway costs far more. It runs only at upload, and the texture caches stay
keyed by the full hash, so a cached texture never pays it again. With no
pack loaded, nothing runs.

No negative cache in the first cut. Repeat misses of one hash come only
after a cache eviction or a generation bump, and they then pay a decode
that dwarfs the hash. Add one only if `pb_cost` shows otherwise.

## D3. Exact wins

The order is: the exact entry, the recolour entry, then the level-0 entry.
An unnamed dump entry (no file joined) keeps its dumped full hash and wins
over a file's level-0 entry, so an owner who dumped a stage and edited one
texture still gets that edit. A dump entry joined to a file takes the file's
level-0 key (D4), as the file's own entry does. An exact entry whose class
is switched off is no miss either: that texture stays stock, never served
from a level-0 entry of a class still on (`nv2a_tex_pack_holds`).

## D4. Pack keys (CLI)

- A file candidate of a swizzled or DXT texture gets `top_key`, its level-0
  hash; a one-level file has it too, since the game may build the chain a
  one-level file lacks. An entry joined to such a file, or not seen, gets
  `top` and is keyed in the pack by it (`build.pack_key`). The full hash is
  not written for it: the fallback finds it, and a second index entry would
  cost 32 bytes for no extra match. It would be needed only on a runtime
  without the fallback, which ships first (D7).
- An unnamed dump entry keeps its dumped hash, and so does an NPOT DXT file
  (the game resizes those, so the dump stays the route).
- Index size: BLiNX 1 2,834 entries from the files and three dumps; BLiNX 2
  8,313 from the files and the attract dump, against 9,364 from its 59
  dump dirs. Pre-baking every prefix would have taken 9,885 keys on BLiNX 1.

## D5. Shared level 0 (the false-match risk)

The fallback merges only textures whose level-0 bytes are equal. Their pack
images would come from the same level 0, so the picture is the same. What
can differ is the treatment (class, upscaler, `edges`, detile, mip blend),
since that comes from names. On BLiNX 1:

- no level-0 key is shared by two files of different shape or different
  texels;
- 40 keys are shared by files with different basenames (for example
  `a_hikari01` and `a_sky02`, `a_tetu01` and `d_tetu01`);
- 6 keys are shared by files with different chains (the only cases where
  the full hash would have kept them apart);
- 24 keys are solid colour (1x1 to 32x32 fills), where any treatment gives
  the same result.

The CLI (`build.key_by_top`) merges the entries that share a key into one,
chosen by rule rank (the first matching rule in config order), then more
levels (a `keep` class keeps its chain), then joined before not seen, then
name, then hash. A key that an entry of the preset the rules skip also holds
(a skip rule, a skip fact, a class off, a language not picked) is not
written at all, since the fallback would serve the skipped texture from it;
the record lists those under `[[dropped_top]]`. BLiNX 1 has none; BLiNX 2
has one: `noicon`, a 16x16 white chain the game binds as a normal map (skip
fact `normal`), shares its level 0 with the one-level `sys_white`, so the
fallback had served a normal-map upload from a world entry. Both stay stock
now (St1-1: 347 hits instead of 350). It lists a key in the build record
(`shared_top`, `[[shared_top]]` with `key`, `chosen` and `names`) only when
it merged entries of different base names (extension and case ignored), so
an archive copy of one file is not reported: BLiNX 1 lists 4, BLiNX 2 9
(armbands of the two teams, the `mis_sub_*` icons of both languages, a
shared cat face), AM none.

A guest texture with no file behind it (a render target written back, a CPU
surface) could hit only if its level 0 equalled a file's level 0 byte for
byte. Its image would then be that file's, which is the same picture.

## D6. Joining dumps by level 0 (CLI)

1. by full hash (as before);
2. by the sidecar's `top_hash` (new dumps), recorded as `by: top`; this also
   runs after a full-hash hit, so a file joined to one dump still meets its
   other chains;
3. for a dump without `top_hash` (older dumps; `_wants_top`: texels, more
   than one level, not a cube, DXT or swizzled, not P8), by decoded level 0
   against the decoded level 0 of the file candidates of the same (w, h,
   format), texel for texel. The decode widens 565 colour as the runtime
   does (`dds.decode_level(.., nv2a=True)`, floor of v*255/31), so the
   comparison is exact: a near match would re-key the entry to a key its
   upload never has and lose the dump's exact hit. A five-block prefilter
   (corners and centre) keeps it cheap. BLiNX 1 joins 626 and BLiNX 2 640
   this way, as with the rounding tolerance.

A joined entry keeps the dump's facts (class from `drawn_2d`, mag, spans).
Its key follows D4. `hash:` rules match an entry's `hash` or its `top`, so
existing rules keep working; name rules reach the entry through its origin.

## D7. Order and compatibility

Ship the toolkit first. A pack keyed by level 0 still works on an older
runtime, but it matches only one-level uploads (HUD, LOD-clamped draws).
That is a partial pack, never a wrong texture. The format version is not
bumped. Packs built today, with dumped full hashes, keep working, and gain
level-0 hits wherever a confirmed one-level prefix entry exists.

## D8. Tests

- Toolkit ctest (`tex_dump`, `test_top`): a one-level exact hit counts no
  level-0 hit; a rebuilt small level hits through the fallback and is
  counted; another aspect misses; a changed level 0 misses;
  `tex_pack_exact` turns it off; the sidecar of a mipped DXT upload has
  `top_hash`, a one-level upload's has none. `enhance_menu`, `overlay`,
  `overlay_theme` and `enhance_text` cover the Pack page and stats rows.
- CLI (`test_enhance_textures.py`): a dump joins its file by `top_hash`; an
  older dump joins by decoded level 0; a resized NPOT DXT still needs a
  dump; name rules reach an entry joined by level 0; entries sharing a key
  keep one and the record lists them; a one-level file names the chain the
  game generates.
- In game: per game, hit counts of a pack built from the files against one
  built from the dumps, `tex_pack_exact` on and off (report).

## D9. Backends

Metal and D3D11 share `nv2a_stage_pack_find`, so they agree by
construction; both print the level-0 count on the 600-flip line. The CPU
rasteriser ignores packs. The GLES backend (`gles/backend`) has no pack
support yet: when it gains one it calls the same helper.

## D10. Per-game classification

Method: the spike's classifier, made generic
(`runs/ITEM-texmatch/classify_game.py`), on each game's dump inventory.

- **BLiNX 1** (spike): 602 of 603 unnamed world textures share level 0
  with a file; the CLI now joins 626 of 652 unnamed by level 0. Left: 22
  YUY2 movies, 1 linear surface, the run-time font atlas, the G8B8 bump
  noise, the NPOT logo.
- **BLiNX 2**: 640 of the 918 unnamed join by level 0 (551 DXT1, 87 DXT3,
  1 DXT5, 1 A8R8G8B8; 638 world, 2 text). 624 keep the file's level count
  with the small levels re-encoded, 16 have levels the file lacks generated.
  The 278 left: 224 P8 world planes (palette variants, served by recolour
  entries keyed by `plane_hash`; 30 of them volatile), 18 YUY2 movies,
  17 G8B8 bump maps, 13 DXT1 and 6 A8R8G8B8 (3 render targets).
  The classifier on those 278 finds no level-0 case missed: the 12 mipped
  DXT1 are costume and shop materials (`h_ft17_*`, `h_o1a_*`, `d_b2_o2a_*`,
  names ending `_cp`/`_cq`) with no file level 0 at all, so the game
  composes them at run time (the tracker item's route); 2 A8R8G8B8 are a resized
  tattoo decal (dumps stay the route, like BLiNX 1's NPOT logo); 1 one-level
  DXT1 is near a file (30 dB), not equal; the G8B8 bump maps and the demo
  logo have no source.
- **Auto Modellista**: every texture is one level P8 (TIM2 in AFS), so the
  fallback never fires. Its 478 unnamed are 444 palette variants of a
  file's index plane (recolour entries), 13 volatile ui planes and 8
  linear. No resize, re-palette or format change affects level 0.

No game showed a format conversion or a level-0 re-encode, so a key over
decoded texels stays out of scope.

## D11. In-game proof (Metal on the Mac)

Hits at the scene's last 600-flip line, pack from the files (plus at most
one or three early dumps) against the pack from every dump; "x1" is
`tex_pack_exact`. BLiNX 1 uses the real split packs (scale 2); BLiNX 2 and
AM use key-equivalent packs (the same picks and keys, 1-texel entries),
since the lookup reads only key and aspect.

| scene | dump pack | files pack | of which level 0 | files, exact only |
|---|---|---|---|---|
| BLiNX 1 rd21 | 219 | 219 | 82 | 137 |
| BLiNX 1 rd51 | 142 | 142 | 39 | 103 |
| BLiNX 1 rd81 | 191 | 191 | 48 | 143 |
| BLiNX 2 St1-1 | 350 | 350 | 153 | 197 |
| BLiNX 2 St4-3 | 214 | 214 | 125 | 89 |
| BLiNX 2 hub | 119 | 118 | 30 | 88 |
| AM course 0 | 115 | 107 | 0 | - |
| AM course 2 | 117 | 109 | 0 | - |

BLiNX 2's hub miss is the resized tattoo decal (D10); AM's 8 per course are
the volatile 256x256 ui planes the game composes, only in dumps. D3D11 on
the PC (native Windows, St1-1, 120 s): 280 hits, 125 by level 0; 155 with
`tex_pack_exact`.

After the review fixes (exact decoded joins, dropped keys), rebuilt from
the same inputs: BLiNX 1 rd21 219 hits, 96 by level 0 (thirty early-dump
entries now keyed by their file's level 0); BLiNX 2 St1-1 347, 151 by
level 0 (the dropped `noicon` key, D5).
