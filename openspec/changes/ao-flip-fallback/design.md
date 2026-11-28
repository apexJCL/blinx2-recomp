# Design

## Where the frame ends

The trigger only knows a frame's last event at the flip, after its HUD.
A pass there would darken the HUD. A pass at an earlier event would miss
the 3D drawn after it. The copy is how the flip tells them apart. At the
event one short of the memo, the backend copies the candidate's colour.
At the flip, it compares that copy with the colour now. A pixel that is
the same, or nearly so, is 3D that nothing was drawn over since, and it
takes the occlusion. A pixel that moved a lot (HUD, text) takes none.

## The mask

An exact compare kept nothing: the hub's glow and reflections move
every pixel a few levels after the last chunk. The PC dump measured it:
the fallback frame darkened 0.0% of the frame, against 25.6% for the
frame before. The ramp on the largest channel's change gives full AO up
to 0.06 and none from 0.20. The fallback frame then darkens 23.3%,
against 25.9% for the frame before, and the dialog text stays
untouched. One known cost, in fallback frames only (about 1% of hub
frames): translucent or fading HUD and text over bright 3D can keep a
little AO. Their pixels move less than 0.20 from the copy, so the ramp
keeps part of the occlusion. Examples are the blinking "Press the A
Button" prompt over the hub's stairs and text over the hub's tower.

## The shown target

The fallback runs after the whole frame. A target drawn offscreen and
composited before the flip (Burnout 3's layout) has been consumed by
then. A pass on it is wasted, and a later read of the target (feedback,
an effect that uses the previous frame) would see the occlusion. The
flip therefore takes the shown target, and the fallback runs only on it.
In BLiNX 2 the shown target is the candidate.

## Drops

The backend may decline a pass (no readable depth of the target's size,
a top-up record that no longer fits). A dropped first pass moves to the
next event, but only once a frame. A decline that persists would
otherwise retry at every event, including a 3D element drawn after the
HUD.

## Cost

The copy runs on every frame that reaches the event one short. That is
nearly every 3D frame once the memo is 2 or more, and only about 0.7% of
frames use it.
- D3D11: one `CopyResource` of the colour target.
- Metal: a blit, which also ends the open render encoder mid-frame.

The measurements are in tasks.md. A tighter gate (copy only once the
history has shown a count below the memo) needs more history than the
16-frame ring, and is left for later unless the cost shows.

## Tests

`tests/nv2a_scene_ao` covers these cases:
- the Mac hub's 4/3 streaks (a fallback on each first frame of 3s, no
  other);
- a lost chunk;
- the fallback's edges: declined, freed target, after a pass, another
  target shown, nothing shown;
- a persistent decline;
- the mask in C and as the whole shader line in both MSL and HLSL.
