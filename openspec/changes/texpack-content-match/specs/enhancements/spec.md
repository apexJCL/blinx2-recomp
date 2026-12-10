## ADDED Requirements

### Requirement: Texture pack level-0 key
With a pack loaded, after an upload's exact hash and its recolour plane both miss the index, the Metal and D3D11 backends SHALL look up a second key for a swizzled or DXT upload of more than one level that is not a cube: the stage hash of level 0's bytes alone (`nv2a_stage_hash` over `nv2a_tex_extent(color, w, h, pitch, 1)`, the P8 palette folded as for the full hash). The aspect rule of the exact lookup SHALL apply. An exact entry whose class is switched off SHALL NOT count as a miss: that upload stays stock. The key SHALL be computed only on that miss at upload; the texture caches stay keyed by the full hash, and with no pack loaded nothing SHALL run. The pack format SHALL be unchanged. `RECOMP_DEBUG=tex_pack_exact` (debug tier) SHALL turn the second lookup off. The 600-flip `textures.pack` trace line, `nv2a_stats` and the enhance menu's Pack page SHALL count level-0 hits beside all hits. The texture dump's sidecar SHALL carry `top_hash`, the same key, for each upload that has one. The CPU rasteriser keeps ignoring the pack.

#### Scenario: Small levels rebuilt by the game
- **WHEN** a pack holds an entry keyed by a file's level-0 hash and the game uploads that texture with its small levels re-encoded
- **THEN** the upload's full hash misses, the level-0 key hits, the host texture comes from the pack entry, and the trace line counts one hit by level 0

#### Scenario: Exact entries win
- **WHEN** a pack holds both an entry under an upload's full hash and one under its level-0 hash
- **THEN** the exact entry is used and no level-0 hit is counted

#### Scenario: Fallback off for A/B
- **WHEN** the same run sets `RECOMP_DEBUG=tex_pack_exact`
- **THEN** the upload whose only match is the level-0 entry misses and is uploaded from guest texels

#### Scenario: A class switched off stays stock
- **WHEN** an upload's exact entry is of a class switched off and its level-0 key names an entry of a class still on
- **THEN** the lookup returns no entry and counts no level-0 hit

#### Scenario: Another shape misses
- **WHEN** an upload's level 0 has the bytes of a pack entry's key but another aspect
- **THEN** the lookup misses

### Requirement: Texture inventory keys files by level 0
The CLI's texture inventory SHALL give each file candidate of a swizzled or DXT texture with power-of-two sides a `top` key, its level-0 hash: for a mipped file the hash of level 0 alone, for a one-level file its own hash (the game may generate the chain it lacks). The pack build SHALL key an entry joined to or made from such a file by `top`; an unnamed dump entry SHALL keep its dumped hash. A dump SHALL join a file by its full hash, then by the sidecar's `top_hash`, then, for a sidecar without it, by its decoded level 0 equal texel for texel to the file's, decoded as the runtime decodes, recorded as `by: top`. Name rules SHALL apply to an entry joined by level 0, and a `hash:` rule SHALL match an entry's hash or its `top`. Entries that share one key SHALL become one pack entry, chosen by rule rank, then more levels, then joined before not seen, then name, then hash, and the build record SHALL list each key that merged entries of other base names (`[[shared_top]]`). A key that an entry the rules skip also holds SHALL NOT be written, and the record SHALL list it (`[[dropped_top]]`).

#### Scenario: A pack from the files alone
- **WHEN** BLiNX 1's split pack is built from the game files and three early dumps
- **THEN** the dumps' textures whose small levels the game rebuilt are joined `by: top` and the pack's hits in game on rd21, rd51 and rd81 are at least those of the pack built from all 42 dumps

#### Scenario: A skip is not undone by a shared key
- **WHEN** a skip rule names one of two files with one level 0
- **THEN** the pack has no entry under that key and `textures-pack.toml` lists it under `[[dropped_top]]` with both names

#### Scenario: A shared key is reported
- **WHEN** two files of different base names have one level 0
- **THEN** the pack has one entry for that key and `textures-pack.toml` lists it under `[[shared_top]]` with both names and the chosen one
