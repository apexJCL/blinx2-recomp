# AO: remember each event count's frame shape past the memo's window

Delta to `ao-short-frame-fire`.

## Why

After the tracker item, scene AO still blinked on the Deck's Stage 1 fly-over and
in the cave by the pool. The Deck's ao_frames trace
(`runs/ao-flicker5/deck-trace-20261108-2015`) has 74 frames with no AO
pass and no fallback, and 68 of them are one pattern:

- The event count cycles with a period of 12 frames: eight frames of 8
  events, then 6, 4, 4, 6.
- The 4 comes back 10 or 11 frames apart, past the memo's window of 8,
  so the memo wants 6 when it comes, and the frame ends two events
  short.
- Its kinds are all `z`, so the last frame's tail (`rz`) does not match,
  and the depth-draw test is not asked, because that frame has a tail.
- Two short of the memo, no colour copy was asked for, so the flip has
  no fallback either: the frame gets no AO.

## What changes

- **Toolkit, shared trigger (`nv2a_scene_ao.{h,c}`):**
  - The trigger keeps the newest frame of each event count over the last
    256 frames that had events (`NV2A_AO_SHAPE_WIN`, `struct
    nv2a_ao_shape`): its event kinds and the depth draws by each event.
    A loading screen clears them with the history.
  - Below the memo, from the second event, an event also fires the first
    pass when the frame so far matches the remembered frame of that
    count (`ends_like_shape`). The kinds must match, the last chunk of
    depth draws must be about the same size (within a factor of two),
    and the candidate must be a target that one of the last two frames
    ended on. The match is refused when a longer remembered frame
    matches the same prefix, as with the Mac hub's equal chunks; those
    frames keep the flip's fallback.
  - The colour copy for the fallback also comes at the counts that the
    window saw at or above its fewest (`floor`), and one under the
    floor, as well as one short of the memo (`copy_here`). The backends
    keep the newest copy.
  - The `ao` trace's summary counts the copies asked for (`colour copies
    asked`, D3D11 and Metal).
- **`tools/ao_check`:** counts the steady frames (a fit, events) that got
  no pass, no early fire and no fallback in an `ao_frames` log. It exits
  1 on any. A frame with no usable depth fit (`ok=0`) is skipped, since
  the trigger cannot fire there.

## Impact

- Deck replay of the trace (`test_deck_stage1_cycle`): intro, cave and
  long9 go to 0 missed frames.
- PC D3D11 AO-on intro with the Deck's config: 2 missed of 5,606 → 0 of
  5,584.
- The user's own Deck session with build 0441-c97815cf: 5,200 steady
  frames, 0 missed.
- The water still blinks at some angles. That is a different cause,
  tracked.

Goldens run with AO off, so they are not affected.
