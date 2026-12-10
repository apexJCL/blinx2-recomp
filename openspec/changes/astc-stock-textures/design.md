# Design

## D1. A slot of its own, in the pack's format

Two shapes were open: a new payload codec inside the HD pack, or a separate
stock-texture cache. The cache is a different thing from an HD pack: the
guest's own texture in another codec, at the guest's size, wanted by every
phone player whatever their HD choices. So it is the pack's format (one
reader, one set of checks, one CLI writer) loaded into a slot of its own:

- `textures.pack`/`textures.edits` answer first (`nv2a_stage_pack_find`);
  the stock slot only on their miss (`nv2a_stage_stock_find`).
- The pack's switches (`textures.world` and the rest, the menu's Pack page)
  belong to the HD pack. Turning the HD world off must still draw the
  world, and the stock texture *is* stock.
- Its hits are counted apart (`nv2a_tex_pack_stock_hits`, `_stock_top_hits`)
  so the pack's trace and Pack page are unchanged.
- It shares the payload read, LRU budget, release and stale check (entry
  `src` 2). `nv2a_tex_pack_unload` now unlinks only its own entries from the
  LRU, so a pack picked or dropped from the menu leaves the cache's held
  payloads (and the resident count) right.

The texture-packs session (format owner) agreed (2026-12-04): v7, bit 9,
no other format work in flight.

## D2. Format v7

Flag bit 9 `XRTP_FLAG_ASTC`, bits 10-12 the footprint (0 4x4, 1 5x5, 2 6x6,
3 8x8). Only square footprints: the GL enums exist for every one, but the
choice the build makes is per texture class and squares cover it. A field
without the flag, an unknown footprint, ASTC with BC1/BC3 or recolour are
refused whole, as every other bad flag is. Payload: per level
`ceil(w/S) * ceil(h/S)` 16-byte blocks, exactly an `.astc` file's body; the
entry's sides need not be whole blocks (ASTC pads). RGBA channel order, so
the GLES texture has no R/B swizzle (the A8R8G8B8 path's `tex_new` keeps it).

## D3. Keys and levels

The CLI keys every file texture as a pack from the files does: the hash of
level 0 (`top_key`), which for a one-level file is its full hash. The
runtime tries the upload's full hash, then level 0's (the same rules as the
HD pack, off under `RECOMP_DEBUG=tex_pack_exact`). An entry serves only an
upload of its exact width and height and at most the guest's level count
(`min(entry, guest)` levels go up), so a level-0 entry carrying the file's
whole chain serves a draw that binds fewer. An entry with fewer levels than
the guest binds is passed over and the texture decoded as stock: a cut
chain would sample a larger level than stock in the distance and alias
(review fix; counted as short chains). Dumps are not needed: BLiNX 1's
626 of 652 mipped DXT textures join by level 0.

Left out: P8 (the cache holds no palette), cube maps, linear textures,
textures whose level 0 the load rebuilds (sides not powers of two), signed
and raw-YUV stages (their texels are post-processed after decode).

## D4. The encoder

Arm's astcenc 5.7.1 (Apache-2.0), pinned per host in `android/pins.json` by
URL, size and sha256 (GitHub's release digests; tag commit recorded),
fetched into `third_party/astcenc-<ver>/` on first use; the runtime never
links it. One process per level (`-cl … -<quality> -j 1 -silent`), a
process pool over textures. Each level is decoded from the file's DXT
blocks with the runtime's rounding (`dds.decode_level(nv2a=True)`) so the
cache encodes what the RGBA path shows. `--check` decodes level 0 back and
records mae and bad% (a channel off by more than 16) per texture.

## D5. Footprints (measured)

BLiNX 1, all file sources, 2725 DXT textures (1131 mipped, 1594 one-level),
RGBA8 decode 364.7 MB over every level; astcenc -medium, level 0 against
the RGBA decode:

| mipped at | flat at | cache | mae mean / worst | bad% mean / worst |
|---|---|---|---|---|
| 4x4 | 4x4 | 91.3 MB | 0.17 / 2.36 | 0.12 / 8.98 |
| 6x6 | 4x4 | 74.1 MB | 0.99 / 7.62 | 1.45 / 40.65 |
| 8x8 | 4x4 | 67.1 MB | 1.71 / 16.49 | 5.05 / 70.83 |

The one-level textures dominate the bytes, so 6x6 on the mipped ones saves
only 19% of the cache for a six-fold error. Defaults: 4x4 for both (D6: the
phone's GPU time does not depend on the footprint).

## D6. Measurement

Phone (Moto Edge 20 Lite, Mali-G57), 2026-12-04, one APK from this branch,
`textures.stock` unset vs the 4x4 cache (runs/astc-packs, profile-settings'
scripts: rd12's opening view from flip 1000, warm program cache):

| settings | flips/s | GPU ms a flip | load flip px_stages | load flip wall |
|---|---|---|---|---|
| 2x, aniso 16, unset | 19.4 | 45.2 | 119.6 ms | 494 ms |
| 2x, aniso 16, cache | 19.4 | 45.3 | 15.9 ms | 345 ms |
| 1x, aniso 16, unset | 24.1 | 25.9 | 116.3 ms | (cold shaders) |
| 1x, aniso 16, cache | 23.9 | 26.0 | 16.7 ms | 345 ms |

- No GPU gain on this Mali. The settings profile already found texture
  sampling a small share of its GPU time (aniso 0 vs 16: 0.3 ms).
- rd12 uploads only 155 DXT textures (120 DXT1, 18 DXT3, 17 DXT5), 15.6 MB as
  RGBA8. All hit the cache (0 refused). The census's other ~460 MB is movie
  frames (YUY2), which the cache does not touch.
- The gain is the stage load: about 100 ms less decode and upload on the
  load flip, and about 12 MB less GPU memory for those textures (15.6 MB
  RGBA8 against ~3.6 MB ASTC).
- 6x6 was not run on the phone: with no sampling cost to save, it would only
  shave a few ms more of upload for a six-fold error.
