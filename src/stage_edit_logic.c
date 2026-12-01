/*
 * stage_edit_logic.c - see stage_edit_logic.h.
 */
#include "stage_edit_logic.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* game.toml [[extract.placement_set]] (scripts/test_stage_edit.py checks
 * the two agree). live: the enemy, item and collectible layouts are
 * mapped (D1); gimmicks, emitters and ambient change through a load. The
 * enemy cap is the enemy list's 34; items and collectibles share the 256
 * item slots. */
const struct se_set se_sets[SE_N_SETS] = {
    /* name          table        entries stride pos rot   cap  live pool */
    { "enemy",       0x004921E8u, 60, 0x5C, 4, 0x14, 34,  1, 0 },
    { "item",        0x00491C18u, 60, 0x28, 4, 0x14, 256, 1, 1 },
    { "collectible", 0x00491DF8u, 60, 0x28, 4, 0x14, 256, 1, 1 },
    { "gimmick",     0x00491EE8u, 60, 0x2C, 4, 0x14, 0,   0, 0 },
    { "emitter",     0x00492788u, 60, 0x28, 4, 0x14, 0,   0, 0 },
    { "emitter2",    0x00492878u, 60, 0x28, 4, 0x14, 0,   0, 0 },
    { "ambient",     0x004922D8u, 60, 0x30, 4, 0x14, 0,   0, 0 },
};

/* game.toml [[extract.stage]] name and placements. */
const struct se_stage se_stages[SE_N_STAGES] = {
    { "M11", 0 },   { "M13", 2 },   { "M14", 3 },   { "M111", 50 }, { "M121", 55 },
    { "M21", 5 },   { "M23", 7 },   { "M24", 8 },   { "M31", 10 },  { "M33", 12 },
    { "M34", 13 },  { "M41", 15 },  { "M43", 17 },  { "M44", 18 },  { "M51", 20 },
    { "M53", 22 },  { "M54", 23 },  { "M61", 25 },  { "M64", 28 },  { "M91", 40 },
    { "M93", 42 },
};

const char *se_stage_name(int index)
{
    int i;
    for (i = 0; i < SE_N_STAGES; i++)
        if (se_stages[i].index == index)
            return se_stages[i].name;
    return NULL;
}

int se_stage_index(const char *s)
{
    int i;
    char *end;
    long v;

    if (!s || !*s)
        return -1;
    for (i = 0; i < SE_N_STAGES; i++) {
        const char *a = se_stages[i].name, *b = s;
        while (*a && *b && toupper((unsigned char)*a) == toupper((unsigned char)*b))
            a++, b++;
        if (!*a && !*b)
            return se_stages[i].index;
    }
    if (!isdigit((unsigned char)*s))
        return -1;
    v = strtol(s, &end, 10);
    if (*end || v < 0 || v >= (long)se_sets[SE_SET_ENEMY].entries)
        return -1;
    return (int)v;
}

void se_stage_file(int index, char *out, uint32_t n)
{
    const char *name = se_stage_name(index);
    if (name)
        snprintf(out, n, "%s.toml", name);
    else
        snprintf(out, n, "S%d.toml", index);
}

int se_boot_parse(const char *s, int *stage, int *mission)
{
    char buf[32];
    const char *colon;
    size_t len;

    *stage = -1;
    *mission = 1;
    while (s && isspace((unsigned char)*s))
        s++;
    if (!s || !*s)
        return 0;
    len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1]))
        len--;
    if (len >= sizeof buf)
        return -1;
    memcpy(buf, s, len);
    buf[len] = 0;
    colon = strchr(buf, ':');
    if (colon) {
        if (strcmp(colon + 1, "1") == 0)
            *mission = 1;
        else if (strcmp(colon + 1, "2") == 0)
            *mission = 2;
        else
            return -1;
        buf[colon - buf] = 0;
    }
    *stage = se_stage_index(buf);
    return *stage < 0 ? -1 : 1;
}

int se_tier(int set_ix, int kind)
{
    if (set_ix < 0 || set_ix >= SE_N_SETS)
        return SE_TIER_RESTART;
    return kind == SE_KIND_MOVE && se_sets[set_ix].live ? SE_TIER_LIVE : SE_TIER_RESTART;
}

int se_in_stage(uint32_t scene, uint32_t playing)
{
    return (scene & 0x80u) && (scene & 0x7Fu) == SE_SCENE_STAGE && playing != 0;
}

int se_safe(uint32_t scene, uint32_t playing, uint32_t mode)
{
    return se_in_stage(scene, playing) && mode == 0;
}

int se_routeb_pokes(int stage, struct se_poke *o)
{
    /* START (players, pad), debug row 0 (team), the stage confirm (the
     * stage and the load's scene), then the title's state: the title
     * fades out and the scene loop loads the stage (probe 0.1). The
     * difficulty keeps the game's default. */
    const struct se_poke p[SE_ROUTEB_POKES] = {
        { 0x00B22E3Cu, 1 }, { 0x00AE7A24u, 1 }, { 0x00AE7A10u, 0 },
        { 0x00B21CB4u, 0 }, { 0x00AE5F04u, 0 }, { SE_STAGE_INDEX, (uint32_t)stage },
        { 0x00AE7424u, 0xA }, { 0x005EB620u, 0x13 },
    };
    memcpy(o, p, sizeof p);
    return SE_ROUTEB_POKES;
}

int se_switch_pokes(int stage, struct se_poke *o)
{
    /* What stage_scene_switch and stage_end write (sub_00062640,
     * sub_00062550): the stage, the load's scene, no goal or result
     * screen, then play mode 2, which ends the stage into the load. */
    const struct se_poke p[SE_SWITCH_POKES] = {
        { SE_STAGE_INDEX, (uint32_t)stage }, { 0x00AE7424u, 0xA },
        { 0x00EC4CF8u, 0 }, { 0x00EC4CE0u, 0 }, { SE_PLAY_MODE, 2 },
    };
    memcpy(o, p, sizeof p);
    return SE_SWITCH_POKES;
}

static void wr3(const struct entl_mem *m, uint32_t va, const float v[3])
{
    uint8_t *h = entl_host(m, va, 12);
    if (h)
        memcpy(h, v, 12);
}

int se_fix_enemies(const struct entl_mem *m, uint32_t rec, uint32_t twin,
                   const float pos[3], const float *rot)
{
    uint32_t objs[ENTL_MAX_NODES];
    int n = entl_walk(m, objs, ENTL_MAX_NODES), i, moved = 0;

    for (i = 0; i < n; i++) {
        uint32_t pl = entl_rd32(m, objs[i] + ENTL_OB_PLACEMENT);
        if (!pl || (pl != rec && pl != twin))
            continue;
        wr3(m, objs[i] + ENTL_OB_POS, pos);
        wr3(m, objs[i] + SE_EN_PREV, pos);
        if (rot)
            wr3(m, objs[i] + ENTL_OB_ROT, rot);
        moved++;
    }
    return moved;
}

/* A slot spawned from a record of class type: the type itself, or the
 * holder the spawn turned it into. */
static int item_is(const uint8_t *h, uint32_t type)
{
    return h[SE_IT_TYPE] == (uint8_t)type
           || (h[SE_IT_TYPE] == SE_IT_HOLDER && h[SE_IT_HELD] == (uint8_t)type);
}

int se_fix_items(const struct entl_mem *m, uint32_t type, uint32_t index, int32_t serial,
                 const float pos[3], const float *rot)
{
    uint32_t i;
    int moved = 0;

    for (i = 0; i < SE_ITEM_SLOTS; i++) {
        uint32_t va = SE_ITEMS + i * SE_ITEM_SIZE;
        uint8_t *h = entl_host(m, va, SE_ITEM_SIZE);
        uint16_t sn;
        if (!h || !h[SE_IT_USED] || !item_is(h, type))
            continue;
        memcpy(&sn, h + SE_IT_SERIAL, 2);
        /* The index is the game's own link, and a respawn copies it; a
         * type the game never respawns keeps 0xFF there and only the
         * setup's serial names its record. */
        if (h[SE_IT_INDEX] != (uint8_t)index && (serial < 0 || sn != (uint16_t)serial))
            continue;
        memcpy(h + SE_IT_POS, pos, 12);
        if (rot)
            memcpy(h + SE_IT_ROT, rot, 12);
        moved++;
    }
    return moved;
}

int se_setup_spawns(int collectible, uint32_t stage, uint32_t team, uint32_t lock, uint32_t cls)
{
    if (stage == 0x1C)
        return 1;
    if (lock)
        return 0;
    if (!collectible && stage == 3 && team == 0)
        return cls == 0x23;
    return (int32_t)team < 2;
}

uint32_t se_setup_serials(const struct entl_mem *m, uint32_t hdr, uint32_t stride,
                          int collectible, uint32_t stage, uint32_t team, uint32_t lock,
                          uint32_t first, uint16_t *out, uint32_t max)
{
    uint32_t n, recs, p;

    for (p = 0; p < max; p++)
        out[p] = SE_NO_SERIAL;
    if (!hdr)
        return first;
    n = entl_rd32(m, hdr);
    recs = entl_rd32(m, hdr + 4);
    /* The loops run while the index is below the signed count. */
    if ((int32_t)n <= 0 || !recs)
        return first;
    for (p = 0; p < n; p++) {
        if (!se_setup_spawns(collectible, stage, team, lock, entl_rd32(m, recs + p * stride)))
            continue;
        if (first >= SE_ITEM_SLOTS)
            break;
        if (p < max)
            out[p] = (uint16_t)first;
        first++;
    }
    return first;
}

int se_setup_lists(const struct entl_mem *m, uint32_t players, uint32_t team, uint32_t stage,
                   uint32_t drill_a, uint32_t drill_b, uint32_t stage_index, uint32_t hdr[2])
{
    const struct se_set *it = &se_sets[SE_SET_ITEM], *co = &se_sets[SE_SET_COLLECTIBLE];

    hdr[0] = hdr[1] = 0;
    if (stage >= it->entries || stage >= co->entries || drill_a
        || (drill_b && stage == stage_index))
        return 0;
    hdr[0] = entl_rd32(m, (se_item_list_2p(players, team) ? SE_ITEM2P_TABLE : it->table)
                              + stage * 4u);
    hdr[1] = entl_rd32(m, co->table + stage * 4u);
    return 1;
}

uint32_t se_setup_snapshot(const struct entl_mem *m, const uint32_t hdr[2], uint32_t stage,
                           uint32_t team, uint32_t lock, uint16_t out[2][SE_ITEM_SLOTS])
{
    uint32_t next = se_setup_serials(m, hdr[0], se_sets[SE_SET_ITEM].stride, 0, stage, team,
                                     lock, 0, out[0], SE_ITEM_SLOTS);
    return se_setup_serials(m, hdr[1], se_sets[SE_SET_COLLECTIBLE].stride, 1, stage, team, lock,
                            next, out[1], SE_ITEM_SLOTS);
}

int32_t se_live_serial(uint16_t snap, uint32_t now)
{
    if (snap == SE_NO_SERIAL || now > (uint32_t)snap + 0xFFFFu)
        return -1;
    return snap;
}

int se_kept_pos(const struct se_copy *c, uint32_t orig)
{
    uint32_t i;
    for (i = 0; i < c->n_kept; i++)
        if (c->kept[i] == orig)
            return (int)(c->tail && i >= c->n_kept - c->tail ? i + c->n_adds : i);
    return -1;
}

int se_copy_orig(const struct se_copy *c, uint32_t p)
{
    uint32_t split = c->tail <= c->n_kept ? c->n_kept - c->tail : 0;

    if (p >= c->n_kept + c->n_adds)
        return -2;
    if (p < split)
        return c->kept[p];
    if (p < split + c->n_adds)
        return -1;
    return c->kept[p - c->n_adds];
}

uint32_t se_item_tail(uint32_t entry)
{
    /* sub_00098D80's switch: bytes 0x98E04[stage - 7] into the table at
     * 0x98DF0; only these five cases pass a count to 0x98E30. */
    switch (entry) {
    case 7: case 12: return 5;
    case 17: return 7;
    case 22: return 8;
    case 42: return 2;
    default: return 0;
    }
}

int se_tail_remove(uint32_t entry, uint32_t count, uint32_t index)
{
    uint32_t t = se_item_tail(entry);
    return t && index < count && index + t >= count;
}

int se_tail_rotate(uint8_t *recs, uint32_t stride, uint32_t n_kept, uint32_t n_adds,
                   uint32_t t)
{
    uint8_t *tmp;

    if (!t || !n_adds || n_kept < t || !(tmp = malloc((size_t)t * stride)))
        return 0;
    memcpy(tmp, recs + (size_t)(n_kept - t) * stride, (size_t)t * stride);
    memmove(recs + (size_t)(n_kept - t) * stride, recs + (size_t)n_kept * stride,
            (size_t)n_adds * stride);
    memcpy(recs + (size_t)(n_kept + n_adds - t) * stride, tmp, (size_t)t * stride);
    free(tmp);
    return 1;
}

int se_note_once(uint8_t *seen, uint32_t n, uint32_t x)
{
    if (x >= n || seen[x])
        return 0;
    seen[x] = 1;
    return 1;
}

long se_tr_used(const struct entl_mem *m)
{
    uint32_t frames = entl_rd32(m, SE_TR_FRAMES), used;

    if (!frames || !entl_ok(m, frames, SE_TR_USED + 4))
        return -1;
    used = entl_rd32(m, frames + SE_TR_USED);
    if (used == 0 || used > SE_TR_BUDGET)
        return -1;
    return (long)used;
}

uint32_t se_tr_item_room(long used, uint32_t prev_item_adds)
{
    long free_b;

    if (used < 0)
        return 0;
    /* The last setup's count holds that setup's own adds: they come back
     * to the pool before this one registers. */
    free_b = (long)SE_TR_BUDGET - used + (long)prev_item_adds * (long)SE_TR_ITEM_SLOT;
    if (free_b <= 0)
        return 0;
    return (uint32_t)(free_b / (long)SE_TR_ITEM_SLOT);
}

uint32_t se_playing(uint32_t players, uint32_t checkpoint, float clock)
{
    return checkpoint != 0 || (players == 2 && clock > 1.0f);
}

int se_item_list_2p(uint32_t players, uint32_t team)
{
    /* 0x7845D: players 2, then team mode 0 or 1. Other team modes read
     * the 1P slot (and skip the records outside M64). */
    return players == 2 && team <= 1;
}

int se_mirror_plan(const struct entl_mem *m, uint32_t entry, struct se_mirror *o)
{
    const struct se_set *s = &se_sets[SE_SET_ITEM];
    const uint8_t *a, *b;

    memset(o, 0, sizeof *o);
    o->entry = entry;
    o->kind = SE_MIR_OTHER;
    if (entry >= s->entries)
        return o->kind;
    o->hdr1 = entl_rd32(m, s->table + entry * 4u);
    o->hdr2 = entl_rd32(m, SE_ITEM2P_TABLE + entry * 4u);
    if (!o->hdr2)
        return o->kind = SE_MIR_NONE;
    if (o->hdr2 == o->hdr1)
        return o->kind = SE_MIR_SHARED;
    if (!o->hdr1 || !entl_ok(m, o->hdr1, 8) || !entl_ok(m, o->hdr2, 8))
        return o->kind;
    o->n1 = entl_rd32(m, o->hdr1);
    o->n2 = entl_rd32(m, o->hdr2);
    o->recs1 = entl_rd32(m, o->hdr1 + 4);
    o->recs2 = entl_rd32(m, o->hdr2 + 4);
    if (o->n2 > o->n1 || o->n1 > SE_MAX_KEPT)
        return o->kind;
    if (!o->n2)
        return o->kind = SE_MIR_PREFIX;
    a = entl_host(m, o->recs1, o->n2 * s->stride);
    b = entl_host(m, o->recs2, o->n2 * s->stride);
    if (a && b && memcmp(a, b, o->n2 * s->stride) == 0)
        o->kind = SE_MIR_PREFIX;
    return o->kind;
}

uint32_t se_mirror_keep(const struct se_copy *c, uint32_t n_adds, uint32_t n2,
                        uint16_t *pos, uint32_t max)
{
    struct se_copy t = *c;
    uint32_t p, n = 0;
    int o;

    t.n_adds = n_adds;
    for (p = 0; p < c->n_kept + n_adds && n < max; p++)
        if ((o = se_copy_orig(&t, p)) == -1 || (o >= 0 && (uint32_t)o < n2))
            pos[n++] = (uint16_t)p;
    return n;
}

int se_mirror_reaches(const struct se_mirror *k, uint32_t index)
{
    return k->kind == SE_MIR_SHARED || (k->kind == SE_MIR_PREFIX && index < k->n2);
}

int se_item_row_acts(int list_2p, const struct se_mirror *k, uint32_t index)
{
    /* A stock2 entry acts too: its 1P slot is back on the stock list
     * (stage_edit.c stock_slot1), whose index is the spawned one. */
    if (!list_2p)
        return 1;
    return k && se_mirror_reaches(k, index);
}
