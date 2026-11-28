# Design: Metal texture cache hint

## D1. Why the hint is exact

An entry is made only on a scan that found no live entry with the key,
and a failed upload leaves the victim not live. So a live key has at most
one entry. A hint points at an entry index; before it is used the entry
must be live and match all eight key fields (offset, colour format, width,
height, pitch, palette, levels, cube). A stale hint (the entry was evicted
and holds another key) or a colliding one (two keys in one slot) fails the
compare and falls through to the scan, which then writes the hint. So a
hint hit binds the entry the scan would have found, and a miss costs one
compare more than today.

The victim is chosen during the scan; a hint hit needs none, since it
evicts nothing.

## D2. Shared slot hash

`nv2a_tex_cache_slot` is D3D11's `tc_slot` as it stands: three
multiplicative mixes over the key, top bits of the result into 2048 slots.
The table is `uint16_t` per slot (entry index + 1, 0 empty): 4 KiB per
backend.

## D3. A/B switch

`RECOMP_DEBUG=metal_memo=0` already turns off Metal's per-batch CPU memos
(`memo_on`); the hint is one, as on D3D11 (`d3d11_memo`).

## D4. Measurement

`RECOMP_TRACE=pb_cost` on BLiNX 2 @stage1, Metal headless, flips
2000-2280 (the tracker item's window): `px_stages` ns per batch, on_draw, and the
`[PB-PERF]` walk, before and after. Stop rule: under ~3% of the walk cut,
no merge.
