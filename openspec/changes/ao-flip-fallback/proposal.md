# AO: a fallback pass at the flip for frames one event short

## Why

After the tracker item, AO still dropped out for whole frames now and then on the
Mac. The trigger runs the first pass at the event count the
memo expects: the fewest events of the last 8 frames. In one state of
BLiNX 2's story hub (the challenge dialog) the count runs in streaks:
4 events for about 45 frames, then 3 for about 30. The first frame of
each streak of 3 is one event short of the memo. Its last 3D chunk ends
before the HUD, and no event follows the HUD, so the frame ends with no
pass. That is a full dropout every 2.5 s. One Mac run had 78 of them in
10916 frames, and the PC shows the same when it lands in that state.

The old tail rule (fire one event early when the last chunk was small)
never fired on the Deck (the review) and does not cover this case.

## What changes

- **Toolkit, shared trigger (`nv2a_scene_ao.{h,c}`):**
  - At the event one short of the memo, the trigger asks the backend
    for a copy of the candidate's colour (`nv2a_ao_snap`).
  - At the flip, a frame with nothing armed and no pass gets a fallback
    pass on the copied target (`nv2a_ao_flip`, mode 2). This happens
    only when that target is the one shown.
  - The tail rule is removed.
  - A dropped first pass is retried once a frame, not at every later
    event.
  - Declined passes are reported to the trigger (`nv2a_ao_dropped`).
    The trace counts late draws, drops and fallbacks.
- **Metal and D3D11, mirrored:**
  - `ao_copy`: a blit of the colour target into `s_ao_snap[0]`, and at
    the fallback the current colour into `s_ao_snap[1]`.
  - The composite shader's mode 2 applies the occlusion where a pixel's
    colour moved little between the copy and the flip. The test is the
    largest channel's change: up to 0.06 (a glow) gets all of it, from
    0.20 (the HUD) none, linear between (`nv2a_ao_fb_keep`, the C
    mirror).

## What does not change

- `render.ao` off: no copy, no texture, no pass. Stock frames and the
  goldens are unchanged.
- No new keys. Only the `ao` and `ao_frames` traces grew (`late=`,
  `drop=`, `fb=`).
- No game code.

## Behaviour change with AO on

A frame one event short of the memo now gets the masked fallback where
the tail rule could fire a full pass before the HUD. The masked pass
loses AO where a glow moved a pixel by more than 0.06, and on any 3D
drawn after the copy.
