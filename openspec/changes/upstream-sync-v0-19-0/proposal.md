# Upstream v0.19.0 sync

## Why
The toolkit fork (`posix-host/portability`, 624aa5c3) last merged upstream at v0.18.0
(37b61d58). Upstream sp00nznet/xboxrecomp has since released v0.19.0 (e71693bb, 121
commits, 114 files). The lifter gained narrow div/idiv, a read-once 32-bit divisor,
`cmpxchg8b m64`, the x87 environment and state images (fninit, fnstenv/fldenv,
fnsave/frstor, fxsave/fxrstor, fxtract), MMX pminub/pmaxub/pmulhuw/maskmovq, CF after
rol/ror, and switch tables read past padding and null slots. The kernel gained
TryEnter on Enter's lock, CS_WATCH in either mode, a 32-stack worker cap that stops with a
message, per-thread KPCR.Irql, async reads that keep the file position, and bounded Ke
shadow scans. The APU queues front-end methods while trapped (JSRF music voice loss).
The online co-op work starts from this base.

## What changes
- Toolkit branch `sync/upstream-v0.19.0`: a real merge commit, as v0.18 (01bcdfee).
- Policy: upstream first on duplicates; every kept-ours case and its reason is in
  design.md and notes/upstream-sync-v0.19/decisions.md. Our pushbuffer executor, the
  `nv2a_gr_notify` software-method traps and the pad_script/pad-session harness stay;
  upstream's executor work, `RECOMP_PGRAPH_TRAP` and pad movies are not ported.
- Upstream's new raw `getenv` switches (RECOMP_MUTE, RECOMP_ETH_LINK, RECOMP_CS_WATCH)
  go through `recomp_env`; docs/env.md gets their rows.
- BLiNX 2, BLiNX 1 and Auto Modellista regenerate gen (`analyze`, then `recomp`) on the
  merged toolkit, branch `sync/toolkit-v0.19.0` in each game.

## Review
A merge record, not a feature: no spec pass. The merge gets the usual review.
