/*
 * lod_table.c - the lod mod's maths (lod_table.h; design D4).
 */
#include <math.h>
#include <string.h>
#include "lod_table.h"

const int32_t lod_stock[LOD_TABLE_N][2] = {
    { 8, 0 }, { 24, 1 }, { 48, 2 }, { 80, 3 }, { 160, 4 }
};

void lod_thresholds(unsigned scale, double distance, int32_t out[LOD_SCALED_N])
{
    double k = (double)(scale ? scale : 1u);
    int i;

    /* NaN fails the test too: stock distance. */
    if (!(distance > 0.0))
        distance = 1.0;
    k *= distance;
    for (i = 0; i < LOD_SCALED_N; i++) {
        double t = (double)lod_stock[i + 1][0] / k;
        long v = lround(t);

        /* Never below 1: a threshold of 0 is above no radius, so its
         * level could never be picked. */
        out[i] = v < 1 ? 1 : (int32_t)v;
    }
}

int lod_table_is_stock(const int32_t words[LOD_TABLE_N][2])
{
    int i;

    for (i = 0; i < LOD_TABLE_N; i++)
        if (words[i][0] != lod_stock[i][0] || words[i][1] != lod_stock[i][1])
            return 0;
    return 1;
}

void lod_stock_thresholds(int32_t out[LOD_SCALED_N])
{
    int i;

    for (i = 0; i < LOD_SCALED_N; i++)
        out[i] = lod_stock[i + 1][0];
}

void lod_state_init(struct lod_state *st)
{
    st->checked = 0;
    st->dead = 0;
    lod_stock_thresholds(st->have);
}

enum lod_step_result lod_step(struct lod_state *st, volatile uint32_t *words,
                              const int32_t want[LOD_SCALED_N])
{
    int i;

    if (st->dead)
        return LOD_DEAD;
    if (!memcmp(want, st->have, sizeof st->have))
        return LOD_SAME;
    if (!st->checked) {
        int32_t w[LOD_TABLE_N][2];

        for (i = 0; i < LOD_TABLE_N; i++) {
            w[i][0] = (int32_t)words[2 * i];
            w[i][1] = (int32_t)words[2 * i + 1];
        }
        if (!lod_table_is_stock(w)) {
            st->dead = 1;
            return LOD_NOT_STOCK;
        }
        st->checked = 1;
    } else {
        /* A patch, a cheat or a later fix writing the table wins: the mod
         * neither overwrites nor "restores" values it did not put there. */
        for (i = 0; i < LOD_SCALED_N; i++) {
            if ((int32_t)words[2 * (i + 1)] != st->have[i]) {
                st->dead = 1;
                return LOD_FOREIGN;
            }
        }
    }
    for (i = 0; i < LOD_SCALED_N; i++)
        words[2 * (i + 1)] = (uint32_t)want[i];
    memcpy(st->have, want, sizeof st->have);
    return LOD_WROTE;
}

int32_t lod_views(uint32_t one_view, uint32_t one_view2, int32_t players)
{
    return one_view || one_view2 ? 1 : players;
}

int lod_aspect_wide(unsigned aspect_w, unsigned aspect_h)
{
    return aspect_w && aspect_h && (uint64_t)aspect_w * 3u > (uint64_t)aspect_h * 4u;
}

double lod_split_restore(unsigned scale, unsigned aspect_w, unsigned aspect_h,
                         enum lod_split_force force)
{
    if (force == LOD_SPLIT_OFF)
        return 0.0;
    if (force == LOD_SPLIT_ON)
        return 1.0;
    if (scale <= 1u || !lod_aspect_wide(aspect_w, aspect_h))
        return 0.0;
    /* A split view is half the frame's height: at scale s it has 240 * s
     * rows, the console's single view 480. From 2x every split view has at
     * least that, so the game's cuts for the smaller view go entirely. */
    return scale >= 2u ? 1.0 : (double)scale - 1.0;
}

double lod_split_factor(int32_t views, uint32_t scene, float k2, float k34)
{
    double f;

    if (views < 2)
        return 1.0;
    /* rdata the game reads; a value that is not a cut (a patch, garbage)
     * counts as no cut, so nothing is taken back. */
    if (!(k2 > 0.0f && k2 <= 1.0f))
        return 1.0;
    f = k2;
    if ((scene & 0x7Fu) == 10u && views >= 3 && views <= 4 && k34 > 0.0f && k34 <= 1.0f)
        f *= k34;
    return f;
}

void lod_thresholds_split(unsigned scale, double distance, double factor, double restore,
                          int32_t out[LOD_SCALED_N])
{
    double k = (double)(scale ? scale : 1u);
    double m = 1.0;
    int i;

    if (!(distance > 0.0))
        distance = 1.0;
    if (factor > 0.0 && factor < 1.0 && restore > 0.0)
        m = pow(factor, restore > 1.0 ? 1.0 : restore);
    k *= distance;
    for (i = 0; i < LOD_SCALED_N; i++) {
        long v = lround((double)lod_stock[i + 1][0] * m / k);

        out[i] = v < 1 ? 1 : (int32_t)v;
    }
}

float lod_side_scale(unsigned aspect_w, unsigned aspect_h)
{
    if (!lod_aspect_wide(aspect_w, aspect_h))
        return 0.0f;
    return (float)(4.0 * aspect_h / (3.0 * aspect_w));
}

double lod_far_limit(double cam_far, double proj_far, double restore)
{
    if (restore >= 1.0)
        return -1.0;
    if (!(restore > 0.0) || !(proj_far > cam_far))
        return cam_far;
    return cam_far + restore * (proj_far - cam_far);
}

double lod_dome_scale(double cam_far, double proj_far, double restore)
{
    /* Just inside the far plane, so depth precision there never lets the
     * plane clip the dome or the dome flicker against far scenery. */
    double top = LOD_DOME_FAR_FRAC * proj_far;

    if (!(restore > 0.0) || !(cam_far > 0.0) || !(top > cam_far))
        return 1.0;
    if (restore > 1.0)
        restore = 1.0;
    return (cam_far + restore * (top - cam_far)) / cam_far;
}

int lod_lift_view(unsigned view, unsigned last, unsigned now)
{
    return (int)(((last | now) >> (view & 3u)) & 1u);
}

int lod_cull_test(const float p[3], float r, float near_z, double far_limit,
                  const float planes[12])
{
    double x = p[0], y = p[1], z = p[2], nr = -(double)r;

    /* As 0x3B2D0: behind the near limit, then (with cam_far_cull) the near
     * side past the far limit, then each side plane, where a dot product at
     * or below -r culls. */
    if (z + r < near_z)
        return 0;
    if (far_limit >= 0.0 && z - r > far_limit)
        return 0;
    if (!(planes[0] * x + planes[2] * z > nr))
        return 0;
    if (!(planes[3] * x + planes[5] * z > nr))
        return 0;
    if (!(planes[7] * y + planes[8] * z > nr))
        return 0;
    if (!(planes[10] * y + planes[11] * z > nr))
        return 0;
    return 1;
}

int lod_split_cap(int32_t views, uint32_t scene, uint32_t team, int32_t cap_sel)
{
    if (views < 2 || views > 4 || (scene & 0x7Fu) != 10u)
        return LOD_LEVEL_TOP;
    /* 0x19A412: versus lifts it to 4, but for [0xEB3BF4] 6 or 7. */
    return team == 3u && (cap_sel < 6 || cap_sel > 7) ? 4 : 3;
}

int lod_level(const int32_t table[LOD_TABLE_N][2], float radius, int cap)
{
    int i, level = LOD_LEVEL_TOP;

    /* fcomp, then test ah 0x41: the threshold must compare above the
     * radius, so equal or unordered goes on to the next. */
    for (i = 0; i < LOD_TABLE_N; i++) {
        if ((double)table[i][0] > (double)radius) {
            level = table[i][1];
            break;
        }
    }
    return level > cap ? cap : level;
}

int lod_lifted_cap(int cap, double restore)
{
    if (cap >= LOD_LEVEL_TOP || !(restore > 0.0))
        return cap;
    if (restore > 1.0)
        restore = 1.0;
    return cap + (int)floor(restore * (LOD_LEVEL_TOP - cap) + 1e-9);
}

uint32_t lod_radius_slot(uint32_t esp)
{
    return ((esp - 4u) & ~0xFu) - 4u;
}
