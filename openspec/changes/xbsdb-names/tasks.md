# Tasks

- [x] 1.1 CLI: `xbsdb` command, harness, pinned fetch and CMake build, names file, tests with a fake harness output
- [x] 1.2 CLI: imported names in symbol_entries, port names, mods, generation key; docs and MIT notice
- [x] 2.1 cat: commit config/symbols.xbsdb.toml; fix the three wrong hand names; regen; gen_diff names only
- [x] 2.2 cat: symbol-map tests cover the imported names' C collisions
- [x] 3.1 Toolkit: translation_coverage --library-symbols (XDK blocks, residue tagged)
- [x] 3.2 Gates: Mac builds and Metal goldens (both games), pytest and ruff (CLI, cat, blinx), toolkit tests
- [x] 4.1 CLI: `xdklib` (COFF archive reader, masked exact match, ties by call targets, callee and global names from relocations), `[pipeline] xdk_symbols` above `imported_symbols`, synthetic-archive tests
- [x] 4.2 cat, blinx: commit config/symbols.xdk.toml (XDK 5849 and 5558, the user's libraries via XBR_XDK_LIBS); regen; gen_diff names only
- [x] 4.3 Gates again (builds, goldens, pytest, ruff, coverage residue)

## Follow-ups (for TASKS.md)

- **Hand names that xdklib contradicts**: the file headers list each
  address a hand name holds beside the XDK symbol. Most agree; a few hand
  names describe a guess (d3d_kick_pfb_flush at D3D::GpuGetOrNewer). They
  are worth a review pass; a rename must follow the port code that uses
  the name.
- **xdklib for Burnout 3** and the other games, with their XDK build's
  libraries.

- **Burnout 3** (and the other games): set `imported_symbols`, run `xbsdb`,
  regen. Burnout 3 links D3D8LTCG and XONLINES; the spike found 320
  functions and 98 globals there.
- **Move the games' CLI pin** to a release with `xbsdb` at the next push
  round (the games build against the local CLI until then).
- **XbSymbolDatabase's param lists** are off by one for four symbols at
  XDK 5558/5849 (XapiThreadStartup, XCalculateSignatureBegin,
  D3DDevice_GetPixelShader, CDirectSound_DoWork): the notes carry them as
  reported; an upstream issue could fix the database.
