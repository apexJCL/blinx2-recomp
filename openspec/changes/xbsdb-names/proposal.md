# XDK library names from XbSymbolDatabase

## Why

The naming push named the game's own functions; the XDK
library code around them stayed `sub_` unless someone named a function by
hand. Signature matching against the XDK's own `.lib` files would name most
of it. That needed XDK files we did not have at first; phase 2 (`xdklib`,
design.md) uses the libraries the user obtained since. The spike
showed that
XbSymbolDatabase (Cxbx-Reloaded's signature database, MIT) names about
250 library functions and 40 globals in each BLiNX game with no false
positive found, and that three of our hand names were wrong.

## What changes

- **CLI** (`xboxrecomp-cli`, any game): a maintainers' command `xbsdb`
  fetches XbSymbolDatabase at a pinned commit (20eced5), builds it with its
  own CMake under a small scanner, scans the XBE, and writes
  `config/symbols.xbsdb.toml` (`[pipeline] imported_symbols`): VA-keyed
  `[[symbol]]` rows, `source = "xbsymboldb 20eced5"`, names
  `<lib>_<snake_case>`. The names load below every hand name (symbol map,
  port names): a clash is left out and listed, never overwritten. They
  reach gen, the port names (`XBR_FN`, `name:` hooks, seeds by name, mods)
  and the generation key like hand names. Builds read the committed file;
  the wizard and player builds never fetch or build XbSymbolDatabase.
- **cat**: `config/symbols.xbsdb.toml` committed (230 functions, 34
  globals); three hand names corrected (0x0029817F lib_create_thread,
  0x00333BD1 snd_create_sound_buffer, 0x0036810F lib_xunmount_mu), each with
  a `conflict` note; the symbol-map tests cover the imported names' C
  collisions too.
- **Toolkit** `tools/translation_coverage`: `--library-symbols` marks XDK
  library blocks (library sections whole, the XAPI/CRT span of `.text`),
  tags residue inside them as library and lists the blocks.

## What does not change

The lifted code: gen differs in identifiers, comments and
`recomp_names.h` only (gen_diff). Hooks, seeds and runtime tables stay
keyed by address.
