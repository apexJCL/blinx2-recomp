# D3D11: fewer context calls per draw

## Why

Under Proton every D3D11 context call goes through Wine into DXVK, and a busy
scene makes thousands of them a frame. BLiNX 1 enhanced at stage
1-3 has a heavy window that runs at 33.4 ms a flip on the Deck: just over the
33.3 ms budget for 30 fps. The draw path is the part that costs
per draw, so fewer calls per draw buys the margin.

A count by kind on the PC (BLiNX 1 stage 1-3 replay, stock, heavy window
1666-1891) gave 9.88 calls a draw, 8.3 without the occlusion `GetData`
spin. Two of them repeated work the previous draw had already done:

- the index buffer: its own `Map` and `Unmap` on `s_ib` every draw, right
  after the vertex streams were written through one `Map` of the `s_vb`
  ring;
- `PSSetShaderResources`: bound every draw, but 84% of batches bind the four
  views the last batch bound.

## What changes

- **Indices in the vertex ring.** `s_vb` is also created with
  `D3D11_BIND_INDEX_BUFFER`. When a batch has a reservation in the ring
  (`vb_begin`), its indices go into the same mapping after its streams, and
  the batch draws with `s_vb` as its index buffer. A batch with no
  reservation (bound over the ring) falls back to the `s_ib` ring as
  before. The index-buffer bind is shadowed by buffer, so it is set only
  when the buffer changes.
- **SRV shadow.** `setup_pixel` skips `PSSetShaderResources` when the four
  views and a generation counter are unchanged. The counter is bumped by
  every call that can change or null what the pixel SRV slots hold: any SRV
  bind in the file, any output bind (the runtime nulls an SRV whose resource
  becomes a target), stream-out target binds and any SRV release (a view
  nulled at its bind is not held by the context, so its address can come
  back as a new view). The existing shadow switch (`RECOMP_D3D11_MEMO=0`)
  and the shadow resets (`s_sc_init = 0`) cover it.
- **Call counter.** `RECOMP_TRACE=d3d11_calls` prints one `[D3D11-CALLS]`
  line per flip: every context call this file makes, by kind. The count is
  one add per call and always runs; only the printing waits on the trace.

Output is unchanged: the same draws, with the same data, from the same
offsets. Only redundant binds and maps go.

## Not in scope

- The occlusion settle spin (`nv2a_occ_settle`, ~1.7 ms a flip and most of
  the `GetData` calls on the PC). It waits on GPU latency, so a shorter spin
  moves the wait, not the wall time. Follow-up in TASKS.md, with the Metal
  side.
- Rasteriser-state alternation (cull back ↔ front for BLiNX 1's inverted-hull
  outlines). Removing it needs reversed indices, which may move
  interpolation by an ulp; it needs a pixel-identity check. Follow-up.
- `IASetVertexBuffers` with only the offsets changed (93% of its calls).
  Follow-up.
- Metal: it already shadows textures, samplers and the vertex buffer
  (`setVertexBufferOffset`), and passes the index buffer to
  `drawIndexedPrimitives` with no map, so neither cut has a Metal
  counterpart. Its unshadowed `setCullMode`, `setFrontFacingWinding` and
  `setBlendColor` per draw are a follow-up in TASKS.md.
