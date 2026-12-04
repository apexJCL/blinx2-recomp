## Context

- **Worktrees.** One worktree per phase: `wt/ovl-rework-<phase>/{xboxrecomp,cat,xboxrecomp-cli}`,
  holding only the repos the phase needs. Toolkit branches go off
  `posix-host/portability`.
- **Mac.** Builds use `export DEVELOPER_DIR=/Library/Developer/CommandLineTools`.
  Runs are headless with `SDL_AUDIODRIVER=dummy`.
- **Shots** go to `runs/overlay-menu-rework/`, never inside a worktree.
- **Order.** P1 → P2 → P3 merge first and fix the user's bug, the spacing and
  the input model. P4 and P5 (game theming) come later, and no fix waits on
  them.
- **Goldens.** They never open the menu (`RECOMP_MENU=0`,
  `RECOMP_CONFIG=none`), so they must not move. That holds: no layer they
  draw is armed. Every toolkit phase still runs them, because the overlay is
  runtime code, and "unchanged" is the pass condition.

## 0. Spec and tickets

- [x] 0.1 Move this draft to `cat/openspec/changes/overlay-menu-rework/`.
- [x] 0.2 File BLX tickets (the tracker item..1337) (`game:blinx-2` plus shared):
  - tooltip over rows;
  - line spacing;
  - input model;
  - stock theme;
  - game colour theme;
  - lifted display face.
  Link the follow-up "About wrap at build time".
- [ ] 0.3 Record "before" shots: compact Render with the help card, and Deck
  rail focus with the section tooltip. Take them at 1080 and 1280x800 (Deck
  scale) into `runs/overlay-menu-rework/before/`.

## P1. Layout, grid, type roles, detail pane (fixes the reported bug)

- [x] 1.1 `nv2a_ovl_unit(s)`; the role table (em, lh_u, floors 11/10); and
  the `lh` growth rule.
- [x] 1.2 Em packing (negative stbtt size).
  - Per-slot ascent, descent and gap.
  - `nv2a_ovl_text_height` returns `lh`.
  - `nv2a_ovl_text_baseline`.
  - The baseline at UI:491 comes from the metrics.
- [x] 1.3 Glyph box ≤ line box (`nv2a_overlay_glyph.c`, `enhance_text.c`).
  Caption key caps. Plain-zero tabular digits.
- [x] 1.4 `enhance_menu_layout` rewrite (D2-D4):
  - u tokens;
  - the rail width by mode;
  - `detail` band and column;
  - `crumb`;
  - `row_h_px[]`, `MENU_ROW_PARA` and `MENU_ROW_PARA_MORE` (a paragraph
    taller than the viewport, cut by `menu_layout_para_fit`);
  - the tight-height ladder (R_pref 6, R_min 2, pane floor 1 line plus the
    overflow cue, then the expanded margin down to the pad; `P.h` in whole
    units, D4);
  - footer fit with the drop order;
  - `MENU_HIT_DETAIL` and `MENU_HIT_SCROLL`.
  Delete `tooltip`, `bar_open`, `labels` and `toolbar_open`.
- [x] 1.5 `enhance_menu.c` drawing:
  - `draw_detail` with overflow `…` plus RS;
  - the breadcrumb header (it shows the shown page);
  - `draw_row` with one baseline, `sel_fill`, the `max(2,1u)` ring only in
    CONTENT focus, and the 1u bar;
  - PARA builder replaces `text_rows`;
  - section header rows at 10u;
  - inline hints wrap to 2 lines with a 1u gap.
  Delete PEEK and `tip_shown`.
- [x] 1.6 `overlay.menu_hints = detail|inline|off`, with `tooltip` read as
  `detail`. L3, F1 and `?` cycle all three. Add the `recomp_env.h` rows and
  the `cat/docs/env.md` rows (closes overlay-revamp H.1 for `menu_size` and
  `menu_hints`).
- [x] 1.7 Ctest `tests/enhance_menu_layout` (D12):
  - real metrics;
  - the output, scale and mode matrix;
  - the u-multiple boxes, with rules excluded;
  - the D1 invariants;
  - the rail width does not depend on focus;
  - a shared baseline;
  - glyph ≤ line;
  - PARA height;
  - Deck: 12 rail entries and at least 7 rows;
  - **ui_scale 2 at 1280x800**: at least 2 rows, the pane at least 1 line,
    and the cue inside `detail`;
  - **the Deck footer fit** and drop order in a 627 px inner width at body
    24 / small 19;
  - ring = `max(2,u)`.
- [x] 1.8 `tests/overlay`: re-pin the checksums; `test_fit` at s = 3 stays
  green.
- [ ] 1.9 Gates:
  - Mac build;
  - `tests/posix_ctest.sh build/posix-ctest`, 0 FAIL;
  - goldens on Metal, and on D3D11 via `blinx2 bench golden` on the Deck:
    they must be unchanged;
  - a Proton menu run on the Deck;
  - `sh notes/build-all.sh TOOLKIT=<wt>`;
  - a review.
- [ ] 1.10 Shots (after) into `runs/overlay-menu-rework/p1/`:
  - compact Render and the Mods › Free camera page;
  - Deck rail focus;
  - 720p, 1280x800 desktop, 1280x800 Deck scale, 1080 and 4K;
  - ui_scale 2 at 1280x800.

- [x] 1.11 The scroll-to-top on the first focusable row, moved here from
  2.2 (the re-review): a pad could not reach the start of a
  split About above a mod page's first setting. With that row selected the
  viewport scrolls to the top, then on only as far as the row needs to be
  seen whole; at ui 2 on the Deck, where the header, the About and the row
  do not all fit, the selected row wins. The selection keeps its row by
  identity when a split About's rows change with the size or the hints.
  Ctests in `tests/enhance_menu` and `tests/enhance_menu_layout` (toolkit
  cd46182e).

## P2. Input and focus model

- [x] 2.1 The rail cursor `s_rail_cur`:
  - Up/Down preview only;
  - A, Right or a click commits;
  - B → CONTENT and resets the cursor;
  - the pane names the cursor, and the header names the shown page.
- [x] 2.2 Non-focusable info, header and PARA rows; the virtual page item
  for Stats info and Debug. (The scroll-to-top on the first focusable row
  moved to P1, 1.11.)
- [x] 2.3 Up from the first focusable row → RAIL. Left → RAIL only on rows
  with no value control. B at a section root → RAIL.
- [x] 2.4 LT/RT page onto the first/last visible focusable row; Home/End;
  RS scrolls the pane or column; Start/Menu = Close. View stays Cancel, and
  L3/F1 stay hints. F2 = size.
- [x] 2.5 LB/RB from FOOTER → CONTENT. The per-page state stack in `page_to`
  (mod sub-page, shader sub-list, folder, recording sub-page).
- [x] 2.6 Contextual footer hints (D7). The rail-path hint is pair 2 on every
  row: `Ⓑ Sections`, or `◀ Ⓑ Sections` where Left applies. Transient status
  goes in the summary slot only.
- [x] 2.7 Rail hover preview. The scrollbar drags, and the track pages. The
  header buttons get hover and pressed states.
- [x] 2.8 The Files reset confirm becomes the modal dialog with glyph hints.
- [x] 2.9 `enhance_menu_input.{c,h}`: LT/RT, Start, RS, F2. Remove
  `MENU_FOCUS_HEADER` and the tip delays.
- [x] 2.10 Tests: the focus-skip and LT/RT cases in the layout ctest, plus the
  existing `tests/enhance_menu` cases updated.
- [x] 2.11 Gates as in 1.9, plus the **Deck pad-only hand pass**:
  - every section;
  - rail preview and commit;
  - the double-B check;
  - PlayStation and Switch glyphs.
  Shots go into `runs/overlay-menu-rework/p2/`.
  - Hand pass: done by the user on toolkit 12b074d1, native Linux in Game
    Mode, 2026-12-02. Everything works as intended.
  - The gates found two bugs, fixed after the hand pass. Their Deck gate
    runs on toolkit 94eba496 check them:
    - the Proton hover on open (8f06f96e, 94eba496). The open frame logs
      `pointer placed`, never `device mouse`, and focus stays on the
      remembered row (`deck-94eba496/ui2-43-{compact,expanded}`);
    - the reset dialog's wrapped body (6d65d9c4). See
      `deck-94eba496/ui2-43-compact-reset` and
      `deck-linux-94eba496/ui2-43-compact`.
  - Gates on 94eba496:
    - POSIX ctests: 200 pass, 0 FAIL.
    - Metal, native Windows D3D11 and Deck Proton D3D11 goldens: pass.
    - Deck Proton and native Linux menu runs: rc 0, 0 present mismatches.

## P3. Stock theme refresh

- [x] 3.1 `nv2a_ovl_theme()` accessor. Convert the ~20 `&nv2a_ovl_theme_default`
  sites. The stock struct is private to `nv2a_overlay_ui.c` (toolkit
  bbc40871).
- [x] 3.2 The D8 colour tokens:
  - `surface` α235;
  - `line`, `sel_fill`, `on_accent`, `text_dim` #A3AFBB, `bad` #FF7A7A;
  - the toggle-off outline.
  Name every literal size and alpha (`MENU_U_*` and `MENU_PANEL_W*` in
  `enhance_menu_layout.h`, toolkit 1e3a2f83; `OVL_ALPHA_*`). Two D8 values
  failed D8's own guards and are adjusted, pending the user's word:
  - `line` #5C6B7A → #627180 (2.78:1 on the panel over a white frame,
    guard 3:1);
  - `good` #7BD88F → #4AA761, same hue darker (OKLab ΔL 0.025 from `warn`,
    guard 0.08).
- [x] 3.3 Embed Atkinson Hyperlegible Bold. Bake the display slots for the
  title and header roles; `header_case=upper`. Bold 1.006 from the
  google/fonts commit Regular came from (sha256 `5a3b0c8c…dab92f`); header
  tracking +4%. The caption role stays Regular: Bold key caps cost the
  Deck keyboard footer its second hint pair (D12).
- [x] 3.4 Contrast ctest for the stock theme: every D8 guard over a white and
  a black composite (`tests/overlay` `test_contrast`).
- [x] 3.5 `test_fit` with Atkinson Bold at s = 3.
- [x] 3.6 Gates as in 1.9. Shots at 720p, 800p, 1080 and 4K, over a bright
  frame and a dark one. On toolkit bbc40871: POSIX ctests 0 FAIL; the
  Metal, Deck Proton D3D11 and native Windows D3D11 goldens pass; the
  native Linux leg runs on the Deck. Shots: 800p on the Deck (Proton
  and Linux, compact and expanded, ui 1 and 2), and on Metal at 1708x960
  (the 1080 class), 3416x1920 (4K) and 1280x960. There is no exact 720p
  shot: the Mac window scale is an integer, and the Deck is 800p.
- [x] 3.7 Review fixes (review of bbc40871):
  - the Bold slots bake Latin-1 only, so the bake is back to mode 1 with
    the 2x prompt glyph at every max height, and an unbaked Bold letter
    falls back to Regular;
  - test_fit asserts the prompt glyph, and the Bold check compares glyphs
    rather than words;
  - `line` on `sel_fill` is pinned at 2.34:1;
  - header labels are fitted with an ellipsis (D11.7).
  The user's decisions are recorded in D8.
  Gates on toolkit c812ec1b:
  - POSIX ctests 0 FAIL;
  - Metal goldens pass;
  - Deck Proton shots at 4:3 ui 2, compact and expanded;
  - a Metal 4K shot at ui 2: its bake at 2560 lines keeps the 2x prompt,
    which bbc40871 dropped there.

## P4. Game colour theme (opt-in, default stock)

- [x] 4.1 `nv2a_overlay_theme.c`:
  - OKLCH solver;
  - worst-case composite;
  - per-token fallback;
  - a `RECOMP_TRACE=overlay` line per fallback.
  The accent's lightness is a scan, not a bisection: its guards bound it
  from both sides (a lighter accent reads better on the panel, worse under
  the text on the washes and on sel_fill). The line climbs for D8's known
  gap (line on sel_fill, 3:1) while it stays under L .72; a miss there is
  a trace line, not a fallback. `nv2a_ovl_theme()` reads a published
  pointer, stock until `nv2a_overlay_set_theme` (toolkit 4dc34685).
- [x] 4.2 `tests/overlay_theme`:
  - hostile seeds (yellow accent, white tint, grey);
  - stock unchanged;
  - preset load.
  Six seeds pinned, the same rows the CLI's mirror pins (toolkit 42387886).
- [x] 4.3 Config `overlay.theme = stock|game` (default **stock**) and
  `overlay.accent`. Add the `recomp_env.h` and env.md rows. The preset
  reaches the runtime as `XBOXRECOMP_OVERLAY_THEME`, on
  `enhance_theme.c` alone (toolkit 42387886). The Render page's Menu
  colours row came with 4.8's decision.
- [x] 4.4 CLI `xbr enhance overlay` (palette):
  - k-means in OKLab;
  - a Python solver mirror;
  - writes `theme.toml`;
  - **prints the hex** for review;
  - pytest on synthetic textures;
  - ruff.
  The textures come through `enhance textures`' sources, so one command
  reads BLiNX 2's IPK, BLiNX 1's loose DDS and Burnout 3's Frontend.txd.
- [x] 4.5 `manifest.py`: optional `[overlay.theme]` (`accent`, `tint`,
  `textures`); `build` passes the preset and refuses an older toolkit.
- [x] 4.6 Run the CLI on each dump. Review the hex values and commit the
  presets to `cat/game.toml`, `blinx/game.toml` and `b3/game.toml`.
  Reviewed by the user (2026-12-03), as proposed: BLiNX 2 #B69746 /
  #21151D, BLiNX 1 #F7AC34 / #242550, Burnout 3 #728A9C / #562F2F
  (steel blue, not the red). They sit on local
  `feat/ovl-rework-p4-presets` branches and land at the push round that
  moves the `[cli]` and `[toolkit]` pins: the CLIs pinned today refuse the
  table (D9). Swatches in `runs/overlay-menu-rework/p4/<game>/`.
- [ ] 4.7 Gates:
  - as in 1.9;
  - CLI pytest and ruff;
  - `build-all` with the CLI pin.
  Shots: the stock and game themes for BLiNX 2, BLiNX 1 and Burnout 3.
- [x] 4.8 Ask the user whether `theme=game` should become the default.
  Decided (the user, 2026-12-03): the default stays `stock`, with a menu
  row, Render's Menu colours (live; unavailable with no source).

## P5. Game display face (opt-in, default stock)

**Dropped (the user, 2026-12-03).** The menu keeps Atkinson Hyperlegible
for every role; no game face is lifted. The tasks below are kept for the
record and will not be done. The tracker item is cancelled.

- [ ] 5.1 CLI:
  - extract the face (DXT5 decode, xBR 4x, `measure()` guided by Atkinson);
  - strip the remapped glyphs;
  - write `display.png` and `display.toml` into the player's data dir only;
  - the `atlas.py` band ignore rule for BLiNX 1.
- [ ] 5.2 BLiNX 1 `[enhance.hud] font_atlas` and a 6-row `font_rows`.
- [ ] 5.3 Runtime:
  - box-filter the glyphs into atlas texture 0 at the title and header sizes;
  - match the cap height;
  - fall back for the whole string.
  `overlay.display_font = stock|game`, default **stock**.
- [ ] 5.4 `test_fit` with a synthetic 160-glyph face at s = 3.
- [ ] 5.5 Packaging: `display.png` goes into the player's bundle like
  `hud.pack`. Never in a repo, `dist/` or a public export. Audit
  `public export`.
- [ ] 5.6 Gates as in 4.7. Deck hand check of the lifted titles. Shots at
  720p, 800p, 1080 and 4K.

## After each merge

- [ ] Windows exe on the PC when it is up on Windows (`BENCH_BUILD_HOST=bench host-win`);
  otherwise the Mac cross-build, then `blinx2 bench integrate --golden`.
- [ ] Copy the notes to `notes/<name>/`, remove the worktree through benchdb,
  and update `cat/TASKS.md`.
