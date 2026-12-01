/*
 * stage_edit.h - the stage_edit dev mod: a stage's placement edits from a
 * delta file (an editor's save), shown in the running game (openspec
 * change oc-quick-iteration). Off by default.
 *
 * Without the layer, or with a toolkit before mod API v7 and the
 * placement_delta helper, stage_edit_mod is NULL and the area-setup call
 * does nothing.
 */
#ifndef CAT_STAGE_EDIT_H
#define CAT_STAGE_EDIT_H

/* The table entry main.c registers before xbox_enhance_init; NULL when
 * the mod cannot be built. */
const void *stage_edit_mod(void);

/* stage_area_setup's wrapper (src/recomp_manual.c) calls this before
 * (post 0) and after (post 1) the game's setup, inside the entity API's
 * calls, so its records see the patched tables (design D3). stage_start:
 * the setup of a stage start, not a retry's. Applies the stage's delta to
 * the tables before the loaders read them. */
void stage_edit_area_setup(int post, int stage_start);

#endif
