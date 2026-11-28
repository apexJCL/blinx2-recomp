# Metal: a key hint before the texture cache scan

## Why

The spike measured Metal's `px_stages` (the stage loop of
`metal_on_draw`: render-target lookup, texture bind, cache entry copy) at
about 866 ns per batch on BLiNX 2 stage1, 48% of Metal's on_draw, against
114-202 ns on D3D11 (table in `TASKS.md`). The work per stage is
the same on both backends but for one thing: D3D11's `tex_bind` looks up a
key hint table (`s_tc_hint`, toolkit 94fac080) before it scans the cache,
and Metal's walks its 256 entries from the first on every bind, comparing
eight fields and keeping a victim. A stage whose entry sits late in the
array pays the whole scan, every batch.

## What changes

- **Shared:** D3D11's key hash moves to `nv2a_backend_common.h` as
  `nv2a_tex_cache_slot` (and `NV2A_TEX_CACHE_HINTS`), unchanged, so the
  two backends use the same slot for the same key.
- **Metal:** `tex_bind_body` checks the hint's entry with the full key
  before the scan and records the entry it binds, as D3D11 does. Behind
  the existing `RECOMP_DEBUG=metal_memo=0` switch, which turns it off for
  an A/B.
- **D3D11:** uses the shared function instead of its own `tc_slot`; no
  behaviour change.
- **Test:** `tests/nv2a_tex` checks the slot range and that a hint table
  filled by the scan gives the entry the scan would, through evictions.

No new env key. Rendering is unchanged: a hint is used only when the full
key matches, and a live key has one entry, so the hit is the scan's entry.

## Out of scope

Other per-stage work (render-target lookup over 16 slots, the RT overlap
check in `tex_bind`) is measured, and cut only if it shows.
