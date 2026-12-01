/*
 * stage_edit_logic.h - the stage_edit mod's guest addresses and its pure
 * rules (stage_edit.c; openspec change oc-quick-iteration), kept apart so
 * scripts/test_stage_edit.py can drive them without the game.
 *
 * The placement sets are the game's own spawn tables in main .data, one
 * u32 slot per entry (a stage index plus a layer) to a {count, records}
 * header (game.toml [[extract.placement_set]]). The mod applies a delta
 * file over them at each area setup (design D3) and moves the live objects
 * of a moved enemy, item or collectible record from on_frame (D1).
 */
#ifndef CAT_STAGE_EDIT_LOGIC_H
#define CAT_STAGE_EDIT_LOGIC_H

#include <stdint.h>
#include "ent_api_logic.h"

/* The release a delta must name: game.toml [xbe] region-version. */
#define SE_GAME             "blinx2"
#define SE_RELEASE          "7-1"

#define SE_STAGE_INDEX      0x00B871ACu     /* the stage a load starts */
#define SE_STAGE_CURRENT    0x00B87168u     /* the stage that runs */
#define SE_PLAY_MODE        0x00AE46ECu     /* 0 play; 2 switch, 4 retry, REW */
#define SE_PLAYING          0x00AE73FCu     /* set once a stage plays (checkpoint) */
/* The stage clock in frames: 1 through a 1P stage's opening, counting
 * once play starts. A 2P stage takes no checkpoint, so 0xAE73FC stays 0
 * there; the clock is its sign of play (probe gate-1p/2p). */
#define SE_HUD_TIMER        0x00AE7428u
#define SE_SCENE            0x00AE73F0u     /* the scene loop's scene, 0x80 inited */
/* The stage's scene: the one the stage switch's 0xAE7424 = 0xA names
 * (seen 0x8A all through M21 play, probe run p03). */
#define SE_SCENE_STAGE      0xAu
#define SE_PLAYERS          0x00B22E3Cu     /* players in the session */
#define SE_GOAL_STATE       0x00B8BD50u     /* 6: the goal path to mission 2 */
#define SE_GOAL_MISSION2    6u

/* The time records (sub_001A8CF0): [0xDDD198] points at the frames,
 * 0x16B0C bytes each; a frame's region count sits at +0xC and its used
 * bytes at +0x10 (the function's ebx is the frame + 8, so its +4 and +8).
 * Regions past the budget are dropped silently (design D10). */
#define SE_TR_FRAMES        0x00DDD198u
#define SE_TR_FRAME_SIZE    0x16B0Cu
#define SE_TR_COUNT         0x0Cu
#define SE_TR_USED          0x10u
#define SE_TR_BUDGET        0x16800u
#define SE_TR_ITEM_SLOT     0x6Cu           /* one item slot's region */

/* Item slots (ent_item_spawn 0x794D0): 256 of 0x6C at 0xB22E68, byte +0
 * in use, +2 the type (the record's class), +0xD the record's index in
 * its entry, pos at +0x14 and rot at +0x20. Outside team modes 3 and up
 * the spawn turns classes 0x50, 0x51, 0x53, 0x55-0x57, 0x5C and 0x5D into
 * type 0x1C (a holder) with the class at +8 (switch 0x79A88). The setup
 * writes +0xD only where sub_00092180 says the type respawns (holders of
 * 0x23, 0x53, 0x57, 0x5C, 0x5D; 0x1A-0x21 but 0x1D; 0x54, 0x73; the time
 * stones); the other slots keep 0xFF. +0xE is the low half of the spawn
 * serial 0xB2A744, which the setup's pool clear (sub_00078350) sets to 0
 * (design D15). */
#define SE_ITEMS            0x00B22E68u
#define SE_ITEM_SIZE        0x6Cu
#define SE_ITEM_SLOTS       256u
#define SE_IT_USED          0x00u
#define SE_IT_TYPE          0x02u
#define SE_IT_HELD          0x08u
#define SE_IT_INDEX         0x0Du
#define SE_IT_SERIAL        0x0Eu
#define SE_IT_HOLDER        0x1Cu
#define SE_IT_POS           0x14u
#define SE_IT_ROT           0x20u

/* A live enemy: its placement at +0x10 (ENTL_OB_PLACEMENT), pos +0x48,
 * previous pos +0x54 and rot +0x6C. +0xF0 is not a home, as the design
 * guessed: the game sets its x to 0 within two seconds of our write, and
 * a path-walking enemy (M21 enemy 0) goes back to its path whatever its
 * pos (probe run p04). The mod leaves it alone; the trace still logs it. */
#define SE_EN_PREV          0x54u
#define SE_EN_F0            0xF0u

/* The game's player calls (design D9). */
#define SE_FN_PLAYER_OBJ    0x000F1DC0u     /* ecx = index -> eax obj or 0 */
#define SE_FN_PLAYER_DETACH 0x000F4E80u     /* eax = obj: off a ride */
#define SE_FN_PLAYERS_FREEZE 0x000F1C20u    /* 2P: both stand after a warp */

/* ---- the sets and stages -------------------------------------------------- */

struct se_set {
    const char *name;
    uint32_t table, entries, stride, pos_at, rot_at;
    uint32_t cap;               /* most records an entry may hold; 0 none */
    int live;                   /* tier A: the mod moves the live object */
    int item_pool;              /* spawns into the item slots (time records) */
};

enum { SE_SET_ENEMY, SE_SET_ITEM, SE_SET_COLLECTIBLE, SE_SET_GIMMICK,
       SE_SET_EMITTER, SE_SET_EMITTER2, SE_SET_AMBIENT, SE_N_SETS };
extern const struct se_set se_sets[SE_N_SETS];

struct se_stage {
    const char *name;           /* the export's stage name, "M21" */
    int index;                  /* its placement entry, 0xB871AC */
};
#define SE_N_STAGES 21
extern const struct se_stage se_stages[SE_N_STAGES];

/* The stage's name for index, or NULL. */
const char *se_stage_name(int index);
/* A stage by name ("M21", any case) or index ("5"); -1 when unknown. */
int se_stage_index(const char *s);
/* The delta's file name for stage index: "<name>.toml", or "S<index>.toml"
 * for a stage the export does not name. */
void se_stage_file(int index, char *out, uint32_t n);

/* boot = "<stage>[:<mission>]". 1 with *stage and *mission (1 or 2) set;
 * 0 for an empty string (no boot); -1 when it does not parse. */
int se_boot_parse(const char *s, int *stage, int *mission);

/* ---- tiers and safe frames ------------------------------------------------ */

enum { SE_KIND_MOVE, SE_KIND_REMOVE, SE_KIND_ADD };     /* placement_delta's order */
enum { SE_TIER_LIVE = 1, SE_TIER_RESTART = 2 };
/* A row's tier (D1): a move in a live set is live; the rest need a load. */
int se_tier(int set_ix, int kind);

/* 1 while a stage scene runs and has played (its checkpoint flag set). */
int se_in_stage(uint32_t scene, uint32_t playing);
/* 1 on a frame where the mod may write records and live objects: a stage
 * in play mode 0 (not REW, a retry or a switch). */
int se_safe(uint32_t scene, uint32_t playing, uint32_t mode);

/* ---- the write lists ------------------------------------------------------ */

struct se_poke {
    uint32_t va, value;
};
/* Route B (D5) from PRESS START to stage s: what START, debug row 0 and
 * the stage confirm write, the title state last. */
#define SE_ROUTEB_POKES 8
int se_routeb_pokes(int stage, struct se_poke *out);
/* The stage switch (D4) to stage s, the play mode last. */
#define SE_SWITCH_POKES 5
int se_switch_pokes(int stage, struct se_poke *out);

/* ---- live objects --------------------------------------------------------- */

/* Write pos (and rot when given) on every listed enemy whose placement is
 * rec or twin (the record's copy in the mod's arena; 0 for none): pos
 * and previous pos. Returns the enemies moved. */
int se_fix_enemies(const struct entl_mem *m, uint32_t rec, uint32_t twin,
                   const float pos[3], const float *rot);
/* Write pos (and rot) on every item slot in use spawned from the record
 * at index with type: a slot of that type, or a holder of it, whose +0xD
 * is index or, with serial >= 0, whose spawn serial is serial (D15).
 * Returns the slots moved. */
int se_fix_items(const struct entl_mem *m, uint32_t type, uint32_t index, int32_t serial,
                 const float pos[3], const float *rot);
/* Whether stage_item_setup (0x784C4, 0x785E4) spawns a record of class
 * cls from the item list (collectible 0) or the collectibles: stage 0x1C
 * (M64) spawns all; elsewhere none when team mode is 2 or more or lock
 * (0xB21C9C) is set; on M14 (3) with team mode 0 the item loop spawns
 * only class 0x23. */
int se_setup_spawns(int collectible, uint32_t stage, uint32_t team, uint32_t lock, uint32_t cls);
/* The spawn serial the setup gave each record of the list at hdr (count,
 * records): from first on, one per record it spawns, SE_NO_SERIAL for the
 * others, into out[0..max). Returns the serial after the list's, where
 * the next list starts (the collectibles follow the items). A spawn into
 * a full pool fails before it takes a serial (0x7963C), so from
 * SE_ITEM_SLOTS serials on no record gets one: exact for the items, which
 * free nothing; for the collectibles, after the tail freed some, which of
 * the rest spawned is unknown, so none is named. */
#define SE_NO_SERIAL 0xFFFFu
uint32_t se_setup_serials(const struct entl_mem *m, uint32_t hdr, uint32_t stride,
                          int collectible, uint32_t stage, uint32_t team, uint32_t lock,
                          uint32_t first, uint16_t *out, uint32_t max);
/* The two lists stage_item_setup reads for stage: hdr[0] the items (the
 * 2P list in two-player co-op and VS, se_item_list_2p), hdr[1] the
 * collectibles. 0 when stage is past the tables or the setup reads the
 * hub drills' lists instead (drill_a 0xEC4CF8 set, or drill_b 0xEC4CE0
 * with the stage the load started, stage_index). */
int se_setup_lists(const struct entl_mem *m, uint32_t players, uint32_t team, uint32_t stage,
                   uint32_t drill_a, uint32_t drill_b, uint32_t stage_index, uint32_t hdr[2]);
/* The setup's serials of both lists, from 0 (its pool clear) and the
 * collectibles after the items. Returns the serial after them. */
uint32_t se_setup_snapshot(const struct entl_mem *m, const uint32_t hdr[2], uint32_t stage,
                           uint32_t team, uint32_t lock, uint16_t out[2][SE_ITEM_SLOTS]);
/* The serial to match a slot by, for a record the setup gave snap, with
 * the game's serial now at now: -1 for none, or when the serial passed
 * snap + 0xFFFF, so a later spawn may carry the same low half at +0xE. */
int32_t se_live_serial(uint16_t snap, uint32_t now);

/* An entry the arena holds a copy of: the original index of each record
 * it kept, in order. The copy's adds follow them, or with tail set they
 * sit before the last tail kept records (se_item_tail). */
#define SE_MAX_KEPT 256
struct se_copy {
    int set_ix;
    uint32_t entry;
    uint32_t recs_va;           /* the copy's first record */
    uint32_t n_kept;
    uint32_t n_adds;            /* the adds after (or among) the kept ones */
    uint32_t tail;              /* kept records moved past the adds, 0 none */
    uint16_t kept[SE_MAX_KEPT];
};
/* Where the original record orig sits in the copy, or -1 (removed). */
int se_kept_pos(const struct se_copy *c, uint32_t orig);
/* What sits at the copy's position p: the original index, -1 for an add,
 * -2 past the copy. */
int se_copy_orig(const struct se_copy *c, uint32_t p);

/* The stage tail (0x98E30, from sub_00098D80 at 0x785B5): on stages 7,
 * 12, 17, 22 and 42 the game frees the last N spawned items of the stage's list
 * when 0xADCA48 is not 1, which sub_000606F0 sets for the easy missions,
 * 2P co-op and VS. The tail is crates (types 0x53, 0x54) that only those
 * sessions get. N by item-set entry (the stage index): 7 (M23) 5,
 * 12 (M33) 5, 17 (M43) 7, 22 (M53) 8, 42 (M93) 2; 0 elsewhere. */
uint32_t se_item_tail(uint32_t entry);
/* Whether a remove of index in entry (count stock records) takes a tail
 * record: the game would then hide the record before the tail instead. */
int se_tail_remove(uint32_t entry, uint32_t count, uint32_t index);
/* A copy laid out as n_kept records then n_adds adds (recs, stride bytes
 * each): move the last t kept records past the adds, in order. 0 when
 * there is nothing to move or no memory, else 1. */
int se_tail_rotate(uint8_t *recs, uint32_t stride, uint32_t n_kept, uint32_t n_adds,
                   uint32_t t);
/* Mark copy slot x of n as noted for this apply: 1 the first time, 0 for
 * the entry's other rows (or x out of range), so its records turn once. */
int se_note_once(uint8_t *seen, uint32_t n, uint32_t x);

/* ---- the two-player item list (openspec change stage-edit-2p-items) ------- */

/* stage_item_setup (0x7845D) spawns a stage's items from 0x491D08[s]
 * instead of the item set's 0x491C18[s] when the session has two players
 * and team mode 0xB21CB4 is 0 or 1; sub_00078650 marks the item models
 * from the same pick. On 15 of the 16 stages with items the two slots hold
 * the same header; M13 (2) has its own list, the 1P list less its last
 * record (21 of 22, byte for byte). The mod mirrors the item set's rows
 * onto the 2P list: a shared slot follows the 1P slot's copy, an own list
 * that is a prefix gets the moves and a copy of its own. */
#define SE_ITEM2P_TABLE     0x00491D08u
#define SE_TEAM_MODE        0x00B21CB4u
/* stage_item_setup spawns no items or collectibles when 0xB21C9C is set
 * (outside M64), and reads the hub drill lists instead of the item set
 * when 0xEC4CF8 is set, or 0xEC4CE0 with the stage the load started. */
#define SE_SPAWN_LOCK       0x00B21C9Cu
#define SE_ITEM_SERIAL      0x00B2A744u     /* ent_item_serial */
#define SE_DRILL_A          0x00EC4CF8u
#define SE_DRILL_B          0x00EC4CE0u

/* 1 when the session spawns the 2P item list (the game's own pick). */
int se_item_list_2p(uint32_t players, uint32_t team);
/* Nonzero once the stage plays: the checkpoint flag, or with two
 * players the stage clock past its first frame. */
uint32_t se_playing(uint32_t players, uint32_t checkpoint, float clock);

enum { SE_MIR_NONE,         /* no 2P list: 2P spawns no items */
       SE_MIR_SHARED,       /* the 2P slot holds the 1P header */
       SE_MIR_PREFIX,       /* its own list, the 1P list's first n2 records */
       SE_MIR_OTHER };      /* its own list, not a prefix: left stock */
struct se_mirror {
    uint32_t entry;
    int kind;
    uint32_t hdr1, hdr2;        /* the stock headers */
    uint32_t n1, n2;            /* their counts */
    uint32_t recs1, recs2;      /* their records */
    uint32_t copy2;             /* the 2P list's copy header, 0 none */
    int stock2;                 /* the setup copied the 1P entry but left
                                 * the 2P list stock (no arena room, no
                                 * copy noted); in 2P the 1P slot then
                                 * reads the stock list too */
};
/* What entry's 2P list is, read on stock tables (the item set's stride). */
int se_mirror_plan(const struct entl_mem *m, uint32_t entry, struct se_mirror *out);
/* The 2P copy of an entry the 1P side copied (c, then n_adds adds): the
 * 1P copy's positions it keeps, in the copy's order: every kept record
 * below n2 and every add. Returns how many (at most max). A kept record's
 * 2P position is its 1P one, since kept is in ascending order. */
uint32_t se_mirror_keep(const struct se_copy *c, uint32_t n_adds, uint32_t n2,
                        uint16_t *pos, uint32_t max);
/* Whether an item-set row on index reaches the 2P list (k's kind). */
int se_mirror_reaches(const struct se_mirror *k, uint32_t index);
/* Whether a live fix-up of an item-set row on index acts in this session
 * (list_2p: it spawned the 2P list; k: the entry's mirror, NULL none).
 * In 2P a stock2 entry spawned the stock list and its 1P slot reads the
 * stock list again, so its rows act on the stock index (no copy). */
int se_item_row_acts(int list_2p, const struct se_mirror *k, uint32_t index);

/* ---- time records --------------------------------------------------------- */

/* The bytes frame 0 has registered, or -1 when the counter reads
 * implausibly (no frames yet, or past the budget). */
long se_tr_used(const struct entl_mem *m);
/* Item adds that fit in free bytes, one slot's region each. */
uint32_t se_tr_item_room(long used, uint32_t prev_item_adds);

#endif
