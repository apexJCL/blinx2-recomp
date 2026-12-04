# Texture packs: an edit pack layered over the base pack

## Why

The runtime loads one `textures.pack`. Customising the HD pack today means
`enhance textures unpack`, editing a few PNG files, then `enhance textures
repack`, which writes the whole pack again (hundreds of MB to GB) for every
round of edits and needs twice its size free. The tracker item's design (D6)
recommended a small edit pack that holds only the changed entries and sits
over the base pack at run time. This change builds it.

## What changes

- **Toolkit runtime (`src/kernel/nv2a_tex_pack.c`), every game**: a second
  pack, the edit pack, is layered over the loaded pack. At load the two
  indexes merge into one sorted index: an edit entry replaces the base
  entry of the same hash, and an edit entry of a hash the base lacks is
  added. The lookup stays one binary search, so the runtime order is edit
  pack first, then base. Each entry reads its payload from its own file,
  with its own stale check; the resident budget, LRU, kind switches,
  recolour and miss ring are shared.
- **Config key `textures.edits`** (string, a pack file, resolved like
  `textures.pack`; env `RECOMP_TEXTURES_EDITS`; recomp_env CONFIG row; docs
  rows in `docs/runtime/config.md`). Unset (the default) = stock: no edit
  pack is opened and the logs are unchanged. It applies only over a loaded
  base pack, at startup and when the menu's picker loads another pack. A
  bad edit pack is refused alone: the base pack loads as before.
- **Log**: the base pack's load line keeps its shape (tools parse it). A
  second line names the edit pack: `[ENHANCE] textures.edits=<v> (N
  entries: R replace, A new)`, or its refusal (`...: <reason> (<path>);
  base pack alone`), or `... ignored: no base pack`.
- **CLI (`xboxrecomp-cli`)**: `enhance textures repack DIR --edits` writes
  an edit pack of the edited entries alone (default
  `dist/enhance/repack/textures.edits.pack`, record
  `textures-edits.toml`), and says the `textures.edits` line to use. The
  golden check counts `textures.edits` as a toolkit key whose stock value
  is `none`.
- **Docs**: toolkit `docs/formats/texture-pack.md` (layering) and
  `docs/runtime/config.md`; CLI `docs/commands.md`, `docs/texture-pack.md`,
  CHANGELOG.

## Out of scope

- Package carrying an edit pack (`package --texture-edits`): a player's
  edit pack lives in their own `textures` folder with a `config.toml`
  line; the bundle ships the base pack as before. Follow-up if wanted.
- A menu picker for the edit pack (the key is read at startup and kept
  across the picker's loads).
- More than one edit pack (a stack). One layer covers the use case; the
  merge would take a list unchanged.
- New hashes from a repack folder: they still go through `enhance hud
  --import`, whose pack can itself serve as the edit pack.
