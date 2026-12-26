# Design: xbsdb names

## D1. Imported names sit below hand names

The imported file is a second symbol map the CLI reads after the hand map
and the port names (`symbols.below`). An address or name a hand entry
holds drops the imported row. `xbsdb` writes those clashes into the file's
header, so a wrong hand name shows next to XbSymbolDatabase's: that is how
the three BLiNX 2 errors (and their two BLiNX 1 cross-match copies) were
found. A correction goes in the hand map with a `conflict` note.

## D2. Names

`<lib>_<snake case>`, the prefix from the XBE library the symbol was found
in (xapi, d3d8, dsound, xgraphic, xacteng, xnet, xonline). The class letter
of a C++ class and the words repeating the library are dropped. On a clash
the class member keeps the name, the interface wrapper (`IDirectSound_X`)
gets `_iface`, others `_2`. Names pass the CLI's `reserved()` (host
baseline included). Hand names keep the game's prefixes (lib_, d3d_, snd_);
imported names keep the library's, so the two are told apart in gen.

## D3. Offsets are not addresses

XbSymbolDatabase reports a few offsets (`_tls_array`, `*_OFFSET`) as
variables. A symbol outside the XBE image is left out (and listed): a
"global" at 0x4 would comment every `0x00000004` in gen.

## D4. Fetch and build stay on the maintainer's machine

Shallow fetch of the pinned commit from the official repository into
`~/.cache/xboxrecomp/xbsdb/<sha>`, CMake with XbSymbolDatabase as a
subproject (library only). Builds and the wizard read the committed file.
MIT credit in the CLI's LICENSES/ and README.

## D5. XDK blocks for coverage and the port map

A library section with hits is library whole. In `.text`, each run of
library functions is a block, from the first function's start to the end of
the last one's. A run goes on across at most 8 other function starts (a
library's statics, ties left unnamed). `.text` mixes the game's code with
XAPI, the C runtime and D3DX helpers: with xdklib's names, one
first-to-last block would cover nearly all of `.text`. The names come from
both imports (`xdk_symbols`, `imported_symbols`). Residue inside a block is
library, not game code.


## Phase 2: the XDK's own libraries (`xdklib`)

The user obtained the release and debug libraries of XDK 5558 (BLiNX 1) and
5849 (BLiNX 2). They stay in the private notes and are never committed.
The CLI reads them from `--lib` or `XBR_XDK_LIBS`.

- **Match:** for each external function symbol of each object in
  xapilib, d3d8, d3dx8, dsound and xgraphics, the code up to the next
  function symbol of its section (COMDAT sections hold one), trailing
  padding dropped, relocated bytes masked. A function start matches when
  every fixed byte is equal. Functions with fewer than 8 fixed bytes are
  never matched directly. Release libraries only: the debug set matches
  under a third as many.
- **Ties:** an address with two candidate names, or a name with two
  addresses, goes to the candidate whose REL32 calls land on functions
  already named as its relocations say. Otherwise it is left out and
  listed.
- **Relocations:** the matches' REL32 and DIR32 fields name the functions
  they call and the globals they read, when every caller agrees. Symbols
  that no archive defines are the C runtime's (`crt_`). Calls into exact
  matches cross-check them (0 disagreements on either game).
- **Order:** hand > port > xdklib > xbsdb. `[pipeline] xdk_symbols` is read
  before `imported_symbols`. Each file's rows yield to the hand names and
  to the files before it. Disagreements with xbsdb are listed in the
  header.
- **Names:** xbsdb's scheme from the undecorated symbol (`Class_Name`, with
  ctor, dtor and operator names). Overloads get `_2`, `_3`. The source is
  `xdk-<build>`.
