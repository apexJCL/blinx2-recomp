# Design

The format of record is the toolkit's `docs/formats/texture-pack.md`
("Recolour entries (v5)") and `docs/formats/texture-dump.md`. D5 and D6 copy
the parts the tracker item builds on, so the CLI work can start from this page.

## D1. The hash split

`nv2a_stage_hash(mem, t, bytes)` was
`H(index bytes) ^ H(palette, pal_len * 4) * 31` for P8, and `H(bytes)` for
everything else (`H` = `nv2a_tex_hash`, seed `NV2A_TEX_HASH_SEED`). It now
calls two helpers, and the result is unchanged bit for bit:

- `nv2a_stage_plane_hash(mem, t)`: `H` over the bytes
  `nv2a_tex_extent(color, width, height, pitch, levels)` gives from
  `t->offset`, which is the backends' non-cube `bytes`. This is the first term.
- `nv2a_stage_palette_hash(mem, t)`: `H` over `pal_len * 4` bytes at
  `t->palette`.

Caches, the dump's `hash` and exact pack entries keep the full hash. Only
recolour lookups use the plane hash.

## D2. Lookup order

`nv2a_stage_pack_find(mem, t, hash)`, called by both backends' 2D upload:

1. `nv2a_tex_pack_find(hash, w, h)`: an exact entry, never a recolour entry.
2. If there is none, and the stage is P8, not a cube, and
   `nv2a_tex_pack_recolour_count() > 0`:
   `nv2a_tex_pack_find_recolour(plane_hash, w, h)`.

Both steps follow the same kind switches (`textures.world` and the others)
and the same aspect rule. With no recolour entries, step 2 is one branch on a
counter, so a pack-off or v4-pack run computes nothing new.

An exact entry wins because it came from a dump of that very palette, upscaled
from the real colours, which beats any recolour.

## D3. The recolour

`nv2a_stage_pack_texels(mem, t, e)` gives a recolour entry's texels through
`nv2a_tex_pack_recolour(e, mem + t->palette, t->pal_len)`. Every other entry
goes through `nv2a_tex_pack_texels(e)` as before. Per texel, on each
A8R8G8B8 channel, alpha included:

```
out = (pal[i0] * (255 - w) + pal[i1] * w + 127) / 255
```

An index at or past `pal_len` reads magenta `0xFFFF00FF`, like the decode.
The formula is computed exactly without a division: red and blue in one
word, alpha and green in another, each lane's `t / 255` as
`(t + 128 + ((t + 128) >> 8)) >> 8` (checked against the formula for every
byte pair and weight in `tests/tex_pack`). The output buffer belongs to the
pack: it grows to the largest entry recoloured (D4). The backends then
upload from it as from any pack payload.

Cost: one pass per upload of a (plane, palette) the texture cache does not
hold. That is about 1 Mtexel for a 256x256 plane at 4x with mips, a few ms
on one core. The cache is keyed by the full hash, so each part pays it when
its palette first goes up and again whenever the cache evicts that copy or
the generation is bumped; a character change pays it once per part and
palette, not per frame.

Volatile palettes. A plane whose palette the game animates (water, fire, a
flashing HUD) would pay that pass at every change and add one upscaled copy
to the GPU cache per palette. The backends hold one cache slot per texture
(keyed on its offset and palette address), so a short cycle through
palettes the plane has shown before re-uploads at every step too; the
second review found the first version, which counted only palettes missing
from a ring of 16, never flagged an 8-step cycle and un-flagged a 16-step
one while it still played. Each recolour entry now keeps the palette of its
last upload and counts every upload under another one against a flip clock
(`nv2a_tex_pack_flip`, at each flip in `nv2a_pb_exec`). More than 12
changes within 30 flips mark the plane volatile:
`nv2a_tex_pack_find_recolour` returns NULL, the guest texels go up as with
no pack (exact entries still apply), and the generation is bumped so the
copies already recoloured go up again from the guest and an animation never
mixes the two. The flip that ends 60 flips without a change clears it, with
another bump so the still-cached guest copies go up recoloured. Uploads in
the two flips after any bump (pack load, a switch, a plane turning
volatile) re-upload known textures and are not counted. A player picking
colours changes a palette a few times a second at most and stays
recoloured; an animation changes it every frame. The rule is per plane and
uses no game address, so it holds for every game. A sticky distinct-palette
count was rejected: BLiNX 2's character editor legitimately shows a part
under dozens of palettes.

Bump cost. A generation bump re-uploads the whole texture cache, guest
textures included, and pack hits re-read their payload from disk. A fade
that recurs would bump twice per cycle (turning volatile, coming back), so
each return of a plane doubles its quiet time (60, 120, ... up to 1920
flips, `NV2A_TEX_PACK_RECOLOUR_QUIET_MAX`). Invalidating only the plane's
textures would be cheaper per event but needs a per-texture key in both
backends' caches; it is left for when a game shows the cost.

## D4. Residency

`nv2a_tex_pack_release` frees a payload once the GPU copy exists. It skips
recolour entries, because the plane's next palette reads the payload again.
The payload stays under the pack's LRU resident budget like any held payload.

The recolour output buffer (D3) counts in the same resident bytes. It is as
large as the largest entry recoloured (a 2048x1040 entry is 8.1 MiB), so
release frees it when it is past `NV2A_TEX_PACK_RECOLOUR_KEEP` (8 MiB) and
the next recolour allocates it again; below that it is kept, since the next
upload reuses it. Unload frees it. When the backend refuses the recoloured texture
(`tex_alloc` on D3D11, `tex_make` on Metal) it calls release too, so the
buffer never stays held past the threshold on that path.

## D5. Pack v5 contract (for the CLI writer)

- Header: version 5, otherwise as in v3 and v4 (text scale, classes). A
  writer uses v5 **only** when the pack holds a recolour entry. Otherwise it
  stays v3, or v4 for detile marks, so older runtimes still read it.
- Entry flags: `XRTP_FLAG_RECOLOUR = 0x80`. Allowed with any kind and with
  `XRTP_FLAG_DETILE_HEX` on world entries. Never with `XRTP_FLAG_BC3` or
  `XRTP_FLAG_BC1`: the reader refuses the whole file.
- Entry hash: `nv2a_tex_hash` (seed `NV2A_TEX_HASH_SEED`) over the guest
  index bytes, swizzled as in guest memory, every level packed
  (`nv2a_tex_extent`). This is the dump's `plane_hash` (D6). Exact entries in
  the same pack keep the full hash, so one pack holds both. The index stays
  sorted by hash across both kinds.
- Size, levels, kind and aspect follow the usual rules. The aspect must
  equal the guest's.
- Payload: one little-endian u32 per texel, every level (level 0 first, each
  halving, floor, minimum 1). Bits 0-7 `i0`, 8-15 `i1`, 16-23 `w`, 24-31
  zero. As bytes: `i0, i1, w, 0`. That is the same 4 bytes per texel as
  A8R8G8B8, so payload sizes and offsets are computed as for an
  uncompressed entry.
- Each mip level is decomposed on its own (index pairs for its own size),
  never blended from a finer level's colours.
- Test vector (the C tests and the CLI tests share it). Palette `FF000000,
  FFFFFFFF, 80FF0000`. Texels `00 01 00 00`, `00 01 FF 00`, `00 01 80 00`,
  `02 02 40 00`, `00 03 00 00`, `03 00 00 00` recolour to `FF000000`,
  `FFFFFFFF`, `FF808080`, `80FF0000`, `FF000000`, `FFFF00FF`.
- Identity: a 1x entry with `w = 0` and `i0` = the guest index decodes to
  exactly the guest's texels under any palette (tested in `tests/tex_dump`).
- Keep the exact entries a dump confirmed, and add the recolour entry for
  the other palettes. Lookup order (D2) makes this safe.

## D6. Dump sidecar contract

A P8 upload's sidecar JSON (`"palette": true`) gains two keys between
`palette_len` and `wrap_u`:

- `plane_hash`: `"%016llX"` (16 upper-case hex digits, no `0x`, written
  like `hash`), the D1 plane hash. The CLI joins a dump to a
  game file's index plane by this key, and writes recolour entries under it.
- `palette_argb`: one string of `palette_len` x 8 hex digits, `AARRGGBB` per
  entry, entry 0 first (at most 256 entries, 2048 characters). The palette is
  read as the guest held it at upload.

A non-P8 upload never writes either key. Dumps from before this change lack
both, and the CLI must accept that.

With the first dumped texture of each plane the dump also writes
`<plane_hash>.xti`: the `.xtd` header with magic `XRTI` (version 1, the plane
hash at +8, width, height, levels, format, pitch, flags, first flip, data
offset 64, the byte count at +48), then the guest's index bytes exactly as
the plane hash read them (swizzled, every level, `nv2a_tex_extent` bytes).
The CLI checks `tex_hash(bytes) == plane_hash` and unswizzles them itself.

A plane can have sidecars that name its `plane_hash` but no `.xti`, and
The tracker item must handle that (treat the plane as having no indices, so exact
entries only, and say so in the inventory):

- dumps from before this change;
- a reused dump directory: a plane whose address had already reached
  `NV2A_TEX_DUMP_VOLATILE` in the earlier run (listed in `volatile.json`) is
  skipped before the `.xti` write, so a later run into the same directory
  adds none for it.

This keeps the tracker item independent of any build-time pairing of a dump with a
game file (the census). Auto Modellista's planes sit in packed
`.afs` archives, and Burnout 3's player car and 8 other planes have no
palette in any uncompressed file. So the runtime keys (`plane_hash`, the full
hash) and the dump alone must be enough to build entries:

- a plane seen under one palette only (most of Auto Modellista): an exact
  entry from the `.xtd`, as today;
- a plane seen under several palettes, or whose palette the player picks:
  a recolour entry from the `.xti` indices plus one dumped palette to upscale
  under (and the index-as-grey probe), with the other palettes as checks.

The indices cannot be read back from the decoded texels where a palette
repeats a colour (BLiNX 2's glass00 has dozens of `FFFFFFFF` entries).
Pairing with a game file stays an optional source for planes never dumped. The P8 sidecar is about 3 KB, inside the
dump writer's 4096-byte rewrite buffer (`tests/tex_dump` pins it).

## D7. Surfaces

- Log: the pack load lines keep their exact text, because `pack.py` in the
  CLI parses them. An extra line is printed when the count is non-zero:
  `textures.pack: N recolour entries (P8 planes, any palette)` at load, and
  `[ENHANCE] textures.pack live: N recolour entries` on a live reload.
- Menu: the info page shows "Recolour entries" when the count is non-zero.
- No new env key or config key: recolour entries are part of the pack and
  follow its switches (`textures.pack`, kinds).
- Misses (`nv2a_tex_pack_miss`, `RECOMP_TRACE=tex_pack`) stay keyed by the
  full hash. `nv2a_tex_pack_find_recolour` records the full hash it was
  asked for and why it returned NULL, so a P8 texture whose recolour entry
  exists is tagged ` (pack off)`, ` (<kind> off)`, ` (palette volatile)` or
  ` (entry refused)` like an exact entry; the menu's miss list reads the
  same reasons.

## D8. Backends

D3D11 (`tex_upload`) and Metal (`tex_upload_body`) change the same lines: the
find, the texels and the dump call. The CPU rasteriser reads no packs and
only has to keep building. A Metal golden on stock is unchanged by
construction (no pack). It runs at the next release round.
