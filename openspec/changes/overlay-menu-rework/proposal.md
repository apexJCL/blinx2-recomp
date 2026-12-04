## Why

The overlay menu (overlay-revamp) is the main way players change
settings, and it ships ON in every game. The user's request (2026-12-02) names
the gaps:

1. **Help covers the content.** When the section sidebar is collapsed, a
   section-name tooltip is drawn opaque over the row labels
   (`enhance_menu_layout.c:223-227`, drawn at `enhance_menu.c:8790-8806`).
   - It shows whenever the rail has focus and for 1.5 s after every LB/RB.
   - It is not hit-tested, so a click or hover acts on the hidden row under it.
   - On the Steam Deck, compact mode never fits the labels (3030 > 2668 at
     `enhance_menu_layout.c:189`), so every section change covers rows.
   - The help card (`enhance_menu.c:8861-8908`) is the same kind of problem:
     it covers the next one or two rows every time the selection rests.
2. **Line spacing.**
   - No leading: the line box is the font's px size (`nv2a_overlay_font.c:557-560`).
   - Wrapped mod text is one 44+4 px row per line (about 2.7x the em).
   - Body and small runs on one row sit 1-3 px off a shared baseline.
   - Three different leadings for small wrapped text.
   - Odd row heights at 720p, 800p and on the Deck (29/33/59).
   - Pad glyphs overflow their lines.
3. **Gamepad first.**
   - B is the only pad path into the sections, and a reflex double B closes the menu.
   - The footer advertises the same hints on every region, including ones
     that do nothing there.
   - In rail focus, every step runs `page_to` and reflows the rows.
   - Read-only rows take focus.
   - Two highlights show at once.
   - The focus cue is weak: the selected-row fill is 1.50:1 against the
     panel, and the pill knob is 1.93:1.
4. **Fit with the game.** The menu looks the same over every game. The user
   asks us to explore fonts lifted from the game and colour schemes computed
   from it, without losing consistency or clarity.

## What Changes

- **Nothing floats over rows (toolkit).** Only the modal dialog and the
  on-screen keyboard may overlap the viewport, and both sit on a scrim.
  - The section tooltip, the 1.5 s peek and the help card are deleted.
  - The section name moves into a header breadcrumb.
  - Help moves into a **detail pane** that the layout reserves: a band under
    the rows in compact mode, or a right-hand column in expanded mode when it
    fits.
  - The rail's width depends on the mode (icons in compact and narrow,
    labelled in expanded), never on focus.
- **One type and spacing grid (toolkit).**
  - Grid unit `u = max(1, round(4s))`. Every box height and vertical offset
    is a whole multiple of `u`.
  - Fonts are packed by em, and each role has a line box.
  - Every run on a line shares one baseline, read from the face's own metrics.
  - Wrapped text becomes a paragraph block.
  - Small and caption text have em floors of 11 and 10 px.
- **Input (toolkit).**
  - The rail gets a cursor separate from the shown page: Up/Down only preview,
    and A commits.
  - Info rows, sub-headers and paragraphs are not focusable.
  - New: LT/RT page, Home/End, and Up from the first row into the rail.
  - Start/Menu is added as Close. View stays Cancel, and L3/F1 stay hints.
  - New: F2 for size, and a draggable scrollbar.
  - The focus ring is `max(2, 1u)`.
  - The footer hints follow the focused region and row.
  - The Files reset confirm becomes the modal dialog with glyph hints.
- **Stock theme refresh (toolkit).**
  - Named colour and size tokens are read through `nv2a_ovl_theme()`.
  - Fixed contrast failures:
    - the selected-row fill;
    - the pill knob;
    - the toggle-off and track states;
    - `bad` over a white frame.
  - Atkinson Hyperlegible Bold is embedded as the display face for the title
    and section headers (upper case), so the stock menu has a type hierarchy.
- **Game theme, opt-in and later (toolkit + CLI + game.toml).**
  - A contrast solver derives every colour from an accent and a tint hue.
  - Sources, in order: config, then a `game.toml` preset, then a palette the
    CLI derives on the player's machine, then stock.
  - An optional display face is lifted from the game's own font atlas on the
    player's machine and packed into atlas texture 0. It is used for the title
    and section headers only.
  - `overlay.theme` and `overlay.display_font` default to `stock`.
  - The CLI only prints derived hex values. A maintainer reviews them and
    commits them as the public preset.
- **No game data leaves the player's machine.** Lifted glyphs and derived
  palettes stay in the player's data dir. Only reviewed hex presets go into
  `game.toml`.

## Phases

The fixes (P1-P3) merge first and do not depend on any theming work. Game
theming is P4 and P5.

| Phase | Scope |
|---|---|
| P1 | Layout, grid, type roles, detail pane, tooltip removal (fixes the reported bug and the spacing) |
| P2 | Input and focus model, contextual footer hints, scrollbar drag, files confirm dialog |
| P3 | Stock theme tokens, contrast fixes, Atkinson Bold display face |
| P4 | Game colour theme: solver, presets, CLI palette derivation |
| P5 | ~~Game display face: CLI extraction and atlas packing~~ (dropped by the user, 2026-12-03) |

## Impact

- **Toolkit:**
  - `src/kernel/nv2a_overlay_{int.h,ui.c,font.c,glyph.c}`;
  - new `nv2a_overlay_theme.c`;
  - `src/enhance/enhance_menu{,_layout,_input}.{c,h}`, `enhance_text.c`,
    `enhance_cfg.c`;
  - `src/platform/recomp_env.h`;
  - `src/kernel/CMakeLists.txt` (Atkinson Bold);
  - tests in `tests/enhance_menu_layout`, `tests/overlay` and the new
    `tests/overlay_theme`.
- **CLI:**
  - `manifest.py` (optional `[overlay.theme]`);
  - new `enhance/overlay.py`;
  - `atlas.py` (band ignore rule);
  - `config_defaults.py`, at the push round that ships the toolkit.
- **Games:**
  - `cat/game.toml`, `blinx/game.toml` and `b3/game.toml` get reviewed
    presets;
  - `blinx/game.toml` also gets `[enhance.hud]` font rows.
- **Docs:** rows in `cat/docs/env.md` and `docs/runtime/config.md` for
  `overlay.menu_hints`, `overlay.menu_size`, `overlay.theme`,
  `overlay.accent` and `overlay.display_font`. This also closes
  overlay-revamp H.1.
- **Goldens:** the menu is disarmed in goldens (`RECOMP_MENU=0`,
  `RECOMP_CONFIG=none`), so they must not move. They still run, because the
  change is runtime code, and an unchanged result is the check.
- **Tickets:** none exist yet. File BLX tickets for the tooltip over rows,
  line spacing, the input model, the stock theme refresh, the game colour
  theme and the lifted display face. Reuse the follow-up "About wrap at build
  time" from `notes/ovl-camera/follow-ups.md`.

## Tracking

- Epic the tracker item; P1 the tracker item (also closes the tracker item), P2 the tracker item, P3 the tracker item, P4 the tracker item, P5 the tracker item.
- Design approved by the user on 2026-12-02; the canvas is linked from the tracker item.
