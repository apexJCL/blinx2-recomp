/*
 * player_warp.c - see player_warp.h.
 */
#include "player_warp.h"

#include <string.h>

int player_warp_place(uintptr_t mem, uint32_t mem_size, uint32_t obj, const float pos[3])
{
    uint8_t *p;
    const float zero = 0.0f;
    const uint32_t ground = 0;

    if (!mem || obj > mem_size || mem_size - obj < PW_SPAN)
        return 0;
    p = (uint8_t *)mem + obj;

    memcpy(p + PW_POS, pos, 12);
    memcpy(p + PW_PREV, pos, 12);
    memcpy(p + PW_VEL_Y, &zero, 4);
    memcpy(p + PW_VEL_X, &zero, 4);
    memcpy(p + PW_VEL_Z, &zero, 4);
    memcpy(p + PW_STATE, &ground, 4);
    return 1;
}

#if defined(RECOMP_ENV_HAVE_ENHANCE_KEYS) && defined(__has_include)
#  if __has_include("mod.h")
#    include "mod.h"
#    if XBOX_MOD_API_VERSION >= 6
#      define PLAYER_WARP_CALLS 1
#    endif
#  endif
#endif

#ifdef PLAYER_WARP_CALLS

#include <stddef.h>
#include <xbox/xboxrecomp.h>     /* g_xbox_total_ram */
#include "stage_edit_logic.h"

int player_warp(const struct xbox_mod_api *api, const struct xbox_mod *m, const float pos[3])
{
    struct xbox_guest_args a;
    uint32_t n, i, obj;
    int moved = 0;

    if (!api->mem || api->size < offsetof(struct xbox_mod_api, guest_call) + sizeof api->guest_call)
        return 0;
    n = XBOX_MOD_MEM32(api, SE_PLAYERS);
    if (n < 1 || n > 4)
        n = 1;
    for (i = 0; i < n; i++) {
        memset(&a, 0, sizeof a);
        a.ecx = i;
        obj = 0;
        if (!api->guest_call(SE_FN_PLAYER_OBJ, &a, &obj) || !obj)
            continue;
        memset(&a, 0, sizeof a);
        a.eax = obj;
        if (obj > (uint32_t)g_xbox_total_ram || (uint32_t)g_xbox_total_ram - obj < PW_SPAN)
            continue;   /* not a player in main RAM: nothing to detach or move */
        api->guest_call(SE_FN_PLAYER_DETACH, &a, NULL);
        moved += player_warp_place(api->mem, (uint32_t)g_xbox_total_ram, obj, pos);
    }
    if (moved > 1) {
        memset(&a, 0, sizeof a);
        api->guest_call(SE_FN_PLAYERS_FREEZE, &a, NULL);
    }
    if (moved)
        api->log(m, "warp: %d player%s to %.2f %.2f %.2f", moved, moved > 1 ? "s" : "",
                 pos[0], pos[1], pos[2]);
    return moved;
}

#else

int player_warp(const struct xbox_mod_api *api, const struct xbox_mod *m, const float pos[3])
{
    (void)api, (void)m, (void)pos;
    return 0;
}

#endif
