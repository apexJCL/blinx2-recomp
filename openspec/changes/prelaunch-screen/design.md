# Design: launch page (prelaunch-screen)

Toolkit branch `prelaunch/screen` (off `gles/backend`), shared layer only:
no game code. BLiNX 1 needs nothing (its `config.default.toml` already has
`menu.enabled = true`).

## D1. Route: the overlay menu, not an Android Activity

Spike (2026-12-04, about an hour, Mac Metal, BLiNX 1): **feasible and
clean**. What made it cheap:

- `xbox_HostWindowMain` (fb_present_sdl.c) opens the window and its
  presenter on the main thread, then runs the title's main on a
  "guest-main" pthread. The page runs at the top of that thread, before
  the title's main: the window is up, the guest is not.
- The window's loop already draws the overlay over the black it shows
  before a first frame (CAMetalLayer: `fbm_present` with no frame; SDL
  renderer: clear plus `ovl_draw`). Android's GLES path presents through
  the SDL renderer (readback), so it takes the same branch. No backdrop
  work was needed: the page is the expanded menu over black.
- The menu steps from the flip tick when no title polls
  (`enhance_actions_tick`, which reads the host pads and keys and calls
  the menu's hook). Before the guest nothing polls and nothing flips, so
  the page's loop calls that same tick every 16 ms on the guest thread
  until the menu has closed. Touch, mouse, keys and pads all reach it as
  they reach the in-game menu (the touch layer turns fingers into the
  menu's pointer while the MENU layer is visible).
- Save is the menu's Save; closing returns the loop and the thread goes on
  into the title's main. No restart, no second process.

An Android Activity would have been a second copy of every row, its help,
its validation and its config writing, Android only. The overlay route
reaches iOS and desktop for free.

Screenshot of the spike: `runs/prelaunch/metal-first/launch-page-metal.png`.

## D2. Threads and the hook

`recomp_prelaunch_set` / `recomp_prelaunch_run` live in the platform layer
next to the exit hook (`recomp_exit_hook.h`): the video library does not
link the enhancements layer. `enhance_prelaunch_start` (from
`xbox_enhance_init`, after the menu and the touch controls arm) sets the
hook when the page is to show. The window's guest thread calls
`recomp_prelaunch_run(unsupported)` first thing; `unsupported` is the
reason when the window cannot show the overlay before a first frame (the
D3D11 swap chain, whose overlay is drawn by the backend's present). The
headless path never calls it, so benches and goldens are untouched.

The page's steps hold the menu-step lock as every step does; before the
guest no other thread steps.

## D3. The key and the first launch

`prelaunch.show` (bool, `RECOMP_PRELAUNCH`). Stock default false; Android,
iOS and iPadOS (`enhance_prelaunch_host_default`, pure, in the ctest) set
the code default true (`enhance_cfg_set_code_default`, unless the
game set its own) before reading it. The first-launch marker is a second
key, `prelaunch.seen` (bool, no row, no env), which the page writes `true`
once the player has been through it (Start game, or a Save while it
shows). Review finding 1 (2026-12-04): with `prelaunch.show` alone as the
marker, a phone that saved the switch back on removed the key (it equals
the default), so a first launch and "show it every time" could not be
told apart and the page showed once more only. The page opens with its
switch turned off as an unsaved change only on the first launch
(`enhance_prelaunch_first`: no marker, and the switch on by a default, not
by the player's own file or the env), so:

| Launch | Config | Page |
|---|---|---|
| first (no keys) | mobile default true, no `seen` | shown, switch off; Start game writes `show = false`, `seen = true` |
| later | `show = false` | not shown |
| player turns it on (Files > Launch page) and saves | `show` equals the default: removed; `seen = true` stays | shown at every launch, switch on, until turned off |
| desktop opt-in | `show = true` in the player's file | shown at every launch, switch on |
| Cancel on the page | nothing written | shown again next launch |

On a desktop the key is opt-in (`true` in config.toml, or
`RECOMP_PRELAUNCH=1`, which makes the switch read only), and the page
never turns a player's own opt-in off. With the key off nothing is logged
and nothing runs: the stock log and frames are as before. With the key on
and the menu off, or under `RECOMP_CONFIG=none` (nothing the page sets
could be kept, its switch included), one line says so and the game
starts. Start game starts the game even when the Save fails (a folder
that cannot be written): a toast and the log say what was not kept
(review finding 5).

## D4. Keys a start reads

`xbox_enhance_init` reads every key before the window opens, so a change
on the page to a key the boot already consumed cannot take effect in this
run:

- `system.language`: the kernel is told again after the page
  (`xbox_SetLanguage`); the title asks once it boots. The menu shows no
  "applies at restart" mark for it on the page.
- `display.aspect`, `present.surface`, a mod's switch without `on_enable`:
  still "applies at restart", as in the game. `display.aspect` is a main
  visual row on the phone once GLES draws it, so this is the first
  follow-up: apply it before the guest (the targets do not exist yet) once
  the mods that read it at init (BLiNX 1's `wide`) can follow, or inherit
  a live aspect if GLES task 7.1 makes it one.

## D5. Hosts

| Host | Default | Page |
|---|---|---|
| Android (GLES or CPU) | on | yes |
| iOS, iPadOS | on (the user, 2026-12-04) | yes, after the host's notices (below) |
| macOS (Metal, SDL renderer) | off | yes when set |
| Linux SDL renderer | off | yes when set |
| Linux dxvk D3D11 | off | no: one line; the Files row is read only |
| Windows (Win32 window) | off | no: one line; the Files row is read only |

On iOS the page comes after the host's own notices, never in their place
(the user, 2026-12-04). The first-run screen (`ios_host.m`: the game files
not copied in yet) runs before the title's main, so before the window and
the page: the page shows once the files are there. The "Connect a game
controller" banner (`fb_present_sdl.c`, UIKit over SDL's window) keeps its
rule and shows over the page as over the game, since the page's step reads
the pads as the game's polling does; touch works the page meanwhile.

## D6. Rows

In order; a group with no row left is dropped. Game: the title's Game
section rows (BLiNX 1 has none today, so the group is dropped).

| Row | Key | Metal, D3D11 | GLES today | GLES after task 7.1 | CPU |
|---|---|---|---|---|---|
| Start game | (action) | yes | yes | yes | yes |
| Render scale | render.scale | yes | not yet | **yes (main row)** | no |
| Aspect ratio | display.aspect | yes (restart, D4) | not yet | **yes (main row)** | no |
| Scaling filter | present.filter | yes | yes | yes | yes |
| Anisotropic filtering | render.aniso | yes | not yet | if 7.1 adds it | no |
| Ambient occlusion | render.ao | yes | not yet | not yet | no |
| Fullscreen | present.fullscreen | desktop only | hidden (phone) | hidden | desktop only |
| Stats strip (fps, frame ms) | overlay.stats | yes | yes | yes | yes |
| Overlay scale | overlay.ui_scale | yes | yes | yes | yes |
| Touch controls, opacity, size | touch.* | where touch is offered | yes | yes | where offered |
| Master volume | audio.volume | yes | yes | yes | yes |
| Language | system.language | when the game names languages | same | same | same |
| Show this screen at launch | prelaunch.show | yes | yes | yes | yes |

"Not yet" rows are not offered: one info row in their group, "Not on this
renderer yet: Render scale, Aspect ratio, ...", whose help says OpenGL ES
does not draw them yet and Metal and Direct3D 11 do. The debug script
(D8) refuses them too, as the page does.

The page as the menu draws it (the ctest's renders, 1920x1080):
`runs/prelaunch/ref/prelaunch-{metal,gles,cpu}.png`.

## D7. Capabilities, not a GLES list

`pb_backend_caps_of(name)` / `pb_backend_caps()` (pb_backend.h): a
`PB_CAP_*` bit per host option (scale, aspect, aniso, 2D snap, overscan,
pack, tile blend, AO). Metal and D3D11 have all, CPU and null none, GLES
`PB_GLES_CAPS` (0 today). It is answered by name, so the page can ask
before the backend registers. The page maps a key to its bit
(`enhance_key_cap`) and asks. Under GLES the regular sections mark the
same rows read only with the same reason (the CPU path keeps its notes, so
the menu's pinned CPU sums do not move).

Task 7.1 sets the bits in `PB_GLES_CAPS` as it lands each feature, next
to dropping it from `nv2a_pb_gles.c opts_drop`. A follow-up can make
`opts_drop` read the same bits, one source for both.

## D8. Debug script

`RECOMP_DEBUG=prelaunch_at=ms[,key=value...][,start|cancel]`: ms after the
page opens, set those rows as a player would (a row that is read only or
missing is named), then Start game (Save, close) or Cancel (revert,
close). The Mac checks use it; an osascript key press does not reach the
window here.

## Open questions

- Q1. `display.aspect` before the guest (D4).
- Q2. A play icon for the section (Lucide subset has none; the check mark
  stands in).
