# Design: texture pack unpack and repack

## D1. The pack is the baseline, not the folder

Repack reads the source pack again and copies every untouched payload
from it. It never re-encodes an untouched entry, so BC entries lose nothing
on a round trip and an unedited folder gives the same bytes (`pack.write`
sorts by hash and lays payloads out in hash order, as `build` and `hud`
do). The index records each payload's sha256; the copy checks it, so a pack
rebuilt in place since the unpack is refused rather than mixed in. The
index row (size, levels, flags, offset) must also match the base's own
index, so `--base` cannot name another pack.

## D2. What counts as untouched

In order, cheapest first:

1. no PNG for the entry (deleted, or never written): kept;
2. the PNG file's sha256 equals the one unpack wrote: kept, no decode;
3. the decoded texels at the entry's size equal the pack's level 0
   (sha256): kept. An editor that re-saves an unchanged image passes here;
   one that changes colour under alpha 0 or premultiplies does not.

The texel baseline always comes from the pack, never from a file already in
the folder, so an edit made before a lost `index.json` is never taken for
the original.

## D3. An edit keeps its entry's shape

- Kind, detile mark and mip-blend mark: kept.
- Encoding: kept, except BC1 when the edit uses alpha (BC3, said) and a
  block format at a size not in whole blocks (raw, said).
- Levels: one stays one; a full chain stays full at the new size; a shorter
  chain (`mips = "guest"`, `keep`) keeps the size of its smallest level.
- Levels below 0 are made from the edit as `build` makes them: when the
  colour under alpha 0 is an image (`alpha.colour_defined`, Burnout 3's
  grass verge), BC3 keeps it (`keep_colour`) and `mips.down2` averages
  straight; otherwise the alpha-weighted box. The choice is made from the
  edit itself, since the pack does not record build's.
- Aspect must equal the entry's (the runtime compares it exactly), sides at
  most 16384.
- The pack keeps its version, header scale and text scale. No edit needs a
  newer version: every flag an edit can carry was already in the pack.

## D4. The index format

`index.json`: `{"schema": 1, "unpacked": {pack, name, size, version, scale,
text_scale, classes}, "entries": {HASH: row}}`. A row: `width`, `height`,
`levels`, `encode` (raw, bc1, bc3), `kind`, `offset`, `bytes`,
`full_chain`, `payload_sha256`, optional `detile`, `recolour`, `mip_blend`,
`guest` and `name` (from the build's record beside the pack, information
only), `png_sha256` and `texels_sha256` for an unpacked entry, `carried`
(`recolour`, `only`) for one that is not. The `unpacked` key tells it apart
from `export`'s index (`textures`), which is how `hud --import` routes.

## D5. Re-runs and folders

A second unpack into the same folder never overwrites a PNG (as `export`),
widens `--only`, and refuses when the folder is another pack's: its index
rows (hashes, size, levels, flags, offset), then its payload digests, are
checked before any file is written, so another pack's PNG never lands where
the owner deleted one (it would pass for an edit at the next repack).

Repack streams: each edit's payload goes to the spill as its worker returns
it (the pool keeps a window of twice the jobs ahead), so memory does not
grow with the number of edits. The disk need is twice the base plus each
resized edit's raw chain, read from the PNG headers. "Nothing edited" is
proven without reading the pack again: every payload was copied and
digest-checked, they tile the file after the index, and the header and
index bytes match the base's. PNG files of carried entries are named and
left out, as are those of no entry. Repack never writes over its base and writes to
`dist/enhance/repack/` under the base's file name, so `package
--texture-pack` or `--hud-pack` takes it as it is. Its record
(`textures-pack.toml`) has no `config` key, so package never tries to
remake it.

## D6. Assessment: an edit pack layered over a base pack at run time

**Recommendation: yes, as a follow-up (toolkit + CLI), not now.**

Today `nv2a_tex_pack.c` holds one pack in file-static state (entries,
path, size and mtime for the stale check, LRU). A layered load:

- `textures.pack_edits` (or a list in `textures.pack`): a second pack whose
  entries win over the base's. The lookup becomes two binary searches,
  edits first, then base when the edit is absent or of another aspect.
  It runs once per texture upload on a host cache miss, never per draw:
  about 20 extra compares per upload, unmeasurable beside the upload.
- Each entry points at its pack (path, size, mtime) for the payload read
  and the stale check; the resident budget and LRU stay shared. Index RAM
  is 32 bytes an entry, a few KB for an edit pack.
- Recolour lookups and the kind switches apply across both. Counts in the
  load line sum both, with a second line naming the edit pack.
- Cost: about 150 to 250 lines in `nv2a_tex_pack.c` and `enhance.c`, a
  ctest in `tests/tex_pack`, an env doc row, and on the CLI a `repack
  --edits-only` (trivial: write only the edited entries) plus package
  carrying the second file.

Why yes: an HD pack is hundreds of MB to GB. A repack writes all of it for
each edit round and needs twice its size free; an edit pack is a few MB,
ships as a patch, and survives a rebuilt base pack. New textures (hashes
the base lacks) would also fit naturally. Why later: unpack and repack
already give a working path today with no runtime change, and the overlay
touches both GPU backends' upload paths through the shared lookup only, so
it is low-risk whenever it is funded.
