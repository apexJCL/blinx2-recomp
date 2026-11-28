# Pushbuffer executor: cheaper method decode

## Why

The nv2a-ack walker thread spends about 6-7 ms of a heavy BLiNX 1 stage 1-3
frame on the Deck in the executor's own decode: `nv2a_pb_exec_method`,
`vsh_method`, `nv2a_ff_method` and `nv2a_pb_scan` (profile). That
is time before any draw reaches D3D11 or Metal, and it keeps enhanced 1-3
under 30 fps on the Deck.

A method log of one heavy flip (flip 1750 of the user's 1-3 replay, about
290k methods) shows where the methods go:

| class | methods | share |
|---|---|---|
| SET_TRANSFORM_PROGRAM (0x0B00-0x0B7C) | 138,412 | 48% |
| SET_TRANSFORM_CONSTANT (0x0B80-0x0BFC) | 61,552 | 21% |
| BEGIN_END | 28,594 | 10% |
| vertex arrays (0x1720-0x179F) | 14,977 | 5% |
| DRAW_ARRAYS | 14,294 | 5% |
| the rest | about 32k | 11% |

The title uploads a vertex program and its constants around nearly every
draw. Each of those dwords goes through the whole per-method path: the
prologue (merge, fence, diagnostics), the fixed-function range checks in
`nv2a_ff_method`, and `vsh_method`'s chain of ranges, only to store one
dword in `prog[]` or `c[]`.

## What changes

- **A run path for the transform uploads.** `nv2a_pb_scan` hands the rest
  of a method header's words to a new `nv2a_pb_exec_run`, which takes
  incrementing and non-incrementing runs in the program and constant
  windows in one call. It does the per-method prologue once per run and
  stores the dwords in a tight loop. Anything else (other methods, other
  subchannels, a one-word header, the survey mode, the `pb_mlog` flip)
  returns 0 and goes word by word as today.
- **`vsh_method` tests the program and constant windows first**, before the
  fixed-function ranges, for the uploads that still arrive one word at a
  time. No fixed-function register shares those windows.
- **A ctest, `pb_xf_run`,** feeds each case once word by word and once as a
  pushbuffer through the walk, and checks that `prog[]`, `c[]`, the load
  pointers, the counters and the `c[]` generation match.

Shared toolkit change, no per-game code, no new env key, no behaviour
change: the goldens stay identical. D3D11 and Metal share the executor, so
both get it.

## Not in scope

- Fewer D3D11 calls per draw and the snap_2d / Hor+ scan cache.
  Findings for them go on their items.
- The Metal occlusion settle spin (`nv2a_occ_settle` on `clock_gettime`),
  about a third of the Mac walker's samples. It is Metal-only and not
  decode; it is noted as a follow-up.
