# Design: upstream v0.19.0 sync

The per-file decisions are in `notes/upstream-sync-v0.19/decisions.md` (workspace notes,
not published). This page keeps the calls that change behaviour and the gen review.

## Upstream first (taken from upstream, ours dropped)
- Narrow div/idiv and the read-once 32-bit divisor (e9122255, b4271776) replace our
  `_lift_narrow_muldiv`. Same semantics; the emitted text differs (`_dv` is now `_d`).
- `block_tail_jump` decodes with `disasm_lite` and memoises (ef9ee55b); our
  `disasm_lazily` there is dropped. `_probes_as_tail_body` takes upstream's `_Proven`
  view and keeps our proof memo.
- A worker past the stack cap stops with a message (f54d8f06), cap 32 (fb6614cd); it no
  longer runs inline on its creator.
- `RtlTryEnterCriticalSection` takes Enter's lock in every mode (0226ee81, 58cd0263),
  with ours kept on top: a full shadow table answers TRUE, as Enter treats it,
  and the CRT lock trace.
- `RECOMP_CS_WATCH` traces in either mode (76c1d6bc).
- XAudio2 defaults to 6 x 512 device buffers (2728b92e). SDL3 stays at 4 x 512.

## Ours kept (same problem fixed twice)
- Software-method traps: our `nv2a_gr_notify` (XBOX_IRQ_NV2A_GR, on by default since
  the tracker item, every host) over upstream's Windows-only, default-off `RECOMP_PGRAPH_TRAP`.
- Pad record and replay: our pad_script, pad_record and pad sessions (the golden harness)
  over upstream's pad movies, which read `RECOMP_PAD_RECORD` and `RECOMP_PAD_CLOCK` with
  other meanings.
- Pushbuffer ring wrap: our walker already follows the title's JUMP (upstream 65df9638,
  b0a0ad7c).
- `nv2a_pb_exec.c` and `nv2a_pb_scan.c`: ours in every hunk. Upstream's work there is its
  CPU rasteriser and its fixed-function path on its own executor.
- The register-combiner fast path (ba736be5) is not taken: its equivalence test fails
  against our interpreter (fog-blend final combiner, 0.287 vs 0.270), so it is not an
  exact shortcut for our evaluator.

## Gen review (base: the same game tree regenerated on 624aa5c3)
Function counts are unchanged in all three games. The diff, with `_dv` renamed to `_d`:

| Game | Div sites (renamed only) | Other changes |
|---|---|---|
| BLiNX 2 | 1,779 | 4 `ROL` sites set `_cf` (CF after rol/ror); 1 fnsave and 1 frstor site gain a comment; recomp_types.h helpers |
| BLiNX 1 | 638 | 1 fnsave and 1 frstor site gain a comment; recomp_types.h helpers |
| Auto Modellista | 937 | `fxtract` (0x0019A3C4) and `fninit` (0x001F76B8) lifted where they were `RECOMP_UNIMPL`; 8 `ROR`/`ROL` sites set `_cf`; fnsave/frstor comments |

recomp_types.h, shared by all three: `RECOMP_ATOMIC_CAS64`, `RECOMP_NOINLINE`,
`recomp_fxtract`, the x87 environment helpers (fninit, fnstenv/fldenv, fxsave/fxrstor) and
a new `recomp_fnsave`/`recomp_frstor` image (derived tag word, reserved halves set to ones
as the CPU stores them), MMX pminub/pmaxub/pmulhuw/maskmovq. The fnsave/frstor change is
the only one that changes what existing call sites do: the saved image's tag word and
reserved bits differ, and frstor still restores only the control word, TOP, condition codes
and registers.
