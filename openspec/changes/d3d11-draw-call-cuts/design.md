# Design: fewer D3D11 context calls per draw

All changes are in the toolkit's `src/d3d/nv2a_pb_d3d11.c` (Win32 only).

## D1. Count first

The context macros from COBJMACROS are redefined in this file to count each
call by kind (`s_cc[CC_*]`). `Map` is also split by which buffer it maps
(`cc_map`: vb, ib, the three constant buffers, other). `flip_log` prints the
per-flip deltas under `RECOMP_TRACE=d3d11_calls` (a TRACE row in
`recomp_env.h`, `cat/docs/env.md`). The counting stays in the build: it costs
one increment per call, and the next cut needs the same numbers.

The cuts below were picked by that count. Before (PC, BLiNX 1 stage 1-3,
stock, heavy window): 9.88 calls a draw. `map_ib` plus its `unmap` was 2.0,
and `ps_srv` was 1.0.

## D2. Indices in the vertex ring

`d3d11_on_draw` already reserves one `Map` of `s_vb` per batch:
`vb_begin(bound)` maps once, and `vb_alloc` hands out 16-aligned pieces.
The bound now adds `nidx * 4 + 16` for the indices. After the streams, if
the batch holds a reservation (`s_vbm_base`), `vb_alloc(nidx * 4)` gives
the index piece. Its offset is 16-aligned, so `at / 4` is a whole first
index, and `s_ib_first` is set from it. The buffer is created with both bind
flags, which D3D11 allows for a dynamic buffer.

When the batch has no reservation (its bound exceeds the ring, or
`vb_begin` was given 0), the old path runs: `ring_map(s_ib)`, copy, `Unmap`.

The index-buffer bind compares the buffer (`s_sc.ib`) and keeps the offset
at 0. `DrawIndexed` takes `s_ib_first`, so moving between `s_vb` and `s_ib`
rebinds, and staying on one doesn't.

`NO_OVERWRITE` stays safe: the indices sit in the same reserved region as
the streams, and the ring's wrap (`DISCARD`) covers both.

## D3. SRV shadow

`s_sc.srv[4]` keeps the four views `setup_pixel` last bound, valid while
`s_sc.srv_gen == s_srv_gen`. `s_srv_gen` is bumped by:

- every `PSSetShaderResources` (the overlay, librashader glue, copies, any
  pass that binds its own views);
- every `OMSetRenderTargets` and `OMSetRenderTargetsAndUnorderedAccessViews`,
  and `SOSetTargets`, since D3D11 nulls a bound SRV whose resource becomes an
  output;
- every `ID3D11ShaderResourceView_Release`, since a view the runtime nulled
  is not referenced by the context, and the freed address may come back as a
  new view: an address compare alone would then skip a needed bind.

The bumps are in the macro wrappers, so new code in this file gets them by
calling the context the normal way. `RECOMP_D3D11_MEMO=0` (`sc_on()`)
turns the skip off with the other shadows.

## D4. What was measured and not changed

- The occlusion `GetData` spin (`nv2a_occ_settle`): ~1.7 ms a flip and about
  8.8k calls a flip on the PC. It is bounded by GPU latency; an early stop
  raised the spin count without lowering the wall time.
- RS alternation 4 ↔ 8 (cull back ↔ front, front CW both): BLiNX 1's
  outlines. One state with reversed indices would remove it, but may change
  interpolation; no shader reads `SV_IsFrontFace` and stencil is one-sided,
  so it is safe in principle but needs a pixel-identity A/B.
- `IASetVertexBuffers` where only the offsets moved: 93% of its calls. A
  rebase of the vertex declaration on a fixed buffer offset would remove
  them; it touches the input layout, so it is its own change.

## D5. Testing

The dedupe is inline in the Win32-only backend, so there is no standalone
ctest for it. It is checked by:

- the call count (before and after, per kind);
- the bench's `present: N/M flips mismatched` line (0) on the BLiNX 1
  stage 1-3 replay;
- the BLiNX 2 goldens on D3D11 (PC) and Metal (Mac);
- one Auto Modellista race A/B on the PC.
