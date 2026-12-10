## Context

Paths are relative to the workspace. Shas read: toolkit
`posix-host/portability` 5a5f0b30, CLI `main` 2c131b1, blinx `main`
d03cb38, cat `main` 0ea2c6c8. Where code and docs disagree, the code is
cited.

**How a mod reaches a build today.**

- The mod API is a source contract, not a plugin ABI
  (`xboxrecomp/src/enhance/mod.h:111-114`). The branch is at API 12
  (`mod.h:59`). BLiNX 1 pins `blinx2-v0.17.1`, API 11
  (`blinx/external/xboxrecomp/src/enhance/mod.h:59`).
- The game registers a hand-written table: `mods[8]`, seven entries and
  the NULL, so it is full (`blinx/src/main.c:1009-1035`). cat's is
  `mods[14]` (`cat/src/main.c:1448-1474`).
- Sources are listed by hand (`blinx/CMakeLists.txt:93-111`).
- A hook needs a generated slot. `api->hook` returns 0 without one
  (`mod.h:369-375`). Slots come from `[mods] hook_functions`
  (`blinx/game.toml:166-167`), which is a generation-key input
  (`xboxrecomp-cli/src/xboxrecomp_cli/pipeline.py:767`). Changing it
  re-runs every analyze stage and the full recomp
  (`package/__init__.py:1140-1142`).
- The frame entry for every mod lives in the draw_distance mod's file:
  `draw_distance_frame()` calls `xbox_mod_frame()`
  (`blinx/src/draw_distance.c:169-172`), called from the `pad_poll_frame`
  wrapper (`blinx/src/recomp_manual.c:183-188`).
- soften's effect is a hand-written wrapper, not a hook
  (`blinx/src/recomp_manual.c:145-169`).
- Each mod's env rows are in the game's table
  (`blinx/src/env/recomp_env_game.h:20-32`). The toolkit refuses a
  descriptor whose setting names a missing row (`xboxrecomp/src/enhance/mod.c:1007-1008`).
  That table is compiled into the toolkit's `recomp_env` library: a game
  adds its rows with a define and an include dir on `recomp_env` PUBLIC
  (`xboxrecomp/src/platform/recomp_env.h:36-39`, `:76-81`;
  `blinx/CMakeLists.txt:75-79`), so every TU agrees on the enum
  (`recomp_env.h:425-433`). 72 toolkit sources include it.
- Whether a mod starts is decided per entry at registration:
  `mods.<id>` (the in-game Mods page's key) defaults to true and, when
  false, skips init (`mod.c:2139-2142`); otherwise a descriptor's enable
  setting decides, and a mod with no descriptor or no enable setting is
  always inited (`mod.c:1888-1902`). An off enable setting whose class is
  LIVE is still inited, dormant, when the menu is on (`mod.c:1902`,
  `mod.c:2205-2206`), which BLiNX 1's default config turns on
  (`blinx/packaging/config.default.toml:122-123`).
- A BOOL setting read from a config file must be a TOML boolean; a string
  there is ignored with a log line (`mod.c:1148-1157`, `:1265-1268`). Only
  the env path takes `"on"`/`"off"` text (`mod.c:1127-1135`).
- `xbox_mod_register_table` keeps only the last table it is given
  (`mod.c:1865-1868`), and the whole hand table sits under
  `RECOMP_ENV_HAVE_ENHANCE_KEYS` and `BLINX_HAVE_MODS`
  (`blinx/src/main.c:69-86`, `:1007-1035`), since the toolkit's
  enhancements layer is an option, OFF by default in the toolkit
  (`xboxrecomp/CMakeLists.txt:52-55`) and ON for BLiNX 1
  (`blinx/CMakeLists.txt:66-68`).
- The iPad and iPhone builds are a plain `cmake -G Xcode` configure with
  no CLI step (`blinx/docs/ipad.md:64-71`).

**What the build would do with a drop-in folder today.**

- The wizard refuses tracked changes in its clone and ignores untracked
  files (`wizard/internal/repo/ensure.go:165-170`).
- The CLI counts untracked, non-ignored files as dirt
  (`package/lib.py:305-330`). Dirt adds `-dirty` to the version
  (`lib.py:385-410`) and drops the manifest's source from `tag` to `dev`.
- A gitignored folder is not dirt, but it then reaches no build key
  either: the compile key hashes the tree's HEAD and its dirt
  (`package/incr.py:239-264`), so a changed mod would reuse a stale exe.
- `options_digest` covers CMake values, the seed and the HUD pack, nothing
  about mods (`lib.py:454-476`). A mods-only change would share a version
  with its base, and the plan would refuse it as `same_version`
  (`package/patch.py:145`).

**What already exists for "patch my install".**

- `package` chooses a full bundle or a patch, with whole-file diffs and
  refusal codes (`package/patch.py:135-194`, `:440-473`). Every platform
  has an atomic applier with rollback: `install.sh patch`
  (`package/templates/steamos/install_lib.py:1911-2102`), `apply.exe`
  (`templates/windows/apply.c`), `apply.command`
  (`templates/macos/apply.command`, which verifies with
  `codesign --verify --deep --strict` at `:320`).
- All three appliers already take `--yes`, which accepts the game-data
  warning, not "run without asking" (`templates/windows/apply.c:12`,
  `:847`; `install_lib.py:9`, `:2074`; `apply.command:5`, `:60`). macOS
  already refuses while the game runs, with `pgrep` on the app's
  `Contents/MacOS/` (`apply.command:98-100`); Windows refuses on the
  game's mutex and SteamOS on the launch lock
  (`openspec/specs/patch-installers/spec.md:81`). Windows and SteamOS keep
  3 versions by default (`install_lib.py:83`, `DEFAULT_KEEP`).
- Without `--patch-from`, `choose()` falls back to a full bundle when the
  install cannot take a patch or the patch is not under half the full
  bundle (`package/patch.py:443-482`); with it, the choice is strict: a
  patch or a refusal. The wizard's Update path already shows such a reason
  and a "Make a Fresh build instead" button
  (`openspec/specs/build-wizard/spec.md:121-126`).
- The CLI finds this computer's install (`package/patch.py:381-413`).
- The wizard has an Update path (`wizard/internal/screens/paths.go:34-43`)
  and an "Apply on this computer" button (`screens/copy.go:625`). It
  starts `apply.exe` without waiting (`screens/wizard.go:2556`), only
  opens the macOS DMG, and runs `install.sh` in a terminal
  (`wizard.go:2546-2581`). It never learns whether the update applied.
- Player data sits outside the program on every platform, and no install,
  patch or rollback writes it (`templates/windows/launcher.c:191-212`,
  `install_lib.py:84`, `:92-94`, `blinx/packaging/macos/BLiNX1.in:46-56`).

**Prior decisions this change builds on.**

- enhancements-layer spike, user decision 4 (2026-10-04): static modules
  first; a scripting engine to be assessed.
- mod-connectivity-layer D10: static C now; the Lua assessment is the
  user's, once three real mods exist (`mod-connectivity-layer/design.md:244-250`).
  D9: no `api_min` until mods are not linked into the title they were
  written for (`:238`).
- mod-framework D1 rejected a root `mods/` tree "because it reads like a
  drop-in plugin directory ... The tracker item is where that gets decided"
  (`mod-framework/design.md:26`). D3: a loader would need its own ABI
  (`:45`). D5: a per-mod manifest "the tracker item may subsume" (`:78`).
- cli-namespaces specs `mod new` (prints the `main.c` lines, edits
  nothing) and `mod list` (`cli-namespaces/specs/cli-mod/spec.md`). None
  of it is implemented (`cat/TASKS.md:3486`).
- The tracker item: the user declined a Fyne patcher UI as too large for a
  patch (`cat/TASKS.md:2526`). This change adds no patcher to the bundle:
  the wizard, which the player already runs to build, applies.

**The proof of concept.** blinx `spike/logic-mod-example` 999cb1e adds
`demo_shuffle` as an in-tree mod: six names, two new hook slots
(`demo_play_load`, `file_read_into`), a logic file with 11 tests. It was
syntax-checked only, never built or run (its commit message), so neither
slot has passed `hooks.resolve` (a function start in the listing, not
inside another function, one ret pop: `hooks.py:280-312`). Its spike run
(section 3 of its tasks) has not started. It is the source for the
external package (D16). Task 0.1 has checked both slots: `hooks.resolve`
refused them until `no_st0` named them (D16).

## Goals / Non-Goals

**Goals**

- A player adds, turns off and removes mods in the wizard. Add and
  remove take effect at the next build; turning off needs no build.
- A mod change updates this computer's install in place, keeping saves,
  config and texture packs, with rollback.
- Mods are packages with one manifest shape, game-agnostic in the toolkit,
  CLI and wizard.
- BLiNX 1's seven mods become packages with unchanged behaviour.
- A third-party mod built from the demo-shuffle edit validates the whole
  path.
- With no third-party mod, builds stay stock: same goldens, same
  version form, same bundle contents apart from what the port moves.

**Non-Goals**

- A runtime loader, WASM, native plugins or a scripting VM. The manifest
  leaves room for them (D2).
- Mod settings edited in the wizard. The game's Mods page does that.
- Mods on iOS through the wizard (D13).
- A mod store, ratings, signing of packages, automatic updates.
- BLiNX 2's mods (library packages, ordering constraints, the HUD table).
  Follow-up.
- New mod API members for the direct toolkit reads some BLiNX 1 mods make.
  

## Decisions

### D1. Source packages built by the player's build

A mod is C, compiled into the exe by the player's own build (the wizard
or the CLI), against the mod API the game pins. The CLI merges the
package into the build. Nothing loads at run time.

Why: every player already compiles the game from their disc, so a
compiler is there. A linked mod needs no ABI, works on every target the
game builds for, and keeps one owner per hook slot, checked at
generation. A slot a mod needs is added to the generated code in the same
build.

This answers the tracker item's format question for source mods. Its scripting
question (D10, user decision 4) is not reopened: it moves to its own
tracker item, parked (the user, 2026-12-03; task 6.1).

*Rejected: a native plugin loader now* (DLL, dylib, so in the data
folder). It needs an ABI the source contract does not give (mod-framework
D3), one binary per mod per platform, quarantine and signing on macOS, and
still cannot add a hook slot, so demo-shuffle could not be one.
*Rejected: WASM or a script VM now.* Same slot limit, plus a VM on every
target and the per-call hook cost mod-connectivity D10 records. Both stay
later options, and D2's manifest has room for them.

### D2. The package and its manifest

A package is a folder, or a `.zip` of one, holding:

```
<id>/
  mod.toml          the manifest (below)
  src/*.c, src/*.h  the mod and its pure logic
  README.md         what it does, its settings, its licence (required)
  LICENSE           when the licence needs its text
  releases/<rel>.toml   optional: placements of the names it adds
  examples/         optional: *.md, *.toml (config lines, the scene to look at)
  tests/            optional: *.py pytest files, *.toml/*.json fixtures
  docs/             optional: *.md, *.png, *.jpg
```

Nothing else. Allowed file types, by place: `.c`/`.h` under `src/`;
`.md`, `.txt` and `LICENSE*` anywhere; `.toml` at the top, in
`releases/`, `examples/` and `tests/`; `.py` and `.json` only under
`tests/`; images only under `docs/`. Refused anywhere: CMake files
(`CMakeLists.txt`, `*.cmake`), shell and batch scripts (`.sh`, `.ps1`,
`.bat`, `.cmd`, `.command`), `.py` outside `tests/`, binaries and game
data. A "script" here is anything the build could run: a package runs no
code at build time. Git metadata is never part of a package: a git add
clones into `<mods-dir>/.cache/git/<id>/` and copies the commit's tree,
without `.git/`, into the package folder; a folder add copies without
`.git/`; and `mods check` on a folder in place skips `.git/`. The CLI
adds its `.c` files to the game target and
nothing more, and neither the build nor `mods add` runs `tests/`; only
`mods check --test` does, on the developer's request (D10).

Package tests find the game, toolkit and CLI through the environment
`mods check --test` sets (`XBR_GAME_ROOT`, `XBR_TOOLKIT_DIR`,
`XBR_CLI_DIR`, `XBR_MOD_DIR`), never through paths relative to the
package. Tests that read the game's own files to check registration
(`src/main.c`, `game.toml`, `config/names.toml`, as the spike's do:
blinx 999cb1e `scripts/test_demo_shuffle.py:31`, `:167`, `:180`, `:248`,
`:259`) become `mods check` invariants instead; logic tests move as they
are.

`mod.toml`, schema 1:

| Table / key | Required | Meaning |
|---|---|---|
| `schema` | yes | `1`. A newer schema is refused with "needs a newer CLI". |
| `[mod] id` | yes | C identifier. The `struct xbox_mod` name, the `mods.<id>` config prefix and the folder name. |
| `[mod] kind` | yes | `"source"`. Reserved: `"wasm"`, `"native"`; v1 refuses them by name. |
| `[mod] name`, `version`, `authors`, `license`, `description` | yes | Shown in the wizard and the credits. `license` is an SPDX id or an SPDX `LicenseRef-…`. |
| `[mod] homepage` | built-ins: no; third-party: yes | Shown in details; where a help report sends a failure in this package (D14). `mods check` refuses a third-party package without one. |
| `[mod] default` | no | `"off"` (default) or `"on"`. A statement about the C descriptor, checked against it: `mods check --describe` compares it with the descriptor's enable default on a built exe. Third-party packages must be `"off"`, and the toolkit holds them off whatever their descriptor says (D11). |
| `[mod] enable` | built-ins with an enable setting | The enable setting the switch writes: `{ key = "<id>.enable", kind = "bool" }`, `{ key, kind = "enum", on = "…", off = "…" }`, or `{ key, kind = "aspect" }` for one that follows `display.aspect`. It lets `mods enable\|disable` write a built-in before any build (D8); `mods check --describe` compares it with the descriptor. Third-party packages leave it out: their switch is `mods.<id>` (D11). |
| `[mod] order` | no | Registration order, integer, default 100. Ties go by id. Pre hooks run in this order, posts in reverse (`mod.h:369-372`). |
| `[mod] golden` | no | `"inert"` (default), `"stock-at-1x"` or `"reference"` (D11). |
| `[game] id` | yes | The game slug (`blinx1`). Another game is refused. |
| `[game] releases` | no | Release ids it supports (`["ntsc"]`). Empty: any release where its names resolve. |
| `[game] fingerprints` | no | XBE sha256s it was tested on; a mismatch is a warning, not a refusal. |
| `[requires] mod_api` | yes | Lowest `XBOX_MOD_API_VERSION` it builds against. |
| `[requires] toolkit`, `cli` | no | Lowest toolkit tag and CLI version. |
| `[names] uses` | no | Game names it reads (from the game's `names.toml`). |
| `[names] optional` | no | Names it reads only under `#if XBR_HAVE`. |
| `[[name]]` | no | Names it adds: the game's `names.toml` row format (`name`, `kind`, `addr` or `value`, `note`). |
| `[hooks] functions` | no | Hook-slot entries in `hook_functions` form (`name:`, `sig:`, `0x…`). |
| `[hooks] skip` | no | The subset of `functions` whose pre may skip the body (`XBOX_MOD_HOOK_MAY_SKIP`). The runtime allows one skipper per VA (`xboxrecomp/src/kernel/recomp_hook_mod.h:66-69`), so the merge refuses two (D4). A mod that passes the flag on an entry not listed here is reported by `mods check --compile` when it can see the call. |
| `[hooks] seeds` | no | Function starts the disassembly does not find, in `pipeline.seeds` form, so an entry there can get a slot (`hooks.py:280-284`). Merged into the effective seed list; a change forces a full analyze (D9), and the package's rebuild cost is `analyze`. |
| `[hooks] st0`, `no_st0` | no | As in `game.toml [mods]`. |
| `[hooks.signatures]` | no | `sig:` rows, namespaced `<id>.<row>` by the CLI. |
| `[build] sources` | yes | Paths under the package. |
| `[build] include_dirs`, `defines` | no | Per-package, never global. `include_dirs` are relative paths that stay inside the package (no `..` out, no absolute path). `defines` are `NAME` or `NAME=VALUE`, `NAME` a C identifier and `VALUE` free of spaces and quotes, so a define cannot smuggle a compiler flag. |
| `[build] entry` | no | The accessor, default `<id>_mod`: `const void *<id>_mod(void)`, NULL when not built. |
| `[[env]]` | third-party only | `recomp_env` rows: `id`, `tier`, `name`, `alias`, `help` (D7). Built-ins keep theirs in the game's `recomp_env_game.h`. |
| `[[config]]` | no | Commented default lines for the README and the generated config docs: `key`, `value`, `note`. |
| `[deps]` | reserved | Library packages for BLiNX 2. v1 refuses a non-empty table. |

In `[game] releases`, `"reference"` is the release the game's
`config/names.toml` describes (NTSC-U for BLiNX 1, `blinx/config/names.toml:1-7`);
other ids are those of `config/releases/<id>.toml`.

A built-in, `blinx/mods/draw_distance/mod.toml`:

```toml
schema = 1

[mod]
id = "draw_distance"
kind = "source"
name = "Draw distance"
version = "1.0.0"
authors = ["BLiNX 1 recomp"]
license = "MIT"
description = "Objects stay on screen further away instead of popping in at the game's 400-unit cutoff."
default = "off"
enable = { key = "draw_distance.enable", kind = "enum", on = "on", off = "off" }  # ENUM k_offon, draw_distance.c:48-50
order = 10
golden = "inert"

[game]
id = "blinx1"
releases = []                 # any release that places gfx_far_cull_dist (NTSC, pal-v3)

[requires]
mod_api = 3                   # on_frame and on_setting (draw_distance.c:28, :133)

[names]
uses = ["gfx_far_cull_dist"]  # game-owned row, names.toml:49-53

[build]
sources = ["src/draw_distance.c", "src/far_cull.c"]
include_dirs = ["src"]
entry = "draw_distance_mod"

[[config]]
key = "draw_distance.enable"
value = "off"
note = "\"on\": objects stay on screen past the game's 400-unit cutoff (more draws)"

[[config]]
key = "draw_distance.distance"
value = 2.0
note = "1 .. 4: the cutoff as a multiple of 400"
```

Its env rows (`RECOMP_DRAW_DISTANCE`, `RECOMP_DRAW_DISTANCE_SCALE`) stay
where they are, in `blinx/src/env/recomp_env_game.h:20-21` with their
`docs/env.md` rows (D7). The config lines are today's comments
(`blinx/packaging/config.default.toml:196-199`).

A third-party package, `blinx1-demo-shuffle/mod.toml`:

```toml
schema = 1

[mod]
id = "demo_shuffle"
kind = "source"
name = "Demo shuffle"
version = "0.1.0"
authors = ["BLiNX 1 recomp"]  # credit waits for the user's word with the outside developer (D16)
license = "LicenseRef-pending" # likewise; an SPDX LicenseRef, which mods check accepts
description = "The title's attract demo is picked at random from three recordings, never the same twice in a row."
homepage = "https://example.invalid/blinx1-demo-shuffle"   # set if and when it is published (D16)
default = "off"
golden = "inert"

[game]
id = "blinx1"
releases = ["reference"]      # NTSC-U only: no PAL placements yet
# The NTSC-U v6 XBE it was tested on (blinx/game.toml:21, [xbe] sha256)
fingerprints = ["771b8b6347d6f4348b79911210c1e17f7a1cd1fbfd3356d56bebee74f04bf745"]

[requires]
mod_api = 4                   # hooks (demo_shuffle_mod.c:58); any third-party
                              # package also needs a toolkit at API 14 (D11)

[names]
uses = []

[[name]]
name = "demo_play_load"
kind = "function"
addr = 0x0007C9D0
note = "game mode 4's init (0xAF64E): builds the attract demo's name and reads it into 0x51BE60"

[[name]]
name = "demo_from_select"
kind = "global"
addr = 0x0051A110
note = "u32: 1 = demo_play_load names the demo from demo_select_stage; set by the stage select (0x79687)"

[[name]]
name = "demo_select_stage"
kind = "global"
addr = 0x001ED100
note = "s32: stage index n, round n/4+1 stage n%4+1 (0x7C9E5)"

[[name]]
name = "file_read_into"
kind = "function"
addr = 0x000DDC00
note = "reads a whole file (arg 0, a path) into arg 1"

[[name]]
name = "demo_play_read_ret"
kind = "site"
addr = 0x0007CA6C
note = "the return address of demo_play_load's call to file_read_into (0x7CA67)"

[[name]]
name = "demo_play_path_bytes"
kind = "value"
value = 0x40
note = "bytes of demo_play_load's path buffer at [esp]"

[hooks]
functions = ["name:demo_play_load", "name:file_read_into"]
skip = []                     # both are pre/post hooks; neither replaces a body
no_st0 = ["name:demo_play_load", "name:file_read_into"]   # task 0.1: neither returns a float

[build]
sources = ["src/demo_shuffle_mod.c", "src/demo_shuffle_logic.c"]
include_dirs = ["src"]
entry = "demo_shuffle_mod"

[[env]]
id = "DEMO_SHUFFLE"
tier = "CONFIG"
name = "RECOMP_DEMO_SHUFFLE"
help = "enhancements: mods.demo_shuffle.enable, off|on (the attract demo picked at random from three recordings)"

[[config]]
key = "demo_shuffle.enable"
value = "off"
note = "\"on\": the title's attract demo is a random one of three"

[[config]]
key = "demo_shuffle.source"
value = "tgs"
note = "\"game\": read them from media\\demoplay instead"

[[config]]
key = "demo_shuffle.seed"
value = 0
note = "any other number: the same order of demos every run"
```

The names, hooks and env row are the spike's (blinx 999cb1e:
`config/names.toml`, `game.toml`, `src/env/recomp_env_game.h`), moved out
of the game.

Why TOML: the game's own config files are TOML and the CLI already reads
them with `tomllib`. Why the names and hook rows reuse the game's forms:
one set of checks in the CLI covers both (`hooks.resolve`,
`hooks.py:201-328`; `names.load`, `names.py:72-112`).

Room for later kinds: a `wasm` or `native` package keeps `[mod]`,
`[game]`, `[requires]`, `[names]` and `[hooks]`, and replaces `[build]`
with an `[artifact]` table. Hook slots stay a build-time fact either way.

*Rejected: settings declared in the manifest.* They are in the C
descriptor already, and a copy would drift. The wizard does not edit
settings (non-goal); `mods show --describe` reads them from a built exe
(`RECOMP_MODS_DESCRIBE`, `xboxrecomp/src/platform/recomp_env.h:132-133`).

### D3. Origins and where packages live

Two origins:

- **built-in**: `<game>/mods/<id>/`, tracked in the game repo, always in
  the build. This is the root `mods/` tree mod-framework D1 rejected
  pending the tracker item; this change reverses that, because now it is a
  drop-in directory. mod-framework D1's `src/mods/` layout stays for game
  code that is not a package. A built-in is never left out of a build or
  removed, only switched off (D8; the user, 2026-12-03).
- **third-party**: anything added with `mods add`. It lives in the mods
  folder, outside the game tree:
  - default `$(git rev-parse --git-dir)/xbr/mods/`, beside the CLI's
    build records (`buildstate.py:29-42`), so the clone stays clean;
  - `--mods-dir DIR` or `XBR_MODS_DIR` override it. The wizard passes
    `mods/` in its settings folder, `hostinfo.SettingsDir(slug)`
    (`wizard/internal/hostinfo/hostinfo.go:153-161`): `os.UserConfigDir()`
    plus `<slug>-wizard`, so `%APPDATA%\blinx1-wizard\mods` on Windows,
    `~/Library/Application Support/blinx1-wizard/mods` on a Mac and
    `$XDG_CONFIG_HOME` (or `~/.config`)`/blinx1-wizard/mods` on Linux. The
    build folder (`<root>`, `hostinfo.DefaultRoot`, `hostinfo.go:37-57`)
    is elsewhere on every platform, so deleting it, or picking another,
    keeps the player's mods (the user, 2026-12-03). Two build folders of
    one game share that one mods folder and its registry.
  - One folder per clone, whoever asks. The first call that passes
    `--mods-dir` (or `XBR_MODS_DIR`) records the absolute path in
    `<git-dir>/xbr/mods-dir.toml`; every later call in that clone without
    the flag uses the recorded folder, and a call naming a different one
    is refused unless it says `--mods-dir-move`. So `./blinx1 mods list`
    or `./blinx1 package` typed by hand in the wizard's clone sees the
    wizard's mods. `mods list` prints the folder it read.

The registry is `<mods-dir>/registry.toml`: per id, `in_build`, `origin`
(`path`, `zip` or `git`), `source` (the path, or the URL and commit), the
package's content sha256, the time added, and `removed` when the player
removed it while an install still holds it (D8). The CLI alone writes it.
`settings.json` in the wizard holds UI state and the wizard's own
preferences (D13's automatic apply), never mod state.

`package` warns, and the plan lists under `mods.dropped`, any third-party
mod the base install's `manifest.json` lists that the build set lacks,
so a hand-run build offered as a patch never drops a player's mod
silently.

*Rejected: third-party mods under `<game>/mods/`* (gitignored). It mixes
origins in one folder and makes the public export and goldens filter by
name. *Rejected: mods in the clone's `src/`*: refused or `-dirty`, as above.

### D4. The build set and the merge

`mods.effective(G)` runs right after the manifest loads and returns a
`Game` whose fields the pipeline already reads, so `hooks.py`, `names.py`
and `pipeline.py` change little.

1. **Set.** All built-ins, then the registry's `in_build` packages. A
   package whose `kind`, `game`, `releases`, `mod_api` or names do not fit
   is left out with one line saying why. A third-party package is never
   silently dropped from a `package` run: the plan lists it under
   `mods.skipped` with the reason, and the wizard shows it.
   - **The game wins over a third-party package.** A third-party package
     that conflicts with the game or a built-in is skipped with its
     reason, not a build error: a name clash, a hook entry the game's
     manual file defines or wraps (`hooks.py:266-279`), an entry
     `hooks.resolve` refuses (no function start, inside another function,
     mixed ret pops: `hooks.py:280-312`), a second skipper on a VA, an
     env row that clashes, an id equal to a built-in's. Between two
     third-party packages, the later in `(order, id)` is skipped, naming
     both. So a game or toolkit update that collides with a player's mod
     leaves the mod out and the build going, and the wizard says why.
   - **Two passes.** Most of these checks read only manifests and the
     game's config, and run in a static pass right after the manifest
     loads, before any stage. `hooks.resolve` needs the disassembly
     (`hooks.py:280-312` looks the VA up in the listing), so its refusals
     come from a second pass in the `hooks` stage, after analyze. A
     package skipped there leaves the hook and names unions before
     `recomp`, so the generated code never holds half a package; its
     seeds were already in this run's analyze and leave the seed union at
     the next build. The build log, the build record (D11) and the help
     report name it with the reason, and the next build's static pass
     skips it again while the package and the game's analysis inputs are
     unchanged, so the seed list does not swing back and forth.
   - Conflicts among the game and its built-ins stay errors: those are the
     game developer's to fix.
   - `mods exclude ID` / `mods include ID` set `in_build` by hand (D8), so
     a third-party package that fails to compile or link can be left out
     without deleting it. Built-ins have no `in_build`: they are always in
     the set, and only switched off (D8).
2. **Order.** `(order, id)`. Built-ins keep today's order: draw_distance
   10, diag_clamp 20, speed_readout 30, soften 40, wide 50, stage_select
   60, model_colors 70 (`blinx/src/main.c:1020-1033`). Third-party
   default 100, after them.
3. **Hook slots.** The game's own `[mods] hook_functions` first, then each
   package's `[hooks] functions` in order. Entries are deduplicated by the
   VA they resolve to, not by spelling, and the dedup is reported. Two
   packages hooking one VA is allowed (`mod.h:369-372`), but at most one
   of them may list it in `[hooks] skip`: the runtime refuses a second
   skipper (`recomp_hook_mod.h:66-69`), which would otherwise drop the
   later mod at run time with only a log line. `st0`/`no_st0` must agree
   across packages for one VA. The one-owner rule against the manual file
   is unchanged (`hooks.py:229-235`, `:267-279`). Package `seeds` join the
   game's seed list in `<out>/mods/seeds.json`. The merged list feeds
   `hooks.mods_key` and `mods_digest`, so the generation key follows with
   no change.
   - **Where the merged list is written.** Today `hooks.json_path` writes
     the slot json to the tracked `config/hook_functions.json` unless an
     entry uses `name:` (`hooks.py:159-172`); cat's list is VA-only
     (`cat/game.toml:186`). Whenever the build set adds any package
     entry, the merged json goes under `<out>/hooks/` instead, and the
     tracked file stays the game-only input, so the clone stays clean
     (the wizard's Ensure refuses tracked changes,
     `ensure.go:165-170`).
4. **Names.** The CLI writes `<out>/mods/names.toml`: the game's rows,
   then each package's `[[name]]` rows, and per release a merged
   `<out>/mods/releases/<rel>.toml` (the game's file plus each package's
   `releases/<rel>.toml`). `G.names` and `G.releases` point there.
   - Same name, same kind and address or value: one row.
   - Same name, anything different: an error naming both sources.
   - A package release row may name only its own rows or game names
     (`names.py:109-112` already refuses unknown ones).
   - `names.sources` (`names.py:433-440`) also scans the packages'
     sources, so the guard check covers them.
   - Built-ins add no `[[name]]` rows in v1: their names stay in the
     game's `config/names.toml`, which `blinx1 match` maintains. Shared
     names (`pad_states` for diag_clamp and stage_select) need one home.
     Third-party packages bring their own.
5. **Sources.** Each package's `sources`, with its own `include_dirs`
   plus the game's `src/` and the toolkit's include dirs, which every
   BLiNX 1 mod uses (`gen/recomp_names.h`, `enhance_menu.h`).
   - **Symbols.** Every package's non-static symbols link into one exe.
     A third-party package's exported functions and globals must start
     with `<id>_`; `mods check --compile` builds its objects and reads
     them with `nm`, refusing an unprefixed export and any symbol that
     another package or the game already defines. Built-ins are checked
     against each other the same way (they already prefix by module, e.g.
     `soften_offset`, `blinx/src/soften.c:104`), but not held to `<id>_`.
     A link error is mapped back to the package that defines the symbol
     in the help report (D14).
6. **Caps.** The toolkit's limits are counted at run time, across mods,
   at registration: `XBOX_MOD_MAX_FRAME 16`, `MAX_FILTER 8`,
   `MAX_ITEMS 32` (`mod.h:574-576`, `mod.c:264`) and the hook table's
   `HOOK_PER_VA 8`, `HOOK_MAX 64` (`recomp_hook_int.h:11`,
   `recomp_hook.c:18`, `:105`). Nothing in a manifest declares those
   counts, so the CLI cannot check them before a build, and v1 does not
   try. It only warns when the build set has more slots than `HOOK_MAX`,
   since each hooked slot takes a chain. A mod that hits a runtime cap
   fails its init and is left out with a log line, as today (the
   descriptor dump runs no init, so it cannot show this).

Slots come from the build set, not from what is on in a config: turning a
mod off never touches the build (D9).

### D5. Generated registration, through a toolkit CMake function

The CLI writes `<out>/mods/xbr_mods.c` (write-if-changed):

```c
/* Generated by `blinx1 mods` from the build set; do not edit. */
#include <stddef.h>
#include "xbr_mods.h"   /* struct xbr_mod_entry, the two functions */
#ifdef RECOMP_ENV_HAVE_ENHANCE_KEYS
#include "mod.h"
const void *draw_distance_mod(void);
/* ... one per package, from [build] entry ... */
const void *demo_shuffle_mod(void);

/* (order, id) order; third = 1 for a third-party package. */
static const struct xbr_mod_entry s_entries[] = {
    { 10, "draw_distance", draw_distance_mod, 0 },
    /* ... */
    { 100, "demo_shuffle", demo_shuffle_mod, 1 },
};
#define XBR_MODS_N (sizeof s_entries / sizeof s_entries[0])

int xbr_mods_entries(const struct xbr_mod_entry **out)
{
    *out = s_entries;
    return (int)XBR_MODS_N;
}

void xbr_mods_register(void)
{
    /* One slot per entry plus the NULL: sized from the table, never a
     * fixed count (the toolkit takes up to MOD_MAX 64, mod.c:58). */
    static const struct xbox_mod *t[XBR_MODS_N + 1];
    static unsigned char third[XBR_MODS_N + 1];
    int n = 0;
    for (size_t i = 0; i < XBR_MODS_N; i++)
        if ((t[n] = s_entries[i].get()) != NULL)
            third[n++] = s_entries[i].third;
    t[n] = NULL;
#if XBOX_MOD_API_VERSION >= 14
    xbox_mod_register_origins(third);
#endif
    xbox_mod_register_table(t);
}
#else
/* No enhancements layer: no mod API, nothing to register. */
int xbr_mods_entries(const struct xbr_mod_entry **out) { *out = NULL; return 0; }
void xbr_mods_register(void) {}
#endif
```

With no package at all the generator writes no `s_entries` (C11 and MSVC
have no empty `{}` initialiser): `xbr_mods_entries()` returns 0 with a
NULL table and `xbr_mods_register()` registers a table holding only the
NULL, as in the `#else` branch. A test compiles both forms.
`struct xbr_mod_entry` (`order`, `id`, `get`, `third`) and the two
prototypes are in the toolkit's `src/enhance/xbr_mods.h`, shipped with the
CMake function in P0b (task 1.8), so the generated file and a game's
hand-written merge (D15) share one definition.

and `<out>/mods/xbr_mods.cmake`: the source list, per-source include dirs
and defines, `XBR_HAVE_MOD_TABLE=1`, and, when any package has `[[env]]`
rows, the folder of `recomp_env_mods.h` (D7).

**The list format** is schema 1, as the toolkit defines it in
`docs/runtime/mods.md` ("The list file") and `cmake/xboxrecomp_mods.cmake`
(P0b). It is the contract P1a's generator (task 2.11) emits: CMake that only
sets variables, `XBR_MODS_SCHEMA` (`1`; another value stops the
configure), `XBR_MODS_TABLE`, `XBR_MODS_PACKAGES` in `(order, id)` order,
and per package `XBR_MODS_PKG_<id>_DIR`, `_SOURCES`, `_INCLUDES` and
`_DEFINES`, every one set (`""` for none) so nothing of the same name in
the caller's scope leaks in; optionally `XBR_MODS_ENV_HEADER`,
`XBR_MODS_REQUIRED_SLOTS` (`mod|VA|name` per slot a built-in needs) and
`XBR_MODS_SLOTS_FILE`. A relative path is relative to the list file's
folder, a package's sources and include dirs to its `DIR`. The toolkit
`include()`s the file, so it runs as CMake code: the CLI writes only ids
that passed D10's C-identifier check and escapes every path and define it
writes (`\`, `"`, `$` and `;`), so a folder name cannot run a command or
split a list.

`xbr_mods_entries()` exists for the port (D15): until the last built-in is
a package, the game merges the generated entries with its remaining
hand-written ones into one table in `(order, id)` order and registers that,
because the toolkit keeps only the last table it is given
(`mod.c:1865-1868`). After the port the game calls `xbr_mods_register()`.

**The merge is the toolkit's.** A game does not sort the two lists itself.
It lists its own mods as `struct xbr_mod_entry` rows and calls
`xbr_mods_register_with(own, n)`, an inline in `xbr_mods.h` under
`XBR_HAVE_MOD_TABLE`, which passes them with the generated entries to
`xbox_mod_register_merged(own, n_own, gen, n_gen)` in `mod.c`. It merges
in `(order, id)` order, the game's own first on ties; marks only package
entries third-party (the game's rows are never third-party, whatever
their flag says); skips entries whose accessor gives NULL; registers the
table and its origins in one call, replacing any given before; drops
a game entry whose id is a package's, keeping the package's and logging
it; and past `MOD_MAX` keeps the first entries in merged order and logs
each one left out, as a long table does at init (-1 only for bad
arguments). Why: a merge by hand
ends in `xbox_mod_register_table`, which leaves the origins as they were
(none, so every third-party package would run by default, or an earlier
call's, which would mark the wrong entries). Merging by hand loses
default-off (D11).

The toolkit gains `cmake/xboxrecomp_mods.cmake` with
`xboxrecomp_mods(<target>)`:

- **Enhancements off.** With `XBOXRECOMP_ENHANCE` off it does nothing and
  defines nothing, so a `-DXBOXRECOMP_ENHANCE=OFF` build
  (`blinx/CMakeLists.txt:66-68`) links as today. No table is compiled, so
  `xbr_mods_register()` and `xbr_mods_entries()` do not exist: the game's
  call sits under `#ifdef XBR_HAVE_MOD_TABLE`, which the function defines
  only when it adds the table. The generated body keeps its
  `RECOMP_ENV_HAVE_ENHANCE_KEYS` guard.
- **Which list.** `XBR_MODS_CMAKE` first, then the game's tracked
  `<game root>/mods/xbr_mods.builtin.cmake`; with neither it stops. Its
  `LIST`, `BUILTIN` and `SLOTS` arguments stand in for the tracked table
  and the slot file in tests only; `XBR_MODS_CMAKE` still wins over them.
- **With the CLI.** It reads `XBR_MODS_CMAKE` (passed by the CLI as `-D`;
  a relative path is the build tree's) and adds what it lists to the
  target.
- **Without the CLI.** With `XBR_MODS_CMAKE` unset it falls back to the
  game's tracked built-in table, `<game>/mods/xbr_mods.builtin.cmake` and
  `xbr_mods.builtin.c`, which `<game> mods generate --builtin` writes
  from the built-in packages and a game pytest keeps current (it fails
  when they differ from a fresh generation). So a build that never runs
  the new CLI still compiles and registers every built-in mod: the iPad
  and iPhone Xcode configure (`blinx/docs/ipad.md:64-71`) and a hand
  `cmake` configure. Registration is not enough for a mod that hooks: its
  slots come from generation, and a CLI that does not merge packages
  (BLiNX 1's pin, v0.24.0, `blinx/game.toml:103`) generates slots only
  from `game.toml [mods] hook_functions`. Without them `api->hook`
  returns 0 with only a log line (`mod.h:369-375`), so the mod runs
  half-wired. Two guards:
  - **The game keeps the built-ins' entries** in `[mods] hook_functions`
    until the push round that moves the `[cli]` pin to a CLI with
    `mods`. The merge deduplicates by VA (D4), so they cost nothing on
    the new CLI. That round empties the list (task 4.7).
  - **A missing slot fails loudly.** `xbr_mods.builtin.cmake` also lists
    each built-in's required slots (VA and name). `xboxrecomp_mods()`
    checks at configure time that the slot file,
    `<game root>/src/recomp/gen/recomp_hook_slots.c` unless the list names
    another, has each slot's row (the `{ 0x%08Xu,` text the CLI's slot
    writer emits) and stops with a message naming the mod and the VA when
    one is missing; the game's pytest makes the same check. A build
    at an old pin, or a hand configure over a stale `gen/`, then fails
    instead of shipping a mod that does nothing. Third-party mods on iOS need
  `<game> mods generate --out DIR` and `-DXBR_MODS_CMAKE=DIR/xbr_mods.cmake`
  on the Xcode configure; `docs/ipad.md` says so.
- **Paths in the exe.** `cmake/reproducible.cmake` maps only the game
  root, the toolkit, the build tree and llvm-mingw. Third-party sources
  sit in the mods folder, outside all of them (in the user's home, D3),
  and their `__FILE__` and debug info would carry that absolute path into
  the exe, which breaks reproducibility and leaks the player's home
  folder into a bundle. A prefix map alone is not enough: CMake names
  objects after the source's full path, and a `-g` link's macOS debug
  map and a Windows PDB's module list record those names. So a package,
  the generated table and the env header that sit outside both the game
  tree and the build tree are first copied, only when they changed, into
  `<build>/xbr_mods/t/<target>/pkg/<id>/`, `<build>/xbr_mods/t/<target>/gen/`
  and `<build>/xbr_mods/env/` (per target under `t/`, so no target name
  can meet another's stage), and compiled from there, with
  `-ffile-prefix-map` so `__FILE__` and the debug info read `mods/<id>/…`
  and `mods-gen/…`. No byte of the player's mods-folder path reaches the
  exe, its debug map or a PDB. The build tree's own path may appear, as
  for any game source; `reproducible.cmake` handles it as today. The
  copies leave out dot entries (a package's `.git`) and linked folders
  (with a warning), and `xboxrecomp_mods()` refuses an id that is not a C
  identifier before it stages or prunes anything. The
  copies are pruned before staging (so a case-only rename on APFS or NTFS
  is copied afresh): a file the original package loses, and a package
  that leaves the build set, leave the staged folder too, so a stale
  copy is never compiled. A package inside the game tree or the build
  tree is compiled in place. A
  test builds a `-g` binary from a folder beside the build tree and finds
  no byte of that folder's path in it.
- **Env rows.** When the list names an env header it adds that folder with
  `target_include_directories(recomp_env PUBLIC ...)` and defines
  `RECOMP_ENV_HAVE_MOD_KEYS` on `recomp_env` PUBLIC, the same way a game
  adds its own keys (`recomp_env.h:36-39`), so the toolkit's TUs and the
  game's agree on the table (D7).

The game calls it once after `add_subdirectory(xboxrecomp)`, guarded so an
older toolkit fails loudly instead of building without mods:

```cmake
if(COMMAND xboxrecomp_mods)
    xboxrecomp_mods(blinx1_recomp)
else()
    message(FATAL_ERROR "this toolkit has no xboxrecomp_mods(); set XBOXRECOMP_DIR to one that does")
endif()
```

A silent build without model_colors would be the worst outcome: its on
state is the reference look (`blinx/game.toml:169-173`). The
`shared_features` table gains a row that reports a game not calling it
(`xboxrecomp-cli/src/xboxrecomp_cli/shared_features.py:24-36`).

Why a table and not self-registration: the toolkit's reason holds, static
libraries drop objects nothing names and section syntax differs per
platform (`mod.h:6-16`). The generated file names every entry.

*Rejected: the CLI's `CMAKE_PROJECT_TOP_LEVEL_INCLUDES` route*, as the
job pool uses (`build.py:222-249`, `cmake/xbr-jobs.cmake:14`). It works
with no game edit but needs CMake 3.24, sits beside the pool include, and
hides from a reader of the game's CMakeLists where the mods come from.
Shared layer first: one toolkit function, one line per game.
*Rejected: mod sources under `gen/`* to ride its glob
(`blinx/CMakeLists.txt:90`): `gen/` is recomp's output and part of the
generate stage's listing (`incr.py:131-135`).
*Rejected: a CMake TOML reader* for the no-CLI fallback. CMake has none,
and a tracked generated table is checked by a test instead.

### D6. The frame entry and other game glue stay in the game

Before any mod becomes a package, the game owns what every mod relies on:

- `game_mod_frame()` in `recomp_manual.c`, called from the
  `pad_poll_frame` wrapper, calls `xbox_mod_frame()`. draw_distance loses
  `draw_distance_frame()`. Otherwise removing draw_distance would stop
  every mod. The frame still runs right after the pad poll, which
  diag_clamp and stage_select rely on; the game's mod docs state it as a
  contract. The tracker item (a toolkit-declared frame function) stays the later,
  shared fix.
- soften moves onto a hook slot. `name:gfx_focus_composite` goes in the
  soften package's `[hooks]`; the wrapper (`recomp_manual.c:145-169`)
  becomes a pre (move the quad) and a post (restore it). One function,
  one owner: the wrapper is deleted in the same commit. This changes what
  the game executes; goldens apply. The shared `soften.h` state moves into
  the package.
- `host_enhance_init`, `pad_input.c`'s filter glue, `config/names.toml`
  and the release maps, `[golden] enhance_stock`, the built-ins' env rows,
  and game defaults that are not a mod's stay in the game.

### D7. Env rows from packages

Today the game's rows reach the table through a define and an include dir
on the `recomp_env` target, PUBLIC, so the toolkit's own TUs (`mod.c`'s
`env_id()`, `mod.c:940-943`) and the game's see one enum
(`recomp_env.h:36-39`, `:425-433`). Rows reaching only the game target
would give two enums: `env_id()` would refuse a mod's row ("no env row",
`mod.c:1007-1008`) and a game TU's `RENV_` id would index past the
toolkit's table.

- **Built-ins keep their rows where they are**, in the game's
  `recomp_env_game.h` with their `docs/env.md` rows, as CLAUDE.md asks
  for game keys. The port moves no env row, so no id shifts and no rule
  changes for them.
- **Third-party rows.** The CLI writes `<out>/mods/recomp_env_mods.h`
  defining `RECOMP_ENV_MOD_KEYS(X)` from the third-party packages'
  `[[env]]` rows. The toolkit's `recomp_env.h` gains a slot after the
  game's keys: under `RECOMP_ENV_HAVE_MOD_KEYS` it includes that header,
  and a missing header is an `#error`, never a silent `__has_include`
  miss. `xboxrecomp_mods()` sets the define and the include dir on
  `recomp_env` PUBLIC (D5). Mod rows come after the toolkit's and the
  game's, so their ids do not shift.
- A third-party row's `name` must be `RECOMP_<ID>` or start with
  `RECOMP_<ID>_` (`<ID>` is the package id in upper case), and its `id`
  likewise `<ID>` or `<ID>_…`, so no package can take a toolkit or game
  key. A clash with an existing row skips the package (D4). That rule
  is for CONFIG rows. TRACE and DEBUG rows name a lowercase token, as
  the toolkit's do (`"flip"`): a third-party token is `<id>` or starts
  with `<id>_`, in `[a-z0-9_]+` (amended after P1a, 2026-12-05).
- A third-party package lists its rows in its README; `mods check`
  verifies they are there. This is a new rule beside CLAUDE.md's (game
  keys in `recomp_env_game.h`, a row in the game's `docs/env.md`), for
  keys the game does not own. The user agreed to it (2026-12-03); it goes
  into CLAUDE.md (task 6.6).
- Cost: the table is in a header 72 toolkit sources and the game's
  include, so adding or removing a package with `[[env]]` rows recompiles
  those TUs (D9).

### D8. The CLI surface

A package's settings are written as quoted flat keys under `[mods]`,
`"<id>.<name>" = …`, never as a `[mods.<id>]` table: TOML cannot hold
the `mods.<id> = true|false` switch beside a table of the same name,
and the toolkit's reader treats `[mods]` as flat (amended after P1a,
2026-12-05). In a git checkout the default mods folder is
`<git-dir>/xbr/mods`, so each worktree has its own, and `git worktree
remove` deletes it; the wizard passes the player's settings folder.

`<game> mods`, plural, is the package manager. cli-namespaces' `mod` stays
the authoring namespace (`hooks`, `hud-map`, `symbols`). This change takes
over two of its verbs: `mod new` becomes `mods new` (it now writes a
package, and there is no `main.c` line to print), and `mod list` becomes
`mods show --describe`. cli-namespaces is unimplemented, so its tasks 3.5
and 3.6 are dropped, not migrated. The `[mods]` to `[mod]` table rename
stays with cli-namespaces; this change keeps `[mods]`.

| Command | What it does |
|---|---|
| `mods list [--json]` | Every package: id, name, version, origin, in build, default, the reason it cannot build here, licence, source, sha256, its rebuild cost (D9), and the folder read. Static: reads no build. `--json` schema 1 is what the wizard reads. |
| `mods show ID [--json] [--describe [--exe P]]` | One package: the manifest, README path, hooks, names, what turning it on or adding it costs. `--describe` runs a built exe with `RECOMP_MODS_DESCRIBE=json` for its settings, including the enable setting's kind, default and whether it follows `display.aspect`. |
| `mods add PATH\|ZIP\|URL[#REF] [--replace] [--json]` | Copies, unpacks or clones into the mods folder, runs `check`, writes the registry with `in_build = true`. A git add records the commit. URLs are `https://`, `ssh://` (or `git@host:path`) and `file://` only; any other scheme (`git://`, `http://`, `ext::`) is refused. Refuses a duplicate id without `--replace`, and any id a built-in has. Prints the native-code warning. |
| `mods remove ID [--purge-config] [--yes] [--json]` | Deletes a third-party package. When this computer's install holds it, first writes `mods.<id> = false` there and keeps the registry row as `removed` until an update without it applies. `--purge-config` also drops its keys from the install's config. A built-in is refused (below). |
| `mods exclude\|include ID [--json]` | Sets `in_build` for a third-party package without deleting it: the way back from a package that fails to compile or link. A built-in is refused (below). |
| `mods enable\|disable ID [--target T \| --seed FILE] [--unload] [--json]` | Turns a mod on or off in the config of an install of target `T` on this computer, or in a seed (below). No build. |
| `mods check [ID…] [--json] [--compile] [--describe --exe P] [--test]` | Static checks (D10); exit 1 on any problem. `--json` carries each package's rebuild cost, as `list` does. `--compile` builds each package's objects against the toolkit and `gen/recomp_names.h` and checks their symbols (D4). `--describe` compares each manifest's `default` with the built exe's descriptor. `--test` runs the package's `tests/` with the paths of D2. |
| `mods generate [--builtin \| --out DIR]` | Writes the generated table without a build: the game's tracked built-in table (D5), or a folder for a hand configure (iOS). |
| `mods new ID` | Writes a package from the toolkit's `templates/mod/` with `mod_api` set to the toolkit's version. Edits nothing else. |
| `mods update ID [--ref REF]` | Re-fetches a git package at a ref; shows the diff of the manifest and file list first. Never automatic. |

**Built-ins stay in the build.** `remove`, `exclude` and `include` on a
built-in exit 1, change nothing and say why and what to do instead, for
example: "draw_distance is part of the game and is always built. To stop
it, switch it off: `blinx1 mods disable draw_distance` (add `--unload` so
it is not even started)." For a `reference` built-in (model_colors) the
line adds that it is part of the game's reference look (D11). The JSON
carries the code `builtin`. Why: a built-in is the game's own code, its
slots and names are the game's, and the goldens and help reports assume
it is there; switching off already stops it, and `--unload` stops its
registration too (D9). The user, 2026-12-03.

`package`, `build` and `bench golden` take `--mods-dir` and
`--no-user-mods`. `bench golden` defaults to `--no-user-mods`. `golden`
builds nothing (`xboxrecomp-cli/src/xboxrecomp_cli/main.py:911-926`), so it
reads the build record instead (D11).

**What on and off write.** The switch is the key the mod's start actually
reads, with the type the config file needs:

- **Third-party packages: `mods.<id>`**, a TOML boolean under `[mods]`.
  It is the in-game Mods page's key and, when false, the mod is not
  inited at all (`mod.c:2139-2142`). From API 14 it defaults to false for
  a third-party entry, and `true` also means its enable setting is on
  unless the config sets that setting itself (D11). So one key means
  running, with no descriptor needed and before the mod's first build:
  demo_shuffle's enable is an ENUM, LIVE, default off, which today's
  init rule (`mod.c:1888-1902`) would leave dormant or not inited.
  `enable` writes `<id> = true`, `disable` writes `<id> = false`. Either
  applies at the next start. The game's own Mods page writes the same
  key for a third-party mod: `true` when switched on, the key removed
  when switched off, since absence is off (D11). When a third-party
  mod's enable is forced (its env row, or `display.aspect`), its toggle
  in the game follows `mods.<id>` alone and moves only that key; Save
  never writes the forced setting (D11).
- **Built-ins: the enable setting** named by the manifest's `[mod]
  enable` (D2), typed by its kind: a TOML boolean for `bool` (a string
  there is ignored, `mod.c:1148-1157`), the `on` or `off` string for
  `enum`. An `aspect` setting (wide, `blinx/packaging/config.default.toml:212`)
  has no switch: the wizard says it follows the aspect. A `reference` mod
  shows its note (D11). `disable --unload` writes `mods.<id> = false`
  instead, so an off built-in is not even inited dormant (D9).
- Neither needs a built exe, so the switch works before the first build
  and for a package added since the last one. `mods check --describe`
  on a built exe catches a manifest whose `enable` disagrees with the
  descriptor.

**Where they write.** The switch follows the build's target, not the
host:

- `--target T` when this computer has an install of target `T` (the
  host's own platform): the install's user config. The CLI finds the
  data folder from `[data]` and the target, as the launcher does
  (`templates/windows/launcher.c:191-212`, `install_lib.py:84`,
  `BLiNX1.in:46-56`). It edits one line in `[mods]`, appending the table
  or key when absent, keeps every other byte, and writes atomically with
  a `.bak`. When the install has no `config.toml` yet (installed, never
  started), it first copies the install's seed into it, as the launcher
  would at first start (`cat/packaging/macos/BLiNX2.in:51-61`,
  `templates/windows/installer.nsi.in:154-161`), then adds the line; so
  the seed's other options are not lost.
  - A Linux host can hold two installs: `steamos` (Proton, data in
    `~/Games/BLiNX1`) and `linux` (native). The native bundle keeps its
    data in its own install root, not in a `[data]` folder: the CLI takes
    it from `patch.linux_root` (`package/patch.py:350-366`;
    `~/Games/BLiNX1-linux`, or `$BLINX1_LINUX_ROOT`; `$BLINX1_ROOT` is
    the Proton root), the folder the patch
    finder already reads (`patch.py:387-390`). `--target` picks which.
- `--seed FILE` otherwise, for a build meant for another device. The seed
  only sets first-install defaults: the launcher and installers copy it
  only when no `config.toml` exists, so on a device that already has one,
  that device's config wins and the player toggles through the game's
  Mods page. The seed's text is part of `options_digest`
  (`package/lib.py:454-476`), so a seed toggle makes a new version; that
  is a new bundle for that device anyway.

### D9. What each action costs

| Action | Build | When |
|---|---|---|
| enable / disable | none: one config line | at the next game start (`mods.<id>`), or at once through the game's own Mods page |
| add / remove, no new slot, name or env row | compile the package, regenerate `xbr_mods.c`, relink | next build |
| add / remove with a new slot | `hooks` and `recomp`, then two generated TUs and the link (D12); for a function a symbol map names, `recomp_funcs.h`, the dispatch table and its callers' chunks change, so every chunk recompiles (D12 A) | next build |
| add / remove with a new name or release row | `hooks` (when any `name:` entry exists) and `recomp`, then what changed | next build |
| add / remove with a seed | the full analyze and `recomp` | next build |
| add / remove with `[[env]]` rows | as above, plus every TU that includes `recomp_env.h` (72 in the toolkit, and the game's) | next build |

Port names land in `config/names.toml` form and are read inside
`stage_recomp` (`names.write_recomp_inputs`,
`xboxrecomp-cli/src/xboxrecomp_cli/pipeline.py:624-636`), and `name:`
hook entries resolve through them (`hooks.py:216-221`). The `names`
stage is something else: it merges Ghidra's and the symbol map's names
into `functions.json` (`pipeline.py:164-184`, `:906-908`). A change to
its Ghidra inputs reruns the whole analysis, and an edited symbol map
reruns `recomp` alone (D12 D).

**Rebuild cost class.** Each package has one, from its manifest alone,
so the wizard can warn before the player adds or removes it (the user,
2026-12-03):

| Class | When | What the next build adds |
|---|---|---|
| `compile` | sources only, or `[[env]]` rows | its sources (and, with env rows, the TUs that include `recomp_env.h`), then the link |
| `recomp` | any `[hooks] functions` or `[[name]]` / release rows | `hooks` and `recomp`, then what changed |
| `analyze` | any `[hooks] seeds` | the full analyze, then `recomp` |

`mods list --json` and `mods check --json` give it per package as
`rebuild_cost: {class, stages, estimate_s}`. `stages` are the plan's stage
names; `estimate_s` sums those stages' last times on this machine, from
the build folder's `build-logs/timings.json` that the plan's own
estimates read (`package/plan.py:1-4`), and is null before they have run
here. The class is the package's own: a slot the game already has, or a
seed already in the list, still counts. The plan, not the class, says
what a given build really runs. The wizard reads the class from the CLI
and never works it out itself (D14).

Remove never shrinks the slot set in a hurry: a removed package's slots
leave the union at its next build, like any other input. The wizard shows
the plan's stages and estimate before the build, as it does now.

A third-party mod switched off is not inited (D11), so it registers no
hook and costs nothing at run time. A built-in switched off through its
enable setting is inited dormant when its setting is LIVE and the menu is
on (`mod.c:1902`), so its hooks stay registered and a hot slot pays the
chain walk (`mod.c:392-413`). The P0 microbenchmark measures it;
`disable --unload` (`mods.<id> = false`) avoids it at the next start.

### D10. Checks and safety

`mods check` and `mods add` refuse:

- a missing or wrong manifest field, an id that is not a C identifier or
  differs from the folder, a third-party id equal to a built-in's (it
  would collide on `<id>_mod` and the `mods.<id>` keys), a third-party
  package without `homepage`;
- another game, a `kind` other than `source`, a `mod_api` above the
  toolkit's (read from `<tk>/src/enhance/mod.h`), a third-party package
  on a toolkit below API 14 (D11);
- a file outside D2's types and places, a symlink, a path that escapes
  the folder, a file over 1 MiB, more than 2,000 files;
- likely game data: an `XBEH` header, an XISO or ISO signature, files
  named like the disc's (`.xbe`, `.xpr`, `.xwb` and the game's own
  extensions from `game.toml`);
- a hook or name conflict, or two skippers on one VA (D4), a third-party
  env row outside its prefix (D7), a third-party package with
  `default = "on"` or `golden` other than `inert`;
- a name used without its `XBR_HAVE` guard, through the existing names
  scan.

- an `include_dirs` entry outside the package, or a `defines` entry that
  is not `NAME[=VALUE]` (D2).

With `--compile`, also an unprefixed export or a duplicate symbol (D4),
and, for a third-party package, any object with a constructor or
destructor section (`.init_array`, `.ctors`, `.fini_array`,
`__mod_init_func`, `__mod_term_func`, `.CRT$X*`): such code would run at
program start whether the mod is on or off, which would make the
warning's "off, it is not started" false. `mods add` cannot see this (it
compiles nothing), so the build checks it too: after compiling a
third-party package's objects and before the link, it reads their
sections and fails naming the package, which the wizard turns into
"Build again without <mod>" (D14).
With `--describe`, also a manifest `default`, or a built-in's `[mod]
enable` key or kind, that differs from the descriptor's. Task 2.4's fixtures include a built-in-shaped package with
`examples/` and `tests/` that passes, and one per refused file type.

It warns when a mod uses toolkit internals outside the mod API. That is
judged on symbols, not includes: `mod.h` itself includes several toolkit
headers (`xboxrecomp/src/enhance/mod.h:48-53`) and a descriptor's `live`
field needs `ENHANCE_LIVE` from `enhance_menu.h`
(`enhance_menu.h:53-55`), which the demo-shuffle spike includes. The
allowed headers are `mod.h`, `recomp_hook_mod.h`, `enhance_menu.h` and
`gen/recomp_names.h`; `--compile` lists the undefined symbols of each
object that the toolkit's libraries define, other than the mod API's,
and warns on each (the built-ins' `nv2a_host_render_scale`,
`enhance_item` and `recomp_env` reads are such cases).

The trust stance is stated, not engineered: a mod is native code from a
third party, compiled into the game and run with the player's rights.
There is no sandbox. The CLI and the wizard say so on add, including that
the code is in the game even while the mod is off (off, it is not
started; only its registration entry, which returns a table, runs). The
registry pins the content sha256 and the git commit, nothing updates by
itself, and details show where the source came from and its licence.

A git add is a download the player asked for, from a host the player
names, with no known checksum. So the Welcome page's downloads line
(`wizard/internal/screens/copy.go:54-56`, "each download is checked
against a known checksum") gains, under the `mods` capability, "Mods you
add are downloaded from where you say, and are not checked." The "sends
nothing" line stays true.

### D11. Stock, goldens and modded builds

- **Defaults, enforced where the mod starts.** API v14 adds
  `xbox_mod_register_origins(const unsigned char *third)`, a flag per
  table entry, and no `struct xbox_mod_api` member. (v13 went to another
  change first: `host_image` and `file_read`, appended for a game's
  branding mod. `file_read`, which sees and may change the bytes of a
  guest file as it is read, could serve file-redirect mods later.) For
  a third-party entry the toolkit reads `mods.<id>` with a default of
  false instead of true (`mod.c:2139-2142`), so a
  third-party mod is not inited unless the config turns it on, whatever
  its descriptor says and whether or not it has one. When `mods.<id>` is
  true for a third-party entry and the config does not set its enable
  setting, the toolkit takes that setting as on (its kind's on value:
  true, or for an ENUM its first choice that is not the default), so
  turning the mod on runs it. A player who sets the enable setting
  itself, in the config or the game's Mods page, still wins: an enable
  line in the config, the setting's env row, and `display.aspect` at 4:3
  for a setting that follows the aspect (`XBOX_SET_FOLLOWS_ASPECT`) all
  beat `mods.<id> = true`. The manifest's `default = "off"` is then a
  checked statement, not the mechanism. The
  CLI refuses a third-party package on a toolkit below API 14, where
  this rule does not exist (BLiNX 1's pinned toolkit is API 11,
  `blinx/external/xboxrecomp/src/enhance/mod.h:59`; players get mods only
  after the push round moves the pin).
- **The game's Mods page.** For a third-party mod its toggle writes
  `mods.<id>`: `true` when switched on, and when switched off the key is
  removed, since absence is off (`false` only when the defaults file sets
  it true). "Reset everything" returns a third-party mod to its stock,
  which is the defaults file's `mods.<id>` when it has one and otherwise
  false, so a stock reset leaves third-party mods off. When the enable
  setting is forced, by its env row or by `display.aspect`
  (`XBOX_SET_FOLLOWS_ASPECT`), the toggle follows `mods.<id>`
  (`xbox_mod_switched(i)`), not the forced setting. Switching it moves
  only `mods.<id>`, and the mod's state becomes RESTART, ON, OFF or a
  live switch as for any toggle; Save writes only `mods.<id>`, never the
  forced setting. Whether the mod runs is still decided by the
  precedence above: with the enable forced off, `mods.<id> = true` does
  not start it.
- **Registration with hand-written mods.** A game that keeps
  hand-written mods beside packages registers through
  `xbr_mods_register_with()` or `xbox_mod_register_merged()` (D5), which
  set the table and the origins together. `xbox_mod_register_table`
  leaves the origins as they were, so a hand merge registered through it
  loses default-off.
- **`mods=` token.** The token prints a third-party mod as `name*`.
  Below v14 the generated table skips the origins call and the token
  prints as now (built-ins only, by the rule above).
- **Goldens.** `build`, `package` and `bench golden` write a build record
  beside the exe, `xbr_mods.json`: the build set's ids, origins,
  versions and sha256s. `golden` builds nothing
  (`xboxrecomp-cli/src/xboxrecomp_cli/main.py:911-926`); it reads that
  record and refuses an exe whose record lists third-party packages,
  unless `--allow-user-mods`, which marks the run non-reference. It also
  refuses a run whose token names any third-party mod (it already treats
  any `mods=` other than `none` as non-stock, `golden.py:1228-1231`).
  `bench golden` builds with `--no-user-mods` by default, so reference
  runs never have them.
- **Golden roles** of built-ins: `reference` (model_colors: on is the
  hardware reference, `blinx/game.toml:169-173`; it reports itself idle
  to the token), `stock-at-1x` (soften at its fine default), `inert`.
  `enhance_stock` stays in `game.toml`. Like every built-in, a
  `reference` package cannot be removed or left out (D8), and the wizard
  shows its switch as "part of the game's reference look".
- **Identity.** `options_digest` (`lib.py:454-476`) gains the third-party
  set, sorted `(id, version, sha256)`. With no third-party package the
  digest is what it is today, so a stock build keeps its version form.
  `manifest.json` gains `mods: [{id, version, origin, sha256}]` for every
  package in the build, and the plan JSON's base and output carry it.
  The bundle record marks `modded: true` with any third-party package.
  These change packaging's "Manifest and version" requirement (a MODIFIED
  delta in this change).
- **Compile key.** `compile_inputs` (`incr.py:239-264`) gains the
  packages' content digests (`incr.content_digest`, `incr.py:89`) and the
  generated files' sha256s, which closes the gitignore gap.
- **The modded-disc question.** The wizard's "Modded code is not
  supported" dialog is about the player's XBE
  (`wizard/internal/runner/runner.go:499-545`, `screens/copy.go:609-612`).
  Its copy becomes "a modified game disc", so it cannot be read as a
  warning about mods.

### D12. Incremental regeneration (a prerequisite)

The brief assumed the generator writes every file each run. It does not
on the CLI's path: the split writer already writes only changed files
(`xboxrecomp/tools/recomp/translator.py:330`, used at `:4300`, `:4392`,
`:4505`, `:4671`). It prints "Wrote" either way (`:4396`), which is
misleading.

On a game with a symbols map the CLI already goes further. The
translator compares each chunk with its own unannotated text, so every
annotated chunk on disk looks changed and is rewritten; `annotate_gen`
then gives a file whose final bytes match the old ones its old mtime back
(`xboxrecomp-cli/src/xboxrecomp_cli/symbols.py:295-310`, run after recomp
and after the slot file is written, `pipeline.py:646-652`). So for
annotated games unchanged `.c` files, the slot file
included, already keep their mtime; B and C matter for games without a
map, and the translator's log is no guide on the annotated path. BLiNX 2
has a map (`cat/game.toml:145`); BLiNX 1 sets no `[pipeline] symbols`, so
it takes the translator's own path, and 1.3's test covers it there while
2.1's CLI test covers the annotated path.

The real fan-out is the shared header:

- A slot renames the body to `sub_X_gen` and declares it in
  `recomp_funcs.h`, with `sub_X` under the manual declarations
  (`translator.py:4231-4233`, `:4285-4290`). Every chunk includes that
  header, so one slot recompiles all 39 chunks.
- No consumer needs `_gen` from the header: the slot file and the manual
  wrappers declare it themselves (`hooks.py:446-477`,
  `blinx/src/recomp_manual.c:183`).

Decisions:

- **A (toolkit).** The header declares the wrapper name, not `_gen`, and
  skips the manual duplicate for wrapped addresses. A slot change then
  rewrites one chunk and the slot file.
  - **Caveat: named functions.** The header stays byte-identical only
    when the slotted function is emitted under its `sub_XXXXXXXX` name. A
    function a symbol map names is renamed to `sub_X` when it gets a slot,
    so adding or removing its slot changes the header, the dispatch table
    and its callers' chunks, and every chunk recompiles. BLiNX 1 has no
    map, so all its slots take the cheap path. BLiNX 2 has one: 9 of its
    16 current slots are on named functions, `hud_sprite_add_a` (747
    callers) among them. The fix is a follow-up (task 1.15): the slot and
    its wrapper keep the generated name, or `apply_symbols` never names a
    VA the hook list holds.
- **B (CLI).** `recomp_hook_slots.c` is written only when it changed
  (`pipeline.py:647-650` writes it every time today; on an annotated game
  `annotate_gen` restores its mtime afterwards, as above).
- **C (CLI and toolkit).** The translator's log says "Wrote" or
  "unchanged"; on the annotated path the CLI reports the count of files
  whose bytes changed after annotation, since the translator's own answer
  is "changed" for every annotated chunk there.
- **D (CLI).** Stage-scoped staleness. The generation key keeps one digest
  per stage input group: analysis, names (the symbol map), hooks and
  recomp. When only the hook inputs moved, `package` runs `hooks` and
  `recomp`. When only the port names or a release map moved
  (`config/names.toml` form, where package `[[name]]` rows land), it runs
  `hooks` (when any `name:` entry exists, since those resolve through the
  names) and `recomp`, which reads the names (`pipeline.py:624-636`).
  `gen_stale_reasons` (`pipeline.py:808-834`) already names the fields.
  What P0c settled (CLI branch `dropin/stage-keys`):
  - **Full reruns.** The XBE, the toolkit's `tools/`, seeds and the
    analysis commands rerun everything, as before. So do the Ghidra
    export, the game's `names_hooks` scripts and extra arguments given to
    the `names` stage: `merge_names` cannot take a name back out of
    `functions.json`, so only a fresh disasm gives what a full run gives.
    Removing a symbol map reruns everything for the same reason.
    `config/names.toml` is an analysis input too when a seed file has
    rows by name.
  - **Recomp alone.** An edited symbol map reruns `recomp` only, not the
    `names` stage: `stage_recomp`'s `apply_symbols` resets the names the
    map gave and applies it again, while `merge_names` and the names
    hooks rerun over a `functions.json` that already holds the map's
    names would not match a fresh disasm. Recomp's own inputs (the split,
    `spin_waits`, the manual file when there is no slot, recomp's extra
    arguments) rerun `recomp` alone.
  - **The argv.** `gen_key` hashed the whole stage argv as one value
    (`pipeline.py:784-793`), and recomp's argv itself changes with the
    first hook entry: `--exclude-manual` switches from the manual file to
    `hooks.scan_path` (`pipeline.py:317-320`). Left so, a game gaining its
    first slot would rerun every stage. Each stage's argv goes into that
    stage's own group. The path choice stays as it was (the manual file
    with no slot, the scan file with slots), and the key holds a
    placeholder for it, since what the two files hold is already among
    the inputs: on BLiNX 1 the scan file with no wraps and the manual file
    give an identical `gen/`. A game's first slot reruns `hooks` and
    `recomp` only, like any hook change.
  - **The CLI's own code.** The CLI modules that write the slot table,
    the slot and scan files, the names header and the comments are hashed
    into the hooks and recomp groups, so a CLI change there reruns `hooks`
    and `recomp` with the toolkit unchanged.
  - **Once per build folder.** The new key layout bumps
    `GEN_KEY_VERSION` (`pipeline.py:686`), and P0a changes the toolkit's
    `tools/`, which generate is keyed on. Every existing build folder
    therefore regenerates in full once, at the first build after the push
    round that moves the pins; any later key format change does the
    same. The CLI's changelog and `docs/wizard.md` say so, and the
    wizard's plan already shows the stage.
  This changes packaging's "Generated code is regenerated when its inputs
  change" requirement (one key, whole stage) into per-group keys, a
  MODIFIED delta in this change.
- **D's proof.** Recompilation is under the golden gate. Instead of
  goldens per partial path, a test shows the partial path is the same
  thing: for BLiNX 1 and for a fixture, `gen/` after a hooks-only (and a
  names-only) partial rerun is byte-identical to a full `analyze` and
  `recomp` of the same inputs. That also holds incremental-builds'
  "Incremental output equals clean output"
  (`openspec/specs/incremental-builds/spec.md:85`) for the new paths.
- **ccache.** `--ccache` or `[build] ccache = "auto"`, off by default,
  passed as `CMAKE_C_COMPILER_LAUNCHER`, with `CCACHE_DIR` under the
  build folder and a 3 GB cap. The cache and the cap are per build
  folder; two clones do not share hits. `package`'s compile key includes
  whether ccache is on, so an exe built through the cache is never reused
  by a build without it, or the other way. It does not replace A: a
  changed header misses the cache for every chunk. Goldens stay on non-ccache builds
  until a ccache build is shown byte-identical (`cmake/reproducible.cmake`
  maps paths; ccache's one `base_dir` must be a common parent of the
  game, the toolkit and the mods folder, which sits outside both (D5):
  the user's home folder in the wizard's layout).
- **Pre-declared hook slots** (always wrapping a curated hookable set, so
  adding a mod never regenerates) only as a measured spike under the perf
  rule. Its budget is 2-3% of median frame time on Metal and on D3D11
  (the user, 2026-12-03): a set that costs more on either backend does
  not ship. CLAUDE.md's 25% stays the alarm line, not a budget.

Recomp itself still re-lifts the whole program (BLiNX 1 average 67 s,
from `bench-logs/bench.db`). A slot add stays the expensive case; the
wizard says so.

### D13. Patching this computer's install

The machinery exists (Context). What is new:

- **CLI `<game> install`**: `apply PATCH [--json]` runs the platform's
  applier on this computer's install, waits, and reports the result as
  JSON; `rollback [--json]` and `status [--json]` likewise. The wizard
  calls these instead of starting `apply.exe` or opening a DMG. `apply`
  takes a patch only: given a full bundle it refuses with the code
  `full_bundle` and changes nothing (below).
- **Appliers: a result contract, not a new `--yes`.** All three already
  take `--yes`, and it means "accept the game-data warning"
  (`apply.c:847`, `install_lib.py:2074`); it keeps that meaning. What
  they lack is a machine-readable result: each gains `--json`, which
  prints one result object (applied version, previous version, or a
  refusal code such as `running`, `base_mismatch`, `verify_failed`,
  `game_data`) and never prompts, and fixed exit codes per refusal.
  `install apply` passes `--yes` only after the wizard has shown that
  warning and the player accepted it. `apply.exe` already waits on its own
  work; the wizard stops using `Start`.
- **macOS running guard.** `apply.command` already refuses while the game
  runs, by `pgrep -f "$APP_PATH/Contents/MacOS/"` (`apply.command:98-100`).
  It stays; a launcher lock replaces it only if a test shows `pgrep`
  missing a running game (for example a copy started from another path),
  which task 2.16 checks. The refusal gets its `--json` code.
- **Re-signing** happens at `package` on the player's own machine, which
  is the build host: `MacOS/`, `Frameworks/` and `_CodeSignature/` ship
  whole and pre-signed (`package/macos.py:206`, `:391-397`), and the
  applier verifies the result with `codesign --verify --deep --strict`
  (`apply.command:320`). A locally built patch carries no quarantine.
- **Kept**: saves, config and texture packs live in the data folder, which
  no applier writes (Context). Mod settings live in the same config.
- **Backup and rollback**: Windows and SteamOS/Linux keep 3 versions by
  default, plus the current and previous (`install_lib.py:83`,
  `openspec/specs/patch-installers/spec.md:81`); macOS keeps the previous
  app beside the installed one. The wizard offers "Undo the last update"
  through `install rollback`.
- **When no patch is possible.** The update flow asks for a strict plan,
  `package --patch-from <the installed version>`, so the CLI never
  quietly makes a full bundle (`patch.py:455-465`). A refusal (a
  `stub_abi` change, a Windows in-place install, differing game files, a
  patch not under half the full bundle, a changed data layout) follows
  build-wizard's existing requirement "Update never falls back to a full
  build silently" (`openspec/specs/build-wizard/spec.md:121-126`): the
  wizard shows the reason and "Make a Fresh build instead", which makes a
  full installer and hands it over as today (opened or started,
  `wizard.go:2546-2581`). `install apply` is not used for it.
- **Apply is a click, unless the player says otherwise** (the user,
  2026-12-03). After a successful build, Done shows "Apply to this
  computer's game" and a "Don't ask again" checkbox; nothing is applied
  before the click. Ticked, the box sets `auto_apply` in the wizard's
  `settings.json`, and later updates apply right after a successful build
  with no click. Done then says the update was applied automatically and
  shows the ticked box as "Apply updates automatically", which the player
  can untick there to go back to the click. Undo is offered after every
  apply, clicked or automatic. Two cases always wait for the click, the
  setting notwithstanding: a patch that writes or deletes game files
  (the appliers' game-data warning, `apply.c:841-849`), since a rollback
  does not restore those; and a build whose plan left out a mod the
  install holds (`mods.dropped`, D3). Why a click by default: the build
  can run for a long time unattended, and the player should choose the
  moment the installed game changes.
- **After a good apply** the wizard deletes the patch bundle and keeps
  its record, so "an installer every time" stops piling up. "Keep a copy"
  keeps it.
- **Installers stay** for first installs and for other devices.
- **The native Linux install** (`install.sh --steam` from the `linux`
  bundle, `~/Games/BLiNX1-linux`, with versions, patches and rollback as
  the Proton bundle has: `blinx/docs/playing.md:24`) is patched the same
  way: the `linux` bundle ships the same `install.sh` and `install_lib.py`
  (`package/linux.py:107`, `:205`), and the patch finder already reads
  its root (`patch.py:389-390`). The wizard's Linux target is D18.
- **iOS is out of scope for the update flow.** There is no CLI bundle or
  patch target for it: the app is built and signed in Xcode and installed
  with `devicectl` (`blinx/docs/ipad.md:89-91`), and the wizard has no iOS
  target. A developer still gets the built-in mods there through the
  tracked built-in table (D5), and third-party mods through
  `mods generate --out` and `-DXBR_MODS_CMAKE` on the Xcode configure; a
  reinstall keeps the data container (`ipad.md:140-142`). An iOS-sysroot
  configure and build is a P2 gate (task 4.12).
- **Gaps fixed on the way**: BLiNX 1's macOS launcher never copies the
  config seed (`blinx/packaging/macos/BLiNX1.in:42-67`, unlike
  `cat/packaging/macos/BLiNX2.in:51-61`), so wizard options and a
  pre-install mod enable never reach a macOS player.
- **Uninstall** removes the program as today. The mods folder is in the
  wizard's settings folder (D3), not in the install, and stays; mod keys in the data
  folder's `config.toml` stay with the rest of the player's config, as
  every uninstaller already leaves the data folder.

### D14. Wizard screens and flows

- **Capability gate.** The embedded config gains an additive `mods` key
  (old wizards ignore it; `gamecfg.Schema` stays 1,
  `wizard/internal/gamecfg/gamecfg.go:21-22`). Without it, today's steps.
- **Mods page** (`pMods`, after `pChanges` in the page enum,
  `screens/wizard.go:343-355`), on both paths, before Summary.
  - One card per package from `mods list --json`, plus one per mod the
    installed game holds that the registry no longer has (from the
    install's `manifest.json` `mods`, D11): name, version, author, origin
    (Built-in, Added from folder, zip or git), and two separate states:
    **in your installed game** (from the install's manifest, with on or
    off from its config) and **in the next build** (from the registry),
    plus a "can't build here" or "left out" reason.
  - **Slow-rebuild marks.** A card whose `rebuild_cost.class` (D9) is
    `recomp` carries one mark, and `analyze` a stronger one (a second,
    heavier icon, not a colour alone); `compile` carries none. Each has a
    tooltip saying why and roughly what it costs, filled from the CLI's
    `stages` and `estimate_s`: "Adding or removing this mod regenerates
    the game's code (hooks, recomp): about N min more on this computer"
    and "…analyses the game again from the start (analyze, recomp): about
    N min more". With no estimate yet it says "a minute or more" and
    "several minutes or more". The wizard reads the class and never
    derives it from a manifest (front end over the CLI).
  - **Add**: a drop zone (the window-level drop router gets a `pMods`
    case, `wizard.go:436`), "Choose a folder…", "Choose a .zip…", and a
    git URL entry. Each calls `mods add … --json`. The wizard never
    unpacks a mod itself (no second pipeline).
  - **Warning** on every add: a dialog in the dump-question pattern, way
    back first, no default button: "Mods are programs written by other
    people. This one will be built into your game and run with your
    permissions, with no sandbox. Its code stays in your game even while
    it is switched off. Add it only if you trust where it came from."
    with the source and licence.
  - **On/off switch**: `mods enable|disable` with the target of this
    build. When the target is this computer's platform and it has an
    install, `--target T` writes the install's config (D8); otherwise
    `--seed` writes `wizard-seed.toml`, and the switch says "applies on
    first install; on a device that already has the game, use its Mods
    page". The switch shows what it controls: a third-party mod's start,
    a built-in's enable setting, "follows the display aspect" with no
    switch for wide, and the note for a `reference` mod.
  - **Leave out of the build**: `mods exclude`, for a third-party
    package; `mods include` puts it back.
  - **Remove**: a confirm, then `mods remove`. When the installed game
    holds the mod, the confirm says it is switched off now and leaves at
    the next update, and offers "Also forget its settings"
    (`--purge-config`).
  - **Built-in cards** have the switch and Details only: no "Leave out of
    the build" and no Remove. Their card says "Part of the game: always
    built; switch it off to stop it" (D8). If a CLI call on a built-in
    is refused anyway (`builtin`), the wizard shows the CLI's message.
  - **Details**: description, version, authors, licence, homepage, source
    location (path or URL and commit), sha256, hooks and names it adds,
    and the README.
- **Summary** gains an "Add-ons" row with Change, and the plan's stages
  say when an add forces `hooks` and `recomp`, and list `mods.skipped`
  and `mods.dropped` with their reasons.
- **Changes page** (Update) shows the base's mods as pills beside its
  tweaks, from the plan's `base.mods`.
- **"Update this computer's game"**: a Welcome tile shown when the plan
  reports an install for the host's platform. It sets the Update path
  with that install as base (`preselect`, `paths.go:339-348`), goes to
  Mods and Changes, plans with `--patch-from` the installed version, and
  builds. On Done it offers "Apply to this computer's game" with "Don't
  ask again", or, when `auto_apply` is set, applies at once (D13); either
  way through `install apply`, then shows the result and "Undo". A
  refused plan shows the reason and "Make a Fresh build instead" (D13).
  After Undo, or any apply, the cards re-read the installed manifest. On
  a Linux host with both a `steamos` and a `linux` install, the tile
  names both and the player picks one; each is its own base (D18).
- **A failed build.** When a build fails in a third-party package (a
  compile unit under its folder, or a link error on a symbol it defines,
  D4), the failure page names the package and offers "Build again
  without <mod>", which runs `mods exclude` and starts the same build.
- **Help report** lists the build set's ids, origins and sha256s; a
  failure in a third-party package points at that package's `homepage`
  (required for third-party packages, D10), not the game's repo.
- **Start over** keeps the mods folder, which is in the settings folder
  (D3), and keeps `auto_apply`.
- **Version skew**: when the game's CLI pin has no `mods` verb, the page
  is hidden (the config key is absent), and a stray call degrades as the
  font check does.

### D15. Migration of the seven BLiNX 1 mods

Order: the game glue first (D6), then one package per commit, simplest
first.

| Mod | Package notes | What could differ |
|---|---|---|
| draw_distance | no hooks; loses the frame entry | none once the entry moves |
| diag_clamp | no hooks; shares `pad_states` names with stage_select (game-owned) | none |
| speed_readout | no hooks; its own status card | none |
| stage_select | no hooks; `menu_add` with toolkit `enhance_item` rows (allowed for a built-in, listed by `check` as internal) | none |
| wide | three slots move from `game.toml` into its `[hooks]` | slot order in `recomp_hook_slots.c` |
| model_colors | one slot; `golden = "reference"` | slot order |
| soften | wrapper becomes a pre/post on a new slot (D6); `golden = "stock-at-1x"`; its live `[fx]` rows stay in `config.default.toml` | generated code: one new slot, one wrapper gone |

Every built-in's env rows stay in `recomp_env_game.h` (D7).

**The in-between commits.** The toolkit keeps only the last table it is
given (`mod.c:1865-1868`), so the generated table and the hand-written one
cannot both be registered, and today's order (draw_distance, diag_clamp,
speed_readout, soften, wide, stage_select, model_colors:
`blinx/src/main.c:1020-1033`) differs from the port order. So:

1. The first port commit adds the `xboxrecomp_mods()` call and turns
   `host_enhance_init`'s table into a merge: a hand-written list of the
   mods not yet ported, as `struct xbr_mod_entry` rows each with its
   `order` from D4, passed to `xbr_mods_register_with()` (D5), which
   merges it with the generated entries by `(order, id)` and registers
   the table and its origins once. The game does not sort or call
   `xbox_mod_register_table` itself. With no package yet, the table is
   today's.
2. Each port commit moves one mod from the hand list into a package. The
   merged table keeps today's order throughout.
3. The soften commit, last, empties the hand list; the merge goes, and
   `host_enhance_init` calls `xbr_mods_register()`.

Every commit's gate checks that the exe's registration is unchanged: the
`[ENHANCE] mods=` token and the per-mod enable lines (`mod.c:2170-2177`)
equal the pre-port exe's, on the stock config and on a config with all
seven on. The all-on config also sets `display.aspect` wider than 4:3
(16:9), since wide follows the aspect and stays off at 4:3. The check is
a short headless run of each exe to the token line, on the PC under its
bench lock (the 2026-12-02 policy: build on the Mac, run on the PC). The
Metal goldens after wide, model_colors and soften are then meaningful
(model_colors stays registered throughout).

Each package has `README.md` (what, settings, keys, env rows, golden
role) and an `examples/` note: the config lines that show it, and the
scene to look at. Per-mod `scripts/test_<mod>.py` move into the package's
`tests/` and the game's pytest gate runs `scripts` and, through
`mods check --test <ids>` naming the seven built-in ids, each built-in
package's tests. The gate names them so it never runs a third-party
package's Python from the player's or developer's mods folder. Tests that grep fixed paths
(`src/main.c` registration, `mods[N]` size) become `mods check`
invariants. `[mods] hook_functions` in `blinx/game.toml` keeps the
built-ins' entries through the port, so a build at the pinned CLI still
gets their slots (D5); the push round that moves the `[cli]` pin empties
it, and the packages' union replaces it. The tracked built-in table (D5) is
regenerated in each commit, and its pytest keeps it current.

"Same behaviour" is shown two ways: the goldens unchanged on Metal and
D3D11, and an A/B per mod with it on (wide at 16:9, soften at 2x,
draw_distance at 2, stage_select opened, diag_clamp and speed_readout on a
scripted run), pre-port exe against post-port exe, frames compared. The
A/B runs on the PC (D3D11); Metal is covered by the goldens.

### D16. The demo-shuffle package, external

The outside developer's edit hand-changed `sub_0007C9D0` in
`gen/recomp_0010.c`. The spike rewrote it as a mod through two hooks
(blinx `spike/logic-mod-example` 999cb1e). This change repackages that
spike as a third-party package that is **not** in the game repo:

- It lives in its own local git repo, `mods-examples/blinx1-demo-shuffle/`
  in the workspace, with its manifest, `src/`, README, tests and the
  walkthrough (the user, 2026-12-03). The orchestrator creates it with
  one initial commit, authored and committed as `carlos
  <4037632+apexJCL@users.noreply.github.com>` from the start, since it
  may be published later and a rewrite is to be avoided. It is a main
  checkout like the others: the P5 agent works in a worktree,
  `wt/dropin-docs/blinx1-demo-shuffle`, on a branch, and the orchestrator
  squash-merges with the same identity. `mods-examples/` goes into
  CLAUDE.md's layout (task 6.6).
- **Publication, credit and licence wait** until the user has reached out
  to the outside developer; no outreach is planned now. Until then the
  repo has no remote and is pushed nowhere, its README says it is based
  on an outside developer's edit with credit and licence pending, and the
  manifest carries `authors = ["BLiNX 1 recomp"]`, `license =
  "LicenseRef-pending"` and an `example.invalid` homepage (D2). Those
  three, and a `LICENSE` file, change in one commit once the user has
  their answer. Nothing in this change depends on that answer.
- It brings its six names as `[[name]]` rows, NTSC only, and its two hook
  entries. Adding it is the tier-2 case (D9): it proves the names union
  and the slot path. On PAL it is skipped with "no placement for
  demo_play_load in pal-v3".
- Both slots were checked by `hooks.resolve` before P1 (task 0.1).
  `hooks` refused both at first: the x87 walk cannot follow every path of
  `demo_play_load` (it ends in the /GS cookie check) or `file_read_into`
  (the file API calls), so it could not tell whether they return a float.
  Neither does: the x87 stack is empty at each one's single `ret`. With
  `[mods] no_st0` naming them,
  both resolve (blinx `dropin/spikecheck` 8222863). The package carries it
  as `[hooks] no_st0` (D2), which P1a's manifest keeps.
- It is added through the wizard on each desktop platform: macOS (the
  Mac), Windows (native, on the PC), and Linux on the Linux/Proton host, where the
  wizard runs twice: once for the SteamOS target (Proton) and once for
  the native `linux` target (D18; the user, 2026-12-03). The PC
  dual-boots and only one OS is up at a time, and running on native
  Windows needs the user's word: the orchestrator asks the user for a
  Windows window and a Linux/Proton window before those legs, and never
  switches the boot itself. The Deck cannot stand in for either Linux
  wizard leg, because the wizard builds and the Deck never compiles
  (`~/.recomp-no-build`); it may only run a bundle built on the Linux/Proton host.
  Acceptance stays open until all three PC legs are done.
- The walkthrough maps what an XBE patcher knows to the mod API:

| XBE patching | Here |
|---|---|
| a function VA you patch | a `[[name]]` row of kind `function`, then a `[hooks]` entry `name:…` |
| a function the disassembly does not find | a `[hooks] seeds` entry, so analyze finds it (a full analyze, D9), then the hook as above |
| a global at a VA | a `[[name]]` row of kind `global`, read through `XBOX_MOD_MEM32(api, XBR_VA(x))` |
| a patch at a function's entry (`jmp` to a cave first thing) | a pre hook (runs before the body) or post hook (after); skip with `XBOX_MOD_HOOK_MAY_SKIP`, listed in `[hooks] skip`, to replace the body |
| a patch in the middle of a function (a cave reached mid-body) | hooks attach only at function starts, and a function another one falls or jumps into is refused (`hooks.py:280-293`). Hook the callee the patched code calls and test the return address (the spike's `file_read_into` pre with `demo_play_read_ret`), or hook the caller around it, or skip the function and reimplement it |
| a data or constant patch (a float in `.rdata`, a table) | write it through `XBOX_MOD_MEM32` from an `on_frame` callback, not from init: guest memory is not mapped at init (`xboxrecomp/src/enhance/mod.h:19-22`); put the old value back when the mod turns off (as draw_distance does with `gfx_far_cull_dist`) |
| stdcall/cdecl args on the stack | `XBOX_MOD_ARG32(api, c, n)` in the hook |
| return in eax / st0 | `c->eax`, `c->st0` in a post (`xboxrecomp/src/kernel/recomp_hook_mod.h:47-51`) |
| an argument in a register (custom convention) | `c->in_eax` and the other entry registers (`recomp_hook_mod.h:54-61`). API 12: BLiNX 1's pinned toolkit is API 11, so this row works for players only after the push round moves the pin |
| calling a game function | `api->guest_call` |
| `.text` byte patches | not possible: the code is recompiled C, so a byte in `.text` changes nothing (`mod-connectivity-layer/design.md:127`) |
| a return address check | a `site` name and `[esp]` in the pre (as `demo_play_read_ret`) |
| a different release | a `releases/<rel>.toml` row, or the package skips that release |

### D17. Documentation

- Toolkit `docs/runtime/mods.md` and `mod-howto.md`: packages, the
  manifest, the CMake function, the env slot.
- CLI `docs/mods.md` (new), `docs/commands.md`, `docs/wizard.md` (Mods
  page, Update this computer), `docs/manifest.md` (`[mods]` now merges
  packages; the Linux patch line at `:316-317` is wrong and is fixed).
- BLiNX 1 `docs/mods.md` (the frame contract, the built-in packages),
  `docs/env.md`, and `docs/ipad.md` (the built-in table, and
  `mods generate --out` for third-party mods).
- The wiki drafts in `notes/mods-wiki/`, rewritten rather than added to,
  so no two pages teach different wiring:
  - `blinx1-recomp-wiki/Modding-game-logic.md` already is the
    demo-shuffle walkthrough, in-tree: it edits `names.toml`, `game.toml`
    `hook_functions`, `CMakeLists.txt` and `main.c` (`:90-94`, `:137-140`,
    `:268-275`) and promises a merge "once it is merged" (`:3-7`). It
    becomes the package walkthrough (D16's table, worked through the
    external package), pointing at the package, not at a merge.
  - `xboxrecomp-cli-wiki/Mod-hooks.md` documents slots as
    `game.toml [mods] hook_functions` (`:9`, `:22-26`, `:212-215`): it
    covers `[hooks]` in `mod.toml`, `skip`, `seeds` and the merge.
  - `xboxrecomp-cli-wiki/Changing-game-logic.md:437` ("There's no mod
    file to drop into an installed game") and `:440` are rewritten.
  - `xboxrecomp-cli-wiki/Mods.md`, `Writing-a-mod.md` and
    `Mod-API-reference.md` describe packages, `mods new` and v14.
  - The BLiNX 1 per-mod pages (`Draw-distance.md`, `Clamp-diagonal-speed.md`,
    `Speed-readout.md`, `Stage-select.md`, `Wide-screen-fixes.md`,
    `Model-colour-fix.md`, `Soften-filter.md`, `Mods.md`) point at the
    packages.
  - The wiki is public: the drafts stay in `notes/` until the user's push
    round, with the usual audit.

### D18. The wizard's native Linux target

The user wants both Linux legs covered: the SteamOS target (Proton) and
native Linux (2026-12-03). Native Linux is the `linux` bundle: Direct3D 11
over Vulkan through DXVK-native, SDL3, no Proton
(`blinx/docs/playing.md:24`, `:71`). The CLI packages it already
(`blinx/game.toml:207`, `package/linux.py`), and a Mac or a Linux host
builds it (`playing.md:13`). The wizard does not offer it: its targets are
`windows`, `steamos` and `macos` (`wizard/internal/gamecfg/gamecfg.go:27-28`,
`model/model.go:15-19`), and BLiNX 1's `[wizard] targets` lists those
three (`blinx/game.toml:238`). Mods are tested on what players run, so the
wizard gains the target in this change.

- **Config.** `gamecfg.Targets` gains `linux`, after `macos`, in the
  CLI's order. `wizard config` and the CLI's `[wizard] targets` check
  accept it. An older wizard refuses a config naming a target it does not
  know (`gamecfg.go:292-297`), but the config is embedded at the wizard's
  own build from the same CLI, so the two move together. BLiNX 1's
  `[wizard] targets` gains `linux` once the wizard has it (task 4.13).
- **Platform page.** The tile reads "Linux, native (testing: a .tar with
  install.sh)", and the SteamOS tile stays the one to play with, as
  `playing.md:24` says. Whether this host can build it comes from
  `doctor`'s per-target blockers, as for every target
  (`screens/checks.go:118`, `:206`): a Windows host cannot, and a
  host without a Docker that answers gets that blocker
  (`linux_sdk.docker_status`, `linux_sdk.py:108-116`), since the first
  build makes the Steam Runtime sysroot through `docker build --output`
  (`linux_sdk.py:1-11`). The tile's note says the first Linux build needs
  Docker and takes longer.
- **Done.** A fresh `linux` build hands over the tar and the
  `install.sh --steam` line as the SteamOS target does, and on a Linux
  host runs it in a terminal the same way (`wizard.go:2546-2581`).
- **Update and mods.** The update tile finds the native install
  (`patch.py:389-390`); the switch writes its config at its root (D8);
  `install apply` patches it with its `install.sh` (D13).
- **Not in scope.** No change to the bundle, the launcher or the renderer:
  the target exists and is tested by the CLI's own gates; this adds the
  wizard's door to it.

*Rejected: the SteamOS target only.* It covers Proton, not the native
build the CLI already makes, and a mod could compile for one and not the
other (the native build links against the sniper sysroot).

## Risks / Trade-offs

- **A slot add still costs a full recomp** (about a minute on the dev
  Mac, unmeasured on player hardware). Accepted for v1; the hookable-set
  spike is the way out if it hurts. On a game with a symbol map, a slot
  on a named function also recompiles every chunk until task 1.15 lands
  (D12 A).
- **Native code from strangers.** No sandbox. Mitigated by the warning,
  the source shown, the pinned sha, no auto-update, default off enforced
  at start (D11).
- **Built-ins use toolkit internals** (`nv2a_host_render_scale`,
  `nv2a_host_opts`, `enhance_item`, `recomp_env`). Fine at one pinned
  toolkit; a third-party author copying them breaks on a toolkit move.
  `check --compile` warns by symbol; the tracker item adds API members.
- **The port changes generated code** (slot order, soften's slot). The
  goldens and the per-mod A/B are the guard.
- **The mods folder sits apart from the build folder** (D3): deleting the
  build folder keeps the mods, and a player who wants them gone removes
  them in the wizard or deletes the settings folder. Two build folders of
  one game share one set of mods.
- **Docker on the Linux build host.** The native Linux target needs a
  Docker that answers for its first build (D18). Players without one see
  the blocker on the Platform page; the SteamOS target needs none.
- **Wizard version skew**: mods reach players only after a CLI release, a
  pin move in BLiNX 1 and a new wizard, at a push round.
- **Dormant built-in hooks** cost a chain walk on hot slots
  (`gfx_sphere_visible` runs per object per frame). Measured in P0.
- **Runtime caps** are not checked before a build (D4); a mod past one
  fails its init with a log line.
- **Disk.** The A/B runs and the e2e wizard runs write builds and frame
  dumps; they go to the PC when it is up on Windows (`D:\bench\scratch`),
  and `df -h` is checked first on the Mac.

## Open Questions

None. The user's answers of 2026-12-03 are folded in.

**Resolved (the user, 2026-12-03)**

1. Third-party mods live in `mods/` in the wizard's settings folder, not
   `<root>/mods`, so deleting the build folder keeps them; the CLI still
   records the folder per clone. D3, D13 (uninstall), D14 (Start over),
   Risks; cli-mods and wizard-mods scenarios; tasks 2.5, 3.3, 3.8.
2. Built-ins are never left out of a build or removed, only switched off;
   the CLI refuses `remove`, `exclude` and `include` on them with a clear
   message, and the wizard offers neither. model_colors as before. D3,
   D4, D8, D11, D14; cli-mods, wizard-mods and mod-packages; tasks 2.7,
   3.4.
3. Updating this computer keeps an Apply click after the build, with
   Undo, and a "Don't ask again" box that makes later updates apply
   automatically; the player can turn it back off, and Undo stays. D13,
   D14; install-patch scenarios; task 3.7.
4. demo-shuffle lives in the local repo `mods-examples/blinx1-demo-shuffle`.
   Publication, credit and licence wait for the user's outreach, which is
   not planned now. D2's example manifest, D16; tasks 5.1, 6.6.
5. The hookable-set spike's budget is 2-3% median frame time on Metal and
   D3D11. D12; task 6.5.
6. Third-party packages may add env rows under `RECOMP_<ID>`. D7; task
   6.6.
7. Both Linux legs: the wizard on the Linux/Proton host for the SteamOS target and for
   native Linux, which the wizard gains. D16, D18, Execution plan (P3, P4,
   P5); build-wizard delta; tasks 3.11, 3.12, 4.13, 5.3, 6.7.
8. The tracker item's scripting question becomes its own tracker item, parked. D1;
   task 6.1.
9. Packages may carry seeds. Each package has a rebuild cost class that
   `mods list --json` and `mods check --json` expose, and the wizard marks
   slow-rebuild mods with a graded icon and tooltip. D2, D9, D14; cli-mods
   and wizard-mods scenarios; tasks 2.7, 3.4.

## Execution plan

Gates follow the user's 2026-12-02 policy, which overrides CLAUDE.md
step 3's per-merge build-all and other-game goldens: build on the Mac, run
on the PC (headless runs, captures, A/B and stock checks under its bench
lock; the Mac runs only when Metal itself is under test); builds and
goldens per merge cover only the game the change is for (BLiNX 1); test
what is immediate to the change. `GAMES=all sh notes/build-all.sh`, every
OS build and every game's goldens belong to the release round. Each
merge's body says which gates the round covers. One targeted exception is
stated where it applies (P0a).

Practical limits found in P0:

- BLiNX 1 has no `golden.json` yet, so a BLiNX 1 golden gate cannot run.
  P0a's gate replaces it (below); BLiNX 1 goldens are owed when
  `golden.json` exists.
- `bench integrate --golden` refuses a detached worktree. An agent in its
  own worktree runs `bench build`, then `bench golden` or `bench run`,
  with the build-host environment set; `integrate` stays the
  orchestrator's step after a merge.
- The full POSIX ctest run needs about 7 GB of disk: check `df -h`
  against the Mac's 40 GB floor first.

Every merge: a review, fixes back to the branch's agent, a squash
merge (`area: what changed`, the body naming the branch and tip sha and
the gates the round covers), the feature branch kept, `cat/TASKS.md`
updated, notes copied to `notes/<name>/`, runs cited by TASKS copied to
`runs/` with `cp -c`, the worktree removed through `benchdb plan` and
`benchdb clean`.

**Identity.** Squash merges into `xboxrecomp-cli` `main` are authored and
committed as `carlos <4037632+apexJCL@users.noreply.github.com>`
(`--author` and `GIT_COMMITTER_NAME`/`GIT_COMMITTER_EMAIL` set), because
that `main` is mirrored publicly; each is checked with
`git log --format='%ae %ce' -1`. The demo-shuffle repo uses the same
identity (D16). Toolkit, blinx and cat merges use the local identity.

**Dependencies, not a single order.** Pins do not move per merge: BLiNX 1
builds against the local trees (`XBOXRECOMP_DIR=<ws>/xboxrecomp`,
`XBOXRECOMP_CLI_DIR=<ws>/xboxrecomp-cli`) until the next push round moves
the `[cli]` and toolkit pins and publishes a BLiNX 1 wizard with the Mods
page.

```
0.1 spike slot check ─┐
P0a (toolkit) ─┐      │
P0b (toolkit) ─┼─ P1a (CLI) ─┬─ P2 (blinx) ───────────────┐
P0c (CLI) ─────┘             ├─ P3 (CLI wizard) ─┐         ├─ P5
P1b (blinx, after P0a) ──────┘   appliers (CLI) ─┴─ P4 ────┘
```

P0a and P0b merge into the toolkit one at a time (a queued round). P0c,
P1a, P3, the appliers and P4 all land in `xboxrecomp-cli`; parallel
branches there (P3 and the appliers) merge through local PRs in a queued
merge round, rebased and re-gated in turn, as CLAUDE.md asks for parallel
agents on one tree.

### 0.1. The spike's slots, before P1

In `wt/dropin-spikecheck/blinx` on a branch off blinx
`spike/logic-mod-example` 999cb1e, with the local CLI: `blinx1 hooks` with
the spike's entries. Both `demo_play_load` (0x7C9D0) and `file_read_into`
(0xDDC00) must pass `hooks.resolve`. No build, no run. A refusal is
settled before P1a fixes the manifest (seeds, or another hook point).

Done: both pass once `[mods] no_st0` names them (blinx `dropin/spikecheck`
8222863; D16). P1a's demo-shuffle manifest carries the same list as
`[hooks] no_st0`.

### P0. Incremental regeneration and the toolkit base

Parallel, three agents:

- **P0a, generator** (`wt/dropin-gen/xboxrecomp`, branch
  `dropin/gen-header` off `posix-host/portability`): D12 A and C, the
  `tools/recomp/test_gen_incremental.py` pytest and its ctest wrapper.
  Gates: Mac build (`DEVELOPER_DIR=/Library/Developer/CommandLineTools`),
  `tests/posix_ctest.sh build/posix-ctest`, `pytest tools/recomp
  tools/disasm`. It changes generated code. BLiNX 1 has no `golden.json`,
  so its gate is: regenerate with the new generator; the `gen/` diff
  limited to the files A is meant to change (the shared header), listed
  in the merge body; every chunk's object byte-identical when compiled
  against the old and the new header; and Metal and D3D11 boot smoke runs,
  cited in the merge body. BLiNX 1 goldens are owed when `golden.json`
  exists. **Targeted exception:** the shared generator header changes every
  game's `gen/`, so BLiNX 2 is regenerated and its goldens run too, on the
  PC (D3D11) and the Mac (Metal), stated as such in the merge body. No
  build-all: the round covers the other games and OSes.
- **P0b, mod API and CMake** (`wt/dropin-modapi/xboxrecomp`, branch
  `dropin/mod-api-13`, a name kept from before the renumbering): API v14
  `xbox_mod_register_origins` (v13 went to `host_image` and `file_read`
  first, D11), the third-party `mods.<id>` default, the Mods page's
  toggle and the `name*` token,
  `cmake/xboxrecomp_mods.cmake` (fallback table, ENHANCE off, env slot),
  the `RECOMP_ENV_MOD_KEYS` slot in `recomp_env.h`, the hook
  microbenchmark ctest. Gates: Mac build, POSIX ctests (1.7, 1.9, 1.10,
  1.13). No goldens: nothing calls the new code until P1 and P2, and with
  no origins call the toolkit behaves as at API 12. The list format it
  reads (D5, schema 1) is the contract P1a's generator emits.
- **P0c, stage staleness** (`wt/dropin-stages/xboxrecomp-cli`, branch
  `dropin/stage-keys` off `main`): D12 B, C's CLI side and D, `--ccache`.
  Gates: `uv run pytest tests`, ruff check and format; the byte-identity
  test (task 2.2) on BLiNX 1, built on the Mac. Goldens: none, because
  that test shows the partial path yields the same `gen/` as a full
  regeneration, so the executed code is the same.

P0c merges on its own (its gate, review and merge are task 2.19) before
P1a starts.

### P1. Manifest, `mods` commands, generated table, identity

Two agents in parallel:

- **P1a, CLI** (`wt/dropin-cli/xboxrecomp-cli`, branch `dropin/mods-cli`,
  after P0c merged): D2-D5, D7, D8, D10, D11 identity and goldens, D9
  config writer, `mods generate`, `shared_features` row. Builds against
  the local toolkit with P0b. Gates: pytest, ruff, and a BLiNX 1 package
  run with a fixture package, built on the Mac (no game change yet). No
  build-all (round).
- **P1b, BLiNX 1 glue** (`wt/dropin-glue/blinx`, branch `dropin/glue` off
  `main`, after P0a merged): D6's frame entry and soften onto a slot,
  still as in-tree code; the macOS seed fix (D13). Changes what the game
  executes: Mac build, `uv run pytest scripts`, ruff, Metal goldens on the
  Mac, D3D11 goldens and Proton runs on the PC. Built with
  `XBOXRECOMP_DIR` and `XBOXRECOMP_CLI_DIR`. After the merge, the Windows
  exe and its golden: `BENCH_BUILD_HOST=bench host-win
  BENCH_BUILD_DIR=D:/bench/build-bench XBOXRECOMP_DIR=<ws>/xboxrecomp
  XBOXRECOMP_CLI_DIR=<ws>/xboxrecomp-cli blinx1 bench integrate --golden`
  when the PC is up on Windows, else built on the Mac under the Mac lock
  and integrated outside it.

### P2. Port the seven mods

One agent, serial, one commit per mod (`wt/dropin-port/blinx`, branch
`dropin/port`, after P1 merged; `XBOXRECOMP_DIR` and `XBOXRECOMP_CLI_DIR`
set). The first commit adds the `xboxrecomp_mods()` call and the merged
registration (D15); then draw_distance, diag_clamp, speed_readout,
stage_select, wide, model_colors, soften in that order, the last one
removing the hand list. Per commit: Mac build and the registration check
of D15 (a short headless run on the PC). After wide, model_colors and soften: Metal goldens on the Mac. At
the branch tip: Metal goldens (Mac), D3D11 goldens and Proton runs (PC),
the per-mod on-state A/B on the PC (D15) with frames in
`D:\bench\scratch\dropin-mods-bench` and the verdicts' runs copied to
`runs/dropin-mods/`, an iOS-sysroot configure and build showing the
built-in table is compiled in (task 4.12), `uv run pytest scripts` with
the packages' tests, ruff. No build-all (round). After the merge: the
Windows exe and golden as for P1b, with `XBOXRECOMP_DIR` set, since the
game's pinned `external/xboxrecomp` has no `xboxrecomp_mods()`
(`xboxrecomp-cli/src/xboxrecomp_cli/bench/config.py:74-82` picks it
otherwise, and D5's guard would stop the configure).

### P3. Wizard mod management

Parallel with P2, after P1a merged (`wt/dropin-wizard/xboxrecomp-cli`,
branch `dropin/wizard-mods`). D14 except the Update-this-computer tile;
D11's modded-disc copy; the Welcome downloads line (D10); D18's `linux`
target (task 3.12). Gates: `wizard/check.sh`, `xbr wizard check` (double
build, equal sha256s, the `linux-x64` asset included), CLI pytest and
ruff, and a dev wizard on the Linux/Proton host that builds the `linux` target once
from a clean build folder (under `~/.recomp-run.lock`, on the data drive,
in a Linux/Proton window the user grants). No goldens (the wizard does not
change what the game executes). After the merge, BLiNX 1's `[wizard]
targets` gains `linux` (task 4.13).

### Appliers

Parallel with P3 (`wt/dropin-appliers/xboxrecomp-cli`, branch
`dropin/appliers`): D13's `--json` result contract and exit codes for
`apply.exe`, `install.sh patch` and `apply.command`, and the `pgrep`
check (task 2.16). Gates: the applier tests, pytest, ruff. Its own
review and merge (task 2.20), in the same queued round as P3.

### P4. Install patching

Serial after P3 and the appliers (it touches the same screens and needs
the result contract), in `wt/dropin-patch/xboxrecomp-cli`, branch
`dropin/install-patch`: `install apply|rollback|status` (task 2.21),
D13's wizard flow with `--patch-from`, Undo, bundle clean-up. Gates:
`wizard/check.sh`, pytest, ruff, and a real update applied and rolled
back on each platform: the Mac (macOS); the PC on native Windows and on
The Linux/Proton host, for both its SteamOS and its native `linux` install, each in a
window the user grants (D16). Both the Apply click and the automatic
apply are run once.

### P5. The demo-shuffle package and docs

After P2 and P4 (the `mods-examples/blinx1-demo-shuffle` repo created by
the orchestrator; docs in
`wt/dropin-docs/{xboxrecomp,xboxrecomp-cli,blinx,blinx1-demo-shuffle}`).
Package the spike (D16), finish its spike run (its tasks section 3: both
slots accepted, off equals `mods=none` with the attract golden unchanged,
on cycles three demos, a sync verdict per TGS demo), then the e2e: a dev
wizard adds it on each desktop platform (the Mac; native Windows; on
The Linux/Proton host, the SteamOS target and the native `linux` target, D16), builds,
applies in place, turns it on, sees it run, turns it off, removes it,
updates again. The Linux/Proton runs take `~/.recomp-run.lock` and build on the
data drive. D17's docs
and the wiki drafts. Gates: pytest and ruff in each repo touched, the
package's own tests through `mods check --test`, `mods check --compile`.
The stock check: `blinx1 golden --allow-user-mods` on an exe built with
demo_shuffle in the build and switched off, on the PC; that run is marked
non-reference by design, and a pass against the stock references counts
for acceptance. Each repo gets its own review and squash merge
(task 5.7).

### After P5

The push round is the user's call. It moves the BLiNX 1 pins, empties
the built-ins' entries from `game.toml [mods] hook_functions` in the same
commit as the `[cli]` pin move (D5, task 4.7), runs
`GAMES=all sh notes/build-all.sh` and each game's goldens on the PC, and
publishes the BLiNX 1 wizard and the wiki drafts. BLiNX 2's port and the
hookable-set spike are follow-ups.
