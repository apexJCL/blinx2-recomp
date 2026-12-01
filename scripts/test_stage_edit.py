#!/usr/bin/env python3
"""Tests for the stage_edit mod (mods."stage_edit.*", openspec change
oc-quick-iteration).

Compiles a driver against src/stage_edit_logic.c and src/ent_api_logic.c
and checks the rules: the placement sets and stage names agree with
game.toml, the boot string parses, a row's tier, the safe frame, the Route B
and stage switch write lists (the state or play mode last), the live
fix-ups on a fake guest memory, the copy's kept indices and the time
records' room. Then checks the keys: each setting has a CONFIG env row and
a docs/env.md row, the descriptor names it, and the golden check knows the
switch's stock value.

  python3 scripts/test_stage_edit.py
  uv run pytest scripts/test_stage_edit.py

The C tests skip when no C compiler is on PATH.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile

import pytest
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
SRC = os.path.join(ROOT, "src")

# env row -> the key its row names
ENV = {
    "RECOMP_STAGE_EDIT": "mods.stage_edit.enable",
    "RECOMP_STAGE_EDIT_DIR": "mods.stage_edit.dir",
    "RECOMP_STAGE_EDIT_BOOT": "mods.stage_edit.boot",
}

# "sets" and "stages" print the tables; "b <text>" se_boot_parse ("-" is
# empty); "i <name>" se_stage_index; "n <index>" se_stage_file; "t <set>
# <kind>" se_tier; "z <scene> <playing> <mode>" se_safe; "r <stage>" and
# "w <stage>" the write lists; "e" and "m" the live fix-ups on a fake
# memory, "h" se_fix_items on holders and serials, "sp <collectible>
# <stage> <team> <lock> <class>" se_setup_spawns and "ss <collectible>
# <stage> <team>" se_setup_serials on a fake list, "sl <players> <team>
# <stage> <drill_a> <drill_b> <stage_index>" se_setup_lists, "sn <items>
# <collectibles>" se_setup_snapshot, "ls <snap> <now>" se_live_serial;
# "k" se_kept_pos; "p <players> <team>" se_item_list_2p; "x
# <kind>" se_mirror_plan on a fake pair of lists (shared, prefix, other,
# none, longer), "y <n2>" se_mirror_keep ("Y" with a tail of 1) and "a
# <list_2p> <kind|-> <stock2> <index>" se_item_row_acts on an M13-shaped
# mirror (n2 21); "kt" se_kept_pos and se_copy_orig on a copy with a tail,
# "T <entry>" se_item_tail, "R <entry> <count> <index>" se_tail_remove,
# "S <kept> <adds> <t>" se_tail_rotate on one-byte records, "O" se_note_once;
# "q <used> <prev>" se_tr_item_room and "u <frames ptr> <used>" se_tr_used.
DRIVER = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stage_edit_logic.h"

static uint8_t g_mem[0x01000000];

static struct entl_mem mem(void)
{
    struct entl_mem m;
    memset(&m, 0, sizeof m);
    m.base = g_mem;
    m.size = sizeof g_mem;
    return m;
}

static void w32(uint32_t va, uint32_t v) { memcpy(g_mem + va, &v, 4); }
static void wf3(uint32_t va, float a, float b, float c)
{
    float v[3] = { a, b, c };
    memcpy(g_mem + va, v, 12);
}
static float rf(uint32_t va) { float f; memcpy(&f, g_mem + va, 4); return f; }

int main(void)
{
    char cmd[16], arg[64];
    while (scanf("%15s", cmd) == 1) {
        if (!strcmp(cmd, "sets")) {
            int i;
            for (i = 0; i < SE_N_SETS; i++) {
                const struct se_set *s = &se_sets[i];
                printf("%s %u %u %u %u %u %u %d %d\n", s->name, s->table, s->entries, s->stride,
                       s->pos_at, s->rot_at, s->cap, s->live, s->item_pool);
            }
            printf("end\n");
        } else if (!strcmp(cmd, "stages")) {
            int i;
            for (i = 0; i < SE_N_STAGES; i++)
                printf("%s %d\n", se_stages[i].name, se_stages[i].index);
            printf("end\n");
        } else if (!strcmp(cmd, "b")) {
            int st, mi, r;
            scanf("%63s", arg);
            r = se_boot_parse(strcmp(arg, "-") ? arg : "", &st, &mi);
            printf("%d %d %d\n", r, st, mi);
        } else if (!strcmp(cmd, "i")) {
            scanf("%63s", arg);
            printf("%d\n", se_stage_index(arg));
        } else if (!strcmp(cmd, "n")) {
            int ix;
            char out[32];
            scanf("%d", &ix);
            se_stage_file(ix, out, sizeof out);
            printf("%s\n", out);
        } else if (!strcmp(cmd, "t")) {
            int s, k;
            scanf("%d %d", &s, &k);
            printf("%d\n", se_tier(s, k));
        } else if (!strcmp(cmd, "z")) {
            unsigned sc, pl, mo;
            scanf("%x %u %u", &sc, &pl, &mo);
            printf("%d %d\n", se_in_stage(sc, pl), se_safe(sc, pl, mo));
        } else if (!strcmp(cmd, "r") || !strcmp(cmd, "w")) {
            struct se_poke p[16];
            int s, n, i;
            scanf("%d", &s);
            n = cmd[0] == 'r' ? se_routeb_pokes(s, p) : se_switch_pokes(s, p);
            for (i = 0; i < n; i++)
                printf("%s%X=%X", i ? " " : "", p[i].va, p[i].value);
            printf("\n");
        } else if (!strcmp(cmd, "e")) {
            /* Three listed enemies: two from the record, one from its twin
             * copy, and one from another record. */
            struct entl_mem m = mem();
            const uint32_t objs[4] = { 0x200000, 0x201000, 0x202000, 0x203000 };
            const uint32_t pl[4] = { 0x451900, 0x451900, 0x800000, 0x451A00 };
            float pos[3] = { 1, 2, 3 }, rot[3] = { 0, 1.5f, 0 };
            int i, n;
            memset(g_mem, 0, sizeof g_mem);
            /* The list's nodes: +4 the next node, +8 the object. */
            w32(ENTL_LIST, 0x300000);
            for (i = 0; i < 4; i++) {
                uint32_t node = 0x300000 + (uint32_t)i * 0x10;
                w32(node + 4, i < 3 ? node + 0x10 : 0);
                w32(node + 8, objs[i]);
                w32(objs[i] + ENTL_OB_PLACEMENT, pl[i]);
                wf3(objs[i] + ENTL_OB_POS, 9, 9, 9);
            }
            n = se_fix_enemies(&m, 0x451900, 0x800000, pos, rot);
            printf("%d", n);
            for (i = 0; i < 4; i++)
                printf(" %g/%g/%g/%g", rf(objs[i] + ENTL_OB_POS), rf(objs[i] + SE_EN_PREV + 4),
                       rf(objs[i] + SE_EN_F0 + 8), rf(objs[i] + ENTL_OB_ROT + 4));
            printf("\n");
        } else if (!strcmp(cmd, "m")) {
            /* Slots: 0 type 3 index 2 in use, 1 the same but free, 2 type 3
             * index 1, 3 type 4 index 2. */
            struct entl_mem m = mem();
            float pos[3] = { 5, 6, 7 };
            uint8_t *s;
            int i, n;
            memset(g_mem, 0, sizeof g_mem);
            for (i = 0; i < 4; i++) {
                s = g_mem + SE_ITEMS + i * SE_ITEM_SIZE;
                s[SE_IT_USED] = i != 1;
                s[SE_IT_TYPE] = i == 3 ? 4 : 3;
                s[SE_IT_INDEX] = i == 2 ? 1 : 2;
            }
            n = se_fix_items(&m, 3, 2, -1, pos, NULL);
            printf("%d", n);
            for (i = 0; i < 4; i++)
                printf(" %g", rf(SE_ITEMS + i * SE_ITEM_SIZE + SE_IT_POS + 4));
            printf("\n");
        } else if (!strcmp(cmd, "h")) {
            /* Holders and serials (D15), for a record of class 0x57 at
             * index 2 and one of 0x1D at index 3 with serial 7. Slots:
             * 0 holder of 0x57 index 2, 1 holder of 0x53 index 2, 2 type
             * 0x1D index 0xFF serial 7, 3 the same but serial 8, 4 type
             * 0x1D serial 7 but free, 5 holder of 0x1D serial 7. */
            struct entl_mem m = mem();
            float pos[3] = { 5, 6, 7 };
            static const uint8_t ty[6] = { 0x1C, 0x1C, 0x1D, 0x1D, 0x1D, 0x1C };
            static const uint8_t he[6] = { 0x57, 0x53, 0, 0, 0, 0x1D };
            static const uint8_t ix[6] = { 2, 2, 0xFF, 0xFF, 0xFF, 0xFF };
            static const uint16_t sn[6] = { 0, 1, 7, 8, 7, 7 };
            uint8_t *s;
            int i, a, b, c;
            memset(g_mem, 0, sizeof g_mem);
            for (i = 0; i < 6; i++) {
                s = g_mem + SE_ITEMS + i * SE_ITEM_SIZE;
                s[SE_IT_USED] = i != 4;
                s[SE_IT_TYPE] = ty[i];
                s[SE_IT_HELD] = he[i];
                s[SE_IT_INDEX] = ix[i];
                memcpy(s + SE_IT_SERIAL, &sn[i], 2);
            }
            a = se_fix_items(&m, 0x57, 2, -1, pos, NULL);
            b = se_fix_items(&m, 0x1D, 3, -1, pos, NULL);
            c = se_fix_items(&m, 0x1D, 3, 7, pos, NULL);
            printf("%d %d %d", a, b, c);
            for (i = 0; i < 6; i++)
                printf(" %g", rf(SE_ITEMS + i * SE_ITEM_SIZE + SE_IT_POS + 4));
            printf("\n");
        } else if (!strcmp(cmd, "sp")) {
            unsigned col, stage, team, lock, cls;
            scanf("%u %u %u %u %x", &col, &stage, &team, &lock, &cls);
            printf("%d\n", se_setup_spawns((int)col, stage, team, lock, cls));
        } else if (!strcmp(cmd, "sl")) {
            /* Header tables with 0x1000 + stage (1P items), 0x2000 +
             * stage (2P items), 0x3000 + stage (collectibles). */
            struct entl_mem m = mem();
            unsigned pl, team, stage, da, db, si;
            uint32_t hdr[2];
            int i, r;
            scanf("%u %u %u %u %u %u", &pl, &team, &stage, &da, &db, &si);
            memset(g_mem, 0, 0x01000000);
            for (i = 0; i < 60; i++) {
                w32(0x00491C18u + i * 4, 0x1000 + i);
                w32(SE_ITEM2P_TABLE + i * 4, 0x2000 + i);
                w32(0x00491DF8u + i * 4, 0x3000 + i);
            }
            r = se_setup_lists(&m, pl, team, stage, da, db, si, hdr);
            printf("%d %#x %#x\n", r, hdr[0], hdr[1]);
        } else if (!strcmp(cmd, "sn")) {
            /* ni items and nc collectibles, all spawned (stage 2, team
             * 0): the serials of the first and last few of each (the
             * last item out holds, 255, when ni is past it). */
            struct entl_mem m = mem();
            static uint16_t out[2][SE_ITEM_SLOTS];
            uint32_t hdr[2] = { 0x1000, 0x2000 }, next;
            unsigned ni, nc, i;
            scanf("%u %u", &ni, &nc);
            memset(g_mem, 0, 0x100000);
            w32(0x1000, ni);
            w32(0x1004, 0x10000);
            w32(0x2000, nc);
            w32(0x2004, 0x40000);
            for (i = 0; i < ni; i++)
                w32(0x10000 + i * 0x28, 0x1A);
            for (i = 0; i < nc; i++)
                w32(0x40000 + i * 0x28, 0x2A);
            next = se_setup_snapshot(&m, hdr, 2, 0, 0, out);
            printf("%d %d %d %d %d %d %u\n", out[0][0] == SE_NO_SERIAL ? -1 : out[0][0],
                   ni ? (out[0][ni > SE_ITEM_SLOTS ? SE_ITEM_SLOTS - 1 : ni - 1] == SE_NO_SERIAL
                             ? -1 : out[0][ni > SE_ITEM_SLOTS ? SE_ITEM_SLOTS - 1 : ni - 1]) : -2,
                   out[1][0] == SE_NO_SERIAL ? -1 : out[1][0],
                   out[1][5] == SE_NO_SERIAL ? -1 : out[1][5],
                   out[1][6] == SE_NO_SERIAL ? -1 : out[1][6],
                   nc ? (out[1][nc - 1] == SE_NO_SERIAL ? -1 : out[1][nc - 1]) : -2, next);
        } else if (!strcmp(cmd, "ls")) {
            unsigned snap, now;
            scanf("%x %x", &snap, &now);
            printf("%d\n", se_live_serial((uint16_t)snap, now));
        } else if (!strcmp(cmd, "ss")) {
            /* A list of classes 0x1A 0x23 0x1D 0x23 0x57 at 0x1000, read
             * into 4 serials from 10. */
            struct entl_mem m = mem();
            static const uint32_t cls[5] = { 0x1A, 0x23, 0x1D, 0x23, 0x57 };
            unsigned col, stage, team;
            uint16_t out[4];
            uint32_t next;
            int i;
            scanf("%u %u %u", &col, &stage, &team);
            memset(g_mem, 0, 0x2000);
            w32(0x1000, 5);
            w32(0x1004, 0x1100);
            for (i = 0; i < 5; i++)
                w32(0x1100 + i * 0x28, cls[i]);
            next = se_setup_serials(&m, 0x1000, 0x28, (int)col, stage, team, 0, 10, out, 4);
            for (i = 0; i < 4; i++)
                printf("%d ", out[i] == SE_NO_SERIAL ? -1 : out[i]);
            printf("%u\n", next);
        } else if (!strcmp(cmd, "k")) {
            struct se_copy c;
            memset(&c, 0, sizeof c);
            c.n_kept = 3;
            c.kept[0] = 0, c.kept[1] = 2, c.kept[2] = 3;
            printf("%d %d %d %d\n", se_kept_pos(&c, 0), se_kept_pos(&c, 1), se_kept_pos(&c, 2),
                   se_kept_pos(&c, 3));
        } else if (!strcmp(cmd, "p")) {
            unsigned players, team;
            scanf("%u %u", &players, &team);
            printf("%d\n", se_item_list_2p(players, team));
        } else if (!strcmp(cmd, "g")) {
            unsigned players, flag;
            float clock;
            scanf("%u %u %f", &players, &flag, &clock);
            printf("%u\n", se_playing(players, flag, clock));
        } else if (!strcmp(cmd, "x")) {
            /* Entry 2: the 1P header 0x100000 (3 records at 0x100100),
             * the 2P one per case at 0x110000 (records at 0x110100). */
            struct entl_mem m = mem();
            struct se_mirror o;
            const uint32_t t1 = se_sets[SE_SET_ITEM].table + 8, t2 = SE_ITEM2P_TABLE + 8;
            uint32_t i, n2 = 2;
            scanf("%63s", arg);
            memset(g_mem, 0, sizeof g_mem);
            w32(t1, 0x100000);
            w32(0x100000, 3);
            w32(0x100004, 0x100100);
            for (i = 0; i < 3 * 0x28; i++)
                g_mem[0x100100 + i] = (uint8_t)(i * 7 + 1);
            if (!strcmp(arg, "shared"))
                w32(t2, 0x100000);
            else if (strcmp(arg, "none")) {
                if (!strcmp(arg, "longer"))
                    n2 = 4;
                w32(t2, 0x110000);
                w32(0x110000, n2);
                w32(0x110004, 0x110100);
                memcpy(g_mem + 0x110100, g_mem + 0x100100, 3 * 0x28);
                if (!strcmp(arg, "other"))
                    g_mem[0x110100 + 0x28 + 5] ^= 1;
            }
            se_mirror_plan(&m, 2, &o);
            printf("%d %u %u %d %d %d\n", o.kind, o.n1, o.n2, se_mirror_reaches(&o, 0),
                   se_mirror_reaches(&o, 1), se_mirror_reaches(&o, 2));
        } else if (!strcmp(cmd, "a")) {
            struct se_mirror o;
            int list_2p, stock2;
            unsigned index;
            scanf("%d %63s %d %u", &list_2p, arg, &stock2, &index);
            memset(&o, 0, sizeof o);
            o.kind = atoi(arg);
            o.n2 = 21;
            o.stock2 = stock2;
            printf("%d\n", se_item_row_acts(list_2p, strcmp(arg, "-") ? &o : NULL, index));
        } else if (!strcmp(cmd, "kt")) {
            /* Kept 0-2 and 4-7 of 8 (3 removed), 2 adds before a tail of 3. */
            struct se_copy c;
            unsigned i;
            memset(&c, 0, sizeof c);
            c.n_kept = 7, c.n_adds = 2, c.tail = 3;
            for (i = 0; i < 7; i++)
                c.kept[i] = (uint16_t)(i < 3 ? i : i + 1);
            for (i = 0; i < 8; i++)
                printf("%s%d", i ? " " : "", se_kept_pos(&c, i));
            printf(" |");
            for (i = 0; i < 10; i++)
                printf(" %d", se_copy_orig(&c, i));
            printf("\n");
        } else if (!strcmp(cmd, "T")) {
            unsigned e;
            scanf("%u", &e);
            printf("%u\n", se_item_tail(e));
        } else if (!strcmp(cmd, "S")) {
            /* Kept records are 0, 1, ...; adds are 100, 101, ... */
            uint8_t recs[64];
            unsigned k, a, t, i;
            int ok;
            scanf("%u %u %u", &k, &a, &t);
            for (i = 0; i < k + a; i++)
                recs[i] = (uint8_t)(i < k ? i : 100 + i - k);
            ok = se_tail_rotate(recs, 1, k, a, t);
            printf("%d", ok);
            for (i = 0; i < k + a; i++)
                printf(" %u", recs[i]);
            printf("\n");
        } else if (!strcmp(cmd, "O")) {
            /* An apply's rows on copy slots 0, 2, 0, 1, 2, then 5 of 4. */
            static const unsigned xs[] = { 0, 2, 0, 1, 2, 5 };
            uint8_t seen[4] = { 0 };
            unsigned i;
            for (i = 0; i < 6; i++)
                printf("%s%d", i ? " " : "", se_note_once(seen, 4, xs[i]));
            printf("\n");
        } else if (!strcmp(cmd, "R")) {
            unsigned e, count, index;
            scanf("%u %u %u", &e, &count, &index);
            printf("%d\n", se_tail_remove(e, count, index));
        } else if (!strcmp(cmd, "y") || !strcmp(cmd, "Y")) {
            /* A copy that kept records 0, 1, 3 and 21 of 22, plus 2 adds;
             * "Y" with the adds before the last kept record (tail 1). */
            struct se_copy c;
            uint16_t pos[16];
            unsigned n2, n, i;
            int tail = !strcmp(cmd, "Y");
            scanf("%u", &n2);
            memset(&c, 0, sizeof c);
            c.n_kept = 4;
            c.tail = (uint32_t)tail;
            c.kept[0] = 0, c.kept[1] = 1, c.kept[2] = 3, c.kept[3] = 21;
            n = se_mirror_keep(&c, 2, n2, pos, 16);
            for (i = 0; i < n; i++)
                printf("%s%u", i ? " " : "", pos[i]);
            printf("\n");
        } else if (!strcmp(cmd, "q")) {
            long used;
            unsigned prev;
            scanf("%ld %u", &used, &prev);
            printf("%u\n", se_tr_item_room(used, prev));
        } else if (!strcmp(cmd, "u")) {
            struct entl_mem m = mem();
            unsigned fr, used;
            scanf("%x %u", &fr, &used);
            memset(g_mem, 0, sizeof g_mem);
            w32(SE_TR_FRAMES, fr);
            if (fr)
                w32(fr + SE_TR_USED, used);
            printf("%ld\n", se_tr_used(&m));
        }
        fflush(stdout);
    }
    return 0;
}
"""


@pytest.fixture(scope="module")
def drv():
    cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
    if not cc:
        pytest.skip("no C compiler")
    d = tempfile.mkdtemp()
    c = os.path.join(d, "drv.c")
    exe = os.path.join(d, "drv")
    with open(c, "w") as f:
        f.write(DRIVER)
    subprocess.run(
        [
            cc,
            "-std=c11",
            "-Wall",
            "-Werror",
            "-I",
            SRC,
            c,
            os.path.join(SRC, "stage_edit_logic.c"),
            os.path.join(SRC, "ent_api_logic.c"),
            "-o",
            exe,
        ],
        check=True,
    )

    def run(cmds):
        out = subprocess.run(
            [exe], input="\n".join(cmds) + "\n", capture_output=True, text=True, check=True
        )
        return out.stdout.split("\n")[:-1]

    yield run
    shutil.rmtree(d)


def _game():
    with open(os.path.join(ROOT, "game.toml"), "rb") as f:
        return tomllib.load(f)


def _read(*p):
    with open(os.path.join(ROOT, *p), encoding="utf-8") as f:
        return f.read()


def test_sets_match_game_toml(drv):
    rows = drv(["sets"])[:-1]
    sets = _game()["extract"]["placement_set"]
    assert len(rows) == len(sets)
    for row, s in zip(rows, sets):
        name, table, entries, stride, pos_at, rot_at, cap, live, pool = row.split()
        assert name == s["name"]
        assert int(table) == s["table"], name
        assert int(stride) == s["stride"], name
        assert int(pos_at) == s["pos_at"] and int(rot_at) == s["rot_at"], name
        # The caps reach game.toml with the CLI that reads them;
        # until then the CLI pin rejects the keys, so only compare them
        # once they are there.
        if "cap" in s:
            assert int(cap) == s["cap"], name
            assert int(pool) == (s.get("cap_pool") == "item"), name
        assert int(entries) == 60
        # D1: only the sets whose live objects the mod can move are live.
        assert int(live) == (name in ("enemy", "item", "collectible")), name


def test_stages_match_game_toml(drv):
    rows = [r.split() for r in drv(["stages"])[:-1]]
    want = [(s["name"], s["placements"]) for s in _game()["extract"]["stage"]]
    assert [(n, int(i)) for n, i in rows] == want


def test_boot_parses_names_indices_and_missions(drv):
    out = drv(["b M21", "b m21:2", "b 5:1", "b -", "b M21:3", "b X99", "b 60", "b M111"])
    assert out == ["1 5 1", "1 5 2", "1 5 1", "0 -1 1", "-1 -1 1", "-1 -1 1", "-1 -1 1", "1 50 1"]


def test_stage_names_and_files(drv):
    assert drv(["i M21", "i m121", "i 7", "i M2"]) == ["5", "55", "7", "-1"]
    assert drv(["n 5", "n 50", "n 6"]) == ["M21.toml", "M111.toml", "S6.toml"]


def test_tiers(drv):
    # sets: enemy 0, item 1, collectible 2, gimmick 3, ambient 6; kinds:
    # move 0, remove 1, add 2.
    out = drv(["t 0 0", "t 1 0", "t 2 0", "t 3 0", "t 6 0", "t 0 1", "t 1 2", "t 9 0"])
    assert out == ["1", "1", "1", "2", "2", "2", "2", "2"]


def test_safe_frames(drv):
    out = drv(["z 8A 1 0", "z 8A 1 2", "z 8A 0 0", "z A 1 0", "z 84 1 0", "z 8A 1 4"])
    assert out == ["1 1", "1 0", "0 0", "0 0", "0 0", "1 0"]


def test_routeb_writes_the_title_state_last(drv):
    (out,) = drv(["r 5"])
    pokes = out.split()
    assert "B871AC=5" in pokes and "AE7424=A" in pokes
    assert pokes[-1] == "5EB620=13"
    assert pokes[0] == "B22E3C=1"


def test_switch_writes_the_play_mode_last(drv):
    (out,) = drv(["w 7"])
    assert out.split() == ["B871AC=7", "AE7424=A", "EC4CF8=0", "EC4CE0=0", "AE46EC=2"]


def test_fix_enemies_moves_the_record_and_twin_ones(drv):
    (out,) = drv(["e"])
    n, *objs = out.split()
    assert n == "3"
    assert objs[:3] == ["1/2/0/1.5"] * 3
    assert objs[3] == "9/0/0/0"


def test_fix_items_moves_only_matching_slots(drv):
    assert drv(["m"]) == ["1 6 0 0 0"]


def test_fix_items_follows_holders_and_serials(drv):
    # A holder of the record's class matches by index; a class the setup
    # gives no index (0x1D) matches only by the setup's serial, and a free
    # slot never.
    assert drv(["h"]) == ["1 0 2 6 0 6 0 0 6"]


def test_setup_spawns_is_the_games_rule(drv):
    # stage_item_setup 0x784C4 (items) and 0x785E4 (collectibles).
    cases = [
        "sp 0 2 0 0 57",  # M13 1P
        "sp 0 2 1 0 57",  # team mode 1 (2P co-op)
        "sp 0 2 2 0 57",  # team mode 2: none
        "sp 0 2 0 1 57",  # 0xB21C9C set: none
        "sp 0 28 3 1 57",  # M64 spawns all
        "sp 0 3 0 0 57",  # M14, team mode 0: class 0x23 only
        "sp 0 3 0 0 23",
        "sp 0 3 1 0 57",  # M14 in team mode 1: all
        "sp 1 3 0 0 2a",  # the collectibles have no M14 rule
        "sp 1 2 2 0 2a",
        "sp 0 3 0 1 23",  # the lock goes before M14's class rule
        "sp 1 28 0 1 2a",  # M64 spawns its collectibles under the lock too
    ]
    assert drv(cases) == ["1", "1", "0", "0", "1", "0", "1", "1", "1", "0", "0", "1"]


def test_setup_serials_count_the_spawned_records(drv):
    # One serial per spawned record, in order, from the first given; the
    # return is past the whole list, records beyond out included.
    assert drv(["ss 0 2 0", "ss 0 3 0", "ss 0 2 2"]) == [
        "10 11 12 13 15",
        "-1 10 -1 11 12",
        "-1 -1 -1 -1 10",
    ]


def test_setup_lists_follow_the_setups_pick(drv):
    assert drv(
        [
            "sl 1 0 7 0 0 7",  # 1P
            "sl 2 0 2 0 0 2",  # 2P co-op: the 2P list
            "sl 2 1 2 0 0 2",  # Tom Tom: the 2P list
            "sl 2 2 2 0 0 2",  # team mode 2 reads the 1P list
            "sl 1 0 2 1 0 2",  # drill flag A: the hub drills' lists
            "sl 1 0 2 0 1 2",  # drill flag B on the stage the load started
            "sl 1 0 2 0 1 5",  # drill flag B on another stage
            "sl 1 0 59 0 0 59",
            "sl 1 0 60 0 0 60",  # past the tables
        ]
    ) == [
        "1 0x1007 0x3007",
        "1 0x2002 0x3002",
        "1 0x2002 0x3002",
        "1 0x1002 0x3002",
        "0 0 0",
        "0 0 0",
        "1 0x1002 0x3002",
        "1 0x103b 0x303b",
        "0 0 0",
    ]


def test_setup_snapshot_carries_the_serial_and_stops_at_a_full_pool(drv):
    # Items first from 0, the collectibles after them. A spawn into a full
    # pool fails before it takes a serial, so from 256 on no record has one.
    assert drv(["sn 3 7", "sn 0 7", "sn 250 10", "sn 300 7"]) == [
        "0 2 3 8 9 9 10",
        "-1 -2 0 5 6 6 7",
        "0 249 250 255 -1 -1 256",
        "0 255 -1 -1 -1 -1 256",
    ]


def test_live_serial_refuses_a_wrapped_serial(drv):
    # +0xE keeps the serial's low half: once the game's serial passed
    # snap + 0xFFFF, a later spawn may carry the same value.
    assert drv(["ls 5 5a", "ls 5 10004", "ls 5 10005", "ls ffff 0"]) == ["5", "5", "-1", "-1"]


def test_kept_positions(drv):
    assert drv(["k"]) == ["0 -1 1 2"]


def test_2p_item_list_is_the_games_pick(drv):
    # stage_item_setup 0x7845D: two players and team mode 0 or 1.
    assert drv(["p 1 0", "p 2 0", "p 2 1", "p 2 2", "p 2 3"]) == ["0", "1", "1", "0", "0"]


def test_play_gate_reads_the_clock_with_two_players(drv):
    # 1P: the checkpoint flag alone (the clock runs on a retry's restore).
    # 2P: no checkpoint; the clock leaves 1 when play starts (probe gate-2p).
    out = drv(["g 1 0 500", "g 1 1 1", "g 2 0 1", "g 2 0 0", "g 2 0 7", "g 2 1 0"])
    assert out == ["0", "1", "0", "0", "1", "1"]


def test_mirror_plan(drv):
    # kind: 0 none, 1 shared, 2 prefix, 3 other; then n1 n2 and whether
    # rows on index 0, 1 and 2 reach the 2P list.
    out = drv(["x shared", "x prefix", "x other", "x none", "x longer"])
    assert out == [
        "1 0 0 1 1 1",
        "2 3 2 1 1 0",
        "3 3 2 0 0 0",
        "0 0 0 0 0 0",
        "3 3 4 0 0 0",
    ]


def test_mirror_keep_drops_records_past_the_2p_list(drv):
    # M13: the 2P list is records 0-20 of 22; the copy kept 0, 1, 3, 21
    # and added two at positions 4 and 5.
    assert drv(["y 21", "y 22", "y 2"]) == ["0 1 2 4 5", "0 1 2 3 4 5", "0 1 4 5"]


def test_mirror_keep_follows_the_tail_order(drv):
    # Tail 1: the copy is 0, 1, 3, the two adds, then 21 at position 5.
    assert drv(["Y 21", "Y 22"]) == ["0 1 2 3 4", "0 1 2 3 4 5"]


def test_kept_positions_with_a_tail(drv):
    # Kept 0-2 and 4-7, the adds at 4 and 5, the tail (5, 6, 7) last.
    assert drv(["kt"]) == ["0 1 2 -1 3 6 7 8 | 0 1 2 4 -1 -1 5 6 7 -2"]


def test_item_tail_is_the_games_switch(drv):
    # sub_00098D80: M23 7, M33 12, M43 17, M53 22, M93 42; none on M21 (5),
    # M13 (2), the entries next to the five, or 27, 32 and 37 (M63, M73,
    # M83: also third stages, but outside the switch).
    out = drv([f"T {e}" for e in (7, 12, 17, 22, 42, 5, 2, 6, 8, 27, 32, 37, 43)])
    assert out == ["5", "5", "7", "8", "2"] + ["0"] * 8


def test_tail_rotate_puts_the_adds_before_the_tail(drv):
    # 5 kept, 2 adds, tail 2: 0 1 2 | adds | 3 4. Nothing moves with no
    # adds, no tail, or fewer kept records than the tail.
    out = drv(["S 5 2 2", "S 5 0 2", "S 5 2 0", "S 1 2 2", "S 3 3 3"])
    assert out == [
        "1 0 1 2 100 101 3 4",
        "0 0 1 2 3 4",
        "0 0 1 2 3 4 100 101",
        "0 0 100 101",
        "1 100 101 102 0 1 2",
    ]


def test_note_once_per_apply(drv):
    # An entry's other rows in one apply do not turn its records again.
    assert drv(["O"]) == ["1 1 0 1 0 0"]


def test_tail_remove(drv):
    # M23: 28 records, the last 5 (23-27) are the tail; M21 has none.
    out = drv(["R 7 28 22", "R 7 28 23", "R 7 28 27", "R 7 28 28", "R 5 30 29", "R 42 1 0"])
    assert out == ["0", "1", "1", "0", "0", "1"]


def test_doc_names_the_tail():
    with open(os.path.join(ROOT, "docs", "mods", "stage_edit.md")) as f:
        doc = f.read()
    assert "0x98E30" in doc
    assert "Testing in two-player" in doc


def test_item_row_acts_on_the_2p_list(drv):
    # 1P: every row, whatever the mirror. 2P: a prefix row below n2, a
    # shared one, not past n2, not with no mirror; a list the setup left
    # stock (stock2) acts too, on the stock index (N-a).
    out = drv(
        [
            "a 0 - 0 5",
            "a 0 2 1 5",
            "a 1 2 0 5",
            "a 1 2 0 21",
            "a 1 1 0 30",
            "a 1 - 0 5",
            "a 1 2 1 5",
            "a 1 1 1 5",
        ]
    )
    assert out == ["1", "1", "1", "0", "1", "0", "1", "1"]


def test_doc_names_the_2p_list():
    with open(os.path.join(ROOT, "docs", "mods", "stage_edit.md")) as f:
        doc = f.read()
    assert "0x491D08" in doc
    assert "M13" in doc


def test_time_record_room(drv):
    budget, slot = 0x16800, 0x6C
    out = drv(["q -1 0", f"q {budget} 0", f"q {budget} 2", f"q {budget - slot * 3 - 1} 0"])
    assert out == ["0", "0", "2", "3"]


def test_time_record_counter_plausibility(drv):
    assert drv(["u 0 100", "u 300000 0", "u 300000 89650", "u 300000 99999999"]) == [
        "-1",
        "-1",
        "89650",
        "-1",
    ]


def test_env_rows_are_config_tier():
    text = _read("src", "env", "recomp_env_game.h")
    for env, key in ENV.items():
        m = re.search(r'X\(\w+,\s*CONFIG,\s*"' + env + r'",\s*NULL,\s*"([^"]*)"', text)
        assert m, f"{env}: no CONFIG row in recomp_env_game.h"
        assert key in m.group(1), f"{env}: its row does not name {key}"
    assert re.search(r'X\(STAGE_EDIT_TRACE,\s*DEBUG,\s*"stage_edit_trace"', text)


def test_env_doc_has_every_key():
    doc = _read("docs", "env.md")
    for env, key in ENV.items():
        assert f"| `{env}` | `{env}`" in doc, f"{env}: no docs/env.md row"
        name = key.split(".", 1)[1]
        assert f'`mods."{name}"`' in doc, f"{key}: not in docs/env.md"
    assert "| (none) | `stage_edit_trace` |" in doc
    assert "RECOMP_STAGE_EDIT*" in doc.split("\n## ", 1)[0], "the intro does not list the keys"


def test_descriptor_and_config_bindings():
    text = _read("src", "stage_edit.c")
    m = re.search(r'\{ "enable", NULL, "RECOMP_STAGE_EDIT".*?\}', text, re.S)
    assert m and "XBOX_SET_ENUM" in m.group(0) and "XBOX_SET_ENABLE" in m.group(0)
    assert 'cfg_bind_env("mods.stage_edit.dir", RENV_STAGE_EDIT_DIR)' in text
    assert 'cfg_bind_env("mods.stage_edit.boot", RENV_STAGE_EDIT_BOOT)' in text
    assert '"stage_edit", init, NULL, &k_desc' in text
    assert "getenv" not in text


def test_registered_and_wrapped():
    assert "stage_edit_mod()" in _read("src", "main.c")
    wrapper = _read("src", "recomp_manual.c")
    body = wrapper[wrapper.index("void sub_000606F0(void)") :]
    body = body[: body.index("\n}\n")]
    order = [
        body.index("ent_api_area_setup(0"),
        body.index("stage_edit_area_setup(0"),
        body.index("RECOMP_ABI_CALL(0x000606F0u"),
        body.index("stage_edit_area_setup(1"),
        body.index("ent_api_area_setup(1"),
    ]
    assert order == sorted(order)
    cmake = _read("CMakeLists.txt")
    for f in ("player_warp.c", "stage_edit_logic.c", "stage_edit.c"):
        assert f"src/{f}" in cmake


def test_golden_knows_the_stock_value():
    stock = _game()["golden"]["enhance_stock"]
    assert stock.get("mods.stage_edit.enable") == "off"


def test_default_config_documents_the_keys():
    text = _read("packaging", "config.default.toml")
    for key in ("stage_edit.enable", "stage_edit.dir", "stage_edit.boot"):
        assert f'# "{key}"' in text, key


def test_release_matches_game_toml():
    xbe = _game()["xbe"]
    text = _read("src", "stage_edit_logic.h")
    rel = re.search(r'#define SE_RELEASE\s+"([^"]+)"', text).group(1)
    assert rel == f"{xbe['region']}-{xbe['version']}"


if __name__ == "__main__":
    sys.exit(pytest.main([__file__, "-q"]))
