## Context

**Base.** Toolkit `posix-host/portability` db40624a, cat `main` fd43f712.

**Short names.**

| Name | File |
|---|---|
| L | `src/enhance/enhance_menu_layout.c` |
| LH | `src/enhance/enhance_menu_layout.h` |
| M | `src/enhance/enhance_menu.c` |
| I | `src/enhance/enhance_menu_input.c` |
| UI | `src/kernel/nv2a_overlay_ui.c` |
| F | `src/kernel/nv2a_overlay_font.c` |
| G | `src/kernel/nv2a_overlay_glyph.c` |
| LT | `tests/enhance_menu_layout/test_main.c` |

**What exists today.**
- The menu is drawn by hand on microui commands. One pure layout module (L)
  feeds both the draw and the hit test.
- The theme is one `const` struct (UI:31-44) read directly at about 20 sites.
- The text face is Atkinson Hyperlegible Regular, packed by its
  ascender-to-descender box (F:352). There is no leading (F:557-560), and the
  baseline is a hard-coded 0.766 (UI:491).
- Help is shown two ways, and both overlap rows:
  - a section-name tooltip when the rail is folded (L:223-227, M:8790-8806);
  - the D11 help card (M:8861-8908).
- Backends draw lists only. D3D11, Metal and SDL share the same list, so a
  change that adds no shader, sampler or format keeps backend parity by
  construction.

## Goals / Non-Goals

**Goals.**
- Nothing covers a row except a modal.
- One spacing grid and one baseline rule, at every scale from 720p to 4K and
  on the Deck at 1280x800.
- Pad first; keyboard and mouse at parity.
- Stock contrast fixed.
- An optional, contrast-guarded game look.

**Non-goals.**
- Sampling the frame at runtime: there is no readback path, and it would
  need work in three backends.
- A theme editor.
- CJK.
- A game face for body text.
- Per-game layout.
- Changing the default size mode.

## Decisions

### D1. Layout rule: help never covers content

**Rule.** `menu_layout_compute` never produces a rectangle that overlaps
`viewport`, except `dlg` and the OSK.
- Both are modal and drawn over a `scrim`.
- The scrim takes every hit.

**What moves where.**

| Before | After |
|---|---|
| Section-name tooltip | Header breadcrumb: `Enhancements · <game> ›` **`<section>`**. The header always shows the **shown page**. |
| Help card, section intro, button descriptions | The detail pane, which the layout reserves |
| `toolbar_open`, `labels`, `bar_open`, `tooltip`, `PEEK_MS` | Deleted (L:181-227; M:87, 9129, 9213, 9446-9449) |
| `tip_shown` and the 350/500 ms settle (I:100-104) | Deleted. The pane updates on the selection change. |

**Rail width.** It is set by the mode and never by focus:
- compact and narrow: icons only, 14u;
- expanded: icons and labels, `14u + max(label_w, 32u) + 4u`.

**Invariants, asserted by the ctest:**
- `detail ∩ viewport = ∅`
- `detail ∩ bar = ∅`
- `detail ∩ footer = ∅`
- `bar ∩ content = ∅`
- `header ∩ (bar ∪ content) = ∅`
- the rail width is the same with the rail focused and unfocused
- every drawn element has a `menu_hit` region; the detail pane is
  `MENU_HIT_DETAIL`, which is passive

*Rationale.* This is the smallest change that removes the bug on every
output. The Deck is where it is always visible today.

### D2. Grid unit and type roles

**Grid unit.** `u = max(1, lroundf(4·s))`, where `s` = `nv2a_ovl_ui_scale`.
- Every vertical box (heights and offsets from `P.y`) and every fixed-width
  box (rail, buttons, controls, scrollbar, ring, bar) is a whole multiple of
  `u`.
- The flexible extents absorb the remainder:
  - the viewport height;
  - the content and rows-column widths;
  - the panel's own size, which keeps its width rule (L:46-61).

**1 px rules are not boxes.** The `rule` lines (header foot, pane top, footer
top, rail edge, detail column edge) are drawn *inside* the edge of a u-multiple
box. The ctest checks the boxes that `menu_layout_compute` returns. Rules are
not in that output, so they cannot break the "multiple of u" assertion.

**Fonts.**
- Packed with a **negative** stbtt size, so the number is the em.
- Each role reads the face's own ascent, descent and lineGap. Today only
  `ascent` is kept (F:337-338).
- Em sizes scale with `s` and round on their own.
- Floors: `small` at least 11 px, `caption` at least 10 px.

| Role | Face | em @1080 | Line box | Used for |
|---|---|---|---|---|
| title | display (stock: Atkinson **Bold**) | 24 | 8u | Section name in the header |
| header | display, `header_case=upper`, +4% tracking | 14 | 5u | Section-header rows |
| body | Atkinson Regular | 18 | 6u | Row labels and values, rail labels, buttons |
| para | Atkinson Regular | 18 | 7u | Paragraph blocks (mod About, Author, State) |
| small | Atkinson Regular | 14 (floor 11) | 5u | Detail pane, breadcrumb, notes, inline hints, footer, dialog body |
| caption | Atkinson Bold | 12 (floor 10) | 4u | Key-cap labels, counters |

**The line box always holds its glyphs.**
- `lh_role = u · max(token_u, ceil((asc − desc)·k / u))`.
- Example: at 720p, caption 10 em has a 12.4 px box, so its line grows from
  4u = 12 to 5u = 15.

**Baseline**, one rule for every run:
- `baseline = line_top + (lh − (asc−desc)·k)/2 + asc·k`, snapped to a pixel.
- Label, value, note and glyph runs on a row share the row's baseline:
  `row_top + 3u + baseline(lh_body)`.

**Glyphs and tabular digits.**
- Glyph box = `lh − 2·max(1, u/2)`. It is never taller than the line box
  (G:122-133, `enhance_text.c:477-479`). At an odd u it is `4u + 1` (small)
  and `5u + 1` (body), not 4u and 5u, so the atlas bakes the small and body
  symbol sizes at this box, not at 4u and 5u: a footer, row or pane glyph
  maps texel for texel at 720p (u 3), the Deck and 1440 (u 5) and ui 2 on
  the Deck (u 11). The rail and header icons stay 6u, the prompt glyph 10u.
- Key-cap labels use the caption role from their own bake slot.
- The tabular digits draw a **plain zero**, not a slashed one.

**Per output**:

| Output | s | u | title/body/small/caption em | row_h 12u | pitch 13u |
|---|---|---|---|---|---|
| 1280x720 | .667 | 3 | 16/12/11/10 | 36 | 39 |
| 1280x800 desktop | .741 | 3 | 18/13/11/10 | 36 | 39 |
| Deck 1280x800 | 1.333 | 5 | 32/24/19/16 | 60 | 65 |
| 1920x1080 | 1 | 4 | 24/18/14/12 | 48 | 52 |
| 2560x1440 | 1.333 | 5 | 32/24/19/16 | 60 | 65 |
| 3840x2160 | 2 | 8 | 48/36/28/24 | 96 | 104 |

*Rationale.* Rounding each token on its own (`menu_layout_px`, L:8-14) lets
the ratios drift, and the rows come out odd. A shared unit keeps the rhythm
at every scale. The 11/10 floors keep small text and key caps readable at
720p, and they still fit: small 11 em is a 13.6 px box in a 15 px line.

### D3. Spacing tokens

| Token | u | 1080 | Deck | 720p | 4K |
|---|---|---|---|---|---|
| pad | 4 | 16 | 20 | 12 | 32 |
| gap | 2 | 8 | 10 | 6 | 16 |
| rgap | 1 | 4 | 5 | 3 | 8 |
| row_h | 12 | 48 | 60 | 36 | 96 |
| section header row (4u air, 5u line, 1u) | 10 | 40 | 50 | 30 | 80 |
| control_h (header and footer buttons) | 10 | 40 | 50 | 30 | 80 |
| header (pad + control_h + gap) | 16 | 64 | 80 | 48 | 128 |
| header, tight | 12 | 48 | 60 | 36 | 96 |
| footer (3u + control_h + 3u) | 16 | 64 | 80 | 48 | 128 |
| footer, tight | 12 | 48 | 60 | 36 | 96 |
| rail, folded | 14 | 56 | 70 | 42 | 112 |
| icon | 6 | 24 | 30 | 18 | 48 |
| detail pane, 3 / 2 / 1 lines | 21 / 16 / 11 | 84/64/44 | 105/80/55 | 63/48/33 | 168/128/88 |
| selection bar | 1 | 4 | 5 | 3 | 8 |
| **focus ring** `max(2, 1u)` | 1 | 4 | 5 | 3 | 8 |
| scrollbar / hit band | 2 / 4 | 8/16 | 10/20 | 6/12 | 16/32 |
| footer button min width | 22 | 88 | 110 | 66 | 176 |
| radius panel / control | 2 / 1 | 8/4 | 10/5 | 6/3 | 16/8 |

**Controls and rows.**
- Pill: 11u x 6u.
- Range: the value, then 3u, then a 40u x 1u track, with a 3.5u knob rounded
  to a whole u.
- Choice: `‹ value ›` with 6u x 6u arrows drawn on the main line. The
  arrows', the value's and the track's hit columns span the row's full
  height, hint lines included: outside them a click is OK, which on a
  choice steps forward, so a 6u hit box let a click above or below `‹`
  step the wrong way.
- Paragraph block: `5u (caption line) + n·7u + 2·2u`. The scroll is a row
  index, so a paragraph taller than the viewport goes on in
  `MENU_ROW_PARA_MORE` rows of `n·7u + 2u` (no caption), each cut to what
  the viewport holds (`menu_layout_para_fit`). As one row, its lines past
  the viewport's foot could never be scrolled to (an About at ui 2 on the
  Deck holds 2 lines a PARA row).
- Inline-hint row: `3u + 6u + 1u gap + k·5u + 3u`, where k is 1 or 2
  wrapped hint lines. That gives 18u or 23u. A hint longer than 2 lines
  ends its second in `…` (D11.7).
- `menu_layout` takes an optional `row_h_px[]`, and the scroll accumulates
  heights.

### D4. Geometry per mode

**Compact, 1920x1080, u = 4.** `P = (16, 16, 720, 1048)`.

| Region | Geometry |
|---|---|
| Header | y 16..80 |
| Rail | x 16..72, y 80..1000. Entry pitch is `min(row_h, bar_h/n)`, at least icon + 2u. All 12 sections fit (576 px). |
| Content | x 72..736, text from x 88 |
| Viewport | y 80..908 (828), so 16 rows (16·48 + 15·4 = 828) |
| Detail pane | y 916..1000, 3 lines |
| Footer | y 1000..1064 |
| Header buttons | 40x40 at y 32 (`P.y + pad`, from D3's header = pad + control_h + gap): Hints x 584, Size x 632, Close x 680 |
| Footer buttons | 40 tall at y 1012, right edge at 720 |

**Compact, Deck 1280x800, s = 4/3, u = 5.** `P = (20, 20, 667, 760)`.

| Region | Geometry |
|---|---|
| Header | y 20..100. Buttons 50x50 at x 497 / 557 / 617. |
| Rail | x 20..90, y 100..700. Pitch `min(60, 600/12)` = 50, so all 12 fit. |
| Content | x 90..687; inner text width 547 |
| Viewport | y 100..585, so 7 rows |
| Detail pane | y 595..700, 3 lines |
| Footer | y 700..780. Inner width 627. |

**Compact, 1280x800 desktop, u = 3.** `P = (12, 12, 512, 774)`.
- `P.h` drops to a whole unit (776 is not a multiple of 3), so the footer
  and the pane sit on the grid from `P.y` as the header does (D2).
- Header and footer are 48 each.
- The pane is 63.
- 15 rows.

**Expanded, 1080.** `P = (32, 32, 1856, 1016)`, over the `scrim`.
- Labelled rail: 200 wide.
- Detail **column**: `clamp(content.w/3, 90u, 120u)` = 480, with a 1 px rule
  on its left.
  - It is used only while the rows column stays at least 120u (480) wide.
  - Otherwise the bottom band is used instead (the Deck in expanded mode:
    content 934, so the band).
- The rows column holds 17 rows (y 96..976, 880 px).

**Narrow** (width under 640, or portrait):
- The panel takes the full width.
- The rail shows icons only.
- The pane uses 2 lines.
- The header shows the section name only, with Hints and Close.

**Tight-height ladder.** Applied in order until the condition holds:
1. While the viewport holds fewer than **6** rows: the pane goes from 3 lines
   to 2.
2. While it holds fewer than **R_min = 2** rows:
   - the pane goes from 2 lines to 1;
   - then the header and footer take their tight forms (12u each);
   - last, in the expanded mode, the panel's margin falls from 8u to the
     compact's pad (4u). Only the panel's edges move; the pane keeps its
     form. At ui 2 on 1280x800 the 8u margin is 88 px a side.

The pane never goes below 1 line in `detail` mode. On its last visible line
it always keeps the overflow cue: `…` plus the RS glyph, inside the pane
rect.

Worked case, **ui_scale 2 on the Deck** (s = 2.667, u = 11, `P.h` = 704 =
64u, whole units of the 712 px left inside the pads):
- header 12u + footer 12u + pane 11u (6u insets and one 5u line), and the
  2u gap above the pane;
- that leaves a viewport of 27u (297 px), which holds 2 rows (25u);
- a PARA row holds 2 para lines there, a PARA_MORE row 3.
- The ctest asserts this case.

**The header role's floor.** The header role (section-header rows) is
drawn from the small slot, so it takes the small role's 11 px floor as
well as its 14 em: at 720p and 1280x800 desktop its em is 11, where 14
scaled alone gives 9 and 10.

### D5. Detail pane content

| Focus | Text (small, `text`) | Meta (small, `text_dim`) |
|---|---|---|
| CONTENT row | The row's help, wrapped | `Default: <value>` · `Applies at restart` · `Set by RECOMP_…` (only the parts that apply) |
| CONTENT virtual page item | The section intro | `<n> settings · <k> unsaved` |
| RAIL cursor | **`<section>`** (body) then its intro | `Ⓐ Open · preview only` |
| FOOTER Save | `Writes <n> changes to <config path>` | — |
| FOOTER Cancel | `Leaves the menu; <n> changes are dropped` | — |
| Mouse over a header button | `Size: compact / expanded` | `R3 · F2` |

**Overflow.**
- Text past the pane ends in `…` plus the RS glyph.
- RS Up/Down, or the wheel over the pane, scrolls one line.
- In the expanded detail column, RS scrolls the whole column when the help
  overflows.

**Transient status and errors** ("Saved", "Write failed: …") go only to the
**footer summary slot**, for 3 s. They never go in the pane or over the rows.

**Hint modes.** `overlay.menu_hints = detail | inline | off`.
- `detail` is the default. The old value `tooltip` is read as `detail`.
- `inline` drops the pane and wraps each row's hint to 2 lines, with a 1u gap
  above it.
- `off` gives the pane's height to the viewport.
- L3, F1 and the `?` button cycle all three.

### D6. Focus regions and the rail cursor

**Regions.**
- RAIL, CONTENT and FOOTER, plus the modal DIALOG and OSK.
- `MENU_FOCUS_HEADER` is deleted. The header is mouse-only.

**Rail cursor.** `s_rail_cur` is separate from the shown page.
- Up/Down move the cursor and preview it in the pane. They never call
  `page_to`.
- A, Right or a click commits.
- B returns to CONTENT and leaves the page unchanged. The cursor is reset to
  the shown page, so an idle preview never lingers.

**Visual roles in the rail.**
- The **shown page**: a 1u accent bar at the rail's left edge, plus an accent
  icon.
- The **cursor**: the focus ring.
- The header breadcrumb always names the shown page, so it always matches the
  rows. The pane names the cursor.
- The footer in RAIL reads `Ⓐ Open · Ⓑ Back · ↕ Preview`.

**Focusable rows.** Info rows, section headers and paragraph blocks are not
focusable, and Up/Down skip them.
- When focus lands on the first focusable row, the viewport scrolls to the
  top so the info above it stays readable.
- Pages with no focusable rows (Stats info, Debug) get a virtual **page
  item**: Up/Down scroll the viewport, and the pane shows the intro.

**Row states.**

| State | Look |
|---|---|
| Selected, CONTENT focus | `sel_fill` + 1u accent bar + `max(2,1u)` `focus_ring` on the row edge, radius 1u |
| Selected, focus elsewhere | `sel_fill` only (remembered row) |
| Disabled | `text_dim` label; value in `text_dim`; never `text_dim` on an accent fill |
| Unsaved | 2u accent dot in the 4u gutter left of the label |
| Changed from default | value in `text`; at default the value is in `text_dim` |

**Per-page state stack.** `page_to` keeps, per page:
- the selected row and the scroll;
- the mod sub-page, the shader sub-list, the browser folder and the
  recording sub-page.

This fixes the `s_sel[PAGE_MODS]` reuse (M:7141-7144).

### D7. Gamepad, keyboard and mouse map

**Gamepad** (Xbox names; other families through `{pad:*}`):

| Button | CONTENT | RAIL | FOOTER | DIALOG |
|---|---|---|---|---|
| Up | Previous focusable row. From the first one, **→ RAIL** (cursor = shown page). No wrap. | Cursor up, wraps; preview only | → CONTENT, same row | Previous button |
| Down | Next focusable row. Past the last, → FOOTER (Save if unsaved, else Cancel). | Cursor down, wraps | Inert | Next button |
| Left | Steps the value on toggle, range and choice rows. On rows with no value control, **→ RAIL** (a convenience). | Inert | Cancel | Move |
| Right | Steps the value; on a `›` row, the same as A | Commit | Save | Move |
| A | Toggle, press, open a sub-page, choice +1 | Commit: open the cursor's section on its remembered row | Press | Activate |
| B | Back out of a sub-level. At a section root, **→ RAIL**. | → CONTENT, page unchanged | → CONTENT | Go Back |
| X | Reset to default (settings); Clear (bindings, slots, stages) | Inert, hidden | Inert, hidden | — |
| Y | Save | Save | Save | Swallowed |
| LB / RB | Section −1/+1, wraps, restores that page's state; focus stays CONTENT | Section ±1, commit, stay in RAIL | Section ±1, focus → CONTENT | — |
| LT / RT | Page by `vis − 1`; focus lands on the first/last **visible focusable** row | First / last section (cursor) | — | — |
| RS Up/Down | Scroll the pane (or the detail column) | Same | Same | — |
| View | **Cancel** (leave request; the dialog if unsaved) | Same | Same | Go Back |
| Start / Menu | **Close** (the same leave request) | Same | Same | Go Back |
| L3 | Hints cycle detail → inline → off | Same | Same | — |
| R3 | Size compact ↔ expanded | Same | Same | — |

**The documented paths into the rail are B (at a section root) and Up from
the first focusable row.** Left → RAIL is a convenience that works only on
rows with no value control.

**Footer hints by focus.** At most 4 pairs, in priority order. They drop from
the right first, then the summary goes.

| Focus | Hints |
|---|---|
| CONTENT, value row (toggle) | `Ⓐ Toggle · Ⓑ Sections · Ⓧ Default · LB RB Section` |
| CONTENT, value row (range or choice) | `◀▶ Adjust · Ⓑ Sections · Ⓧ Default · LB RB Section` |
| CONTENT, row with no value control | `Ⓐ <verb> · ◀ Ⓑ Sections · LB RB Section` (both rail paths shown) |
| CONTENT, sub-level | `Ⓐ <verb> · Ⓑ Back · LB RB Section` |
| CONTENT, page item | `↕ Scroll · Ⓑ Sections · LB RB Section` |
| RAIL | `Ⓐ Open · Ⓑ Back · ↕ Preview · LB RB Section` |
| FOOTER | `Ⓐ Press · Ⓑ Back` |
| Buttons (always) | `⧉ Cancel` (View) and `Ⓨ Save` |

- The rail-path hint is always the second pair, so it is the last pair to
  drop.
- The ctest proves the first two pairs fit on the Deck (D11).
- The header's × button tooltip text in the pane names `☰ Close`.

**Keyboard.**
- Arrows = d-pad. Enter / Space = A. Esc / Backspace = B. Delete = X.
- Q / E and Ctrl+Tab / Ctrl+Shift+Tab = LB / RB.
- PgUp / PgDn = LT / RT. Home / End = first / last focusable row.
- Tab / Shift+Tab cycle RAIL → CONTENT → FOOTER.
- F5 / Ctrl(Cmd)+S = Save. Shift+Esc = Cancel. F10 = Close.
- F1 = hints. **F2 = size** (new).
- The dialog access keys N, S and G stay.

**Mouse.**
- Hovering a row selects it.
- Hovering a rail entry previews it in the pane, without switching. This adds
  the missing TOOLBAR hover case (M:8082-8084).
- A click commits.
- Header buttons are control_h squares with hover and pressed states.
- The scrollbar thumb drags, and a click on the track pages. This is a new
  `MENU_HIT_SCROLL` case in `click()`.
- The wheel steps a hovered range or choice, and scrolls elsewhere. Over the
  pane, it scrolls the help.
- Right click = B.

**Files reset confirm.** The confirm becomes the modal dialog:
- title "Reset everything?";
- buttons "Reset" (R) and "Go Back" (G, focused);
- glyph hints from `{pad:*}`.

It replaces the literal `A / Enter` and `B / Esc` (M:3045-3047).

**Decided in P2 (the user, 2026-12-02).** The defaults P2 shipped where the
map above was silent stay:
1. Esc and Backspace are B everywhere. At a section root they go to the
   rail, and from the rail back to the rows; Esc never closes the menu.
   Shift+Esc is Cancel, F10 and Start are Close.
2. With the mouse as the device, the footer shows no `↕ Preview` and no
   `◀▶ Adjust` pairs (hover previews, and a click or the wheel adjusts).
3. Plain Tab and Shift+Tab keep cycling RAIL → CONTENT → FOOTER.
4. Down (and Up) scroll one row first when the next focusable row would
   pass rows nothing selects without showing them whole, then move; this
   holds under inline hints too (a section header over a tall row at ui 2),
   so a pad reads every line.

### D8. Stock theme tokens

`struct nv2a_ovl_theme` grows and is read only through
`const struct nv2a_ovl_theme *nv2a_ovl_theme(void)`.

**Colour tokens.**

| Token | Stock | Guard |
|---|---|---|
| `surface` (was `bg`) | #101418 α235 (was α219) | Themed panels are forced to α ≥ 235 |
| `surface_2` (was `bg_row`) | #1A2027 | — |
| `rule` | #2E3843 | 1 px separators only |
| `line` | #627180 (D8 drafted #5C6B7A: 2.78:1 over a white frame) | ≥ 3:1 against surface: the toggle-off 2 px outline and the empty track |
| `sel_fill` | #243A4E (accent 18% over surface_2) | `text` and `text_dim` ≥ 4.5:1 on it |
| `focus_ring` | = accent #4FB3FF | ≥ 3:1 against surface and sel_fill |
| `accent` | #4FB3FF | ≥ 4.5:1 where it is drawn as text |
| `on_accent` | #0B1620 | ≥ 4.5:1 on accent (pill knob on; it was 1.93:1) |
| `text` | #E8EDF2 | ≥ 7:1 |
| `text_dim` | #A3AFBB (was #9AA7B4) | ≥ 4.5:1 on sel_fill |
| `header_text` | = accent | Falls back to `text` if it is under 4.5:1 |
| `warn` / `bad` / `good` | #FFB84F / #FF7A7A / #4AA761 (D8 drafted #7BD88F: ΔL 0.025 from warn) | ≥ 4.5:1; the hue is fixed; pairwise ΔL ≥ 0.08 |
| `scrim` | surface at α170 | — |
| `keycap_ink` | = surface | Stays dark (G:160-169) |

**Size tokens:**
- `unit`, the role table `{face, em, lh_u}`, `radius 2u / 1u`, shadow
  12 / 0.35.
- Every literal in M and L becomes a named u multiple: the 3/4/6/10/12/14/16
  px values, 150, 110, and the alphas 60/110/170/217/255.

**Toggles.**
- On: an accent fill and an `on_accent` knob.
- Off: a 2 px `line` outline and a `text_dim` knob.

**Display face.** Atkinson Hyperlegible Bold is embedded in
`CMakeLists.txt:74-97`. It adds about 55 KB, under the 0.7 MB cap.
- The two Bold slots (title, header) bake Basic Latin, Latin-1 and the
  punctuation, but not Latin Extended-A. With Extended-A, the 2048x2048
  atlas at OVL_UI_SCALE_MAX lost the rebinding prompt's 2x input glyph.
  A letter the Bold slots leave out is drawn from the largest Regular slot,
  scaled to the slot's size.
- The caption stays Regular. With Bold key caps, the Deck keyboard footer
  dropped below its two hint pairs (D12). The user confirmed this
  (2026-12-03).

**Decisions and known gaps (P3 review, the user, 2026-12-03).**
- `line` #627180 and `good` #4AA761 replace the drafted values. Each
  drafted value failed its own guard above; the contrast ctest pins both.
- The on-screen keyboard stays on the grid: 11u keys, a 2u gap (was 6 px),
  a 1u radius (was 6 px) and a 1u focus bar (was 3 px).
- Known gap, for P4's solver: `line` on `sel_fill` (the off pill's outline
  on a selected row) is 2.34:1, and D8 sets no guard for it. The ctest
  pins the value, so a token change that moves it is a deliberate choice.
- Accepted: the inside of the off pill is opaque `popup` on a translucent
  row. In the Deck shots over a near-white frame (P3 bbc40871), the pill
  reads as a dark slot with a visible outline. There is no halo and no
  mismatch with the row.
- Follow-up ticket, not P3: the wider Bold title cuts the breadcrumb sooner
  in expanded mode at ui 2 on 800p.

### D9. Game theme (P4, opt-in)

**Resolution order.** Each step must pass the solver, or it falls through to
the next:
1. Config `[overlay] accent = "#RRGGBB"`.
2. `game.toml [overlay.theme] accent, tint`: a reviewed public preset.
3. `<data>/enhance/overlay/theme.toml`, derived by the CLI on the player's
   machine.
4. Stock.

**Switch.** `overlay.theme = stock | game`, default **stock** (the user,
2026-12-03: it stays stock, with a menu row). The row is Render's **Menu
colours** (stock / game). It applies live: the theme in force is a
published copy the presenters read at each draw, and a switch resolves the
sources again. With no source (no preset built in, no `overlay.accent`, no
`theme.toml`) the row is unavailable: drawn disabled (D6), the reason in
its help pane, a change refused with it.

**Solver** (new `src/kernel/nv2a_overlay_theme.c`, pure C, `tests/overlay_theme`).
- The inputs are only `accent` and `tint` (a hue).
- Derived colours:
  - `surface` = OKLCH(L .18, C ≤ min(.035, .25·C_accent), H tint);
  - `surface_2` = L +.06;
  - `rule` = L .32;
  - `line` = L .52;
  - `sel_fill` = accent at 18% over `surface_2`.
- `accent`: the hue and chroma are held, and L is searched against the
  D8 guards. If the colour leaves the gamut, the chroma is reduced. (P4: a
  scan in .0025 steps from L .30 to .98, the passing step nearest the
  seed's L. A bisection cannot work: the guards bound L from both sides.
  A lighter accent reads better on the panel, and worse under the text
  on the washes and on `sel_fill` made from it.)
- `line` climbs from L .52 to its 3:1 guard on `surface`, and on toward
  3:1 on `sel_fill` (D8's known gap) while it stays under L .72. A miss
  there is a trace line, not a fallback. `text` and `text_dim` keep
  stock's L and chroma on the tint's hue (no more chroma than the tint
  has), climbing in L only if a guard fails.
- `on_accent` is black or white, whichever has more contrast.
- `warn`, `bad` and `good` keep their hues; only L moves, up from stock's.
  Each takes stock's value where it passes, else climbs to its guards.
  Then, lowest first, each is pushed up to ΔL .08 over the one below
  (never down, so its contrast only grows). No status colour ships under
  its guard: stock's can fail over a theme's `sel_fill` (#FF7A7A is 4.20:1
  over the yellow seed's), so a set that cannot pass sends all three back
  to stock and **fails the seeds**, as a failed accent does
  (`NV2A_OVL_THEME_REJECT`): the next source is tried. (P4 review M1;
  P4 first let the three fall back to stock together, shipping that
  4.20:1.)
- All checks run against the worst-case composite: `surface` at its α over a
  white frame and over a black one.
- **Per-token fallback.** A token that still fails falls back to its stock
  value. The reason is logged under `RECOMP_TRACE=overlay`, with the token,
  the seed, the ratio and the guard. When stock's value breaks a guard
  over this theme too, the line says "and still breaks" with that guard.
  The accent and the status set fail the seeds instead (above).
- **Reach.** A dense grid (every 17th level of each channel under twelve
  tints: 49,152 seeds) has no fallback and no trace line at all, and its
  lines top out at L .63, under the .72 ceiling. The fallbacks, the source
  fall-through and the line's ceiling are guards against seeds no 8-bit
  pair reaches. `tests/overlay_theme` reaches them through a test-only
  veto (`nv2a_ovl_theme_veto`, zero in a game). Two guards, text on `sel_fill` and
  `text_dim` on `hover`, never bind on that grid (dropping either changes
  no seed's colours); they stay, as D8's table has them.

**Live update.** Colours are re-read at every compose, so a change applies
live.

**CLI derivation.** `xbr enhance overlay` runs on the player's machine:
1. It reads the game's UI textures (for BLiNX 2, the `[enhance.hud]`
   `pause_*` and `h_title*` textures).
2. It crops them to the live 640x480 region and drops near-black and
   near-white pixels.
3. It runs alpha-weighted k-means (k = 6) in OKLab:
   - `accent` = argmax(chroma x population), with L between .55 and .85;
   - `tint` = the dominant hue.
4. It runs a Python mirror of the solver. The C solver stays authoritative.
5. It writes `theme.toml` and **prints the derived hex values**. A maintainer
   reviews them and commits them as the public `[overlay.theme]` preset.
6. `package` does not ship `theme.toml` (it comes from the game's art). The
   player copies it to `enhance/overlay/` beside `config/`, as the command
   says.

**Presets** (reviewed by the user, 2026-12-03): BLiNX 2 #B69746 / #21151D,
BLiNX 1 #F7AC34 / #242550, Burnout 3 #728A9C / #562F2F. A game's
`[overlay.theme]` table is refused by the CLI its `[cli]` pin names, and the
new CLI refuses a preset on a toolkit without the solver. So the presets
wait on local `feat/ovl-rework-p4-presets` branches in cat, blinx and b3,
and land at the push round that moves the `[cli]` and `[toolkit]` pins
(P4 review H1).

### D10. Game display face (P5, opt-in)

**Dropped (the user, 2026-12-03):** the stock Atkinson faces stay for
every role. The design below is kept for the record only.

**Roles.** The game face is used only for the title role and the
section-header role.
- Body, values, rail labels, help and the footer stay Atkinson.

**CLI.**
- Reads `[enhance.hud] font_atlas` and `font_rows`.
- Decodes the DXT5 (`dds.py`).
- Upscales 4x with xBR.
- Measures with `atlas.measure()`, using the toolkit's Atkinson as the
  grouping guide.
- Writes `<data>/enhance/overlay/display.png` (coverage) and `display.toml`.
  The TOML holds the cmap, ink rects, advance (= slot width), baseline and
  cap height.
- Strips glyphs that are not what their code point says (BLiNX 2 `@` → ©,
  `^` → arrow; U+FFFD).

**Runtime.** No backend change and no new command type.
- `nv2a_ovl_font_bake` loads `display.png` with the vendored stb_image.
- It **box-filters** each glyph from the 96 px source to the title and header
  em sizes at the bake scale.
- It packs the glyphs into **atlas texture 0** as slots
  `OVL_FONT_DISPLAY_TITLE` and `OVL_FONT_DISPLAY_HEADER` (slots 3-7 are free).
  The stock Atkinson Bold display face fills the same slots.
- Vertex colour tints the glyphs, so the theme recolours them.
- The glyphs stay in the same draw command as the text: no texture switch,
  and no cost against the 256-command cap.
- **Cap-height match.** The face is scaled so that its cap height equals
  Atkinson Bold's cap height at the role's em (0.668 em). The line box and
  baseline come from the role, never from the face.
- **Whole-string fallback.** If any code point of a display string (after
  `header_case`) is missing, the whole string is drawn in Atkinson Bold.
- **Budget.** About 160 glyphs x 2 sizes at s = 3 is about 0.4 M texels,
  against 4.2 M in 2048². `test_fit` gains a synthetic 160-glyph face.

**Switch.** `overlay.display_font = stock | game`, default **stock**.

**Per game.**
- BLiNX 2: Arial Narrow Bold. `font_rows` already exists.
- BLiNX 1: Century Gothic Bold. It needs `[enhance.hud] font_atlas` and a
  6-row `font_rows`, plus an ignore rule for the label band (`atlas.py:231-234`).
- Burnout 3: no face found. It gets a colour preset only.

**Legal.** `display.png` and `theme.toml` are player-local, like `hud.pack`:
never in a repo, `dist/` or a release. Only hex presets are public.

### D11. Line-spacing fixes, mapped to the defects

1. Line box = role `lh`. New `nv2a_ovl_text_baseline(font, line_top, lh)`.
2. Wrapped paragraphs become `MENU_ROW_PARA` at `para` lh, full width. The
   150 px label column goes.
3. Help card removed. The pane uses `lh_small` with 3u vertical and 4u
   horizontal insets.
4. One `lh_small` for the pane, dialog body and inline hints. It replaces
   `small_h + 4` (L:283, M:8986).
5. Inline hints get a 1u gap above, wrap to 2 lines, and the selection covers
   them symmetrically.
6. The intro moves into the pane and wraps (it was cut to one line at
   M:9025-9030).
7. Overflow ends in `…` plus RS. It no longer cuts silently (M:8876-8887).
   Inline hints cut at their two lines end in `…` too.
8. One row baseline for all runs (M:8522, 8583, 8605).
9. Footer: control_h 10u with 3u margins, symmetric (L:139-149).
10. Header buttons are control_h squares (they were title_h, L:128-132).
11. Section header rows: 10u (4u air, a 5u line, 1u).
12. Glyph box ≤ line box. Key caps use the caption role.
13. Every row height is a whole u multiple.

### D12. Tests

**`tests/enhance_menu_layout`.**
- Metrics come from the theme and the real faces, no longer
  36/27/21/24 (LT:48-59).
- The matrix:
  - outputs 720p, 800p desktop, Deck (s 4/3), 1080, 1440 and 4K;
  - ui_scale 0.75, 1 and 2;
  - compact, expanded and narrow;
  - rail focused and not;
  - hints detail, inline and off.
- Asserts:
  - every returned box height, vertical offset from `P.y` and fixed width is a
    multiple of u (rules excluded by construction, D2);
  - the D1 invariants;
  - the rail width does not depend on focus;
  - mixed runs share a baseline;
  - glyph box ≤ line box;
  - PARA height = `5u + n·7u + 4u`;
  - the Deck shows all 12 rail entries and at least 7 rows;
  - **ui_scale 2 on 1280x800:** at least 2 rows, the pane at least 1 line, and
    the overflow cue rect inside `detail`;
  - **Deck footer fit:** 4 hint pairs + summary + Cancel + Save are laid out
    in the 627 px inner width at body 24 / small 19 with the real Atkinson
    advances. Hints drop from the right, then the summary. The buttons and the
    first two pairs always fit. `tests/enhance_menu` runs the same fit on
    the Deck with the pairs the menu draws (pad, keyboard and mouse sets,
    the key caps measured as drawn);
  - a paragraph taller than the viewport is cut into rows that each fit
    it, and every one shows whole at some scroll (the Deck at ui 2 among
    the cases); the arrows', value's and track's hit columns span the row.
  - the focus ring is at least 2 px and equals `max(2, u)`.
- Pure layout cases for the input rules:
  - focus skips non-focusable rows;
  - LT/RT land on visible focusable rows;
  - Up from the first row goes to RAIL;
  - a rail preview never changes the shown page.

**`tests/overlay`.**
- Re-pin the checksums (`:211`).
- `test_fit` with Atkinson Bold and a synthetic 160-glyph display face at
  s = 3.

**`tests/overlay_theme`** (new).
- Hostile seeds: a yellow accent, a white tint, a grey accent.
- Every guard is met, or that token falls back to stock and logs.
- The stock theme is unchanged by a resolve.
- The preset loads.

**CLI.** pytest with synthetic atlases and synthetic UI textures. Tests never
touch game data.

### D13. Backend parity and goldens

- No shader, sampler, texture format or command type changes. D3D11, Metal
  and SDL draw the same lists, so the backends agree by construction.
- Goldens never open the menu. The overlay is disarmed under `RECOMP_MENU=0`
  and `RECOMP_CONFIG=none` (`nv2a_overlay.h:5-7`), so goldens must not move.
  - The em packing changes the stats strip and toast fonts, but those layers
    are disarmed in goldens too.
  - This holds; the goldens still run per the gate, and an unchanged result
    is the check.

### D14. Changes by file

**Toolkit.**

| File | Change | Phase |
|---|---|---|
| `nv2a_overlay_int.h` | Theme struct (colours, unit, role table); `nv2a_ovl_theme()`; display slots; glyph quad gets baseline info | P1, P3 |
| `nv2a_overlay_ui.c` | `nv2a_ovl_unit`; baseline from metrics (UI:491); stock values; text callbacks dispatch per slot | P1, P3 |
| `nv2a_overlay_font.c` | Negative em sizes; per-slot fontinfo, ascent, descent and gap; `lh`-based height; plain-zero tabular digits; Atkinson Bold slots; display PNG bake | P1, P3, P5 |
| `nv2a_overlay_glyph.c`, `enhance_text.c` | Glyph-in-line rule; caption key caps; `keycap_ink` | P1 |
| new `nv2a_overlay_theme.c` | Solver, loaders, trace | P4 |
| `CMakeLists.txt` | Embed Atkinson Bold | P3 |
| `enhance_menu_layout.{c,h}` | Rewrite: u tokens; `detail`, `detail_lines` and `crumb`; `row_h_px[]`; `MENU_ROW_PARA`; `MENU_HIT_DETAIL` and `MENU_HIT_SCROLL`; the tight ladder; footer fit and drop order. Removes `tooltip`, `bar_open`, `labels` and `toolbar_open`. | P1 |
| `enhance_menu.c` | `draw_detail`; breadcrumb header; `draw_row` baseline, states and ring; PARA builder; PEEK and `tip_shown` deleted (P1). Rail cursor, focusable rules, page item, LT/RT, Home/End, Start, F2, state stack, contextual hints, files confirm dialog, scroll drag (P2). | P1, P2 |
| `enhance_menu_input.{c,h}` | LT/RT, Start, RS, F2; HEADER focus and the tip delays removed | P2 |
| `enhance_cfg.c`, `recomp_env.h` | `menu_hints` (`detail`, with `tooltip` as an alias); `theme`, `accent` and `display_font` | P1, P4, P5 |

**CLI.**
- `manifest.py` gets an optional `[overlay.theme]` table (P4).
- New `enhance/overlay.py`: palette (P4) and face (P5).
- `atlas.py`: the band ignore rule (P5).
- `config_defaults.py`: at the push round that ships the toolkit.

**Games.** `[overlay.theme]` presets after review (P4). BLiNX 1 font rows (P5).

**Docs.** `cat/docs/env.md`, `docs/runtime/config.md`.

## Risks / Trade-offs

- **Input semantics change.** B no longer closes from the rail, and Up/Down in
  the rail preview only. This needs the Deck pad-only hand pass
  (overlay-revamp tasks 555-556).
- **Fewer rows on the Deck: 7 instead of about 9.** None is covered now,
  where today 1-3 were.
- **Atlas fit at s = 3** with Atkinson Bold and a display face. It is proven
  by `test_fit`. If the fit is tight, the display face is limited to its cmap
  ∩ printable ASCII.
- **Lifted-face quality** (24 px DXT5 source). This is why it is limited to
  the title and headers, and why it is opt-in.
- **Checksum churn** in `tests/overlay`.

## Open Questions

1. Should the game colour theme default to `game` after the Deck hand pass?
   The user decides; it stays `stock` until then.
2. The Burnout 3 font: it waits on a menu texture dump.
