/*
 * lod_table.h - the maths of the lod mod (lod_scale.c; openspec change
 * lod-scale), pure C so scripts/test_lod_scale.py can drive it.
 *
 * sub_0019A2C0 picks a character's detail level from its screen radius in
 * 640x480 units, looked up in the (threshold, level) table at 0x450B08:
 * the first threshold above the radius gives the level. The mod divides
 * thresholds 1..4 by the render scale times a distance factor, so a model
 * reaches each level at the size on screen it had at 480 lines.
 */
#ifndef CAT_LOD_TABLE_H
#define CAT_LOD_TABLE_H

#include <stdint.h>

#define LOD_TABLE_VA  0x450B08u     /* (int32 threshold, int32 level) x 6 */
#define LOD_TABLE_N   5             /* entries the lookup reads (0..4) */
#define LOD_SCALED_N  4             /* thresholds 1..4; 0 stays the game's */

/* The stock table as the XBE ships it: threshold, level for entries 0..4. */
extern const int32_t lod_stock[LOD_TABLE_N][2];

/* Thresholds 1..4 for this render scale and distance:
 * max(1, lround(stock / (scale * distance))). scale <= 0 or a distance
 * that is not a positive number counts as 1. */
void lod_thresholds(unsigned scale, double distance, int32_t out[LOD_SCALED_N]);

/* 1 when words (LOD_TABLE_N pairs, as read at LOD_TABLE_VA) are the stock
 * table. */
int lod_table_is_stock(const int32_t words[LOD_TABLE_N][2]);

/* The stock thresholds 1..4: what the mod puts back when it is off. */
void lod_stock_thresholds(int32_t out[LOD_SCALED_N]);

/* The mod's hold on the table (design D5). have is what it last wrote,
 * stock at the start, so an off mod that never wrote writes nothing. */
struct lod_state {
    int checked;                    /* the stock table was seen */
    int dead;                       /* not ours any more: no write this run */
    int32_t have[LOD_SCALED_N];
};

enum lod_step_result {
    LOD_SAME,       /* want == have: nothing read or written */
    LOD_WROTE,      /* thresholds 1..4 now hold want */
    LOD_DEAD,       /* stopped earlier: nothing read or written */
    LOD_NOT_STOCK,  /* first write found a table that is not the stock one */
    LOD_FOREIGN     /* the table no longer holds have: someone else wrote it */
};

void lod_state_init(struct lod_state *st);

/* Bring thresholds 1..4 of the table at words (LOD_TABLE_N pairs of
 * little-endian words, the guest's LOD_TABLE_VA) to want. Before the
 * first write the whole table must be stock, after it thresholds 1..4 must
 * still be have; otherwise the state goes dead and the table is never
 * touched again, restore included. Threshold 0 and the level words are only
 * read. */
enum lod_step_result lod_step(struct lod_state *st, volatile uint32_t *words,
                              const int32_t want[LOD_SCALED_N]);

/* ---- The bundle's split-screen parts (openspec change detail-bundle) ----
 *
 * The game cuts what split screen draws in two places: gfx_lod_select
 * scales the radius by 0.6 with two or more views (and by 0.75 more in
 * scene 10 with three or four), and with cam_far_cull set the draw-time
 * test sub_0003B2D0 drops every model whose near side is past cam_far
 * (400, or 300 with three or four views). Both parts follow one restore
 * fraction, from the same inputs as the Hor+ side planes. */

#define LOD_VIEWS_VA      0x4B2728u   /* the view count gfx_lod_select reads */
#define LOD_PLAYERS_VA    0xAE7408u   /* player count: stage_render's views */
#define LOD_ONE_VIEW_VA   0xB8BBACu   /* either set: stage_render draws one view */
#define LOD_ONE_VIEW2_VA  0xEC4B6Cu
#define LOD_SCENE_VA      0xAE73F0u   /* stage_scene_cur; & 0x7F == 10: x0.75 */
#define LOD_SPLIT_K2_VA   0x3DF020u   /* 0.6f, two or more views (rdata: read only) */
#define LOD_SPLIT_K34_VA  0x3DEE14u   /* 0.75f, scene 10 with 3..4 views */
#define LOD_FAR_CULL_VA   0x881080u   /* cam_far_cull: the far test is on */
#define LOD_FAR_VA        0xA88498u   /* cam_far */
#define LOD_NEAR_VA       0x3DECB8u   /* the near limit sub_0003B2D0 tests */
#define LOD_PROJ_FAR_VA   0x9FD95Cu   /* cam_proj_param: the far plane, 3500 */
#define LOD_PLANES_VA     0xA0019Cu   /* four side-plane normals, 12 bytes each */
#define LOD_CULL_VA       0x0003B2D0u /* nj_model_cull_test */
#define LOD_CULL_DRAW_RET 0x0003B711u /* its call in sub_0003B5C0, the draw path */
#define LOD_SCALE_VA      0x0003FF50u /* nj_scale (matrix, sx, sy, sz) */
#define LOD_DOME_RET      0x000E5A4Bu /* its call in sub_000E58D0: the split dome */
#define LOD_VIEW_VA       0xAE73B8u   /* the view stage_render is drawing (0..3) */

/* How lod_split_restore is decided: by the inputs, or forced for A/B runs
 * (RECOMP_DEBUG=lod_split=off|on). */
enum lod_split_force { LOD_SPLIT_AUTO = 0, LOD_SPLIT_OFF, LOD_SPLIT_ON };

/* The view count stage_render (0x67EF9-0x67F1E) writes to LOD_VIEWS_VA and
 * 0xAF0EE0 before its draws: 1 when either one-view flag is set, else the
 * player count. Worked out from its inputs, since the mod frame runs
 * outside stage_render and other passes set 0xAF0EE0 (and through
 * sub_00200940, LOD_VIEWS_VA) to 1 for their own draws. */
int32_t lod_views(uint32_t one_view, uint32_t one_view2, int32_t players);

/* 1 when aspect_w:aspect_h is wider than 4:3 (0:0, the layer off, is not). */
int lod_aspect_wide(unsigned aspect_w, unsigned aspect_h);

/* The fraction 0..1 of the split-screen cuts the bundle takes back: 0
 * unless the render scale is above 1 and the aspect wider than 4:3, then
 * min(1, scale - 1), the share of a 480-line view's rows a half-height
 * split view has above the console's 240 (design D2). */
double lod_split_restore(unsigned scale, unsigned aspect_w, unsigned aspect_h,
                         enum lod_split_force force);

/* The radius factor gfx_lod_select applies for this view count and scene:
 * 1 below two views, k2, or k2 * k34 in scene 10 with three or four. */
double lod_split_factor(int32_t views, uint32_t scene, float k2, float k34);

/* Thresholds 1..4 with the split factor taken back by `restore`:
 * max(1, lround(stock * factor^restore / (scale * distance))). factor 1
 * or restore 0 gives lod_thresholds. */
void lod_thresholds_split(unsigned scale, double distance, double factor, double restore,
                          int32_t out[LOD_SCALED_N]);

/* The side-plane factor for the main view (h/w 3/4) and the split views
 * (h/w 3/8): (4/3) / aspect, or 0 at 4:3 and narrower (stock). */
float lod_side_scale(unsigned aspect_w, unsigned aspect_h);

/* The far limit the draw path tests: cam_far + restore * (proj_far -
 * cam_far) below a restore of 1, and a negative value (no far test, as in
 * single player, where only the projection's far plane clips) at 1. */
double lod_far_limit(double cam_far, double proj_far, double restore);

/* What the split-screen dome's horizontal scale is multiplied by so the
 * dome sits out at the far limit rather than at cam_far: (cam_far + restore
 * * (0.98 * proj_far - cam_far)) / cam_far, just inside the projection's far
 * plane at a restore of 1; 1 at a restore of 0 or with nothing to gain. */
#define LOD_DOME_FAR_FRAC 0.98

/* Whether the draw path may lift the far cull for this view: only when the
 * split-screen dome was drawn in it, this frame (now) or the last (last),
 * one bit per view. The stage pass (sub_000E7950) draws a view's groups
 * before that view's dome call, so the last frame's bit covers them; on
 * interiors the dome never draws and the lift would only add what is
 * behind walls. */
int lod_lift_view(unsigned view, unsigned last, unsigned now);
double lod_dome_scale(double cam_far, double proj_far, double restore);

/* sub_0003B2D0 with a far limit: 1 when the sphere (view-space centre p,
 * radius r) is in front of near_z and inside the four side planes, and,
 * with far_limit >= 0, its near side no further than far_limit. planes is
 * the twelve floats at LOD_PLANES_VA. The comparisons are the game's
 * (equal to the far limit is kept, on a side plane is culled). */
int lod_cull_test(const float p[3], float r, float near_z, double far_limit,
                  const float planes[12]);

/* ---- The split-screen level cap (detail-bundle D6, issue #14) ----
 *
 * Besides the radius factor, gfx_lod_select caps the level in scene 10, the
 * scene every split-screen stage runs in, with two to four views
 * (0x19A412-0x19A44C): 3, or 4 in versus (team mode 3) unless [0xEB3BF4]
 * is 6 or 7. The top level (5, past the last threshold) and level 4 hold the
 * cats' whiskers, finer gloves and their shadow, so split screen never drew
 * them however close the camera came. */

#define LOD_SELECT_VA     0x0019A2C0u /* gfx_lod_select: eax = the level */
#define LOD_TEAM_VA       0xB21CB4u   /* stage_team_mode: 3 is versus */
#define LOD_CAP_SEL_VA    0xEB3BF4u   /* read in versus: 6 or 7 keep the cap at 3 */
#define LOD_LEVEL_TOP     5           /* the level when no threshold is above the radius */

/* The game's cap for these inputs, or LOD_LEVEL_TOP when it applies none. */
int lod_split_cap(int32_t views, uint32_t scene, uint32_t team, int32_t cap_sel);

/* The game's lookup: the level of the first of the LOD_TABLE_N (threshold,
 * level) pairs whose threshold is above radius (a NaN radius matches none),
 * else LOD_LEVEL_TOP; then no more than cap. */
int lod_level(const int32_t table[LOD_TABLE_N][2], float radius, int cap);

/* The cap the bundle lets the draw reach: cap + restore of the way up to
 * LOD_LEVEL_TOP, rounded down (the whole way at a restore of 1). */
int lod_lifted_cap(int cap, double restore);

/* Where gfx_lod_select keeps the screen radius it looked up, from the esp
 * a hook sees (the return address slot): its frame is the entry esp less
 * the pushed ebp, aligned down to 16, less 0x28 and two pushes, and the
 * radius (after the split factors) sits at +0x2C of that, so 4 bytes
 * below the aligned ebp. Read in the post hook, before any guest code
 * reuses the stack. */
uint32_t lod_radius_slot(uint32_t esp);

#endif
