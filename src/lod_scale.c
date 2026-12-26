/*
 * lod_scale.c - the lod mod (lod_scale.h; openspec change lod-scale).
 *
 * sub_0019A2C0 measures a character's screen radius in 640x480 units
 * whatever the render scale, so at 2x and 3x a model drops to its low
 * levels (no goggle geometry, blocky hands and feet, no shadow) as close
 * to the camera as at 480 lines. The mod rewrites thresholds 1..4
 * of the game's table at 0x450B08 (lod_table.c) so each level is reached at
 * the same size on screen as on the console.
 *
 * Threshold 0 is never written: level 0 is what the off-screen counter
 * (sub_00143F80) tests, so visibility and that logic stay the game's. The
 * game's split-screen factors scale the radius before the table and stay.
 *
 * Every write runs on the guest's thread from the mod frame (on_frame and
 * the on_enable callback both come from xbox_mod_frame), between the pad
 * poll and the frame's draws. The render scale has no change event; it is
 * read each frame (design D2).
 *
 * The detail bundle (openspec change detail-bundle): this mod is the one
 * menu entry for character detail, split-screen draw distance and the Hor+
 * side planes, which all follow render.scale and display.aspect.
 *  - Split-screen detail: with two or more views and the player above stock
 *    (scale > 1, wider than 4:3), the thresholds also take back the game's
 *    split-screen radius factor, whether the switch is on or off (D2). Still
 *    only thresholds 1..4, so level 0 and the off-screen counter see the
 *    game's own radius.
 *  - Split-screen draw distance: the hidden mod lod_far (below) hooks the
 *    draw-time model test sub_0003B2D0 on its draw-path call only and lifts
 *    the cam_far test there (D3). The split-screen sky dome is sized by
 *    cam_far and would hide what the lift draws, so the same mod scales the
 *    dome's nj_scale call (sub_0003FF50 from 0xE5A4B) out to the far limit
 *    (D3a). Both act on call arguments and return values only: cam_far,
 *    cam_far_cull, sub_0003B750 (whose culls feed the off-screen counter)
 *    and sub_0003B5C0 are not touched, so game logic sees the game's culls.
 *  - Split-screen level cap: gfx_lod_select also caps the level at 3 (4 in
 *    versus) in split screen, so the cats never reached their top models
 *    (whiskers, finer hands and feet, shadow; issue #14). lod_far's post
 *    hook on it lifts the cap by the same restore fraction (D6).
 *  - Side planes: the main view's are the sub_0003B180 wrapper's
 *    (recomp_manual.c, from lod_side_scale). The split views' are widened in
 *    the same hook, for drawing only (D4).
 * One restore fraction drives the first two, from lod_split_restore. */
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "lod_scale.h"
#include "lod_table.h"
#include "nv2a_backend_common.h"    /* nv2a_host_opts, nv2a_host_render_scale */

#if defined(RECOMP_ENV_HAVE_ENHANCE_KEYS) && defined(__has_include)
#  if __has_include("enhance_net.h")
#    include "enhance_net.h"     /* enhance_net_sim_scale, _sim_aspect */
#  endif
#  if __has_include("mod.h")
#    include "mod.h"
#    include "mod_lockstep.h"
#    if XBOX_MOD_API_VERSION >= 3
#      define LOD_MOD 1
#    endif
#  endif
#endif

/* The last aspect argument of sub_0003B180 (h/w, negated), from its
 * wrapper in recomp_manual.c: the hook widens the split views' side planes
 * only while they are the ones built. Guest thread. */
static float s_cull_arg;

void lod_note_cull_arg(float arg)
{
    s_cull_arg = arg;
}

void lod_guest_aspect(unsigned *w, unsigned *h)
{
#ifdef ENHANCE_NET_OWN_ASPECT
    enhance_net_sim_aspect(w, h);
#else
    const struct nv2a_host_opts *o = nv2a_host_opts();

    *w = o ? o->aspect_w : 0;
    *h = o ? o->aspect_h : 0;
#endif
}

#ifdef LOD_MOD

#include "enhance_menu.h"
#include "recomp_env.h"
#if XBOX_MOD_API_VERSION >= 16
#  include "recomp_hook_mod.h"
#  define LOD_FAR_MOD 1
#endif

enum { SET_ENABLE, SET_FOLLOW, SET_DISTANCE, SET_N };

static const char *const k_offon[] = { "off", "on", NULL };

static const struct xbox_mod_setting k_set[SET_N] = {
    /* name, key, env, aliases, label, help, unit, kind, live, flags,
     * def, lo, hi, step, choices */
    [SET_ENABLE] = { "enable", NULL, "RECOMP_LOD", NULL, "Detail follows resolution",
      "Characters keep their detailed models at the distance they had at 480p:"
      " goggles, gloves, boots and shadows at 2x and 3x. Follows the render"
      " scale setting, not the size drawn. Costs more draws. Above 1x on a"
      " wide screen, split screen gets single-player detail, draw distance"
      " and sky by itself, with this switch on or off; it draws more there"
      " too (about a third more draws at 2x).",
      NULL, XBOX_SET_ENUM, ENHANCE_LIVE, XBOX_SET_ENABLE, 0, 0, 0, 0, k_offon },
    [SET_FOLLOW] = { "follow_scale", NULL, "RECOMP_LOD_FOLLOW_SCALE", NULL,
      "Follow render scale",
      "Divide the detail distances by the render scale. Off: only the distance"
      " below applies.",
      NULL, XBOX_SET_BOOL, ENHANCE_LIVE, 0, 1, 0, 1, 0, NULL },
    [SET_DISTANCE] = { "distance", NULL, "RECOMP_LOD_DISTANCE", NULL, "Detail distance",
      "How far detail holds, on top of the render scale: 2 keeps it twice as far,"
      " 0.5 drops it at half the distance.",
      "x", XBOX_SET_FLOAT, ENHANCE_LIVE, 0, 1, 0.5, 4, 0.25, NULL },
};

static const struct xbox_mod_desc k_desc = {
    XBOX_MOD_DESC_VERSION, sizeof k_desc, "Detail and draw distance",
    "Character detail follows the render scale; above 1x on a wide screen,"
    " split screen draws as far as single player, far scenery included", NULL, "3",
    k_set, SET_N, NULL, 0
};

static const struct xbox_mod s_mod;
static const struct xbox_mod_api *s_api;    /* the first init's (both get one) */

/* Guest thread only (init, then the mod frame), but for the best-effort
 * restore at exit (shutdown_mod). */
static int s_on;
static struct lod_state s_state;

/* The split-screen state bundle_frame works out for the hook (guest thread
 * both): the restore fraction while split screen is on (0 otherwise), and
 * the split views' side-plane widening (0: none). */
static double s_far_restore;
static float s_split_side;
static enum lod_split_force s_force;
static struct {                     /* what the last split log line said */
    int32_t views;
    double factor, restore;
    float side;
} s_said = { -1, 0, 0, 0 };

#ifdef LOD_FAR_MOD
static const struct xbox_mod s_far_mod;
static int s_far_on;                /* lod_far inited: it runs the frame */
static int s_far_listed = -1;       /* its last api->active */
static int s_dome_on;               /* the dome slot hooked: the lift may run */
static unsigned s_dome_now;         /* views whose dome drew this frame (bits) */
static unsigned s_dome_last;        /* ... and in the last frame */
static unsigned s_dome_said;        /* the last mask logged */
static int s_cap_said;              /* the level-cap line was logged */
static int s_cap_odd;               /* a frame check failed: no more lifts */
#endif

/* Thresholds 1..4 into the table when they differ from the last write
 * (lod_step: the guards of design D5), and the log line that says so. */
static void put(const int32_t t[LOD_SCALED_N], unsigned scale, double dist, double split)
{
    volatile uint32_t *w;

    if (!s_api || !s_api->mem)
        return;
    w = (volatile uint32_t *)(s_api->mem + LOD_TABLE_VA);
    switch (lod_step(&s_state, w, t)) {
    case LOD_SAME:
    case LOD_DEAD:
        break;
    case LOD_WROTE:
        if (split < 1.0)
            s_api->log(&s_mod, "thresholds %d/%d/%d/%d/%d (scale %u, distance %g,"
                       " split x%.3f)", lod_stock[0][0], t[0], t[1], t[2], t[3],
                       scale, dist, split);
        else if (scale)
            s_api->log(&s_mod, "thresholds %d/%d/%d/%d/%d (scale %u, distance %g)",
                       lod_stock[0][0], t[0], t[1], t[2], t[3], scale, dist);
        else
            s_api->log(&s_mod, "stock thresholds back");
        break;
    case LOD_NOT_STOCK:
        s_api->log(&s_mod, "table at 0x%X is not the stock one (%d/%d/%d/%d/%d);"
                   " left alone", LOD_TABLE_VA, (int32_t)w[0], (int32_t)w[2],
                   (int32_t)w[4], (int32_t)w[6], (int32_t)w[8]);
        break;
    case LOD_FOREIGN:
        s_api->log(&s_mod, "table at 0x%X changed outside the mod (%d/%d/%d/%d);"
                   " left alone", LOD_TABLE_VA, (int32_t)w[2], (int32_t)w[4],
                   (int32_t)w[6], (int32_t)w[8]);
        break;
    }
}

static void put_stock(void)
{
    int32_t t[LOD_SCALED_N];

    lod_stock_thresholds(t);
    put(t, 0, 0.0, 1.0);
}

/* The split-screen inputs this frame: the restore fraction from the render
 * scale and display.aspect, the game's radius factor from its view count
 * and scene, and the split views' side-plane widening. Logs a change. */
static double split_inputs(unsigned scale, double *factor)
{
    unsigned aw, ah;
    int32_t views = lod_views(XBOX_MOD_MEM32(s_api, LOD_ONE_VIEW_VA),
                              XBOX_MOD_MEM32(s_api, LOD_ONE_VIEW2_VA),
                              (int32_t)XBOX_MOD_MEM32(s_api, LOD_PLAYERS_VA));
    double restore;
    float side;

    lod_guest_aspect(&aw, &ah);
    restore = lod_split_restore(scale, aw, ah, s_force);

    *factor = lod_split_factor(views, XBOX_MOD_MEM32(s_api, LOD_SCENE_VA),
                               XBOX_MOD_MEMF(s_api, LOD_SPLIT_K2_VA),
                               XBOX_MOD_MEMF(s_api, LOD_SPLIT_K34_VA));
    if (*factor >= 1.0)
        restore = 0.0;
    /* The split views' widening is part of the bundle, so it follows the
     * same gate: only above 1x and wider than 4:3, never under
     * lod_split=off (the user, 2026-12-23; design D4). */
    side = restore > 0.0 ? lod_side_scale(aw, ah) : 0.0f;
    s_far_restore = restore;
    s_split_side = side;
    if (views != s_said.views || *factor != s_said.factor || restore != s_said.restore
        || side != s_said.side) {
        if (views >= 2 || s_said.views >= 2)
            s_api->log(&s_mod, "views %d: split factor %g, restore %g (scale %u, aspect"
                       " %u:%u), split side planes x%g", (int)views, *factor, restore,
                       scale, aw, ah, side > 0.0f ? 1.0 / side : 1.0);
        s_said.views = views;
        s_said.factor = *factor;
        s_said.restore = restore;
        s_said.side = side;
    }
    return restore;
}

/* The bundle's frame (D5): the table from the switch, the scale and split
 * screen, and the state the hook reads. lod_far runs it when it is built,
 * since a hidden mod is always inited; lod's own init runs it otherwise
 * (no split-screen part then: no hook to lift the far test). */
static void bundle_frame(void *user)
{
    int32_t t[LOD_SCALED_N];
    unsigned scale, lscale = 1;
    double dist = 1.0, factor = 1.0, restore = 0.0;

    (void)user;
    /* render.scale changes live from the menu (a FLUSH item) and has no
     * event: one load a frame. It is the scale asked for; the CPU backend,
     * or D3D11 clamping a large window, may draw at less, and then the mod
     * keeps detail further out than the screen needs (design D2). */
    /* The thresholds, the split restore and the lifted cap reach game state
     * (the stored levels, the skeleton build, the hand point that aims
     * shots: detail-bundle D5, D6), so in an online session they follow the
     * session's scale, the same on both peers, and each player draws at
     * their own render.scale. Outside a session it is
     * render.scale. */
#ifdef ENHANCE_NET_SIM_SCALE
    scale = enhance_net_sim_scale();
#else
    scale = nv2a_host_render_scale();
#endif
#ifdef LOD_FAR_MOD
    if (s_far_on) {
        int doing;

        restore = split_inputs(scale, &factor);
        /* A new frame: the dome bits roll over (lod_lift_view). */
        /* Logged as the two-frame union, which stays steady even if the
         * mod frame falls between two views' passes. */
        if ((s_dome_now | s_dome_last) != s_dome_said) {
            s_dome_said = s_dome_now | s_dome_last;
            s_api->log(&s_mod, "split dome in views 0x%x", s_dome_said);
        }
        s_dome_last = s_dome_now;
        s_dome_now = 0;
        /* lod_far is listed in mods= while it changes something: split
         * screen with its cuts taken back or its side planes widened. */
        doing = restore > 0.0 || s_split_side > 0.0f;
        if (doing != s_far_listed) {
            s_api->active(&s_far_mod, doing);
            s_far_listed = doing;
        }
    }
#endif
    if (s_state.dead)
        return;
    if (!s_on && !(restore > 0.0)) {
        put_stock();    /* a no-op unless the mod wrote last */
        return;
    }
    if (s_on) {
        lscale = s_api->setting(&k_desc, SET_FOLLOW) != 0 ? scale : 1u;
        dist = s_api->setting(&k_desc, SET_DISTANCE);
    }
    lod_thresholds_split(lscale, dist, factor, restore, t);
    put(t, lscale, dist, restore > 0.0 ? pow(factor, restore) : 1.0);
}

/* The first init (lod's, or lod_far's when lod is not inited: switched off
 * with no menu to turn it on) sets the shared state. */
static void bundle_init(const struct xbox_mod_api *api)
{
    const char *e;

    if (s_api)
        return;
    s_api = api;
    lod_state_init(&s_state);
    e = recomp_env(RENV_LOD_SPLIT);
    if (e && !strcmp(e, "off"))
        s_force = LOD_SPLIT_OFF;
    else if (e && !strcmp(e, "on"))
        s_force = LOD_SPLIT_ON;
    if (s_force)
        api->log(&s_mod, "split screen forced %s (RECOMP_DEBUG=lod_split)", e);
}

static void on_enable(int on, void *user)
{
    (void)user;
    if (on == s_on)
        return;
    s_on = on;
    s_api->log(&s_mod, "%s", on ? "on" : "off");
    /* The frame that follows (this one: on_enable runs from the same
     * xbox_mod_frame, before the frame hooks) writes or restores. */
}

static int init(const struct xbox_mod_api *api)
{
    if (api->size < offsetof(struct xbox_mod_api, on_setting))
        return 1;   /* no v3 setting getter: leave the table alone */
    bundle_init(api);
    /* Inited dormant (switched off, the menu able to turn it on) or on. */
    s_on = api->setting(&k_desc, SET_ENABLE) != 0;
#ifndef LOD_FAR_MOD
    api->on_frame(bundle_frame, NULL);
#endif
    api->on_enable(on_enable, NULL);
    if (s_on)
        api->log(&s_mod, "on: follow_scale %s, distance %g",
                 api->setting(&k_desc, SET_FOLLOW) != 0 ? "true" : "false",
                 api->setting(&k_desc, SET_DISTANCE));
    return 0;
}

/* Exit: the stock table back, best effort. This can run on the exit hook's
 * thread while a mod frame is still in flight, which may then write its
 * scaled values again or log a "changed outside the mod" line; neither
 * matters, since guest memory goes with the process (and after a crash
 * nothing runs here at all). s_on is left to the guest thread. */
static void shutdown_mod(void)
{
    put_stock();
}

static const struct xbox_mod s_mod = { "lod", init, shutdown_mod, &k_desc, 0, NULL,
                                       CAT_MOD_LOCKSTEP_SAFE };

const void *lod_mod(void)
{
    return &s_mod;
}

#ifdef LOD_FAR_MOD

/* ── lod_far: the bundle's frame and its draw culls (D3, D4, D5) ────────
 *
 * sub_0003B2D0 has two callers: sub_0003B5C0 (0x3B70C, return 0x3B711),
 * which composes each model's world x view for nj_draw_model and the
 * skinned draw, and sub_0003B750 (0x3B7DD), whose culls the update phase
 * stores at +0x2B4 for the off-screen counter. Only the first is changed,
 * so only what is drawn changes.
 *
 * A hidden mod, so it is inited and runs whatever the lod switch says: its
 * own switch is render.scale and display.aspect. It runs the bundle's frame
 * (which leaves the table stock unless split screen or the lod switch asks
 * otherwise) and the hook; with neither part needed, or on another call,
 * the game's body runs. */

/* The four side-plane normals, the split views' x planes widened by w: a
 * plane through the eye holding the frame's edge (hx, 0, zf) has the normal
 * (zf, 0, -hx) up to sign and length, so widening the edge to w * hx scales
 * the z component by w before it is made unit again. */
static void planes_widened(const float in[12], float w, float out[12])
{
    int i;

    memcpy(out, in, 12 * sizeof(float));
    for (i = 0; i < 2; i++) {
        double x = in[3 * i], z = (double)in[3 * i + 2] * w;
        double n = sqrt(x * x + z * z);

        if (n > 0.0) {
            out[3 * i] = (float)(x / n);
            out[3 * i + 2] = (float)(z / n);
        }
    }
}

static void far_pre(struct xbox_mod_call *c, void *user)
{
    const struct xbox_mod_api *a = s_api;
    double restore = s_far_restore, far_limit;
    float w = s_split_side, arg = s_cull_arg, p[3], planes[12], r;
    int far_on, lift, widen;

    (void)user;
    if (XBOX_MOD_MEM32(a, c->esp) != LOD_CULL_DRAW_RET)
        return;
    far_on = XBOX_MOD_MEM32(a, LOD_FAR_CULL_VA) != 0;
    /* Only in views that show the dome (D3a): on interiors the lift would
     * only draw what lies behind walls. */
    lift = s_dome_on && restore > 0.0 && far_on
           && lod_lift_view(XBOX_MOD_MEM32(a, LOD_VIEW_VA), s_dome_last, s_dome_now);
    /* The split views' build passes h/w 240/640 (-0.375); the main view's
     * -0.75 and a square target's -1 keep their planes. */
    widen = w > 0.0f && arg < -0.37125f && arg > -0.37875f;
    if (!lift && !widen)
        return;
    memcpy(p, (const void *)(a->mem + c->ecx), sizeof p);
    r = XBOX_MOD_ARGF(a, c, 0);
    if (lift)
        far_limit = lod_far_limit(XBOX_MOD_MEMF(a, LOD_FAR_VA),
                                  XBOX_MOD_MEMF(a, LOD_PROJ_FAR_VA), restore);
    else
        far_limit = far_on ? XBOX_MOD_MEMF(a, LOD_FAR_VA) : -1.0;
    memcpy(planes, (const void *)(a->mem + LOD_PLANES_VA), sizeof planes);
    if (widen)
        planes_widened(planes, 1.0f / w, planes);
    c->eax = (uint32_t)lod_cull_test(p, r, XBOX_MOD_MEMF(a, LOD_NEAR_VA), far_limit, planes);
    c->skip = 1;
}

/* The split-screen dome: sub_000E58D0 scales the dome model by cam_far
 * times two constants on x and z (y stays 1), so at 400 it occludes every
 * model the lift lets through. Its nj_scale call gets those two arguments
 * scaled to the far limit; the argument slots are the caller's pushes, read
 * by this call alone. Same gate as the lift. */
static void dome_pre(struct xbox_mod_call *c, void *user)
{
    const struct xbox_mod_api *a = s_api;
    double k;

    (void)user;
    if (XBOX_MOD_MEM32(a, c->esp) != LOD_DOME_RET || !(s_far_restore > 0.0)
        || !XBOX_MOD_MEM32(a, LOD_FAR_CULL_VA))
        return;
    s_dome_now |= 1u << (XBOX_MOD_MEM32(a, LOD_VIEW_VA) & 3u);
    k = lod_dome_scale(XBOX_MOD_MEMF(a, LOD_FAR_VA), XBOX_MOD_MEMF(a, LOD_PROJ_FAR_VA),
                       s_far_restore);
    if (k > 1.0) {
        XBOX_MOD_ARGF(a, c, 0) = (float)(XBOX_MOD_ARGF(a, c, 0) * k);
        XBOX_MOD_ARGF(a, c, 2) = (float)(XBOX_MOD_ARGF(a, c, 2) * k);
    }
}

/* The split-screen level cap (D6): gfx_lod_select caps the level at 3 (4
 * in versus) in scene 10 with two to four views, after the table, so the
 * thresholds alone never reach levels 4 and 5. With the bundle on, the
 * post hook looks the level up again from the radius the game measured
 * (still in its frame, below the return address) and the table as it is
 * now, under the lifted cap, and returns that when it is higher. It first
 * redoes the game's own lookup under the game's cap and stops lifting for
 * the run on a mismatch; that only catches a slot holding less than the
 * cap's threshold, so the real guard on the frame layout is the gen test
 * (scripts/test_lod_scale.py) that pins the function's frame lines. Only
 * levels the cap held (3 or 4) are raised, so level 0, the one the
 * off-screen counter tests, is the game's. The level goes on into the
 * entity's +0x2B4 as before (the highest of the frame's calls). */
static void level_post(struct xbox_mod_call *c, void *user)
{
    const struct xbox_mod_api *a = s_api;
    double restore = s_far_restore;
    int32_t table[LOD_TABLE_N][2];
    int cap, lifted, game, want, i;
    float r;

    (void)user;
    if (!(restore > 0.0) || s_cap_odd)
        return;
    /* The count gfx_lod_select itself reads, not the frame's: other passes
     * set it to 1 for their own draws, and then the game applied no cap. */
    cap = lod_split_cap((int32_t)XBOX_MOD_MEM32(a, LOD_VIEWS_VA),
                        XBOX_MOD_MEM32(a, LOD_SCENE_VA),
                        XBOX_MOD_MEM32(a, LOD_TEAM_VA),
                        (int32_t)XBOX_MOD_MEM32(a, LOD_CAP_SEL_VA));
    if ((int32_t)c->eax != cap)
        return;     /* below the cap, or no cap: the game's level stands */
    lifted = lod_lifted_cap(cap, restore);
    if (lifted <= cap)
        return;
    r = XBOX_MOD_MEMF(a, lod_radius_slot(c->esp));
    for (i = 0; i < LOD_TABLE_N; i++) {
        table[i][0] = (int32_t)XBOX_MOD_MEM32(a, LOD_TABLE_VA + 8u * (uint32_t)i);
        table[i][1] = (int32_t)XBOX_MOD_MEM32(a, LOD_TABLE_VA + 8u * (uint32_t)i + 4u);
    }
    game = lod_level(table, r, cap);
    if (game != (int32_t)c->eax) {
        s_cap_odd = 1;
        a->log(&s_mod, "split level cap: radius %g gives level %d, the game said %d;"
               " cap left as the game has it", (double)r, game, (int)c->eax);
        return;
    }
    want = lod_level(table, r, lifted);
    if (want <= cap)
        return;
    c->eax = (uint32_t)want;
    if (!s_cap_said) {
        s_cap_said = 1;
        a->log(&s_mod, "split level cap %d lifted to %d (restore %g)", cap, lifted, restore);
    }
}

static int far_init(const struct xbox_mod_api *api)
{
    if (api->size < offsetof(struct xbox_mod_api, hud_table))
        return 1;   /* no hook API: the game's culls stay */
    bundle_init(api);
    api->on_frame(bundle_frame, NULL);
    /* Without the slot (game.toml [mods]) the frame still serves the lod
     * switch, and split screen stays the game's. */
    if (!api->hook(LOD_CULL_VA, far_pre, NULL, XBOX_MOD_HOOK_MAY_SKIP, NULL)) {
        api->log(&s_far_mod, "no hook on 0x%X: split screen stays stock", LOD_CULL_VA);
        return 0;
    }
    /* Without the dome's slot the lift would draw behind the dome for
     * nothing: keep the draw cull's far test as stock then (D3a). */
    s_dome_on = api->hook(LOD_SCALE_VA, dome_pre, NULL, 0, NULL) != 0;
    if (!s_dome_on)
        api->log(&s_far_mod, "no hook on 0x%X: split-screen draw distance stays stock",
                 LOD_SCALE_VA);
    /* Without this slot split screen keeps the game's level cap (D6). */
    if (!api->hook(LOD_SELECT_VA, NULL, level_post, 0, NULL))
        api->log(&s_far_mod, "no hook on 0x%X: split-screen detail stays capped",
                 LOD_SELECT_VA);
    api->active(&s_far_mod, 0);
    s_far_listed = 0;
    s_far_on = 1;
    return 0;
}

static const struct xbox_mod s_far_mod = { "lod_far", far_init, shutdown_mod, NULL, 0, NULL,
                                           XBOX_MOD_HIDDEN | CAT_MOD_LOCKSTEP_SAFE };

const void *lod_far_mod(void)
{
    return &s_far_mod;
}

#else /* no mod API v16: no hidden part */

const void *lod_far_mod(void)
{
    return NULL;
}

#endif

#else /* no mod API v3: stock */

const void *lod_mod(void)
{
    return NULL;
}

const void *lod_far_mod(void)
{
    return NULL;
}

#endif
