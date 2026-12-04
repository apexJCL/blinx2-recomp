# Design: an edit pack layered over the base pack

## D1. Merge at load, one lookup at run time

`nv2a_tex_pack_load(path)` parses the base pack as before. When an edit pack
is set (`nv2a_tex_pack_set_edits`, from `textures.edits`), it is parsed the
same way (same header, version and per-entry checks) and the two sorted
indexes merge into one sorted array: on equal hashes the edit entry is kept
and the base entry dropped. `lookup` stays one binary search over one
array, so the cost at run time is nil; the merge is O(n + m) once per load.

The alternative from the tracker item D6, two arrays and two searches (edits, then
base), costs a second search per upload and would split the LRU, counts,
recolour scans and miss tagging across two arrays. The merge gives the same
answer for every hash with less code.

**Aspect.** An edit entry of another aspect than the base's (the CLI's
repack never writes one) still replaces it: the edit pack is the owner's
word for that hash. With two arrays the base would answer a guest of the
other aspect, a case no tool produces.

## D2. Each entry knows its file

The entry gains `src` (0 base, 1 edits). The file state the payload read
checks (path, size, mtime, changed flag) becomes a two-slot array indexed by
`src`. A pack rebuilt in place is refused for that file alone: an edit pack
rewritten by a new repack while the game runs stops serving, the base keeps
serving.

## D3. Counts, version, scale

`nv2a_tex_pack_count` and the kind, BC, detile, recolour and blend counts
are counted over the merged array, so the switches, the menu's pack page
and the backends see the pack as the player gets it. The version, scale and
text scale are the base's (informational). `nv2a_tex_pack_edits_count`,
`_edits_replaced` and `_edits_error` describe the edit pack for the log.

## D4. Opt-in and failure

`textures.edits` unset: `nv2a_tex_pack_set_edits(NULL)`, and load is the
code path of today plus one NULL test. An edit pack that cannot be opened
or fails a check is refused whole and alone: the base loads, the reason is
kept for the log line, and nothing of the edit pack is used. No base (pack
none or refused): the edit pack is not opened. The key is kept across
unload and load, like the keep switch, so the menu's picker layers it over
whichever pack the player picks.

## D5. CLI: `repack --edits`

The repack already knows which entries are edited (D2). With
`--edits` it writes only those, re-encoded as for a full repack, with the
base's header scale, text scale and version, so an edit pack is a few MB.
The base is still read for the shape checks but never copied. Nothing
edited: no file is written, and the command says so. The record is
`textures-edits.toml` (`hud-edits.toml` for a HUD pack): `edits = true`,
`base` (the base's file name) and `base_index_sha256`, the digest of the
base's header and index, which names the base without reading a pack of
gigabytes. Both record names join the publish refusal list beside
`textures-pack.toml`. The disk check counts only the PNG files newer than
the unpack's `index.json`, not the base.

## D6. Tests

- ctest `tests/tex_pack`: merge order (edit wins, base kept, new hash
  added), each entry read from its own file, a bad edit pack refused alone
  (base loads), no edits without a base, the edit pack's own stale check,
  counts over the merged index, key unset = the stock path.
- `tests/enhance_cfg`: `textures.edits` resolves and logs, unset logs
  nothing.
- CLI pytest: `repack --edits` writes only the edited entries, which read
  back equal to the full repack's; nothing edited writes nothing; the golden
  check treats `textures.edits` as a stock-`none` key.

## D7. Goldens

Texture lookup is runtime, so the BLiNX 2 goldens run on Metal (Mac) and
D3D11 (native Windows on the PC). They run with no pack, so they show the
unset path is stock.
