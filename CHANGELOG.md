# Changelog

What changed for players in each release of the BLiNX 2 static
recompilation, newest first, in the style of
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Releases are
tagged `vYEAR.MONTH.N`, with `-rc.N` for release candidates, and each
release's section is its notes on the
[releases page](https://github.com/apexJCL/blinx2-recomp/releases).
No release contains game data: you build the game from your own disc.

## [Unreleased]

## [2026.12.5] - 2026-12-27

**LAN co-op: play BLiNX 2's two-player mode with a friend on another
machine on the same network.**

- **LAN co-op:** two machines on the same local network play the
  two-player mode together, each with its own screen and controller. A
  Mac, a Windows PC and a Steam Deck play with each other in any mix.
  Each machine runs the whole game; only the controller presses cross
  the network. Guide: [Online co-op](https://github.com/apexJCL/blinx2-recomp/wiki/Online-co-op) on the wiki.
- **No addresses to type:** host from the menu's Netplay page, and the
  other machine lists the hosts it finds on the network. Pick one, join.
- **Input delay sets itself:** the session measures the link and adapts
  the delay while you play.
- **Your mods stay yours:** a mod that can't keep two games in step is
  held off for that session only, with a note; your config is never
  touched, and the next normal run has it back.
- **Smooth sound in co-op:** when the pair runs below full speed, the
  audio now stretches without changing pitch instead of stuttering.
- **Your own picture:** each player keeps their own render scale, aspect
  ratio and HUD layout, and with the same aspect ratio flares now hide
  behind walls on both machines even at different render scales.
- **A desync no longer freezes both games:** each one plays on alone, and
  the session's saves are not copied back over yours.
- This release plays over a local network only.
- **Sharper above your screen's resolution:** a render scale larger than
  the screen (4x and up on a 1440p monitor) used to sample the frame once
  a pixel, so every scale past the screen's size showed the same jaggies,
  only slower. The frame is now averaged down on Windows, macOS and Linux,
  so the extra scale smooths the edges.

### For developers

- **Pins:** xboxrecomp-cli v0.31.0 and toolkit blinx2-v0.18.2, up from
  v0.30.0 and blinx2-v0.18.1 (2026.12.4). gen/ regenerates on the next
  build (the middleware names below).
- **Names:** BLiNX 2's CRI blocks (ADX audio, Sofdec movies) are marked
  as third-party with `[[pipeline.middleware]]`: unnamed functions there
  read `cri_XXXXXXXX` in gen, CRI's own spellings stay bare (`ADXT_Create`)
  and names of mine there carry `cri_`. CRI names come from the XBE's own
  error strings and, as a names-only dictionary, RE4's CC0 symbol list.
  197 new hand names and 15 renames, derived rows 502 -> 605; 3,419
  functions named (was 3,119), 1,984 marked as CRI. gen changes in names
  only.
- **Co-op decisions:** lockstep over a deterministic run (only presses
  cross the network; every byte of game memory agrees across Metal,
  D3D11 and the Deck). LAN discovery (`net.discover`) and adaptive delay
  (`net.delay_auto`) are on by default, exceptions to my opt-in rule: no
  socket opens in normal play or goldens. Unsafe mods are held off for
  the session's run rather than refused at the handshake. `det.pipe`
  (the render half of a deterministic walk on its own thread) is opt-in:
  a session never turns it on, and both players must set it alike;
  `config.default.toml` lists it commented out. Internet play is not
  part of this release.
- **Toolkit blinx2-v0.18.2:** netplay LAN discovery and the session mod
  hold-off; time-stretched session audio (WSOLA, bit-exact at tempo 1);
  occlusion counts at guest resolution above 1x (`occ_grid`); the
  occlusion settle budget follows `render.scale` (8 ms a 1x step, at most
  32 ms); the present averages a shrunk frame (D3D11, Metal); `det.pipe`
  and deterministic scheduling (direct wakes, one APU grant a step, the
  deterministic threads on one CPU on Linux and Windows); Android asks
  for a 60 Hz display mode and caps `render.scale` by memory.
- **CLI v0.31.0:** `[[pipeline.middleware]]`, third-party ranges whose
  functions read as the library's in gen; the new-game
  `config.default.toml` carries `det.pipe`.

## [2026.12.4] - 2026-12-25

**The cats keep their detailed models in split screen, plus a renderer fix and
names for 539 more of the game's functions.**

- **Detailed cats in split screen:** in co-op and versus the game also
  capped the cats' model detail, so the draw-distance fix brought the far
  scenery back but not the cats' best models. With "Detail and draw
  distance" on, a render scale above 1x and a screen wider than 4:3, the
  cap is lifted too. One side effect, kept on purpose: shots and the
  vacuum aim from the detailed model's hand, as in single player (at most
  2 units off the split-screen model, where a cat is about 13).
- **No more one-frame slabs on Windows and the Steam Deck:** the D3D11
  renderer could hand a big batch of models a half-written vertex buffer
  when its ring wrapped mid-batch, so a skinned model could flash as a
  screen-wide slab for a frame (seen on BLiNX 1's ice stages). A batch
  now always gets one unbroken piece of the ring.

### For developers

- **Pins:** xboxrecomp-cli v0.30.0 and toolkit blinx2-v0.18.1, up from
  v0.29.0 and blinx2-v0.18.0 (2026.12.3). gen/ regenerates on the next
  build: the analysis no longer lifts switch-table runs as code (11 such
  starts in this game; no real function changes).
- **Names:** 502 derived names (`config/symbols.derived.toml`, from
  `xbr derive` with BLiNX 1 as its peer) and 37 hand names for the game's
  own code, XDK library names from the XDK's `.lib` files and
  XbSymbolDatabase, and names for the switch-table runs; gen changes in
  names only. D3DX and zlib data no longer lift as functions.
- **Toolkit blinx2-v0.18.1:** the D3D11 vertex ring never wraps inside a
  batch (one map per batch for all its streams and indices, grown for a
  batch larger than the ring; Metal waits for its last command buffer
  before resetting its rings; `RECOMP_PB_RING_STRESS=N` forces wraps);
  switch-table runs and `not_function` seeds stay out of the function
  list; `div`/`idiv` are defined for a zero divisor and `INT_MIN / -1`;
  `tools/translation_coverage` and `tools/ghidra_naming`; mod API v18.
- **CLI v0.30.0:** `derive` (tiered names from the names a game already
  has, and from a peer game of the same engine), `xdklib` and `xbsdb`
  (XDK library names), `gen_diff` (a regeneration changed names only)
  and `cross_match`; `[pipeline] names` may be the symbol map itself.

## [2026.12.3] - 2026-12-24

**Split screen keeps its detail and draw distance, the diagonal run
forgives like BLiNX 1's, and the toolkit merges upstream xboxrecomp
v0.19.0.**

- **Split screen keeps the far scenery:** in local co-op and versus
  the game lowered every model's detail, cut the views at their 4:3 edges
  and shrank the sky dome, so the lighthouse and the far cliffs vanished.
  With "Detail and draw distance" on (the menu's Mods page) and a render
  scale above 1x at a wide aspect, split screen now keeps single-player
  detail and the full draw distance. It only changes what is drawn,
  never the game's logic; at 1x or 4:3 nothing changes.
- **A more forgiving diagonal run:** with Full Diagonal Movement on, the
  walk reads the left stick the way BLiNX 1 does: the stick's corners
  reach full speed and the dead zone is smaller, so a round pad's
  diagonals get the boost. The camera stick and menus are unchanged, and
  so is everything with the mod off.
- **Play co-op online by streaming:** until online co-op lands, a new
  guide (`docs/online-coop.md`) shows how to share a co-op session over
  Parsec or Steam Remote Play, and how to get your friend's controller
  onto player 2.
- **Your console saves import from an ordinary zip:** the menu's saves
  import refused zips made with Windows' or macOS' own "Compress", since
  those compress their files. It now reads them, with the same size and
  integrity checks as before.
- **Windows builds get past certificate errors:** when setup's download
  failed Python's certificate check (an expired cross-signed certificate,
  or antivirus HTTPS scanning) the build stopped at NSIS or llvm-mingw.
  It now retries through Windows' own downloader, and every file is still
  checked against its pinned sha256.
- **The macOS wizard finds Homebrew when opened from Finder:** it read
  sdl3, openssl and libepoxy as missing even when they were installed, so
  macOS stayed greyed out. It now finds Homebrew, and runs one install at
  a time.

### For developers

- **Pins:** xboxrecomp-cli v0.29.0 and toolkit blinx2-v0.18.0, up from
  v0.28.0 and blinx2-v0.17.5 (2026.12.2). gen/ regenerates on the next
  build: upstream's narrow `div`/`idiv` replace this fork's lift (same
  code, other text), and every build now compiles with
  `-ffp-contract=off`.
- **Toolkit blinx2-v0.18.0:** upstream xboxrecomp v0.19.0 merged (where
  both sides fixed the same thing, upstream's fix is taken; this fork
  keeps its own pushbuffer executor); cross-host determinism for online
  co-op (vendored musl x87 transcendentals, exact `rcpss`/`rsqrtss`, x86
  default NaNs on arm64, occlusion results always waited for in the
  deterministic mode, `tools/det/compare.py`); wheel force feedback with
  a Wheel page and mod API v17; the touch layout editor
  (`touch.active_layout`); deflated entries in the saves import;
  `ARRAY_ELEMENT16` index runs in the walker (about 14% less walker time
  in heavy scenes); and the `rol`/`ror` by `cl` carry fix.
- **CLI v0.29.0:** `det replay` and `det compare`, the cross-host
  determinism gate for online co-op; `report` reads deflated save zips;
  Windows downloads retry a failed certificate check through
  `curl.exe` (Schannel); the macOS wizard finds Homebrew from a Finder
  launch.
- I took upstream's fixes wherever both sides had fixed the same bug, and
  left upstream's software rasteriser and fixed-function work out: they
  are written for upstream's own pushbuffer executor, which this fork
  does not use.

## [2026.12.2] - 2026-12-09

**A toolkit and CLI update: wheels and joysticks, render scale past 4x,
fewer draw calls, recompiler fixes that bring the game closer to the
console, and a wizard that builds on exFAT and FAT32 drives.**

- **Wheels and joysticks:** a wheel, pedal set or flight stick that is
  not a gamepad can now drive the game. On the menu's "Wheels and
  joysticks" page, turn the wheel or press a pedal to bind it, then set
  its range, dead zone and direction. On macOS and Linux (the Steam Deck
  included) for now; Windows comes later. A device you never bind is
  left alone.
- **Render scale past 4x:** the menu's Render scale is no longer capped
  at 4x; the factor is yours to pick. Only your GPU's limits lower it
  (its largest texture size), and each step costs more video memory and
  speed.
- **The wizard builds on exFAT and FAT32 drives:** a build folder on
  such a drive (a USB stick or an SD card, say) made the wizard stop and
  say the release had moved. It now builds there.
- **Fewer draw calls in busy scenes:** batches of triangles stay merged
  when the game sets the same state again, on every renderer.
- **Closer to the console:** when the game tests for zero right after
  two code paths meet, the recompiler now reads the result instead of a
  register the game has just overwritten, so the choices made that way
  come out as on the Xbox. BLiNX 2 has a dozen such places, among them a
  coin-flip in its enemy lists. It also locks `xchg` on memory as the
  console does, leaves the flags alone after a shift by zero, and fills
  memory in checked blocks. The game regenerates with these fixes when
  it builds.
- **Texture packs find more textures:** a pack made from the game's
  files now also matches the textures the game rebuilds as it loads
  them, with no texture dump needed.
- **A missing GPU backend** (D3D11 on a Mac without DXVK-native, for
  instance) now falls back to the CPU renderer with one log line instead
  of failing to start.

### For developers

- **Pins:** xboxrecomp-cli v0.28.0 and toolkit blinx2-v0.17.5, up from
  v0.25.0 and blinx2-v0.17.2 (2026.12.1). The lifter changes the
  generated code, so gen/ regenerates on the next build.
- **Toolkit blinx2-v0.17.3 to v0.17.5:** mod API v13 to v16 (host images
  and file-read filters, origins and `xboxrecomp_mods()` for drop-in mod
  packages, the tilt steering hooks, hidden mods); run-time text redrawn
  at the render scale (`textures.glyphs`, opt-in); an OpenGL ES 3
  backend and the Android APK with its launch page, touch layer and tilt
  steering (this game has no Android target); texture packs matched by
  level 0 after an exact miss; wheels and joysticks on the SDL hosts
  (`input.joysticks`); the overlay inside the window's safe area; and
  the lifter fixes: the zero-flag join, atomic `xchg` on memory, shifts
  by `cl` at a zero count, single reads for memory read-modify-write and
  `div`, and bounded `rep stos` fills; and `render.scale` with no fixed
  top (only the GPU's limits lower it).
- **CLI v0.26.0 to v0.28.0:** drop-in mod packages (`mods`), `--ccache`
  and per-stage generation keys, `enhance textures` AFS and TIM2
  sources, `sharpen`, level-0 keys and the ASTC stock cache, `golden run
  --backend gles`, the Android target in the wizard for games that list
  it, the wizard's headless `--prepare` and `--play` for RecompLauncher,
  and the wizard on drives that record no owner.
- `[pipeline] adx_notice = false`: `analyze` prints only the one-line
  CRI ADX finding, since this game's guest threading is settled.

## [2026.12.1] - 2026-12-03

**A toolkit and CLI update: a reworked in-game menu, the Mac wizard's
new download name and steadier code discovery when the game builds.**

- **A reworked in-game menu:** sections sit on an icon rail with a help
  pane beside them, and the pad drives it all (LT and RT page between
  sections, the right stick scrolls the help, Start closes). Resetting
  settings on the Files page asks first, and the stock theme is clearer,
  with the Atkinson Hyperlegible face. The Render page's "Menu colours"
  row switches to a theme in the game's own colours; stock stays the
  default.
- **Windows builds get past a broken download mirror:** the wizard's
  setup fetched NSIS from whichever SourceForge mirror it was sent to,
  and one with an expired certificate stopped Windows builds in France.
  It now tries four named mirrors, each checked against the same
  sha256.
- **The Mac wizard has a new file name:**
  `blinx2-wizard-<version>-macos-arm64.zip` (it was `-macos.zip`), the
  name game launchers look for. A wizard you already have still finds
  new releases.
- **Every setting in the default config:** `config.toml` now lists the
  toolkit's newer settings with a comment each (the master volume,
  ambient occlusion, overscan, the menu's size and more), and the README
  names the menu's Audio page.
- **Steadier code discovery when the game builds:** the toolkit now
  finds by itself the functions the game's hand-made lists supply, and
  no longer mistakes jump tables or padding for code.

### For developers

- **Pins:** xboxrecomp-cli v0.25.0 and toolkit blinx2-v0.17.2, up from
  v0.24.0 and blinx2-v0.17.0 (2026.12.0).
- **Toolkit blinx2-v0.17.1:** shadow volumes that count into destination
  alpha skip the Hor+ 2D layer test on both backends; function discovery
  finds the starts the seed lists carried (EH unwind funclets,
  field-store dispatch, `call; int3` ends, tail jumps) and no longer
  starts functions on switch tables or padding; the recompiler removes a
  stale `recomp_stubs_unresolved.c` once nothing is left unresolved.
- **Toolkit blinx2-v0.17.2:** the menu rework (icon rail, help pane,
  pad-first focus, reset dialog, Atkinson Hyperlegible Bold, an opt-in
  game colour theme from `[overlay.theme]`), on-screen touch controls
  for iOS and Android, iPadOS and iPhone builds, `textures.edits` edit
  packs, mod API v12 (entry registers for hooks),
  `XBOX_SET_FOLLOWS_ASPECT`, the HUD table's `[[projection]]` and
  `[[split]]` rows, fixed-function lit colours under vertex programs,
  and a POSIX contiguous-RAM mapping leak fixed.
- **CLI v0.25.0:** launcher listings (`.decompbuddy.json` at every public
  export, `recomplauncher.json` from `[wizard.launcher]`), `enhance
  textures unpack` and `repack`, doctor notes for missing
  `config.default.toml` rows, a WARNING naming unresolved indirect calls
  in golden and bench runs, and goldens must pin the menu and the stats
  overlay off; `setup` falls back to four named SourceForge mirrors when
  the NSIS download fails, `hud-map` knows `[[projection]]` and
  `[[split]]`, and `enhance overlay` makes the menu's game colour
  theme from the owner's dump.

## [2026.12.0] - 2026-12-01

**A faster wide screen, the HUD gauge in its frame at 16:9, and a stage
editor for modders.**

- **The HUD gauge at 16:9:** the items and battery capsules inside the
  gauge under Time move with its frame at wide aspect ratios instead of
  drawing outside it.
- **Faster frames in wide screen:** draws now merge under Hor+ and
  `render.snap_2d` too, as they did at stock.
- **Stage edit, a mod for modders (off by default):** applies the
  placement edits made in the CLI's Godot placement editor (move, remove
  or copy enemies, items and gimmicks), reloads them live when the file
  changes, and can boot straight into a stage. Path-walking enemies
  return to their path, and item edits reach two-player sessions too
  (one M13 item excepted).
- **The debug menu mod** says why some entries are skipped: they were
  tested broken.

### For developers

- **Pins:** xboxrecomp-cli v0.24.0 and toolkit blinx2-v0.17.0, up from
  v0.23.0 and blinx2-v0.16.0 (2026.11.3).
- **Toolkit blinx2-v0.17.0:** upstream xboxrecomp v0.18.0 merged (its
  x86-64 MMIO forms, the `+inf` w rule, heap split and 64 KB VA
  alignment by default); mod API v11 (`input_watch`, `placement_delta`,
  `file_watch`); `RECOMP_NT_VA_ALIGN`; Hor+ post passes over the whole
  wide frame; `RECOMP_TRACE=skip`; `prof_buckets.py --top`.
- **CLI v0.24.0:** `[[xbe.variant]]` for a dump one patch away from a
  listed one; `[mods] hook_functions` takes `name:<name>`; `extract
  --placements` ships a Godot placement editor, and `extract
  delta-check` validates its files.

## [2026.11.3] - 2026-11-27

**Native Linux and the Steam Deck without Proton, a vsync switch and a
volume knob in the menu, and faster frames on the Deck.**
BLiNX 2 also gets the BLiNX 1 way of running diagonals.

- **Full Diagonal Movement**, a new mod: diagonals run up to 1.69x as fast
  as straight, as in BLiNX 1. Pads and the keyboard need Controls >
  Sticks > Square left stick. Off by default.
- **Speed readout**, a debug mod: shows Blinx's run speed on screen, 1.00
  straight, up to 1.69 on diagonals with Full Diagonal Movement. Off by
  default.
- **Sharper text with texture packs:** the font, ui and text classes get
  mip chains, and the gap between glyphs in the font atlas is fixed.
- **Native Linux.** The game now has a native Linux build of its
  Direct3D 11 renderer (dxvk-native), so SteamOS no longer needs Proton.
  `install.sh` copies an existing Proton install's saves and settings
  over. A game started on a Steam Deck outside Steam warns that Game Mode
  controls need Steam.
- **Vsync on the menu** (`present.vsync`). Stock stays the default.
- **Master volume** (`audio.volume`) on a new Audio page in the menu.
- **The same menu everywhere:** holding Back+L3 opens the menu and F3
  shows the stats strip, as in every game. The menu is drawn at the
  display's native resolution, so it stays sharp at any render scale.
- **Texture packs:** pick a pack by name on the Pack page. Pack v5
  recolours palettised textures from the live palette, and pack v6 gives
  shrunk text and 2D art mip chains, so text at 2x and 3x is no longer
  doubled or stair-stepped.
- **Faster frames:** the GPU command walker now runs ahead of the game
  by default, the occlusion wait happens on the GPU instead of a spin,
  draws merge across more state changes, and stdio is buffered on
  Windows.
- **Fixes:**
  - Textures that use signed channels now filter correctly on D3D11 and
    Metal.
  - A pad button held while the game boots no longer fires on the first
    frame.
  - The recompiler no longer reads unset CPU flags where code paths join.
- **Crash reports:** a `[FATAL]` line on every host when startup config
  fails.

### For developers

- **Pins:** xboxrecomp-cli v0.23.0 and toolkit blinx2-v0.16.0, up from
  v0.21.0 and blinx2-v0.14.0 (2026.11.2).
- **Present shaders come from the toolkit:** librashader and the
  `shaders/` presets are staged beside every exe that links the
  enhancements layer, so the game's own `xboxrecomp_present_shaders` call
  is gone.
- **A key that waited for the pin:** `[enhance.textures]` describes the
  whole-game texture pack for `blinx2 enhance textures`; v0.21.0 refused
  the table.
- **Toolkit blinx2-v0.16.0:** the dxvk-native D3D11 backend for Linux
  and librashader's D3D11 runtime there; the occlusion settle on the GPU;
  the checkpoint and semaphore defers, on by default; walker decode trims;
  `d3d11_prof` GPU timestamps and `host_prof`; PNG frame dumps on writer
  threads; `recomp --trace-stores`; `RECOMP_TRACE=suspend`; flags assigned
  at joins the recompiler cannot follow; the NOTICE's LGPL list and the
  patched librashader.so.
- **CLI v0.23.0:** `package` for native Linux, with the migration from a
  Proton install; `.recomp.json` for recomp.fyi; `doctor` warns on menu
  drift; `disc run` and `disc list`; `bench golden` ships hdd seeds and
  pad files to native Windows hosts; the build wizard's redesign (welcome,
  update path, help report); `enhance` packs v4 to v6 (recolour, mips,
  detile, dering, tone flattening); `report` replays menu bug reports; a
  disk-floor guard.

## [2026.11.2] - 2026-11-04

**Play in your language, bring your saves, and a menu you can read on the
Deck.** This release also smooths stage 2 at 16:9 and tidies the
widescreen HUD.

- **Your language.** The menu's Game page now offers the six languages
  BLiNX 2 ships in. Pick one and the game uses it from the next start;
  English stays the default.
- **Bring your saves.** `./blinx2 saves import --from PATH` brings saves
  from a console copy, another install or a zip (the menu's Saves export
  too) into your game, re-signed for your build. Your current saves are
  backed up first. See "Bring your saves" in the README.
- **A menu sized for your screen.** On the Steam Deck the menu is now
  large enough to read, and on a high-DPI desktop it follows your scale.
  Render scale and shaders no longer change its size, the Size setting
  applies at once, and taps reach every button at render scale 2 and 3.
- **Stage 2 at 16:9 no longer slows down.** Widescreen kept the game from
  merging its draws, so it issued over twice the draws of 4:3; it merges
  them again, with the same picture.
- **Widescreen HUD:** the boss health bar and the boss stage's Team block
  sit at the screen edges at 16:9, and a long health bar no longer splits
  in two (GitHub #6).
- **BLiNX 1 crystals, now named for what they do.** The crystals mod is
  now "BLiNX 1 crystals" on the Mods page: turn it on to collect crystals
  the BLiNX 1 way, in a row of four. Heart crystals now show in the row,
  drawn with the heart above your heart gauge, and the hearts above the
  gauge light up for them again. Your
  `mods."crystals.enable"` setting and `RECOMP_CRYSTALS` keep working.
- **Bloom on the Mods page.** The game's bloom, the project's first
  tweak, is now a mod: turn it off or set its strength (0 to 2) from the
  menu and see it at once. Your `[fx] glow` and `glow_intensity` settings
  and the `RECOMP_GLOW` keys keep working as before.
- **Free camera from the Deck's pad.** Hold Back then R3 for 0.4 s to
  start and stop the free camera where Guide never reaches the game (Steam
  on the Deck, the Game Bar on Windows), as Back+L3 opens the menu.
- **See the stage's collision.** A new Collision mod on the Mods page
  (F4) draws the stage's collision around you in the game itself,
  coloured by slope, with x-ray and edge options. It is off by default
  and only for the curious: it changes nothing in play.
- **A clear warning for another release.** If your dump is another
  region or revision than the one this port was made from, the wizard
  says so and asks before building, instead of failing at the very end
  with no reason.

### For developers

- **Pins:** xboxrecomp-cli v0.21.0 and toolkit blinx2-v0.14.0, up from
  v0.20.0 and blinx2-v0.13.0. The bootstrap `blinx2.py` is unchanged.
- **Keys that waited for the pin:** `[xbe] region`, `version` and `title`
  record the reference release, so `fingerprint`, `doctor`, the wizard
  and the build stamp (`release=`) name a dump of another release;
  `[saves]` describes the save import; `[system] languages` lists the six
  languages for `system.language` (`RECOMP_SYSTEM_LANGUAGE`). v0.20.0
  refused all three.
- **Readable gen names:** `[pipeline] symbols` points analyze at
  `config/symbols.toml`, so 196 gen functions carry their reverse-
  engineered names. Gen is otherwise identical to a stock regen.
- **Mod API 8:** a 3D debug draw (`draw3d_*`) over the frame at the flip,
  on D3D11 and Metal; the collision mod is its first user. The CPU
  backend draws nothing yet.
- **Texture dumps for packs:** `RECOMP_DEBUG=tex_dump=<dir>` writes each
  texture once by the hash the pack loader looks up; the texture
  inventory in `analysis/` sizes the upscale work.
- **Toolkit groundwork, off by default:** the in-window game reset's stop
  probe, statics scan and guest unwind (openspec `game-reset`), and
  deterministic mode stepping its clock only at frame-wait loops (about
  32 flips per virtual second, up from 8).
- **`.gitattributes`:** JSON stays LF on Windows checkouts, so a
  `core.autocrlf=true` clone never rewrites `hook_functions.json`.

## [2026.11.1] - 2026-11-03

**The Windows build wizard works again, and your saves can travel.**
2026.11.0's wizard stopped partway on many Windows PCs; this patch fixes
it and brings a mouse-friendly menu along.

- **Windows wizard fixed.** Builds on a stock Windows PC finish again: no
  more `UnicodeEncodeError` in the hook scan, no more refusal of
  `shaders/param-kinds.toml`, and Retry works after a failed step.
- **Move your saves.** The menu's new Saves page exports your saves to a
  zip and imports one on another PC. Your current saves are backed up
  first, and the game closes so its next start loads the imported ones.
- **Share your settings.** The Files page exports your settings or a
  shader profile and imports one back, with a file browser in the menu.
- **The menu takes the mouse.** Hover, click, drag sliders and scroll;
  an on-screen keyboard pops up for renames on a touch screen.
- **A tidier menu.** Compact and expanded sizes (R3), a toolbar that
  folds to icons and button glyphs in the footer.
- **Free camera, easier to fly.** A small indicator and a controls
  reminder while you fly, bindings drawn as the buttons and keys you
  press, mouse buttons for fly controls and one row to reset them.
- **Fixed:** at 16:9 the lit heart crystals now move with the health
  panel instead of floating at their 4:3 spot.

### For developers

- **Pins:** xboxrecomp-cli v0.20.0 and toolkit blinx2-v0.13.0, up from
  v0.19.0 and blinx2-v0.12.0. The CLI writes every text file as UTF-8,
  clones the toolkit with `core.autocrlf=false` and heals an older CRLF
  clone; the toolkit's `.gitattributes` keeps packaged text LF. The
  bootstrap `blinx2.py` is the CLI's refreshed template.
- **Why a patch release:** the fix lives in the CLI and the toolkit, and
  the wizard runs the pinned CLI, so the pins had to move before players
  could build again. The menu and mod changes already on the toolkit
  come along rather than being held back.
- **Collision class names:** `[[extract.collision_class]]` rows name
  BLiNX 2's collision classes in `blinx2 extract --collision`, so the Godot
  scene lists them by name. v0.19.0 refused the key, so the table waited
  for this pin.
- **Mod API 7:** `glyph_name`, the `{ctl:}` token and a per-mod status
  panel; the free camera's flight panel uses them. Off with the camera,
  so goldens draw nothing.
- **Deterministic mode** (`RECOMP_DEBUG=deterministic`, off): a virtual
  clock, a fixed thread order and pad records on the title's poll clock,
  so a pad replay repeats state hash for state hash on one host. It is
  a debugging tool; stock runs read the clock as before.
- **Frame dumps as PNG:** `blinx2 frames compact` keeps dumps lossless
  at a fraction of the BMP size, and the shot tools read both.

## [2026.11.0] - 2026-11-01

**A widescreen HUD, sharper CRT shaders and a handful of new mods.**
Everything new is off until you turn it on, except the HUD at the
screen edges, and that one changes nothing at 4:3.

- **Widescreen HUD.** At 16:9, 16:10 or 21:9 the HUD moves out to the
  edges: panel, Time and radar on the left; TS, the item counter, the
  goal message and the REW/PAUSE legend on the right. On by default;
  *HUD at the screen edges* on the Mods page turns it off, live.
- **The title movie fills a wide screen.** It crops to the width instead
  of sitting in black bars (`display.movie` brings back `black` or `fit`).
- **CRT shaders fixed at high scales.** The shader picture sits in the
  game's frame, and the scanlines no longer band at render scale 2 or 3.
- **Shader profiles.** Chain up to 8 shaders, tune them, save them by
  name on the Shaders page and switch between them. On/off effects are
  toggles now, not sliders.
- **A friendlier menu.** Changed rows are marked, Save and Revert work
  from any page, leaving with unsaved changes asks first, and the
  selected row explains itself in the footer.
- **Free camera on the Mods page.** Turn it on, set speed, mouse
  sensitivity, invert and fast/slow, and rebind its controls there.
  Guide+Y starts it on a pad.
- **New mods, all off until you pick them:**
  - **Enemies:** spawn a copy of the nearest enemy, defeat the nearest
    one, or give enemies up to 10 times the hp.
  - **Crystal sets:** BLiNX 1's rules, where a row of crystals grants a
    time control (Sweepers stages).
  - **Shop:** change shop prices and gun power, speed and ammo. Never
    saved; off puts them back.
  - **Debug menu:** opens the game's own debug menu and stage select
    from the title screen.
- **The real audio DSP, on by default.** The game's own reverb, effect
  sends and mix, instead of a plain stereo fold. `RECOMP_APU_DSP=0` in
  `config/launch.env` brings the old sound back.
- **Less disk wear.** The cache partition lives in memory (up to the
  console's 750 MB) instead of being rewritten on your disk.
  `ram_cache = false` under `[storage]` puts it back on the disk.
- **Fixed:** rewinding no longer loops when the cache partition is full.
- **Heads-up:** the free camera's default keys moved: End freezes the
  world and Home resets the camera (were F8 and F5). The old
  `free_*_key` lines in your `config.toml` still work.

### For developers

- **Pins:** xboxrecomp-cli v0.19.0 and toolkit blinx2-v0.12.0, up from
  v0.16.0 and blinx2-v0.9.0. The toolkit adds the HUD anchor layer with
  its `full` stretch key, mod API v4 to v6 (hooks on recompiled
  functions, `guest_call`, `guest_alloc`), shader profiles, the menu's
  Save and Revert, and the lifter's 8- and 16-bit `mul`/`div` (19 sites
  in gen change).
- **Why the HUD mod is on by default:** it is the one exception to
  default-off among the mods. At 4:3 it returns before any table lookup,
  so stock frames are untouched, and wide-screen players should not have
  to find a switch to see their HUD. The table keys 201 call sites in 18
  groups; each moved draw is restored byte for byte after it. Goldens run
  with `mods=none`.
- **Why `display.movie = "fill"`:** at 16:9 a cropped title movie looks
  better than a stretched or pillarboxed one. It does nothing at 4:3.
- **Regenerate gen:** the HUD, entities, shop and walls mods add hook
  slots (`config/hook_functions.json`), so a build tree needs
  `blinx2 analyze` then `blinx2 recomp`.
- **Mod APIs:** the entity API (`src/ent_api.h`: list, spawn, kill and
  hp scale for class-1 enemies, run on the guest thread through
  `guest_call`) and the shop and weapon API (catalogue, story-shop price
  lists, weapon stats) give mods typed access instead of raw guest
  memory.
- **Walls (experimental, off):** a `walls` mod keeps the near face when
  the player sits inside a wall thinner than its own diameter, where the
  game's single best contact can push it through. That clip happens on
  original hardware too and may matter to speedruns, so it stays opt-in.
- **Gamepads on by default on every host,** macOS included; only an
  input script or `RECOMP_HOST_PAD=0` keeps them out. Packaged builds
  already had them on.
- **Per-title hard disk:** dev runs without `RECOMP_HDD_DIR` now use
  `<data>/xboxrecomp/<title id>`, copying old saves once from the shared
  root. Installed builds are unchanged.
- **Pad scripts and recordings** (`RECOMP_PAD_SCRIPT`, `pad_record`) now
  drive BLiNX 2, which polls its pads itself, and recordings can anchor
  to file opens so a longer load no longer drifts the presses.
- **Symbol map and extraction:** `config/symbols.toml` gathers the
  functions, globals and fields named so far, each with its source, and
  imports into Ghidra; feeding it into gen through the CLI's
  `[pipeline] symbols` comes later. `blinx2 extract` turns the owner's
  stages into a local Godot project, with floor reflections, mirrored
  skies and additive glows; nothing it writes is shared.
- **Extract keys:** `[extract]` in `game.toml` gains the stages'
  collision trees (M64 has none), the placement sets with per-stage
  layers, and 168 placement models with the collectible set, for
  `blinx2 extract --collision` and `--placements`.
- **Why the DSP is on:** it is the faithful path; the stub skipped the
  game's effects mix. The default moved into the toolkit
  (`XBOXRECOMP_APU_DSP` ON where a dsp56300 archive exists), and a tree's
  own OFF stays OFF.

## [2026.10.4] - 2026-10-29

**CRT shaders, an in-game menu and a lighter Steam Deck.** Everything new is
off until you turn it on, except the menu, and the menu only shows when you
open it.

- **CRT looks.** Shadow mask, scanlines and a gentle curve on the final
  picture: `crt-lottes`, `crt-lottes-fast`, `crt-hyllian`, or AMD's `fsr`
  upscaler. Metal and Direct3D 11, with nothing extra to install on
  Windows.
- **A Shaders page.** Pick a shader in the menu and tune its curvature,
  mask, scanlines and bloom live, with a Reset to preset. Save keeps only
  what you changed. The page shows only where this system can run the
  shaders.
- **An in-game menu, on by default.** F10, Guide+A or Back+L3 held for a
  moment (and an Elite's P1 on macOS) opens it over the game: change the
  options while you play, rebind the host actions, turn mods on or off. On
  a Steam Deck, SteamOS keeps Guide+A: use Back+L3, or bind R4 to F10 once
  in Steam Input.
- **A stats strip.** F3 shows fps, frame time, pacing, scale and backend in
  the corner.
- **Lighter on the Steam Deck.** A heavy frame's draw work went from about
  18.5 to 14.4 ms.
- **Render scale switches at once.** Textures stay loaded when you change
  the scale, on Metal and Direct3D 11.
- **Clean 2D at high scales.** "2D on guest grid" (`render.snap_2d`, on
  the menu's Render page) removes the seams in loading screens and HUD
  tiles at scale 2 and up.
- **Character detail mod.** On the Mods page: characters keep their
  detailed models further away, following the render scale.
- **Borderless fullscreen on macOS.** No separate Space, and Cmd-Tab away
  and back just works.
- **The far sea fills widescreen.** The distant sea now reaches the
  edges at 16:9 and wider.
- **Nintendo pads by position.** On macOS and Linux, Switch Pro and
  GameCube pads map like an Xbox pad: the right face button is B whatever
  its label says. Windows is unchanged.
- **Heads-up:** if you edited `[input.bindings]` or `[input.actions]` in
  `config/config.toml`, some names changed. See below.

### Breaking: new names for controls and keys

The game now uses upstream xboxrecomp's names in `[input.bindings]` and
`[input.actions]`. The old names are not read any more: rewrite your own
lines with the table below (`config.default.toml` is updated for you).
Until you do, each old name logs an `unknown control`, `unknown input` or
`unknown name` line, and:
- an old control name (`ltrigger = ...`) is ignored, and that control
  keeps its default;
- an old key name is skipped but the rest of the line still applies, so a
  line left with no valid entries unbinds that control
  (`start = "KPEnter"` leaves Start with no key);
- an action line such as `menu.open` keeps only its valid entries.

| Old | New |
|---|---|
| `ltrigger` `rtrigger` | `left_trigger` `right_trigger` |
| `lthumb` `rthumb` | `left_thumb` `right_thumb` |
| `lstick_up` `lstick_down` `lstick_left` `lstick_right` | `left_stick_up` `left_stick_down` `left_stick_left` `left_stick_right` |
| `rstick_up` `rstick_down` `rstick_left` `rstick_right` | `right_stick_up` `right_stick_down` `right_stick_left` `right_stick_right` |
| `back+lthumb@400` (the menu chord) | `back+left_thumb@400` |
| `KP0` .. `KP9` | `Numpad0` .. `Numpad9` |
| `KPEnter` `KPPlus` `KPMinus` | `NumpadEnter` `NumpadAdd` `NumpadSubtract` |
| `KPMultiply` `KPDivide` `KPPeriod` | `NumpadMultiply` `NumpadDivide` `NumpadDecimal` |
| `LBracket` `RBracket` | `LeftBracket` `RightBracket` |
| `MouseLeft` `MouseRight` `MouseMiddle` | `Mouse1` `Mouse2` `Mouse3` |

Every other name works as before (`Return`, `Esc`, `Mouse4`, `WheelUp`
...), and `Pause`, `CapsLock` and `Control` are new. `RECOMP_TRACE=key`
prints each key by its new name (`[KEY] down enter`). The full list is in
`docs/input.md`.

### For developers

- **Pins:** xboxrecomp-cli v0.16.0 and toolkit blinx2-v0.9.0, up from v0.10.1
  and blinx2-v0.6.0. The toolkit now carries upstream xboxrecomp v0.15.0
  and v0.16.0, and the POSIX hosts link SDL3 instead of SDL2.
- **Why the menu is on by default:** closed, it draws nothing and takes no
  input but the Guide+A and Back+L3 chords, and players should find F10
  without editing a file. A Deck A/B at stage 1 read 30.00 flips/s with it
  on and 29.99 off. `enabled = false` under `[menu]` turns it off; the
  goldens run with `RECOMP_MENU=0`. Every other new option stays off by
  default.
- **Why the rename breaks old configs:** one vocabulary with upstream
  means every game on the toolkit reads the same file the same way. An
  old name is refused and named in the log, never guessed at.
- **Shaders:** `present.shader` (`RECOMP_PRESENT_SHADER`, default `none`)
  runs a RetroArch slang preset through librashader v0.12.0 at present.
  The library is fetched at build time, pinned by sha256, and loaded at
  run time, never linked: without it the game logs one line and looks
  stock. On x86-64 Windows it is the toolkit's own D3D11-only build of the
  unmodified v0.12.0 source, which imports only system DLLs, so it runs
  on a stock Windows 11 without D3DX9 or the Visual C++ runtime. The CPU
  renderer ignores it.
- **Licences:** every package carries the full third-party notices. The
  Windows exe's MinGW-w64 and llvm-mingw runtime terms are in `LICENSES/`
  with a `NOTICE` naming what each one links; the macOS app ships each
  bundled dylib's licence in `Resources/LICENSES` with
  `BUNDLED-LIBRARIES.md`; librashader's MPL-2.0 text and crate notices sit
  in `shaders/`.
- **Shader parameters:** the Shaders page reads each preset's
  `#pragma parameter` table and sets values live on Metal and D3D11.
  Overrides live in `[present.shader_params.<preset>]` as
  `<param> = <number>`, and `RECOMP_MODS_DESCRIBE=json` lists every
  bundled preset's parameters. My wrapper presets calm the curvature
  (crt-lottes `warpX` 0.031 to 0.01, `warpY` 0.041 to 0.02; crt-lottes-fast
  `CURVATURE` 0.02 to 0.01); the vendored upstream files are untouched.
- **No fringing under gamescope:** with a shader running, the present
  surface is the output, not the 640x480 frame, so gamescope no longer
  rescales the mask and scanlines by a non-integer factor.
- **Deck draw cost:** D3D11 skips unchanged vertex constants and
  output-merger state, and the pushbuffer decode and per-batch setup are
  memoised within a flip (Metal gets the constant-upload skip too).
  `RECOMP_D3D11_MEMO=0` turns the skips off for A/B runs.
- **Audio:** the stub fix promised in v2026.10.3 ships: the stub re-arms
  its interrupt only when the sequencer is switched off, so the game's
  audio recovery runs once per boot, not about 23 times a second. The
  emulated audio DSP (MIT dsp56300 JIT) is now compiled into every build,
  but the stub stays the run-time default until the DSP shows no frame-rate
  cost; `RECOMP_APU_DSP=1` turns it on.
- **cpuid:** the game sets `RECOMP_CPUID_NO_SIMD=1` by default again. The
  v0.16 toolkit reports MMX and SSE in cpuid, and the game's MMX JPEG
  decoder has not been checked lifted yet; `RECOMP_CPUID_NO_SIMD=0`
  reports them.

## [2026.10.3] - 2026-10-21

**Updating works again.** If v2026.10.2 failed to build when you updated an
older install, run this release's wizard and choose Update.

- **Updates that build.** The wizard now moves the toolkit to this
  release's version before it builds, so an update no longer compiles
  against old code.
- **Clearer build errors.** When a build fails, the wizard shows the
  compiler's error lines first, not just the end of the log.
- **Widescreen and free camera, documented.** The README now has sections
  and screenshots for `[display] aspect` (Hor+ 16:9, 16:10, 21:9) and the
  free camera (F6), plus the new options in the settings table.

### For developers

- **Pins:** xboxrecomp-cli v0.10.1 and toolkit blinx2-v0.6.0 (unchanged),
  so the game runs the same code as v2026.10.2.
- **Why updates broke:** setup only checked that a toolkit clone existed.
  An update moved the `[toolkit]` pin but kept the clone at the first
  setup's tag. The CLI now marks the clones it makes and moves a marked
  clone to the pin (a developer's own checkout is left alone), and
  `doctor` reports a clone that is off its pin.
- **New release gate:** `scripts/release_build_check.py` builds a clone of
  the previous release, updates it in place and packages it, the path
  that broke. It reproduces the v2026.10.1 → v2026.10.2 failure, and
  `docs/packaging.md` runs it before every tag.
- **Coming next, already merged in my toolkit:**
  - **Audio stub fix.** The stub that stands in for the audio DSP re-armed
    its interrupt on every recovery, so the game ran its audio recovery
    about 23 times a second. It now runs once per boot. It ships in the
    next toolkit release.
  - **An emulated audio DSP**, opt-in at build time and at run time. The
    stub has no DSP, so games lose reverb and 3D effects, surround is
    folded to stereo, and Burnout 3's menu music is silent. The real
    programs now run on the MCPX's two DSPs through the MIT-licensed
    dsp56300 JIT. It stays opt-in until the goldens and the Deck and
    Windows numbers show it costs no frame rate. Licence rule: permissive
    or LGPL code only, no GPL, so the glue is written from hardware facts,
    not from xemu's GPL files.
  - **Groundwork for a native Linux build** (x86-64 MMIO handling). The
    plan: native by default on SteamOS with Proton as the opt-in, after
    the move to SDL3.

## [2026.10.2] - 2026-10-21

Widescreen, a free camera and a friendlier build wizard. Built with
xboxrecomp-cli v0.10.0 and the toolkit at blinx2-v0.6.0. Every new option
is off by default, so the game looks and plays as before until you turn
one on in `config.toml`.

### Added
- Hor+ widescreen on Metal and Direct3D 11: `[display] aspect = "16:9"`
  (or `"16:10"`, `"21:9"`) shows more of the world at the sides instead of
  stretching it. The HUD keeps its 4:3 layout, and `movie` chooses how
  the cutscene movies fill the wider frame (`"black"`, `"fit"`, `"fill"`).
- A free camera: `[camera] free = "on"`, then F6 starts and stops it. Fly
  with the pad or the mouse while BLiNX stands still; F8 stops and
  restarts the world, F7 shows or hides the HUD and F5 goes back to the
  game's camera. The keys and speeds are in `config.default.toml`.
- `[display] overscan` crops the edges of the picture, as a TV did, for
  games that leave a border there. 0 (the default) shows the whole frame.
- The build wizard can build for several platforms in one go, and its
  Welcome page, Fresh and Update choices and error messages are clearer.

### Fixed
- Audio under Proton (Steam Deck, Linux) has a deeper buffer, which
  removes the occasional crackle when the game is idle.
- macOS: events the game sets and resets in quick succession now wake
  every thread waiting on them, as on Windows.

## [2026.10.1] - 2026-10-17

Updates are now patches: from this release on, the build wizard
rebuilds only what changed and installs it over your current version,
instead of downloading and building the whole game again. Built with
xboxrecomp-cli v0.8.0 and the toolkit at blinx2-v0.5.1.

### Added
- Incremental builds and patch installers. Rebuilding gives the same
  files byte for byte, so an update ships only the files that differ
  from your installed version. A 2026.10.0 install can take this
  release as its first patch; on Windows, the first update moves the
  install to the new versioned layout and may be a full install once.
- `docs/frame-generation.md`: how to get a 60 fps look with outside
  frame-generation tools (Lossless Scaling, lsfg-vk) while the game
  itself runs at its stock 30 fps.

### Fixed
- Direct3D 11 and Metal: texture-shader clip planes now cut what they
  should, as the software renderer already did. No BLiNX 2 scene seen
  so far uses them, so nothing in the game is expected to look different.

### Known issues
- The game crashed once in stage 5-1 on macOS, after about 90 seconds;
  it has not happened again in later runs and is still being watched.

## [2026.10.0] - 2026-10-17

The first stable release. It builds and installs the game from your own
disc image with the build wizard for Windows, macOS and Linux (Steam Deck
included), and fixes what the release candidates left open. Built with
xboxrecomp-cli v0.7.7 and the toolkit at blinx2-v0.5.0.

### Added
- Anisotropic filtering: `aniso` under `[render]` in
  `config/config.toml` (2 to 16; 0, the stock look, by default) sharpens
  ground and walls at a distance, on Direct3D 11 and Metal.

### Fixed
- The game no longer freezes after the Tom Tom Gang rank exam.
- macOS: the game no longer crashes when started from the Finder,
  including the first boot with no saves.
- Steam Deck: controllers work again. The Proton release the bundle used
  started no controller driver, so the game saw no pads; the Deck build
  now uses GE-Proton11-7, which updating downloads once.
- Steam Deck: a second launch while the game is starting says so instead
  of starting it twice, and the "Checking the Steam Linux Runtime" notice
  shows only once.
- Controllers: a pad connected after launch on macOS and Linux is picked
  up, and a replugged pad takes its old port back. A controller on a
  second slot (Steam Deck Desktop Mode) now reaches player 1.
- The stage 1 ocean and the Boss 3 ripple draw their bump-mapped
  surfaces instead of a plain texture. The Direct3D 11 side is by
  [@hgeorgilas](https://github.com/hgeorgilas).
- The characters on the Story Mode menu no longer go missing.
- Sound: a voice the game is still updating no longer plays as a short
  burst, and a wide ADPCM block no longer overruns the decoder. Both
  fixes build on Matt Graham's ([@MattSG](https://github.com/MattSG))
  voice processor work in upstream xboxrecomp
  ([#217](https://github.com/sp00nznet/xboxrecomp/pull/217)); he
  co-authors them.
- The game's cache files no longer share a folder with the hard disk's
  cache partitions, where they could collide.

### Known issues
- The game crashed once in stage 5-1 on macOS, after about 90 seconds;
  it has not happened again in later runs and is still being watched.

## [2026.10.0-rc.2] - 2026-10-15

### Added
- The wizard's Building page lists each part of the build in order, with
  its own progress, time and log, and shows that the build is still
  working during the long, quiet recompile step.
- You choose where the finished build goes; by default it is a folder
  beside the wizard, not hidden in your user data.
- When a build fails, the wizard shows which step failed, an excerpt of
  its log and the folder with the full logs.
- Credits for this project, the tools it is built with and the
  third-party software, with their licences in `NOTICES.txt`.
- The wizard has a gamepad icon on every platform.

### Changed
- The font hint for the sharper HUD appears only when the font is
  missing, with a link to get it.
- Stopping a build asks first and says what a new run will reuse.
- Releases carry these notes, and release candidates are marked as
  pre-releases.
- Built with xboxrecomp-cli v0.7.5 and the toolkit at blinx2-v0.3.1
  (unchanged).

### Fixed
- The build wizard now builds on Windows. In rc.1 a Windows build stopped
  while packaging; the setup program's disk space estimate also left out
  the game files.

## [2026.10.0-rc.1] - 2026-10-15

The first release with downloads: a build wizard for Windows, macOS and
Linux (Steam Deck included) that builds and installs the game from your
own disc image. Built with xboxrecomp-cli v0.7.2 and the toolkit at
blinx2-v0.3.1.

### Added
- The build wizard: download the one for your system, point it at your
  disc image or dump folder, pick the options, and it fetches the tools,
  builds the game and installs it. Options: render scale (1x, the stock
  640x480, up to 4x), fullscreen, and a sharper HUD and menus redrawn
  from your own game files.
- Building by hand in one command from a disc image (`.iso`) or a dump
  folder: `./blinx2 /path/to/BLiNX2.iso`.
- Bundles for the Steam Deck and Linux (Direct3D 11 under Proton), macOS on
  Apple silicon (Metal) and Windows (Direct3D 11).
- Controllers, keyboard and mouse, with keys you can rebind in
  `config/config.toml`.
- Settings in `config/config.toml` that survive updates, over the stock
  `config.default.toml`.
- Frame pacing that sleeps between frames by default, which frees a CPU
  core; the console's busy wait is one setting away.

### Fixed
- The freezes on the results screen after mission 1 and after the
  mission 3 boss, and the freezes in stage 5-1.
- Dark ground and water on multi-core PCs, and the stutter when
  wading in stage 1.
- The frame rate on Windows, which heavy logging had slowed.
- Windows builds use the XInput that every Windows install ships.

### Known issues
- The Windows wizard's build stops while packaging (fixed in rc.2).
- Native Windows is otherwise tested under Proton only.
- Bump-environment mapping (the stage 1 ocean, the Boss 3 ripple) draws
  as a plain texture.
- A controller connected after launch is ignored on macOS: connect it
  first.
- The game crashed once in stage 5-1 on macOS, after about 90 seconds;
  this is being investigated.

[Unreleased]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.12.5...HEAD
[2026.12.5]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.12.4...v2026.12.5
[2026.12.4]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.12.3...v2026.12.4
[2026.12.3]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.12.2...v2026.12.3
[2026.12.2]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.12.1...v2026.12.2
[2026.12.1]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.12.0...v2026.12.1
[2026.12.0]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.11.3...v2026.12.0
[2026.11.3]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.11.2...v2026.11.3
[2026.11.2]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.11.1...v2026.11.2
[2026.11.1]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.11.0...v2026.11.1
[2026.11.0]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.10.4...v2026.11.0
[2026.10.4]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.10.3...v2026.10.4
[2026.10.3]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.10.2...v2026.10.3
[2026.10.2]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.10.1...v2026.10.2
[2026.10.1]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.10.0...v2026.10.1
[2026.10.0]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.10.0-rc.2...v2026.10.0
[2026.10.0-rc.2]: https://github.com/apexJCL/blinx2-recomp/compare/v2026.10.0-rc.1...v2026.10.0-rc.2
[2026.10.0-rc.1]: https://github.com/apexJCL/blinx2-recomp/releases/tag/v2026.10.0-rc.1
