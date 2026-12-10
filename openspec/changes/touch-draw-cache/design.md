# Design

## D1 Pieces, not a cached whole layer

The knob is drawn between the stick's base and the next control, and the
list order is the draw order, so a "static layer plus a knob layer" would
change what is drawn over what. Pieces keep the order. Each item gives one
piece, a stick gives two (base, knob), and the list is the pieces copied in
order with their indices moved to their first vertex. Copying about 6,500
vertices is a memcpy, far cheaper than building them.

A piece's key is its item's fields. A stick's base leaves out the pressed
state and the knob, a knob takes both, and the other controls take the
pressed state but no knob. What every piece shares (the opacity, the
theme's surface and accent, the atlas generation and its white texel)
drops all the pieces when it changes. One window thread writes the layer,
so the cache has no lock. A piece keeps its own copy of its word (Black,
White, CENTRE: up to 15 bytes), so a caller's buffer may change or go; a
longer word is drawn directly on every draw.

## D2 The same bytes

- The corner tables hold `cosf`/`sinf` of the same float angle outline()
  computed per point.
- A piece is built by the same drawing code into its own room. A piece that
  does not fit the room, or no longer fits the list, is drawn directly as
  before, shape by shape, so a cut list is cut where it was.
- The overlay ctest pins the full-list FNV of the 720- and 2160-line pads
  at the values from before the change, and their reference rasters.
- `touch_cache` checks every cached list against the direct build (a
  ctest-only switch) through a 40-frame stick sweep, one knob axis at a
  time, presses, a control moved, the opacity, a control removed, a stick
  that becomes a button and back, and a resize.

## D3 The checksum

`nv2a_overlay_list_sum` stays the layer-independent identity that the
other layers and the ctests use. The touch layer's published sum is FNV
over its pieces' sums (each the list sum of the piece's vertices, then its
indices from its first vertex) and the totals. It identifies the list as
well, costs about 30 words a frame, and is the same for the direct and
cached builds.

## D4 Dirty range

The list carries `[dirty_lo, dirty_hi)`. Outside that range its vertices
equal the previous publish's (gen - 1, same count). Pieces that hit at
unchanged offsets are clean. Any rebuilt piece of a new size, a kind
change, a new count, a new output size or a cut makes the whole list
dirty. The SDL presenter keeps the converted vertex count with the gen and
converts only the range when it saw gen - 1 at the same placement. With a
knob sweep that is the knob's piece, about 400 of 6,500 vertices.

## D5 Release APK by default, debuggable on request

The default is release because players are the ones who build by default
(the wizard runs `package android`, which runs `build android`), and a
debuggable APK costs them CPU on every touch. The flag is for us, since
run-as, simpleperf and the `xbr.env` extra need a debuggable build. The
CLI passes the value on every build and compares it with the cache, like
the game's -D values. A tree built once with `--debuggable` therefore makes
a release APK on the next build without it. A CMake option is sticky, so
without this a test tree would quietly ship a debuggable APK.

Both builds are signed with the same debug keystore, so `adb install -r`
swaps one for the other and keeps the app's data. What changes for us:

- run-as stops working while a release APK is installed, so per-thread
  `/proc` reads and the internal files dir can only be read under a
  debuggable install;
- the external files dir (`files/`) stays readable over adb.

A user-data check therefore reads the internal files under the debuggable
install, and `files/` either way.
