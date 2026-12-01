/*
 * player_warp.h - put a player at a point, standing still (openspec change
 * oc-quick-iteration D9): what the game's goal sequence does to teleport a
 * player (evt_goal_sequence), plus the motion a warp must not keep.
 *
 * player_warp_place is the write alone, for a caller that cannot run guest
 * code (walls_mod's probe). player_warp also gets the player through the
 * game's own getter and takes them off a ride first; it runs only from a
 * mod's on_frame (mod API v6 guest_call).
 */
#ifndef CAT_PLAYER_WARP_H
#define CAT_PLAYER_WARP_H

#include <stdint.h>

#define PW_PLAYERS      0x00CD2440u     /* player 0; sub_000F1DC0's stride below */
#define PW_PLAYER_SIZE  0xC30u
#define PW_POS          0xECu
#define PW_PREV         0xF8u
#define PW_STATE        0x34u   /* 0 ground, 1 jump, 2 second jump, 0x10 fall, 0x11 landing */
#define PW_VEL_Y        0x130u  /* +y is down */
#define PW_VEL_X        0x138u
#define PW_VEL_Z        0x140u

/* The bytes of a player object player_warp_place writes. */
#define PW_SPAN         (PW_VEL_Z + 4u)

/* Write pos and previous pos, zero the velocity and set the state to
 * ground at the player object obj (a guest va), in the mem_size bytes of
 * guest memory mapped at mem. A warp that kept its velocity and state
 * would carry a fall into the landing. 0, writing nothing, when
 * the object is not inside that memory (obj comes from a guest call). */
int player_warp_place(uintptr_t mem, uint32_t mem_size, uint32_t obj, const float pos[3]);

struct xbox_mod_api;
struct xbox_mod;
/* Every player of the session to pos (2P: then the game's freeze, as the
 * goal sequence does). Guest thread, from on_frame only. Returns the
 * players moved; 0 when the game has none or the API cannot call. */
int player_warp(const struct xbox_mod_api *api, const struct xbox_mod *m, const float pos[3]);

#endif
