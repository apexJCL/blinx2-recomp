# Texture packs: unpack to PNG and repack

## Why

The runtime loads one `textures.pack`. The ways to make a pack of edited
PNG files today (`enhance textures export` from a dump, then `enhance hud
--import`) give a pack of the edits alone, at guest-size reference. A
player who wants to change a few textures of the HD pack `enhance textures
build` made therefore loses the HD pack. The user (2026-12-02) wants the
BLiNX 1 wiki's Custom-textures page to say how to unpack an existing pack,
edit some textures and repack it, ending with the HD pack plus the edits.

## What changes

- **`enhance textures unpack PACK [--out DIR] [--only HASH] [--list]`**
  (CLI, game-agnostic): level 0 of each entry as `<hash>.png` at the pack's
  own size, BC1 and BC3 decoded, plus an `index.json` holding each entry's
  pack index row, encoding, kind, marks and three digests (payload, PNG
  file, decoded texels).
- **`enhance textures repack DIR [--out DIR] [--base PACK] [--list]`**: the
  full pack again. Untouched entries are copied from the source pack byte
  for byte (each payload checked against its digest); edited ones are
  re-encoded as their entry was. `enhance hud --import DIR` on an unpacked
  folder runs the same repack.
- **Carried entries**: recolour entries (palette index pairs, no picture)
  and those `--only` left out are copied unchanged. A pack holds no cube
  map.
- `pack.write` gains a `base` pack to copy unchanged payloads from.
- Docs: `docs/commands.md`, `docs/texture-pack.md`, CHANGELOG.
- **Assessed, not built**: a small edit pack layered over a base pack at
  run time (toolkit). Recommendation in design.md.

## Out of scope

- New textures (hashes the pack lacks) in a repack: they go in a pack of
  their own with `enhance hud --import`, until layering exists.
- Painted mip levels: an edit's levels are made from its level 0, as
  `--import` does.
- The runtime overlay (design D6): a follow-up item if the user funds it.
