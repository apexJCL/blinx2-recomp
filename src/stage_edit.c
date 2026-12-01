/*
 * stage_edit.c - the stage_edit dev mod (stage_edit.h; openspec change
 * oc-quick-iteration).
 *
 * An editor (the Godot export's plugin, or a hand) saves a stage's
 * placement edits as <dir>/<stage>.toml, a delta over the game's own spawn
 * tables (the toolkit's placement_delta). The mod applies it in two tiers
 * (design D1):
 *
 *   - at each area setup (stage_edit_area_setup, D3) every row: the
 *     tables are reverted, the file read again and applied before the
 *     loaders read them, so a stage start, a retry and the restart below
 *     all load the edited stage;
 *   - live, when the file changes while a stage plays: moves of enemies,
 *     items and collectibles are written in the records and on the live
 *     objects spawned from them. Every other row waits for a load, which
 *     "Apply and restart stage" (or the file's auto_restart) starts with
 *     the game's stage switch to the stage itself (D4).
 *
 * A retry reruns the setup and then restores the checkpoint, which puts
 * the enemies and item slots back as they were: the first frame back in
 * play moves them again (the post-setup fix-up).
 *
 * Every table write goes through the delta's journal, reverted at every
 * setup, on "Revert all", and when the mod turns off (D7). Records an
 * entry gains or loses go to a copy in the mod's guest block. The
 * checkpoint's enemies keep pointers into the copies across a retry, so a
 * retry with the same load rows lays them out again at the same addresses
 * (the layout mark), and one with other rows lays its copies out after
 * them. A stage start empties the block.
 *
 * A live reload reverts the journal too, so the slots the setup repointed
 * go back to stock for pd_validate; when the load rows are the ones the
 * setup applied, it points them at the same copies again.
 *
 * RECOMP_STAGE_EDIT_BOOT boots straight to a stage (Route B, D5) and puts
 * the player at the delta's [focus]; "Teleport to focus" does that on
 * demand (player_warp, D9).
 *
 * Threads: the menu's rows only queue requests; every guest write happens
 * in on_frame or in the area setup, both on the guest thread. The status
 * row reads counters a frame may leave stale.
 *
 * Off (the default, every golden): on_frame returns before reading the
 * guest and the area setup returns at once (D12).
 */
#include <stddef.h>
#include "stage_edit.h"

#if defined(RECOMP_ENV_HAVE_ENHANCE_KEYS) && defined(__has_include)
#  if __has_include("mod.h") && __has_include("placement_delta.h") \
      && __has_include("file_watch.h")
#    include "mod.h"
#    if XBOX_MOD_API_VERSION >= 7
#      define STAGE_EDIT_MOD 1
#    endif
#  endif
#endif

#ifdef STAGE_EDIT_MOD

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xbox/xboxrecomp.h>     /* g_xbox_total_ram */
#include "debug_menu_logic.h"
#include "enhance_menu.h"
#include "file_watch.h"
#include "placement_delta.h"
#include "player_warp.h"
#include "recomp_env.h"
#include "stage_edit_logic.h"

#ifdef ENHANCE_MENU_HELP
#  define ROW_HELP(h) , h
#else
#  define ROW_HELP(h)
#endif

#define ARENA_SIZE      0x10000u    /* D3: 700 enemy records, 1,600 items */
#define MAX_FILE        (1u << 20)
#define POLL_FRAMES     15          /* two polls apart: a save shows within 1 s */
#define CARD_FRAMES     150
#define LEAVE_FRAMES    300         /* a switch leaves play within 10 s */
#define LOAD_FRAMES     3600        /* and plays again within 2 min */
#define MAX_COPIES      32
#define MAX_SLOTS       ((SE_N_SETS + 1) * 60)    /* the sets and the 2P item list */
#define MAX_MIRRORS     8
/* The placement records, all of them (design Context). */
#define REC_LO          0x00451898u
#define REC_HI          0x00484158u

enum { SET_ENABLE, SET_N };
enum { CTL_TELEPORT, CTL_RESTART, CTL_REVERT, CTL_N };

static const char *const k_offon[] = { "off", "on", NULL };

static const struct xbox_mod_setting k_set[SET_N] = {
    /* name, key, env, aliases, label, help, unit, kind, live, flags,
     * def, lo, hi, step, choices */
    [SET_ENABLE] = { "enable", NULL, "RECOMP_STAGE_EDIT", NULL, "Stage edit",
      "Developer mod: applies <dir>/<stage>.toml, a placement delta saved by"
      " the stage editor, to the stage's enemies, items and props. Moves show"
      " live; adds and removes at the next stage load.",
      NULL, XBOX_SET_ENUM, ENHANCE_LIVE, XBOX_SET_ENABLE, 0, 0, 0, 0, k_offon },
};

static const struct xbox_mod_control k_ctl[CTL_N] = {
    /* id, label, help, when, kind, defaults, aliases, env */
    [CTL_TELEPORT] = { "teleport", "Teleport to focus",
      "Puts the player at the delta's [focus] point.", "in a stage",
      XBOX_CTL_ACTION, NULL, NULL, NULL },
    [CTL_RESTART] = { "restart", "Apply and restart stage",
      "Loads the stage again, so every row of the delta applies.", "in a stage",
      XBOX_CTL_ACTION, NULL, NULL, NULL },
    [CTL_REVERT] = { "revert", "Revert all",
      "Puts every edited table back as the game had it; restart to see the"
      " stock stage.", "in a stage", XBOX_CTL_ACTION, NULL, NULL, NULL },
};

static const struct xbox_mod_desc k_desc = {
    XBOX_MOD_DESC_VERSION, sizeof k_desc, "Stage edit",
    "A stage's placement edits from the stage editor, shown in the running game",
    NULL, "1", k_set, SET_N, k_ctl, CTL_N
};

static const struct xbox_mod s_mod;
static const struct xbox_mod_api *s_api;

enum { REQ_TELEPORT = 1, REQ_RESTART = 2, REQ_REVERT = 4 };
enum { BOOT_NONE, BOOT_TITLE, BOOT_LOAD, BOOT_MISSION_LEAVE, BOOT_MISSION_LOAD };
enum { RS_NONE, RS_LEAVE, RS_LOAD };

static int s_on;                /* guest thread */
static int s_req;               /* any thread sets, the guest thread takes */
static int s_act[CTL_N];
static char s_dir[768];
static int s_boot_stage = -1, s_boot_mission = 1, s_boot = BOOT_NONE, s_boot_frames;
static int s_restart = RS_NONE, s_restart_frames;

static struct pd_arena s_arena;
static int s_alloc_failed;
static struct pd_journal s_journal;
static struct pd_delta s_delta;     /* the file in force; n_rows 0: none */
static int s_have_delta;
static struct se_copy s_copies[MAX_COPIES];
static int s_n_copies;
static uint32_t s_sig_b;            /* the load-tier rows the last setup applied */
static uint32_t s_item_adds;        /* item and collectible adds it applied */
/* The copies' layout: rows (sig_b after the rail) and where in the arena
 * they start. */
static uint32_t s_layout_sig, s_layout_mark;
static int s_have_layout;
/* The table slots the last setup repointed, and what to. */
static struct { uint32_t va, value; } s_slots[MAX_SLOTS];
static int s_n_slots;
/* The last setup's load-tier rows in file order, as it left them
 * (applied, or refused by the rail or the arena). */
static struct pd_row *s_setup_b;
static size_t s_n_setup_b;

/* The 2P item list of each item-set entry the delta names (D13), planned
 * on stock tables. */
static struct se_mirror s_mir[MAX_MIRRORS];
static int s_n_mir;

static struct file_watch s_watch;
static int s_watch_stage = -1;
static int s_reload, s_fix_after_setup;

/* The spawn serial the last stage start gave each item and collectible
 * record of the stage, by its position in the list it read (D15). entry
 * starts past every stage, so a first setup is never taken for a retry. */
static struct {
    int valid;
    uint32_t entry;
    uint16_t serial[2][SE_ITEM_SLOTS];
} s_spawned = { 0, UINT32_MAX, { { 0 } } };
static uint32_t s_frame;
static long s_tr_used = -1;
static uint32_t s_tr_count;
static uint32_t s_card_until;

/* What the status row shows (menu thread reads). */
static int s_st_stage = -1, s_st_applied, s_st_refused, s_st_waiting, s_st_file;

/* stage_edit_trace (debug tier): the probe lines of tasks 0.4-0.7. */
static int s_trace;
static uint32_t s_trace_every = 30 * 30;
static uint8_t *s_rec_snap;
static uint32_t s_rec_frame;

static const struct pd_set *pd_sets(void)
{
    static struct pd_set sets[SE_N_SETS];
    static int done;
    int i;

    if (!done) {
        for (i = 0; i < SE_N_SETS; i++) {
            const struct se_set *s = &se_sets[i];
            sets[i].name = s->name;
            sets[i].table_va = s->table;
            sets[i].n_entries = s->entries;
            sets[i].stride = s->stride;
            sets[i].pos_at = s->pos_at;
            sets[i].rot_at = s->rot_at;
            sets[i].cap = s->cap;
            sets[i].live = s->live;
            sets[i].no_adds = 0;
            /* Items and collectibles spawn into ent_item_spawn's 256 slots
             * (D6): one pool. */
            sets[i].pool = s->item_pool ? 1u : 0u;
        }
        done = 1;
    }
    return sets;
}

static struct entl_mem emem(void)
{
    struct entl_mem m;

    m.base = (uint8_t *)s_api->mem;
    m.size = (uint32_t)g_xbox_total_ram;
    m.hi = NULL;
    m.hi_va = m.hi_size = 0;
    /* The block sits in the contiguous window, mapped at the same offset;
     * a block there proves the window is mapped. */
    if (s_arena.va >= ENTL_CONTIG_BASE) {
        m.hi = m.base + ENTL_CONTIG_BASE;
        m.hi_va = ENTL_CONTIG_BASE;
        m.hi_size = ENTL_CONTIG_SIZE;
    }
    return m;
}

static uint8_t *mem_ptr(void *ctx, uint32_t va, uint32_t len)
{
    struct entl_mem *m = ctx;
    return entl_host(m, va, len);
}

static uint32_t rd(uint32_t va)
{
    return XBOX_MOD_MEM32(s_api, va);
}

static void poke_all(const struct se_poke *p, int n)
{
    int i;
    for (i = 0; i < n; i++)
        XBOX_MOD_MEM32(s_api, p[i].va) = p[i].value;
}

/* The stage plays: 1P has the checkpoint flag, 2P the clock (D13). */
static uint32_t playing(void)
{
    return se_playing(rd(SE_PLAYERS), rd(SE_PLAYING), XBOX_MOD_MEMF(s_api, SE_HUD_TIMER));
}

static int safe_now(void)
{
    return se_safe(rd(SE_SCENE), playing(), rd(SE_PLAY_MODE));
}

static void stage_path(int stage, char *out, size_t n)
{
    char name[32];
    se_stage_file(stage, name, sizeof name);
    snprintf(out, n, "%s/%s", s_dir, name);
}

static char *read_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    char *buf;
    long len;

    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) || (len = ftell(f)) < 0 || (unsigned long)len > MAX_FILE
        || fseek(f, 0, SEEK_SET) || !(buf = malloc((size_t)len + 1))) {
        fclose(f);
        return NULL;
    }
    if (fread(buf, 1, (size_t)len, f) != (size_t)len) {
        free(buf);
        fclose(f);
        return NULL;
    }
    buf[len] = 0;
    fclose(f);
    return buf;
}

static void card(const char *text)
{
    s_api->status(&s_mod, text);
    s_card_until = s_frame + CARD_FRAMES;
}

/* ---- the delta ------------------------------------------------------------ */

static int row_live(const struct pd_row *r)
{
    return se_tier(r->set_ix, r->kind) == SE_TIER_LIVE;
}

/* A row only a load applies, still valid. */
static int row_b(const struct pd_row *r)
{
    return r->state != PD_ST_REFUSED && !row_live(r);
}

/* A hash of the rows only a load applies, as pd_validate left them: equal
 * across two reads of the file, the live tier reloads without restarting
 * for rows the last setup already placed. */
static uint32_t sig_b(const struct pd_delta *d)
{
    uint32_t h = 2166136261u;
    size_t i;

    for (i = 0; i < d->n_rows; i++) {
        const struct pd_row *r = &d->rows[i];
        struct {
            int kind, set_ix, has_pos, has_rot;
            uint32_t entry, index, from_entry, from_index;
            float pos[3], rot[3];
            char add_id[32];
        } k;
        if (!row_b(r))
            continue;
        memset(&k, 0, sizeof k);
        k.kind = r->kind;
        k.set_ix = r->set_ix;
        k.has_pos = r->has_pos;
        k.has_rot = r->has_rot;
        k.entry = r->entry;
        k.index = r->index;
        k.from_entry = r->from_entry;
        k.from_index = r->from_index;
        memcpy(k.pos, r->pos, sizeof k.pos);
        memcpy(k.rot, r->rot, sizeof k.rot);
        memcpy(k.add_id, r->add_id, sizeof k.add_id);
        h = (h ^ pd_fnv1a32(&k, sizeof k)) * 16777619u;
    }
    return h;
}

static void count_rows(const struct pd_delta *d)
{
    size_t i;
    int a = 0, r = 0, w = 0;

    for (i = 0; i < d->n_rows; i++) {
        int st = d->rows[i].state;
        if (st == PD_ST_APPLIED)
            a++;
        else if (st == PD_ST_REFUSED)
            r++;
        else if (st == PD_ST_PENDING)
            w++;
    }
    s_st_applied = a;
    s_st_refused = r;
    s_st_waiting = w;
}

static void log_refused(const struct pd_delta *d)
{
    size_t i;
    int n = 0;

    for (i = 0; i < d->n_rows; i++) {
        const struct pd_row *r = &d->rows[i];
        if (r->state != PD_ST_REFUSED)
            continue;
        s_api->log(&s_mod, "refused: line %d (%s entry %u index %u): %s", r->line, r->set,
                   r->entry, r->index, r->why);
        if (n++ == 0)
            s_api->toast(&s_mod, "Stage edit: line %d refused: %s", r->line, r->why);
    }
    for (i = 0; i < (size_t)d->n_warn && i < PD_MAX_WARN; i++)
        s_api->log(&s_mod, "warning: %s", d->warn[i]);
}

static void revert_all(void)
{
    struct entl_mem m;
    struct pd_mem pm;
    size_t n;

    if (!s_journal.n)
        return;
    m = emem();
    pm.ptr = mem_ptr;
    pm.ctx = &m;
    n = pd_revert(&s_journal, &pm);
    s_api->log(&s_mod, "reverted %zu writes", n);
}

static void drop_delta(void)
{
    if (s_have_delta)
        pd_free(&s_delta);
    memset(&s_delta, 0, sizeof s_delta);
    s_have_delta = 0;
}

/* Read and check stage's file into s_delta, on stock tables. 1 when there
 * is a delta to apply. */
static int load_delta(int stage)
{
    char path[1024], err[160];
    struct entl_mem m = emem();
    struct pd_mem pm = { mem_ptr, &m };
    char *text;
    int bad;

    drop_delta();
    stage_path(stage, path, sizeof path);
    s_st_file = 0;
    if (!(text = read_file(path)))
        return 0;
    s_st_file = 1;
    if (pd_parse(text, path, &s_delta, err, sizeof err)) {
        free(text);
        s_api->log(&s_mod, "%s: %s", path, err);
        s_api->toast(&s_mod, "Stage edit: %s", err);
        return 0;
    }
    free(text);
    s_have_delta = 1;
    bad = pd_validate(&s_delta, SE_GAME, SE_RELEASE, pd_sets(), SE_N_SETS, &pm, err,
                      sizeof err);
    if (bad < 0) {
        s_api->log(&s_mod, "%s refused: %s", path, err);
        s_api->toast(&s_mod, "Stage edit: file refused: %s", err);
        count_rows(&s_delta);
        return 0;
    }
    return 1;
}

/* D10: item and collectible adds past the time records' free bytes are
 * refused, since the game drops a region past the budget silently. The
 * item pool's 256 slots are pd_validate's (pd_set.pool, D6). */
static void rail_item_adds(struct pd_delta *d)
{
    uint32_t room = se_tr_item_room(s_tr_used, s_item_adds), n = 0;
    size_t i;

    /* Before the stage has played the counter is not known: the adds go
     * ahead and the post-setup check warns. */
    if (s_tr_used < 0)
        room = UINT32_MAX;

    for (i = 0; i < d->n_rows; i++) {
        struct pd_row *r = &d->rows[i];
        if (r->state != PD_ST_OK || r->kind != PD_ADD || !se_sets[r->set_ix].item_pool)
            continue;
        if (n < room) {
            n++;
            continue;
        }
        r->state = PD_ST_REFUSED;
        snprintf(r->why, sizeof r->why, "the time records are full (%ld of %u bytes)",
                 s_tr_used, SE_TR_BUDGET);
    }
}

/* An entry's pool count after its rows still in force (pd_validate's cap
 * rule, D6): the stock records of every pool set, plus adds, less removes.
 * A remove refused after pd_validate can put an entry at the cap past it. */
static long long pool_count(const struct pd_delta *d, const struct entl_mem *m,
                            uint32_t entry, uint32_t *cap)
{
    long long n = 0;
    size_t i;
    int x;

    *cap = 0;
    for (x = 0; x < SE_N_SETS; x++) {
        const struct se_set *s = &se_sets[x];
        uint32_t hdr;
        if (!s->item_pool || entry >= s->entries)
            continue;
        if (s->cap && (!*cap || s->cap < *cap))
            *cap = s->cap;
        hdr = entl_rd32(m, s->table + entry * 4u);
        n += hdr ? entl_rd32(m, hdr) : 0;
    }
    for (i = 0; i < d->n_rows; i++) {
        const struct pd_row *r = &d->rows[i];
        if (r->state == PD_ST_REFUSED || r->entry != entry || !se_sets[r->set_ix].item_pool)
            continue;
        n += r->kind == PD_ADD ? 1 : r->kind == PD_REMOVE ? -1 : 0;
    }
    return n;
}

/* The stage tail (se_item_tail): on stages 7, 12, 17, 22 and 42 the game
 * frees the last N spawned items of the list in a normal 1P mission. A
 * remove there would shift the next stock item into that range, so the
 * game would hide it and spawn the removed one's place empty: refused in
 * every mode, since the file does not know the session. Adds are kept out
 * of the range by tail_last. Reads stock tables (after revert_all). */
static void rail_item_tail(struct pd_delta *d)
{
    const struct se_set *s = &se_sets[SE_SET_ITEM];
    struct entl_mem m = emem();
    size_t i, k;

    for (i = 0; i < d->n_rows; i++) {
        struct pd_row *r = &d->rows[i];
        uint32_t hdr, count;
        if (r->state != PD_ST_OK || r->kind != PD_REMOVE || r->set_ix != SE_SET_ITEM
            || r->entry >= s->entries)
            continue;
        hdr = entl_rd32(&m, s->table + r->entry * 4u);
        count = hdr ? entl_rd32(&m, hdr) : 0;
        if (!se_tail_remove(r->entry, count, r->index))
            continue;
        r->state = PD_ST_REFUSED;
        snprintf(r->why, sizeof r->why, "index %u is in the stage's last %u items,"
                 " which the game hides", r->index, se_item_tail(r->entry));
        {
            uint32_t cap;
            long long n = pool_count(d, &m, r->entry, &cap);
            if (!cap || n <= (long long)cap)
                continue;
            for (k = 0; k < d->n_rows; k++) {
                struct pd_row *o = &d->rows[k];
                if (o->state != PD_ST_OK || o->kind != PD_ADD || o->entry != r->entry
                    || !se_sets[o->set_ix].item_pool)
                    continue;
                o->state = PD_ST_REFUSED;
                snprintf(o->why, sizeof o->why, "pool entry %u would hold %lld records,"
                         " the cap is %u", r->entry, n, cap);
            }
        }
    }
}

/* copy_entry lays a copy out as the kept records, then the adds; on a
 * stage with a tail that puts the adds in the range the game hides and
 * pushes the stock tail out of it. Move the last tail kept records past
 * the adds, so the game hides the same crates as stock. */
static void tail_last(struct se_copy *c, uint32_t count)
{
    const struct se_set *s = &se_sets[c->set_ix];
    struct entl_mem m = emem();
    uint32_t t = c->set_ix == SE_SET_ITEM ? se_item_tail(c->entry) : 0, n, i;
    uint8_t *recs;

    if (!t || !c->n_adds || c->n_kept < t)
        return;
    /* rail_item_tail refuses the removes that would break this. */
    for (i = 0; i < t; i++)
        if (c->kept[c->n_kept - t + i] != count - t + i)
            return;
    n = c->n_kept + c->n_adds;
    if (!(recs = entl_host(&m, c->recs_va, n * s->stride))
        || !se_tail_rotate(recs, s->stride, c->n_kept, c->n_adds, t))
        return;
    c->tail = t;
    s_api->log(&s_mod, "item entry %u: %u adds placed before the last %u stock items"
               " (the game hides those in a normal 1P mission)", c->entry, c->n_adds, t);
}

/* The entries the last full apply copied, for the live tier's twins. */
static void note_copies(const struct pd_delta *d)
{
    struct entl_mem m = emem();
    uint8_t seen[MAX_COPIES] = { 0 };
    size_t i, k;

    for (i = 0; i < d->n_rows; i++) {
        const struct pd_row *r = &d->rows[i];
        const struct se_set *s;
        struct se_copy *c;
        uint32_t hdr, count, n, j;
        int x;

        if (r->state != PD_ST_APPLIED || r->kind == PD_MOVE)
            continue;
        /* One copy per entry, the newest: a retry with other rows lays the
         * entry out again, and the live tier moves the one now in use. */
        for (x = 0; x < s_n_copies; x++)
            if (s_copies[x].set_ix == r->set_ix && s_copies[x].entry == r->entry)
                break;
        if (x == s_n_copies && s_n_copies >= MAX_COPIES)
            continue;
        /* An entry's other rows: tail_last would turn the records again. */
        if (!se_note_once(seen, MAX_COPIES, (uint32_t)x))
            continue;
        s = &se_sets[r->set_ix];
        hdr = entl_rd32(&m, s->table + r->entry * 4u);
        c = &s_copies[x];
        memset(c, 0, sizeof *c);
        c->set_ix = r->set_ix;
        c->entry = r->entry;
        c->recs_va = entl_rd32(&m, hdr + 4);
        /* The original count: the source header the journal holds. */
        count = 0;
        for (k = 0; k < s_journal.n; k++) {
            const struct pd_jent *e = &s_journal.e[k];
            uint32_t orig;
            if (e->va != s->table + r->entry * 4u || e->len != 4)
                continue;
            memcpy(&orig, e->old, 4);
            count = entl_rd32(&m, orig);
        }
        for (j = 0; j < count && c->n_kept < SE_MAX_KEPT; j++) {
            int removed = 0;
            for (k = 0; k < d->n_rows; k++) {
                const struct pd_row *o = &d->rows[k];
                if (o->state == PD_ST_APPLIED && o->kind == PD_REMOVE
                    && o->set_ix == r->set_ix && o->entry == r->entry && o->index == j)
                    removed = 1;
            }
            if (!removed)
                c->kept[c->n_kept++] = (uint16_t)j;
        }
        n = entl_rd32(&m, hdr);
        c->n_adds = n > c->n_kept ? n - c->n_kept : 0;
        if (x == s_n_copies)
            s_n_copies++;
        tail_last(c, count);
    }
}

static const struct se_copy *copy_of(int set_ix, uint32_t entry)
{
    int i;
    /* note_copies keeps one per entry, the newest. */
    for (i = 0; i < s_n_copies; i++)
        if (s_copies[i].set_ix == set_ix && s_copies[i].entry == entry)
            return &s_copies[i];
    return NULL;
}

/* ---- the 2P item list (D13) ----------------------------------------------- */

static const struct se_mirror *mirror_of(uint32_t entry)
{
    int i;
    for (i = 0; i < s_n_mir; i++)
        if (s_mir[i].entry == entry)
            return &s_mir[i];
    return NULL;
}

/* On stock tables: the 2P list of every item-set entry a valid row names.
 * keep: the 2P copies the last setup laid out stay known (a live reload
 * that keeps the setup's load rows points the slot at them again). */
static void plan_mirrors(const struct pd_delta *d, int keep)
{
    struct se_mirror old[MAX_MIRRORS];
    int n_old = s_n_mir, j, capped = 0;
    struct entl_mem m = emem();
    size_t k;

    memcpy(old, s_mir, sizeof old);
    s_n_mir = 0;
    for (k = 0; k < d->n_rows; k++) {
        const struct pd_row *r = &d->rows[k];
        struct se_mirror *o;
        if (r->state == PD_ST_REFUSED || r->set_ix != SE_SET_ITEM || mirror_of(r->entry))
            continue;
        if (s_n_mir >= MAX_MIRRORS) {
            if (!capped++)
                s_api->log(&s_mod, "item entry %u: past %d item entries;"
                           " two players see it and the rest stock", r->entry, MAX_MIRRORS);
            continue;
        }
        o = &s_mir[s_n_mir++];
        se_mirror_plan(&m, r->entry, o);
        /* stock2 is the setup's outcome, as the spawned world is: it
         * holds whatever load rows a live reload brings. */
        for (j = 0; j < n_old; j++)
            if (old[j].entry == o->entry && old[j].kind == o->kind) {
                o->stock2 = old[j].stock2;
                if (keep)
                    o->copy2 = old[j].copy2;
            }
        if (o->kind == SE_MIR_OTHER)
            s_api->log(&s_mod, "item entry %u: its 2P list is not the 1P list's prefix;"
                       " two players see it stock", o->entry);
    }
}

/* A 2P session that spawned the stock 2P list (stock2) points the 1P slot
 * back at the stock header: respawn (sub_00091F10) reads the 1P slot by
 * the spawned record's index, and the copy's indices name other records
 * past a remove or M13's dropped 21. The stock records hold the moves
 * (pd_apply writes them in place), as the 2P list's own records do. */
static void stock_slot1(const struct se_mirror *o, struct pd_mem *pm)
{
    if (!se_item_list_2p(rd(SE_PLAYERS), rd(SE_TEAM_MODE)))
        return;
    pd_journal_write(&s_journal, pm, se_sets[SE_SET_ITEM].table + o->entry * 4u, &o->hdr1, 4);
    s_api->log(&s_mod, "item entry %u: 1P slot back on the stock list %#x (respawn reads it)",
               o->entry, o->hdr1);
}

/* After an apply, the 2P list takes the item set's rows. Moves go in an
 * own list's records (a shared slot has them already). At a setup (full)
 * a copied 1P entry repoints its 2P slot: a shared slot to the same copy,
 * an own prefix list to its own copy filtered from the 1P one. A 2P
 * session then points the 1P slot at that copy too, since respawn
 * (sub_00091F10) reads the 1P slot by the spawned record's index. Every
 * slot and record write is journalled. */
static void mirror_2p(const struct pd_delta *d, struct pd_mem *pm, int full)
{
    const struct se_set *s = &se_sets[SE_SET_ITEM];
    struct entl_mem m = emem();
    int i;
    size_t k;

    for (i = 0; i < s_n_mir; i++) {
        struct se_mirror *o = &s_mir[i];
        uint32_t slot1, slot2 = SE_ITEM2P_TABLE + o->entry * 4u;

        if (o->kind == SE_MIR_PREFIX) {
            for (k = 0; k < d->n_rows; k++) {
                const struct pd_row *r = &d->rows[k];
                uint32_t rec;
                if (r->state != PD_ST_APPLIED || r->set_ix != SE_SET_ITEM
                    || r->entry != o->entry || r->kind == PD_ADD)
                    continue;
                if (!se_mirror_reaches(o, r->index)) {
                    /* A remove there needs nothing: 2P has no such record. */
                    if (full && r->kind == PD_MOVE)
                        s_api->log(&s_mod, "line %d (item entry %u index %u): not in the 2P"
                                   " list (%u records), skipped there", r->line, o->entry,
                                   r->index, o->n2);
                    continue;
                }
                if (r->kind != PD_MOVE)
                    continue;
                rec = o->recs2 + r->index * s->stride;
                if (r->has_pos)
                    pd_journal_write(&s_journal, pm, rec + s->pos_at, r->pos, 12);
                if (r->has_rot)
                    pd_journal_write(&s_journal, pm, rec + s->rot_at, r->rot, 12);
            }
        }
        if (!full)
            continue;
        o->copy2 = 0;
        o->stock2 = 0;
        slot1 = entl_rd32(&m, s->table + o->entry * 4u);
        if (slot1 == o->hdr1 || (o->kind != SE_MIR_SHARED && o->kind != SE_MIR_PREFIX))
            continue;       /* the 1P entry was not copied */
        if (o->kind == SE_MIR_SHARED) {
            pd_journal_write(&s_journal, pm, slot2, &slot1, 4);
            continue;
        }
        {
            const struct se_copy *c = copy_of(SE_SET_ITEM, o->entry);
            uint16_t pos[SE_MAX_KEPT];
            uint32_t n1c = entl_rd32(&m, slot1), recs1c = entl_rd32(&m, slot1 + 4);
            uint32_t n, base, need, j, hdr[2];
            uint8_t *dst;
            const uint8_t *src = NULL;

            if (!c || n1c < c->n_kept) {
                o->stock2 = 1;
                s_api->log(&s_mod, "item entry %u: no copy noted; two players spawn the"
                           " stock list", o->entry);
                stock_slot1(o, pm);
                continue;
            }
            n = se_mirror_keep(c, n1c - c->n_kept, o->n2, pos, SE_MAX_KEPT);
            need = 8 + n * s->stride;
            base = (s_arena.used + 15u) & ~15u;
            if (base > s_arena.size || need > s_arena.size - base
                || !(dst = entl_host(&m, s_arena.va + base, need))
                || (n1c && !(src = entl_host(&m, recs1c, n1c * s->stride)))) {
                o->stock2 = 1;
                s_api->log(&s_mod, "item entry %u: no arena room for the 2P list; two"
                           " players spawn the stock list", o->entry);
                stock_slot1(o, pm);
                continue;
            }
            for (j = 0; j < n; j++)
                memcpy(dst + 8 + j * s->stride, src + pos[j] * s->stride, s->stride);
            hdr[0] = n;
            hdr[1] = s_arena.va + base + 8;
            memcpy(dst, hdr, 8);
            s_arena.used = base + need;
            o->copy2 = s_arena.va + base;
            pd_journal_write(&s_journal, pm, slot2, &o->copy2, 4);
            s_api->log(&s_mod, "item entry %u: 2P list copied, %u records (1P %u)", o->entry,
                       n, n1c);
            /* The 2P list's positions differ from the 1P copy's past a
             * dropped record (M13's 21): respawn must read the list the
             * items spawned from. Team modes 2 and up spawn the 1P list. */
            if (se_item_list_2p(rd(SE_PLAYERS), rd(SE_TEAM_MODE))) {
                pd_journal_write(&s_journal, pm, s->table + o->entry * 4u, &o->copy2, 4);
                s_api->log(&s_mod, "item entry %u: 1P slot on the 2P list's copy %#x too"
                           " (respawn reads it)", o->entry, o->copy2);
            }
        }
    }
}

/* The serials stage_item_setup gave the stage's records (D15): in
 * order, one per record it spawned, the item list's first and the
 * collectibles' after them, from 0 (its pool clear). Read at the setup's
 * end, from the lists it read; the hub drills' lists are not the sets'.
 * A retry keeps the start's table: if the lists now give another (a
 * reload changed the adds or removes), which one the pool holds is not
 * known, so serials stay off until the next stage start. */
static void note_spawned(int stage_start)
{
    static uint16_t now[2][SE_ITEM_SLOTS];
    struct entl_mem m = emem();
    uint32_t stage = rd(SE_STAGE_CURRENT), team = rd(SE_TEAM_MODE), hdr[2], next;
    int retry = !stage_start && s_spawned.entry == stage;

    if (!se_setup_lists(&m, rd(SE_PLAYERS), team, stage, rd(SE_DRILL_A), rd(SE_DRILL_B),
                        rd(SE_STAGE_INDEX), hdr)) {
        s_spawned.valid = 0;
        return;
    }
    next = se_setup_snapshot(&m, hdr, stage, team, rd(SE_SPAWN_LOCK), now);
    if (retry) {
        if (s_spawned.valid && memcmp(now, s_spawned.serial, sizeof now)) {
            s_spawned.valid = 0;
            if (s_trace)
                s_api->log(&s_mod, "trace spawned: stage %u retry with other lists, serials off"
                           " until the next start", stage);
        }
        return;
    }
    memcpy(s_spawned.serial, now, sizeof now);
    s_spawned.entry = stage;
    s_spawned.valid = 1;
    if (s_trace)
        s_api->log(&s_mod, "trace spawned: stage %u, %u serials (serial now %u)", stage, next,
                   rd(SE_ITEM_SERIAL));
}

/* The setup's serial of the record at list position p of a pool set's
 * entry, or -1 (not spawned by the last setup, another entry, or a serial
 * the game has since wrapped past). */
static int32_t spawn_serial(int set_ix, uint32_t entry, uint32_t p)
{
    int k = set_ix == SE_SET_ITEM ? 0 : set_ix == SE_SET_COLLECTIBLE ? 1 : -1;

    if (k < 0 || !s_spawned.valid || entry != s_spawned.entry || p >= SE_ITEM_SLOTS)
        return -1;
    return se_live_serial(s_spawned.serial[k][p], rd(SE_ITEM_SERIAL));
}

/* Move the live objects of every applied move in a live set (D1). */
static void fix_live(int also_twins)
{
    struct entl_mem m = emem();
    struct pd_mem pm = { mem_ptr, &m };
    size_t i;
    int en = 0, it = 0;
    int list_2p;

    if (!s_have_delta)
        return;
    list_2p = se_item_list_2p(rd(SE_PLAYERS), rd(SE_TEAM_MODE));
    for (i = 0; i < s_delta.n_rows; i++) {
        const struct pd_row *r = &s_delta.rows[i];
        const struct se_set *s;
        const struct se_copy *c;
        const struct se_mirror *k;
        uint32_t twin = 0, live_ix = r->index;
        float pos[3];
        const float *rot;
        int at = -1;

        if (r->state != PD_ST_APPLIED || r->kind != PD_MOVE || !row_live(r))
            continue;
        s = &se_sets[r->set_ix];
        k = r->set_ix == SE_SET_ITEM ? mirror_of(r->entry) : NULL;
        /* 2P spawned its items from the 2P list (D13): a record it lacks
         * has no slot there, and its index may name another one. */
        if (r->set_ix == SE_SET_ITEM && !se_item_row_acts(list_2p, k, r->index))
            continue;
        /* A list the setup left stock spawned by stock index, and both
         * slots read stock records (stock_slot1): no copy to follow. */
        c = list_2p && k && k->stock2 ? NULL : copy_of(r->set_ix, r->entry);
        if (c && (at = se_kept_pos(c, r->index)) >= 0) {
            twin = c->recs_va + (uint32_t)at * s->stride;
            live_ix = (uint32_t)at;
            /* The copy the objects point at moves with its record,
             * journalled: a move row deleted later puts it back. */
            if (also_twins) {
                if (r->has_pos)
                    pd_journal_write(&s_journal, &pm, twin + s->pos_at, r->pos, 12);
                if (r->has_rot)
                    pd_journal_write(&s_journal, &pm, twin + s->rot_at, r->rot, 12);
                /* The 2P list's copy holds the record at the same place. */
                if (k && k->copy2 && se_mirror_reaches(k, r->index)) {
                    uint32_t twin2 = entl_rd32(&m, k->copy2 + 4) + (uint32_t)at * s->stride;
                    if (r->has_pos)
                        pd_journal_write(&s_journal, &pm, twin2 + s->pos_at, r->pos, 12);
                    if (r->has_rot)
                        pd_journal_write(&s_journal, &pm, twin2 + s->rot_at, r->rot, 12);
                }
            }
        }
        {
            const uint8_t *h = entl_host(&m, r->record_va, s->stride);
            if (!h)
                continue;
            memcpy(pos, h + s->pos_at, 12);
        }
        rot = r->has_rot ? r->rot : NULL;
        if (r->set_ix == SE_SET_ENEMY)
            en += se_fix_enemies(&m, r->record_va, twin, pos, rot);
        else {
            uint32_t type = entl_rd32(&m, r->record_va) & 0xFFu;
            int32_t sn = spawn_serial(r->set_ix, r->entry, live_ix);
            int n = se_fix_items(&m, type, live_ix, sn, pos, rot);
            if (s_trace)
                s_api->log(&s_mod, "trace fix %s entry %u index %u: type %#x at %u serial %d,"
                           " %d slots", s->name, r->entry, r->index, type, live_ix, (int)sn, n);
            it += n;
        }
    }
    if (en || it)
        s_api->log(&s_mod, "moved %d live enemies and %d items", en, it);
}

static void start_restart(void)
{
    struct se_poke p[SE_SWITCH_POKES];
    int s = (int)rd(SE_STAGE_CURRENT);

    if (!safe_now()) {
        s_api->toast(&s_mod, "Stage edit: restart only while a stage plays");
        return;
    }
    poke_all(p, se_switch_pokes(s, p));
    s_restart = RS_LEAVE;
    s_restart_frames = 0;
    s_api->log(&s_mod, "restart: stage %d", s);
}

static void teleport(int quiet)
{
    if (!s_have_delta || !s_delta.has_focus) {
        if (!quiet)
            s_api->toast(&s_mod, "Stage edit: the delta has no [focus]");
        return;
    }
    if (!safe_now()) {
        if (!quiet)
            s_api->toast(&s_mod, "Stage edit: teleport only while a stage plays");
        return;
    }
    if (!player_warp(s_api, &s_mod, s_delta.focus) && !quiet)
        s_api->toast(&s_mod, "Stage edit: no player to move");
}

/* The slots the setup repointed, as the journal shows them now. */
static void note_slots(void)
{
    struct entl_mem m = emem();
    size_t k;
    int i;

    s_n_slots = 0;
    for (k = 0; k < s_journal.n && s_n_slots < MAX_SLOTS; k++) {
        uint32_t va = s_journal.e[k].va;
        if (s_journal.e[k].len != 4)
            continue;
        for (i = 0; i < SE_N_SETS; i++)
            if (va >= se_sets[i].table && va < se_sets[i].table + se_sets[i].entries * 4u)
                break;
        /* The 2P item list's slot, which mirror_2p repoints (D13). */
        if (i == SE_N_SETS && !(va >= SE_ITEM2P_TABLE
                                && va < SE_ITEM2P_TABLE + se_sets[SE_SET_ITEM].entries * 4u))
            continue;
        s_slots[s_n_slots].va = va;
        s_slots[s_n_slots].value = entl_rd32(&m, va);
        s_n_slots++;
    }
}

/* Keep the load-tier rows as the setup left them. */
static void note_setup_rows(const struct pd_delta *d, const unsigned char *was_b)
{
    size_t i, n = 0;

    free(s_setup_b);
    s_setup_b = NULL;
    s_n_setup_b = 0;
    for (i = 0; was_b && i < d->n_rows; i++)
        n += was_b[i];
    if (!n || !(s_setup_b = malloc(n * sizeof *s_setup_b)))
        return;
    for (i = 0; i < d->n_rows; i++)
        if (was_b[i])
            s_setup_b[s_n_setup_b++] = d->rows[i];
}

/* A live reload whose load rows are the setup's: those rows are in the
 * world, so they take the setup's outcome, their in-place moves go back
 * on the records and their slots point at the setup's copies again (the
 * revert gave all of it back to stock). */
static void keep_setup_rows(struct pd_delta *d, const unsigned char *was_b, struct pd_mem *pm)
{
    size_t i, k = 0;
    int j;

    for (i = 0; i < d->n_rows && k < s_n_setup_b; i++) {
        struct pd_row *r = &d->rows[i];
        const struct se_set *s;
        if (!was_b[i])
            continue;
        r->state = s_setup_b[k].state;
        memcpy(r->why, s_setup_b[k].why, sizeof r->why);
        k++;
        /* A gimmick, emitter or ambient move: pd_apply(LIVE) left it
         * pending, so its record would read stock until the next setup
         * while the status row counts it applied. The copies already
         * carry it; an uncopied entry needs it written again. */
        if (r->state != PD_ST_APPLIED || r->kind != PD_MOVE)
            continue;
        s = &se_sets[r->set_ix];
        if (r->has_pos)
            pd_journal_write(&s_journal, pm, r->record_va + s->pos_at, r->pos, 12);
        if (r->has_rot)
            pd_journal_write(&s_journal, pm, r->record_va + s->rot_at, r->rot, 12);
    }
    for (j = 0; j < s_n_slots; j++)
        pd_journal_write(&s_journal, pm, s_slots[j].va, &s_slots[j].value, 4);
}

/* was_b[i]: row i is a valid load-tier row now (before any apply). */
static unsigned char *mark_b(const struct pd_delta *d)
{
    unsigned char *b = calloc(d->n_rows ? d->n_rows : 1, 1);
    size_t i;

    if (b)
        for (i = 0; i < d->n_rows; i++)
            b[i] = (unsigned char)row_b(&d->rows[i]);
    return b;
}

static uint32_t count_item_adds(const struct pd_delta *d)
{
    uint32_t n = 0;
    size_t i;

    for (i = 0; i < d->n_rows; i++) {
        const struct pd_row *r = &d->rows[i];
        n += r->state == PD_ST_APPLIED && r->kind == PD_ADD && se_sets[r->set_ix].item_pool;
    }
    return n;
}

/* The file changed while the stage plays (D1 tier A). */
static void live_reload(void)
{
    struct entl_mem m;
    struct pd_mem pm;
    uint32_t sig;
    int stage = s_watch_stage, applied, waiting, same;
    unsigned char *was_b;
    char text[160];

    /* Everything back to stock, the slots too: pd_validate reads stock
     * tables. */
    revert_all();
    if (!load_delta(stage)) {
        if (!s_st_file) {
            s_api->log(&s_mod, "the delta is gone: stock tables");
            card("Stage edit\nfile removed: stock tables");
        }
        return;
    }
    m = emem();
    pm.ptr = mem_ptr;
    pm.ctx = &m;
    sig = sig_b(&s_delta);
    same = sig == s_sig_b;
    was_b = mark_b(&s_delta);
    plan_mirrors(&s_delta, same);
    applied = pd_apply(&s_delta, pd_sets(), SE_N_SETS, &pm, &s_arena, &s_journal,
                       PD_APPLY_LIVE);
    if (same && was_b)
        keep_setup_rows(&s_delta, was_b, &pm);
    free(was_b);
    mirror_2p(&s_delta, &pm, 0);
    fix_live(1);
    count_rows(&s_delta);
    log_refused(&s_delta);
    waiting = s_st_waiting;
    s_api->log(&s_mod, "live reload: %d applied, %d refused, %d wait for a load", applied,
               s_st_refused, waiting);
    snprintf(text, sizeof text, "Stage edit\n%d moved live, %d refused%s", applied,
             s_st_refused, waiting ? "\nrows wait for a restart" : "");
    card(text);
    if (waiting && s_delta.auto_restart)
        start_restart();
}

/* ---- the area setup (D3) -------------------------------------------------- */

void stage_edit_area_setup(int post, int stage_start)
{
    struct entl_mem m;
    struct pd_mem pm;
    unsigned char *was_b;
    uint32_t lsig;
    int stage;

    if (!s_api || !s_api->mem)
        return;
    /* Read only, and on or off: a mod turned on mid-stage moves the
     * setup's items too. */
    if (post)
        note_spawned(stage_start);
    if (!__atomic_load_n(&s_on, __ATOMIC_RELAXED)) {
        /* Off writes only to give back what on wrote. It forgets the
         * stage it watched and its file: turned on again in another
         * stage, a save of the old stage's file must not be applied
         * live to this one (se_fix_items matches by type, index and serial). */
        if (post)
            return;
        if (s_journal.n)
            revert_all();
        s_watch_stage = -1;
        drop_delta();
        s_n_copies = 0;
        s_n_mir = 0;
        s_sig_b = 0;
        note_setup_rows(&s_delta, NULL);
        if (stage_start) {
            s_arena.used = 0;
            s_have_layout = 0;
            s_tr_used = -1;
        }
        return;
    }
    if (post) {
        s_fix_after_setup = 1;
        return;
    }
    stage = (int)rd(SE_STAGE_INDEX);
    if (s_trace)
        s_api->log(&s_mod, "trace setup: stage_start %d 0xB871AC %u 0xB87168 %u mode %u",
                   stage_start, rd(SE_STAGE_INDEX), rd(SE_STAGE_CURRENT), rd(SE_PLAY_MODE));
    revert_all();
    if (stage_start) {
        /* Nothing points into the copies once a stage starts, and the
         * time records count the stage before. */
        s_arena.used = 0;
        s_n_copies = 0;
        s_have_layout = 0;
        s_tr_used = -1;
    }
    if (stage != s_watch_stage) {
        char path[1024];
        stage_path(stage, path, sizeof path);
        file_watch_init(&s_watch, path);
        s_watch_stage = stage;
    }
    s_reload = 0;
    s_st_stage = stage;
    s_st_applied = s_st_refused = s_st_waiting = 0;
    s_n_slots = 0;
    if (!load_delta(stage)) {
        if (s_have_delta)
            log_refused(&s_delta);
        s_sig_b = 0;
        s_item_adds = 0;
        s_n_copies = 0;     /* stock tables: no entry is a copy */
        s_n_mir = 0;
        note_setup_rows(&s_delta, NULL);
        return;
    }
    m = emem();
    pm.ptr = mem_ptr;
    pm.ctx = &m;
    s_sig_b = sig_b(&s_delta);
    was_b = mark_b(&s_delta);
    rail_item_adds(&s_delta);
    rail_item_tail(&s_delta);
    /* The layout: a retry with the rows the copies were laid out for
     * writes them again where they are (the checkpoint's enemies point
     * into them); other rows go after them, and those stay too. */
    lsig = sig_b(&s_delta);
    if (s_have_layout && lsig == s_layout_sig) {
        s_arena.used = s_layout_mark;
    } else {
        s_layout_mark = s_arena.used;
        s_layout_sig = lsig;
        s_have_layout = 1;
        /* New tables: the copies noted for the old ones would map a live
         * move to the wrong index (an entry no longer copied, or copied
         * with other removes). */
        s_n_copies = 0;
    }
    plan_mirrors(&s_delta, 0);
    pd_apply(&s_delta, pd_sets(), SE_N_SETS, &pm, &s_arena, &s_journal, 0);
    s_item_adds = count_item_adds(&s_delta);
    note_copies(&s_delta);
    /* After the copies (the 2P one filters the 1P one) and before the
     * slots are noted (a live reload repoints the 2P slot again). */
    mirror_2p(&s_delta, &pm, 1);
    note_slots();
    if (was_b)
        note_setup_rows(&s_delta, was_b);
    free(was_b);
    count_rows(&s_delta);
    log_refused(&s_delta);
    s_api->log(&s_mod, "stage %d: %d rows applied, %d refused (arena %u of %u bytes)", stage,
               s_st_applied, s_st_refused, s_arena.used, s_arena.size);
}

/* ---- the frame ------------------------------------------------------------ */

static void trace_records(void)
{
    struct entl_mem m = emem();
    uint8_t *now = entl_host(&m, REC_LO, REC_HI - REC_LO);
    uint32_t i, runs = 0, bytes = 0, start = 0;
    int in = 0;

    if (!now)
        return;
    if (!s_rec_snap) {
        if (!(s_rec_snap = malloc(REC_HI - REC_LO)))
            return;
        memcpy(s_rec_snap, now, REC_HI - REC_LO);
        s_rec_frame = s_frame;
        s_api->log(&s_mod, "trace records: snapshot at frame %u", s_frame);
        return;
    }
    for (i = 0; i <= REC_HI - REC_LO; i++) {
        int diff = i < REC_HI - REC_LO && now[i] != s_rec_snap[i];
        if (diff && !in) {
            start = i;
            in = 1;
        } else if (!diff && in) {
            in = 0;
            runs++;
            bytes += i - start;
            if (runs <= 8)
                s_api->log(&s_mod, "trace records: changed %#x..%#x", REC_LO + start,
                           REC_LO + i);
        }
    }
    s_api->log(&s_mod, "trace records: %u runs, %u bytes changed since frame %u", runs, bytes,
               s_rec_frame);
}

/* Which list the items came from, and every live item slot: a 2P run
 * shows its moves, removes and adds by slot. */
static void trace_items(const struct entl_mem *m)
{
    uint32_t st = rd(SE_STAGE_CURRENT), n = 0, i;
    uint32_t h1 = st < 60 ? entl_rd32(m, se_sets[SE_SET_ITEM].table + 4 * st) : 0;
    uint32_t h2 = st < 60 ? entl_rd32(m, SE_ITEM2P_TABLE + 4 * st) : 0;

    for (i = 0; i < SE_ITEM_SLOTS; i++) {
        uint32_t it = SE_ITEMS + i * SE_ITEM_SIZE;
        const uint8_t *h = entl_host(m, it, SE_ITEM_SIZE);
        if (!h || !h[SE_IT_USED])
            continue;
        n++;
        s_api->log(&s_mod,
                   "trace item slot %u: type %#x held %#x index %u serial %u pos %.2f %.2f %.2f",
                   i, h[SE_IT_TYPE], h[SE_IT_HELD], h[SE_IT_INDEX],
                   (unsigned)(h[SE_IT_SERIAL] | h[SE_IT_SERIAL + 1] << 8),
                   entl_rdf(m, it + SE_IT_POS),
                   entl_rdf(m, it + SE_IT_POS + 4),
                   entl_rdf(m, it + SE_IT_POS + 8));
    }
    s_api->log(&s_mod,
               "trace items: players %u team %u list %s, 1P %#x (%u) 2P %#x (%u), %u live slots",
               rd(SE_PLAYERS), rd(SE_TEAM_MODE),
               se_item_list_2p(rd(SE_PLAYERS), rd(SE_TEAM_MODE)) ? "2P" : "1P", h1,
               h1 ? entl_rd32(m, h1) : 0, h2, h2 ? entl_rd32(m, h2) : 0, n);
}

static void trace_frame(void)
{
    struct entl_mem m = emem();
    uint32_t frames = entl_rd32(&m, SE_TR_FRAMES);
    size_t i;

    s_api->log(&s_mod, "trace tr: frames %#x count %u used %u (budget %u)", frames,
               frames ? entl_rd32(&m, frames + SE_TR_COUNT) : 0,
               frames ? entl_rd32(&m, frames + SE_TR_USED) : 0, SE_TR_BUDGET);
    /* Probe 0.3: where a teleport lands, and whether the player stays. */
    s_api->log(&s_mod, "trace player: pos %.2f %.2f %.2f mode %u", entl_rdf(&m, ENTL_PLAYER0_POS),
               entl_rdf(&m, ENTL_PLAYER0_POS + 4), entl_rdf(&m, ENTL_PLAYER0_POS + 8),
               rd(SE_PLAY_MODE));
    for (i = 0; s_have_delta && i < s_delta.n_rows; i++) {
        const struct pd_row *r = &s_delta.rows[i];
        uint32_t objs[ENTL_MAX_NODES];
        int n, k;

        if (r->state != PD_ST_APPLIED || r->kind != PD_MOVE || r->set_ix != SE_SET_ENEMY)
            continue;
        n = entl_walk(&m, objs, ENTL_MAX_NODES);
        for (k = 0; k < n; k++) {
            uint32_t pl = entl_rd32(&m, objs[k] + ENTL_OB_PLACEMENT);
            const struct se_copy *c = copy_of(r->set_ix, r->entry);
            int at = c ? se_kept_pos(c, r->index) : -1;
            if (pl != r->record_va
                && !(at >= 0 && pl == c->recs_va + (uint32_t)at * se_sets[0].stride))
                continue;
            s_api->log(&s_mod,
                       "trace enemy line %d: obj %#x state %u pos %.2f %.2f %.2f +f0 %.2f %.2f"
                       " %.2f record %.2f %.2f %.2f",
                       r->line, objs[k], entl_rd32(&m, objs[k] + ENTL_OB_STATE),
                       entl_rdf(&m, objs[k] + ENTL_OB_POS), entl_rdf(&m, objs[k] + ENTL_OB_POS + 4),
                       entl_rdf(&m, objs[k] + ENTL_OB_POS + 8), entl_rdf(&m, objs[k] + SE_EN_F0),
                       entl_rdf(&m, objs[k] + SE_EN_F0 + 4),
                       entl_rdf(&m, objs[k] + SE_EN_F0 + 8), entl_rdf(&m, pl + 4),
                       entl_rdf(&m, pl + 8), entl_rdf(&m, pl + 12));
        }
    }
    trace_items(&m);
    trace_records();
}

static void boot_step(uint32_t scene)
{
    struct se_poke p[SE_ROUTEB_POKES];

    switch (s_boot) {
    case BOOT_TITLE:
        if (se_in_stage(scene, playing())) {
            s_boot = BOOT_NONE;     /* the player got there first */
            return;
        }
        if (!dbgm_at_press_start(scene, rd(DBGM_TITLE_PTR), rd(DBGM_STATE)))
            return;
        poke_all(p, se_routeb_pokes(s_boot_stage, p));
        s_api->log(&s_mod, "boot: stage %d from PRESS START", s_boot_stage);
        s_boot = BOOT_LOAD;
        s_boot_frames = 0;
        return;
    case BOOT_LOAD:
    case BOOT_MISSION_LOAD:
        if (++s_boot_frames > LOAD_FRAMES) {
            s_api->log(&s_mod, "boot: the stage did not start playing");
            s_api->toast(&s_mod, "Stage edit: the boot did not reach the stage");
            s_boot = BOOT_NONE;
            return;
        }
        if (!safe_now())
            return;
        if (s_boot == BOOT_LOAD && s_boot_mission == 2) {
            /* The goal state the STAGE1_2 preset writes: the game's own
             * path to mission 2. */
            XBOX_MOD_MEM32(s_api, SE_GOAL_STATE) = SE_GOAL_MISSION2;
            s_api->log(&s_mod, "boot: mission 2");
            s_boot = BOOT_MISSION_LEAVE;
            s_boot_frames = 0;
            return;
        }
        teleport(1);
        s_api->log(&s_mod, "boot: in stage %d", (int)rd(SE_STAGE_CURRENT));
        s_boot = BOOT_NONE;
        return;
    case BOOT_MISSION_LEAVE:
        if (++s_boot_frames > LEAVE_FRAMES * 3) {
            s_api->log(&s_mod, "boot: mission 2 did not start");
            s_boot = BOOT_NONE;
            return;
        }
        if (!safe_now()) {
            s_boot = BOOT_MISSION_LOAD;
            s_boot_frames = 0;
        }
        return;
    default:
        return;
    }
}

static void restart_step(void)
{
    switch (s_restart) {
    case RS_LEAVE:
        /* The switch leaves the stage scene; a load that keeps it shows
         * only as play resuming, so a long wait moves on too. */
        if (++s_restart_frames > LEAVE_FRAMES || !se_in_stage(rd(SE_SCENE), playing())) {
            s_restart = RS_LOAD;
            s_restart_frames = 0;
        }
        return;
    case RS_LOAD:
        if (++s_restart_frames > LOAD_FRAMES) {
            s_api->log(&s_mod, "restart: the stage did not start playing");
            s_restart = RS_NONE;
        } else if (safe_now()) {
            teleport(1);
            s_api->log(&s_mod, "restart: playing after %d frames", s_restart_frames);
            s_restart = RS_NONE;
        }
        return;
    default:
        return;
    }
}

static void on_frame(void *user)
{
    uint32_t scene;
    int req, i, safe;

    (void)user;
    s_frame++;
    req = __atomic_exchange_n(&s_req, 0, __ATOMIC_ACQ_REL);
    for (i = 0; i < CTL_N; i++)
        if (s_act[i] >= 0 && s_api->action_pressed(s_act[i]))
            req |= 1 << i;
    if (!s_on || !s_api->mem) {
        /* D7: off gives the tables back at the next safe frame; a load
         * under way gets them from the area setup, before its loaders. */
        if (s_api->mem && s_journal.n && safe_now())
            revert_all();
        if (req)
            s_api->toast(&s_mod, "Stage edit: turn the mod on first");
        return;
    }
    if (!s_arena.va && !s_alloc_failed) {
        /* Asked once the mod runs, so a mod left off never changes the
         * guest's memory map. */
        s_arena.va = s_api->guest_alloc(&s_mod, ARENA_SIZE, 0x1000);
        s_arena.size = s_arena.va ? ARENA_SIZE : 0;
        s_arena.used = 0;
        if (!s_arena.va) {
            s_alloc_failed = 1;
            s_api->log(&s_mod, "no guest memory for copies: adds and removes refused");
        }
    }
    if (s_card_until && s_frame >= s_card_until) {
        s_api->status(&s_mod, NULL);
        s_card_until = 0;
    }
    scene = rd(SE_SCENE);
    if (s_boot != BOOT_NONE)
        boot_step(scene);
    if (s_restart != RS_NONE)
        restart_step();
    safe = se_safe(scene, playing(), rd(SE_PLAY_MODE));
    if (s_fix_after_setup && safe) {
        /* After a retry's restore, and harmless after a start. */
        s_fix_after_setup = 0;
        fix_live(0);
        {
            struct entl_mem m = emem();
            s_tr_used = se_tr_used(&m);
            s_tr_count = s_tr_used >= 0 ? entl_rd32(&m, entl_rd32(&m, SE_TR_FRAMES) + SE_TR_COUNT)
                                        : 0;
        }
        if (s_tr_used >= 0 && SE_TR_BUDGET - (uint32_t)s_tr_used < SE_TR_ITEM_SLOT)
            s_api->toast(&s_mod, "Stage edit: the time records are nearly full (%ld of %u)",
                         s_tr_used, SE_TR_BUDGET);
        if (s_have_delta) {
            char text[160];
            snprintf(text, sizeof text, "Stage edit\n%d applied, %d refused\ntime records %ld/%u",
                     s_st_applied, s_st_refused, s_tr_used, SE_TR_BUDGET);
            card(text);
        }
        if (s_trace) {
            free(s_rec_snap);
            s_rec_snap = NULL;
            trace_frame();
        }
    }
    if (s_watch_stage >= 0 && s_frame % POLL_FRAMES == 0 && file_watch_poll(&s_watch))
        s_reload = 1;
    if (s_reload && safe && s_restart == RS_NONE) {
        s_reload = 0;
        live_reload();
    }
    if (req & (1 << CTL_REVERT)) {
        revert_all();
        drop_delta();
        s_st_applied = s_st_waiting = 0;
        s_api->toast(&s_mod, "Stage edit: reverted; restart the stage to see it stock");
    }
    if (req & (1 << CTL_TELEPORT))
        teleport(0);
    if (req & (1 << CTL_RESTART))
        start_restart();
    if (s_trace && safe && s_frame % s_trace_every == 0)
        trace_frame();
}

static void on_enable(int on, void *user)
{
    (void)user;
    if (on == s_on)
        return;
    __atomic_store_n(&s_on, on, __ATOMIC_RELAXED);
    s_restart = RS_NONE;
    if (!on) {
        s_boot = BOOT_NONE;
        s_api->status(&s_mod, NULL);
    }
    s_api->log(&s_mod, "%s", on ? "on" : "off");
}

/* ---- the rows on the mod's page (menu thread) ------------------------------ */

static void req_set(const struct enhance_item *it, const char *value)
{
    (void)value;
    __atomic_or_fetch(&s_req, (int)(intptr_t)it->user, __ATOMIC_ACQ_REL);
}

static const char *status_get(const struct enhance_item *it, char *buf, size_t n)
{
    const char *name;

    (void)it;
    if (s_api->setting(&k_desc, SET_ENABLE) == 0)
        snprintf(buf, n, "off");
    else if (s_st_stage < 0)
        snprintf(buf, n, "waiting for a stage; files in %s", s_dir);
    else if (!s_st_file)
        snprintf(buf, n, "no file for %s",
                 (name = se_stage_name(s_st_stage)) ? name : "this stage");
    else
        snprintf(buf, n, "%d applied, %d refused, %d wait; time records %ld/%u",
                 s_st_applied, s_st_refused, s_st_waiting, s_tr_used, SE_TR_BUDGET);
    return buf;
}

static const struct enhance_item k_rows[] = {
    { "mods.stage_edit.status", "Status", NULL, ENHANCE_ITEM_INFO,
      NULL, 0, 0, 0, NULL, NULL, status_get, ENHANCE_LIVE, ENHANCE_ITEM_NOSAVE,
      NULL, NULL ROW_HELP("The stage's delta: rows applied, refused and waiting for a load,"
                          " and the time records' use") },
    { "mods.stage_edit.restart_now", "Apply and restart stage", NULL, ENHANCE_ITEM_ACTION,
      NULL, 0, 0, 0, "in a stage", req_set, NULL, ENHANCE_LIVE, ENHANCE_ITEM_NOSAVE,
      NULL, (void *)(intptr_t)(1 << CTL_RESTART)
      ROW_HELP("Loads the stage again so adds, removes and prop edits show") },
    { "mods.stage_edit.teleport_now", "Teleport to focus", NULL, ENHANCE_ITEM_ACTION,
      NULL, 0, 0, 0, "in a stage", req_set, NULL, ENHANCE_LIVE, ENHANCE_ITEM_NOSAVE,
      NULL, (void *)(intptr_t)(1 << CTL_TELEPORT)
      ROW_HELP("Puts the player at the delta's [focus] point") },
    { "mods.stage_edit.revert_now", "Revert all", NULL, ENHANCE_ITEM_ACTION,
      NULL, 0, 0, 0, NULL, req_set, NULL, ENHANCE_LIVE, ENHANCE_ITEM_NOSAVE,
      NULL, (void *)(intptr_t)(1 << CTL_REVERT)
      ROW_HELP("Gives every table back as the game had it; restart to see the stock stage") },
};

static void read_trace(void)
{
    const char *v = recomp_env(RENV_STAGE_EDIT_TRACE);
    long every;

    if (!v || !*v)
        return;
    s_trace = 1;
    every = strtol(v, NULL, 10);
    if (every > 0)
        s_trace_every = (uint32_t)every * 30u;
}

static int init(const struct xbox_mod_api *api)
{
    const char *dir, *boot;
    size_t i;
    int r;

    if (api->size < offsetof(struct xbox_mod_api, status) + sizeof api->status)
        return 1;   /* no v7 status panel */
    s_api = api;
    s_on = api->setting(&k_desc, SET_ENABLE) != 0;
    for (i = 0; i < CTL_N; i++)
        s_act[i] = api->control_action(&k_desc, (uint32_t)i);
    api->cfg_bind_env("mods.stage_edit.dir", RENV_STAGE_EDIT_DIR);
    api->cfg_bind_env("mods.stage_edit.boot", RENV_STAGE_EDIT_BOOT);
    dir = api->cfg_string("mods.stage_edit.dir", "stage_edit");
    snprintf(s_dir, sizeof s_dir, "%s", dir && *dir ? dir : "stage_edit");
    boot = api->cfg_string("mods.stage_edit.boot", "");
    r = se_boot_parse(boot, &s_boot_stage, &s_boot_mission);
    if (r < 0)
        api->log(&s_mod, "boot \"%s\": not a stage (a name such as M21, or an index)", boot);
    else if (r > 0 && s_on)
        s_boot = BOOT_TITLE;
    read_trace();
    api->actions_arm("mods.stage_edit.enable");
    api->on_frame(on_frame, NULL);
    api->on_enable(on_enable, NULL);
    for (i = 0; i < sizeof k_rows / sizeof k_rows[0]; i++)
        api->menu_add(&k_rows[i]);
    if (s_on)
        api->log(&s_mod, "on: files in %s%s%s", s_dir, s_boot ? ", boot " : "",
                 s_boot ? boot : "");
    return 0;
}

static const struct xbox_mod s_mod = {
    "stage_edit", init, NULL, &k_desc, XBOX_MOD_NEED_POKE | XBOX_MOD_NEED_PLACE
};

const void *stage_edit_mod(void)
{
    return &s_mod;
}

#else /* no mod API v7 or no placement_delta: stock */

const void *stage_edit_mod(void)
{
    return NULL;
}

void stage_edit_area_setup(int post, int stage_start)
{
    (void)post, (void)stage_start;
}

#endif
