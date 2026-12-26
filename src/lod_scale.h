/*
 * lod_scale.h - the lod mod: character detail levels that follow the render
 * scale (openspec change lod-scale), and the detail bundle's split-screen
 * parts (openspec change detail-bundle). The switch is off by default; the
 * split-screen parts act only above 1x on a wide screen.
 *
 * Without the layer, or with a toolkit before mod API v3, lod_mod is NULL
 * and the game's table is never touched; before v16, lod_far_mod is NULL
 * and the game's draw culls stay.
 */
#ifndef CAT_LOD_SCALE_H
#define CAT_LOD_SCALE_H

/* The table entries main.c registers before xbox_enhance_init: the lod mod
 * (NULL when the mod API v3 is not built) and its hidden draw-cull part
 * lod_far (NULL before v16). */
const void *lod_mod(void);
const void *lod_far_mod(void);

/* The sub_0003B180 wrapper's aspect argument (negated h/w) for the build
 * it is about to make; lod_far widens the split views' side planes only
 * while theirs (-0.375) are the ones built. Guest thread. */
void lod_note_cull_arg(float arg);

/* The aspect the game's wide-screen work that reaches guest state follows
 * (the main and split views' Hor+ side planes, which the game's logic
 * culls read, the split detail restore and the far sea fan): display.aspect,
 * or in an online session where each player keeps their own aspect the
 * session's (enhance_net_sim_aspect, the wider of the two, the same on
 * both; the tracker item B). 0:0 is stock. */
void lod_guest_aspect(unsigned *w, unsigned *h);

#endif
