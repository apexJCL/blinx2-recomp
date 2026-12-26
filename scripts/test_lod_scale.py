#!/usr/bin/env python3
"""Tests for the lod mod (mods."lod.*", openspec changes lod-scale and
detail-bundle).

Compiles a driver against src/lod_table.c and checks the threshold maths
(stock at 1x, the spike's 2x and 3x tables, the distance factor, follow_scale
off, the floor of 1, non-decreasing output), the stock-table check and the
table guard over a simulated table (the first write, a foreign change, the
restore, no write when nothing changed), and the detail bundle's split-screen
maths (the view count, the restore fraction, the game's split factor, the
split thresholds, the side-plane factor, the far limit and the draw cull
test against the game's rule). Then checks the keys: each setting has a CONFIG env row and a docs/env.md row, the
descriptor names them, and the golden check knows the switch's stock value.

  python3 scripts/test_lod_scale.py
  uv run pytest scripts/test_lod_scale.py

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

STOCK = [(8, 0), (24, 1), (48, 2), (80, 3), (160, 4)]

# setting name -> (env row, kind in the descriptor)
SETTINGS = {
    "enable": ("RECOMP_LOD", "XBOX_SET_ENUM"),
    "follow_scale": ("RECOMP_LOD_FOLLOW_SCALE", "XBOX_SET_BOOL"),
    "distance": ("RECOMP_LOD_DISTANCE", "XBOX_SET_FLOAT"),
}

# "t <scale> <distance>" prints thresholds 1..4; "s <ten ints>" prints the
# stock check. The state machine runs over a simulated table: "i" resets the
# state and the table to stock, "W <scale> <distance>" steps to that scale
# (the mod on), "o" steps to stock (the mod off), "p <word> <value>" pokes a
# table word as another writer would; each step prints its result and the
# ten table words.
DRIVER = r"""
#include <stdio.h>
#include <string.h>
#include "lod_table.h"

static volatile uint32_t table[2 * LOD_TABLE_N];
static struct lod_state st;

static void step(const int32_t want[LOD_SCALED_N])
{
    int i, r = (int)lod_step(&st, table, want);

    printf("%d", r);
    for (i = 0; i < 2 * LOD_TABLE_N; i++)
        printf(" %d", (int32_t)table[i]);
    printf("\n");
}

int main(void)
{
    char cmd[8];
    while (scanf("%7s", cmd) == 1) {
        if (!strcmp(cmd, "i")) {
            int i;
            for (i = 0; i < LOD_TABLE_N; i++) {
                table[2 * i] = (uint32_t)lod_stock[i][0];
                table[2 * i + 1] = (uint32_t)lod_stock[i][1];
            }
            lod_state_init(&st);
            printf("ok\n");
        } else if (!strcmp(cmd, "W")) {
            unsigned s;
            double d;
            int32_t t[LOD_SCALED_N];
            scanf("%u %lf", &s, &d);
            lod_thresholds(s, d, t);
            step(t);
        } else if (!strcmp(cmd, "o")) {
            int32_t t[LOD_SCALED_N];
            lod_stock_thresholds(t);
            step(t);
        } else if (!strcmp(cmd, "p")) {
            int i, v;
            scanf("%d %d", &i, &v);
            table[i] = (uint32_t)v;
            printf("ok\n");
        } else if (!strcmp(cmd, "t")) {
            unsigned s;
            double d;
            int32_t t[LOD_SCALED_N];
            scanf("%u %lf", &s, &d);
            lod_thresholds(s, d, t);
            printf("%d %d %d %d\n", t[0], t[1], t[2], t[3]);
        } else if (!strcmp(cmd, "v")) {
            unsigned a, b;
            int p;
            scanf("%u %u %d", &a, &b, &p);
            printf("%d\n", (int)lod_views(a, b, p));
        } else if (!strcmp(cmd, "r")) {
            unsigned sc, aw, ah;
            int f;
            scanf("%u %u %u %d", &sc, &aw, &ah, &f);
            printf("%.6f\n", lod_split_restore(sc, aw, ah, (enum lod_split_force)f));
        } else if (!strcmp(cmd, "f")) {
            int v;
            unsigned scene;
            float k2, k34;
            scanf("%d %u %f %f", &v, &scene, &k2, &k34);
            printf("%.6f\n", lod_split_factor(v, scene, k2, k34));
        } else if (!strcmp(cmd, "x")) {
            unsigned sc;
            double d, f, r;
            int32_t t[LOD_SCALED_N];
            scanf("%u %lf %lf %lf", &sc, &d, &f, &r);
            lod_thresholds_split(sc, d, f, r, t);
            printf("%d %d %d %d\n", t[0], t[1], t[2], t[3]);
        } else if (!strcmp(cmd, "a")) {
            unsigned aw, ah;
            scanf("%u %u", &aw, &ah);
            printf("%.6f\n", lod_side_scale(aw, ah));
        } else if (!strcmp(cmd, "l")) {
            double cf, pf, r;
            scanf("%lf %lf %lf", &cf, &pf, &r);
            printf("%.6f\n", lod_far_limit(cf, pf, r));
        } else if (!strcmp(cmd, "d")) {
            double cf, pf, r;
            scanf("%lf %lf %lf", &cf, &pf, &r);
            printf("%.6f\n", lod_dome_scale(cf, pf, r));
        } else if (!strcmp(cmd, "v2")) {
            unsigned v, last, now;
            scanf("%u %u %u", &v, &last, &now);
            printf("%d\n", lod_lift_view(v, last, now));
        } else if (!strcmp(cmd, "c")) {
            float p[3], r, nz, pl[12];
            double fl;
            int i;
            scanf("%f %f %f %f %f %lf", &p[0], &p[1], &p[2], &r, &nz, &fl);
            for (i = 0; i < 12; i++)
                scanf("%f", &pl[i]);
            printf("%d\n", lod_cull_test(p, r, nz, fl, pl));
        } else if (!strcmp(cmd, "k")) {
            int v, sel;
            unsigned scene, team;
            scanf("%d %u %u %d", &v, &scene, &team, &sel);
            printf("%d\n", lod_split_cap(v, scene, team, sel));
        } else if (!strcmp(cmd, "L")) {
            int32_t w[LOD_TABLE_N][2];
            float rad;
            int cap, i;
            for (i = 0; i < LOD_TABLE_N; i++)
                scanf("%d %d", &w[i][0], &w[i][1]);
            scanf("%f %d", &rad, &cap);
            printf("%d\n", lod_level(w, rad, cap));
        } else if (!strcmp(cmd, "u")) {
            int cap;
            double r;
            scanf("%d %lf", &cap, &r);
            printf("%d\n", lod_lifted_cap(cap, r));
        } else if (!strcmp(cmd, "e")) {
            unsigned e;
            scanf("%x", &e);
            printf("%x\n", lod_radius_slot(e));
        } else if (!strcmp(cmd, "s")) {
            int32_t w[LOD_TABLE_N][2];
            int i;
            for (i = 0; i < LOD_TABLE_N; i++)
                scanf("%d %d", &w[i][0], &w[i][1]);
            printf("%d\n", lod_table_is_stock(w));
        }
        fflush(stdout);
    }
    return 0;
}
"""


def _cc():
    return shutil.which("clang") or shutil.which("gcc") or shutil.which("cc")


def _run(lines):
    """Run the driver over the command lines; one output line each."""
    if not _cc():
        pytest.skip("no C compiler")
    with tempfile.TemporaryDirectory() as d:
        c, exe = os.path.join(d, "t.c"), os.path.join(d, "t")
        with open(c, "w") as f:
            f.write(DRIVER)
        subprocess.run(
            [
                _cc(),
                "-std=c11",
                "-Wall",
                "-Werror",
                "-Wno-unused-result",
                "-I",
                SRC,
                "-o",
                exe,
                c,
                os.path.join(SRC, "lod_table.c"),
                "-lm",
            ],
            check=True,
        )
        out = subprocess.run(
            [exe], input="\n".join(lines) + "\n", check=True, capture_output=True, text=True
        ).stdout
    return out.splitlines()


def _t(scale, dist):
    return [int(x) for x in _run([f"t {scale} {dist}"])[0].split()]


# ---- thresholds ----------------------------------------------------------------


def test_one_x_is_stock():
    assert _t(1, 1.0) == [24, 48, 80, 160]


def test_spike_tables():
    # The values the tracker item poked and measured (+27% at 2x, +35% at 3x).
    assert _t(2, 1.0) == [12, 24, 40, 80]
    assert _t(3, 1.0) == [8, 16, 27, 53]
    assert _t(4, 1.0) == [6, 12, 20, 40]


def test_distance_multiplies_the_scale():
    assert _t(1, 2.0) == _t(2, 1.0)
    assert _t(2, 0.5) == [24, 48, 80, 160]
    assert _t(1, 0.5) == [48, 96, 160, 320]
    assert _t(2, 1.5) == _t(3, 1.0)


def test_bad_inputs_are_stock():
    # scale 0 and a non-positive or NaN distance count as 1.
    assert _t(0, 1.0) == [24, 48, 80, 160]
    assert _t(1, 0.0) == [24, 48, 80, 160]
    assert _t(1, -2.0) == [24, 48, 80, 160]
    assert _t(1, "nan") == [24, 48, 80, 160]


def test_floor_and_order():
    lines = [f"t {s} {d}" for s in (1, 2, 3, 4) for d in (0.5, 1, 2.25, 4)]
    lines.append("t 4 1000")
    for line in _run(lines):
        t = [int(x) for x in line.split()]
        assert min(t) >= 1, line
        assert t == sorted(t), line
    assert _t(4, 1000) == [1, 1, 1, 1]


def test_stock_check():
    flat = " ".join(f"{a} {b}" for a, b in STOCK)
    out = _run(
        [
            "s " + flat,
            "s " + flat.replace("24 1", "12 1"),
            "s " + flat.replace("160 4", "160 5"),
            "s " + flat.replace("8 0", "9 0", 1),
        ]
    )
    assert out == ["1", "0", "0", "0"]


# ---- the state machine (design D5) ------------------------------------------------

SAME, WROTE, DEAD, NOT_STOCK, FOREIGN = range(5)
STOCK_WORDS = [w for pair in STOCK for w in pair]


def _steps(cmds):
    """Run "i" then cmds; (result, words) for each step, None for a poke."""
    out = []
    for line in _run(["i"] + cmds)[1:]:
        if line == "ok":
            out.append(None)
            continue
        v = [int(x) for x in line.split()]
        out.append((v[0], v[1:]))
    return out


def _with(t):
    """The stock table words with thresholds 1..4 set to t."""
    w = list(STOCK_WORDS)
    for i, x in enumerate(t):
        w[2 * (i + 1)] = x
    return w


def test_off_never_writes():
    for r, w in _steps(["o", "o"]):
        assert (r, w) == (SAME, STOCK_WORDS)


def test_one_x_writes_nothing():
    assert _steps(["W 1 1"]) == [(SAME, STOCK_WORDS)]


def test_on_writes_once_then_holds():
    s = _steps(["W 2 1", "W 2 1", "W 2 1"])
    assert s[0] == (WROTE, _with([12, 24, 40, 80]))
    assert s[1:] == [(SAME, _with([12, 24, 40, 80]))] * 2


def test_scale_change_writes_once():
    s = _steps(["W 2 1", "W 3 1", "W 3 1"])
    assert [r for r, _ in s] == [WROTE, WROTE, SAME]
    assert s[2][1] == _with([8, 16, 27, 53])


def test_off_restores_stock():
    s = _steps(["W 3 1", "o", "o", "W 2 1"])
    assert [r for r, _ in s] == [WROTE, WROTE, SAME, WROTE]
    assert s[1][1] == STOCK_WORDS
    assert s[3][1] == _with([12, 24, 40, 80])


def test_threshold_0_and_levels_never_written():
    for _, w in _steps(["W 4 4", "W 1 0.5", "o"]):
        assert w[0] == 8
        assert w[1::2] == [0, 1, 2, 3, 4]


def test_not_stock_first_is_dead():
    # Another writer (a patch, a poke) got there first: never written,
    # restore included.
    s = _steps(["p 2 30", "W 2 1", "o", "W 3 1"])
    poked = _with([30, 48, 80, 160])
    assert s[1] == (NOT_STOCK, poked)
    assert s[2:] == [(DEAD, poked)] * 2


def test_not_stock_level_word_is_dead():
    s = _steps(["p 9 5", "W 2 1"])
    assert s[1][0] == NOT_STOCK
    assert s[1][1][2] == 24


def test_foreign_change_stops_without_restore():
    s = _steps(["W 2 1", "p 4 50", "W 3 1", "o"])
    left = _with([12, 50, 40, 80])
    assert s[0][0] == WROTE
    assert s[2] == (FOREIGN, left)
    assert s[3] == (DEAD, left)


def test_foreign_change_to_stock_is_still_foreign():
    # Even stock values put back by someone else end the mod's hold.
    s = _steps(["W 2 1", "p 2 24", "p 4 48", "p 6 80", "p 8 160", "W 3 1"])
    assert s[-1] == (FOREIGN, STOCK_WORDS)


# ---- keys ------------------------------------------------------------------------


def _read(*p):
    with open(os.path.join(ROOT, *p), encoding="utf-8") as f:
        return f.read()


def test_table_matches_the_c_source():
    text = _read("src", "lod_table.c")
    pairs = [(int(a), int(b)) for a, b in re.findall(r"\{ (\d+), (\d+) \}", text)]
    assert pairs == STOCK
    assert "0x450B08u" in _read("src", "lod_table.h")


def test_env_rows_are_config_tier():
    text = _read("src", "env", "recomp_env_game.h")
    for name, (env, _) in SETTINGS.items():
        m = re.search(r'X\(\w+,\s*CONFIG,\s*"' + env + r'",\s*NULL,\s*"([^"]*)"', text)
        assert m, f"{env}: no CONFIG row in recomp_env_game.h"
        assert f"mods.lod.{name}" in m.group(1), f"{env}: its row does not name the key"


def test_env_doc_has_every_key():
    doc = _read("docs", "env.md")
    for name, (env, _) in SETTINGS.items():
        assert f"| `{env}` | `{env}`" in doc, f"{env}: no docs/env.md row"
        assert f'`mods."lod.{name}"`' in doc, f"lod.{name}: not in docs/env.md"


def test_descriptor_declares_each_setting():
    text = _read("src", "lod_scale.c")
    for name, (env, kind) in SETTINGS.items():
        m = re.search(r'\{ "' + name + r'", NULL, "' + env + r'".*?\}', text, re.S)
        assert m, f"{name}: no descriptor row with env {env}"
        assert kind in m.group(0), f"{name}: not {kind}"
    assert "XBOX_SET_ENABLE" in re.search(r'\{ "enable".*?\}', text, re.S).group(0)
    # The flags field (CAT_MOD_LOCKSTEP_SAFE, coop-p1-lockstep) follows.
    assert '{ "lod", init, shutdown_mod, &k_desc' in text


# ---- the detail bundle's split-screen parts ------------------------------------


def _one(cmd):
    return _run([cmd])[0]


def test_views_follow_stage_render():
    assert _one("v 0 0 2") == "2"
    assert _one("v 0 0 4") == "4"
    assert _one("v 1 0 2") == "1"
    assert _one("v 0 5 3") == "1"


def test_restore_only_above_stock():
    r = lambda s, w, h, f=0: float(_one(f"r {s} {w} {h} {f}"))  # noqa: E731
    # Stock (1x, 4:3), either alone, and the layer off are all 0.
    assert r(1, 4, 3) == 0
    assert r(1, 16, 9) == 0
    assert r(2, 4, 3) == 0
    assert r(3, 0, 0) == 0
    assert r(2, 5, 4) == 0
    # Above both: full from 2x, where a split view has 480 rows.
    assert r(2, 16, 9) == 1
    assert r(3, 21, 9) == 1
    # Forced for A/B runs.
    assert r(4, 16, 9, 1) == 0
    assert r(1, 4, 3, 2) == 1


def test_split_factor_is_the_games():
    f = lambda v, sc, k2=0.6, k34=0.75: float(_one(f"f {v} {sc} {k2} {k34}"))  # noqa: E731
    assert f(1, 10) == 1
    assert f(0, 0) == 1
    assert f(2, 0) == pytest.approx(0.6)
    assert f(2, 10) == pytest.approx(0.6)  # 0.75 needs three or four views
    assert f(3, 10) == pytest.approx(0.45)
    assert f(4, 0x8A) == pytest.approx(0.45)  # scene & 0x7F
    assert f(4, 11) == pytest.approx(0.6)
    assert f(5, 10) == pytest.approx(0.6)
    # A table value that is not a cut takes nothing back.
    assert f(2, 0, 0.0) == 1
    assert f(2, 0, 1.5) == 1


def _x(s, d, f, r):
    return [int(v) for v in _one(f"x {s} {d} {f} {r}").split()]


def test_split_thresholds():
    # Restore 0 or factor 1 is the lod mod's own table.
    assert _x(1, 1, 0.6, 0) == [24, 48, 80, 160]
    assert _x(2, 1, 1.0, 1) == _t(2, 1.0)
    assert _x(3, 1.5, 0.6, 0) == _t(3, 1.5)
    # Full restore: the 0.6 radius reaches each level where single player
    # does (stock * 0.6), with the switch off (scale 1) or on at 2x.
    assert _x(1, 1, 0.6, 1) == [14, 29, 48, 96]
    assert _x(2, 1, 0.6, 1) == [7, 14, 24, 48]
    assert _x(1, 1, 0.45, 1) == [11, 22, 36, 72]
    # Half way, and the floor of 1.
    assert _x(1, 1, 0.6, 0.5) == [19, 37, 62, 124]
    assert min(_x(4, 4, 0.45, 1)) >= 1


def test_side_scale():
    a = lambda w, h: float(_one(f"a {w} {h}"))  # noqa: E731
    assert a(4, 3) == 0
    assert a(0, 0) == 0
    assert a(5, 4) == 0
    assert a(16, 9) == pytest.approx(0.75)
    assert a(21, 9) == pytest.approx(4 * 9 / (3 * 21))


def test_far_limit():
    lim = lambda c, p, r: float(_one(f"l {c} {p} {r}"))  # noqa: E731
    assert lim(400, 3500, 0) == 400
    assert lim(400, 3500, 1) < 0  # no far test, as single player
    assert lim(400, 3500, 0.5) == pytest.approx(1950)
    assert lim(400, 300, 0.5) == 400  # a far plane nearer than cam_far


def test_dome_scale():
    k = lambda c, p, r: float(_one(f"d {c} {p} {r}"))  # noqa: E731
    assert k(400, 3500, 0) == 1  # stock: the dome as the game sizes it
    top = 0.98 * 3500  # just inside the far plane
    assert k(400, 3500, 1) == pytest.approx(top / 400)
    assert k(400, 3500, 0.5) == pytest.approx((400 + 0.5 * (top - 400)) / 400)
    assert k(400, 3500, 2) == pytest.approx(top / 400)  # never past it
    assert k(400, 300, 1) == 1  # a far plane nearer than cam_far
    assert k(0, 3500, 1) == 1


def test_lift_only_in_dome_views():
    lift = lambda v, last, now: _one(f"v2 {v} {last} {now}") == "1"  # noqa: E731
    assert not lift(0, 0, 0)  # interiors: no dome, no lift
    assert lift(0, 1, 0)  # the stage pass draws before the dome: last frame's bit
    assert lift(1, 0, 2)  # the dome already drew in this view this frame
    assert not lift(1, 1, 0)  # only the views that showed it
    assert lift(5, 2, 0)  # the view index masked to 0..3


# Planes as the main view at 4:3 builds them (unit normals, x and y planes).
_PL = [0.79, 0.0, 0.61, -0.79, 0.0, 0.61, 0.0, 0.86, 0.51, 0.0, -0.86, 0.51]


def _game_cull(p, r, near, far_on, far, pl):
    """sub_0003B2D0 as the generated body reads (x87 compares)."""
    x, y, z = p
    if z + r < near:
        return 0
    if far_on and z - r > far:
        return 0
    for a, b, u in ((pl[0], pl[2], x), (pl[3], pl[5], x), (pl[7], pl[8], y), (pl[10], pl[11], y)):
        if not (a * u + b * z > -r):
            return 0
    return 1


def test_cull_test_matches_the_game():
    pts = [
        ((0, 0, 50), 5),
        ((0, 0, 0.5), 0.2),
        ((0, 0, 405), 5),
        ((0, 0, 406), 5),
        ((0, 0, 2000), 30),
        ((400, 0, 300), 10),
        ((-400, 0, 300), 10),
        ((0, 500, 300), 10),
        ((0, -500, 300), 10),
        ((300, 0, 300), 400),
    ]
    lines, want = [], []
    pl = " ".join(str(v) for v in _PL)
    for p, r in pts:
        for far_on, far, lim in ((0, 400, -1), (1, 400, 400), (1, 1950, 1950)):
            lines.append(f"c {p[0]} {p[1]} {p[2]} {r} 1.0 {lim} {pl}")
            want.append(_game_cull(p, r, 1.0, far_on, far, _PL))
    got = [int(v) for v in _run(lines)]
    assert got == want
    # Equal to the far limit is kept, as the game's fcomp/test 0x41 keeps it.
    assert _one(f"c 0 0 405 5 1.0 400 {pl}") == "1"
    assert _one(f"c 0 0 2000 30 1.0 400 {pl}") == "0"
    assert _one(f"c 0 0 2000 30 1.0 -1 {pl}") == "1"


def test_split_cap_is_the_games():
    k = lambda v, sc, team=0, sel=0: int(_one(f"k {v} {sc} {team} {sel}"))  # noqa: E731
    # Scene 10 with two to four views: 3 in co-op (issue #14's case).
    assert k(2, 10) == 3
    assert k(3, 10) == 3
    assert k(4, 0x8A) == 3  # scene & 0x7F
    # Versus lifts it to 4, but for [0xEB3BF4] 6 or 7.
    assert k(2, 10, 3, 0) == 4
    assert k(2, 10, 3, 5) == 4
    assert k(2, 10, 3, 6) == 3
    assert k(2, 10, 3, 7) == 3
    assert k(2, 10, 3, 8) == 4
    # One view, five, or another scene: no cap.
    assert k(1, 10) == 5
    assert k(5, 10) == 5
    assert k(2, 11) == 5
    assert k(0, 0) == 5


def _lv(radius, cap, table=STOCK):
    flat = " ".join(f"{a} {b}" for a, b in table)
    return int(_one(f"L {flat} {radius} {cap}"))


def test_level_is_the_games_lookup():
    # The first threshold above the radius gives the level; equal goes on.
    assert _lv(0, 5) == 0
    assert _lv(7.9, 5) == 0
    assert _lv(8, 5) == 1
    assert _lv(24, 5) == 2
    assert _lv(159.9, 5) == 4
    assert _lv(160, 5) == 5
    assert _lv(1000, 5) == 5
    assert _lv("nan", 5) == 5  # unordered matches no threshold
    # The cap holds the top levels, never the low ones.
    assert _lv(1000, 3) == 3
    assert _lv(100, 3) == 3
    assert _lv(30, 3) == 2
    assert _lv(1000, 4) == 4
    # The lod mod's table at 2x with the split factor taken back.
    split2x = [(8, 0), (7, 1), (14, 2), (24, 3), (48, 4)]
    assert _lv(30, 3, split2x) == 3
    assert _lv(30, 5, split2x) == 4
    assert _lv(48, 5, split2x) == 5


def test_lifted_cap():
    u = lambda cap, r: int(_one(f"u {cap} {r}"))  # noqa: E731
    assert u(3, 0) == 3
    assert u(3, 1) == 5
    assert u(4, 1) == 5
    assert u(3, 0.5) == 4
    assert u(3, 0.49) == 3
    assert u(3, 2) == 5
    assert u(5, 1) == 5
    assert u(3, "nan") == 3


def test_radius_slot():
    # Entry esp at the return address: ebp = esp - 4, aligned down to 16,
    # then the radius 4 bytes below it (+0x2C of the 0x30-byte frame).
    e = lambda esp: int(_one(f"e {esp:x}"), 16)  # noqa: E731
    assert e(0xD0FF40) == 0xD0FF30 - 4
    assert e(0xD0FF44) == 0xD0FF40 - 4
    assert e(0xD0FF4C) == 0xD0FF40 - 4
    assert e(0xD0FF50) == 0xD0FF40 - 4


def test_bundle_wiring():
    with open(os.path.join(ROOT, "game.toml"), "rb") as f:
        mods = tomllib.load(f)["mods"]
    # The draw cull's hook slot, returning an int in eax (no st0).
    assert "0x0003B2D0" in mods["hook_functions"]
    assert "0x0003B2D0" in mods["no_st0"]
    # The dome's nj_scale slot: a pre that only scales the call's arguments.
    assert "0x0003FF50" in mods["hook_functions"]
    assert "0x0003FF50" in mods["no_st0"]
    # gfx_lod_select: a post that raises the capped level in eax (D6).
    assert "0x0019A2C0" in mods["hook_functions"]
    assert "0x0019A2C0" in mods["no_st0"]
    main = _read("src", "main.c")
    assert "mods[nm++] = lod_far_mod();" in main
    lod = _read("src", "lod_scale.c")
    assert "XBOX_MOD_HIDDEN" in lod
    assert "LOD_CULL_DRAW_RET" in lod
    # The Hor+ main view and the split views share one side-plane factor.
    # Both read lod_guest_aspect: the session's aspect online (B).
    assert "s_cull_scale = lod_side_scale(aw, ah);" in _read("src", "recomp_manual.c")
    assert "lod_guest_aspect(&aw, &ah);" in _read("src", "recomp_manual.c")
    assert "lod_guest_aspect(&aw, &ah);" in lod
    assert "side = restore > 0.0 ? lod_side_scale(aw, ah) : 0.0f;" in lod
    assert "lod_note_cull_arg(a);" in _read("src", "recomp_manual.c")
    env = _read("src", "env", "recomp_env_game.h")
    assert re.search(r'X\(LOD_SPLIT,\s*DEBUG,\s*"lod_split"', env)
    assert "| (none) | `lod_split` |" in _read("docs", "env.md")
    # Each env row citing lod_scale.c points at the line that defines or
    # reads its key.
    rows = 0
    for row in _read("docs", "env.md").splitlines():
        cite = re.search(r"`cat:src/lod_scale\.c:(\d+)`", row)
        if not cite:
            continue
        rows += 1
        line = lod.splitlines()[int(cite.group(1)) - 1]
        key = re.match(r"\| (?:`(RECOMP_\w+)`|\(none\)) \| `?(\w+)", row)
        want = key.group(1) if key.group(1) else "RENV_" + key.group(2).upper()
        assert want in line, (row[:40], line)
    assert rows == 4
    assert '"0x3B711u"' not in lod  # the return address is the header's
    assert "0x0003B711u" in _read("src", "lod_table.h")
    assert "0x000E5A4Bu" in _read("src", "lod_table.h")
    # The lift runs only with the dome hooked, so it never draws behind it.
    assert "lift = s_dome_on && restore > 0.0 && far_on" in lod
    assert "lod_lift_view(XBOX_MOD_MEM32(a, LOD_VIEW_VA), s_dome_last, s_dome_now)" in lod
    assert "0xAE73B8u" in _read("src", "lod_table.h")
    assert "LOD_DOME_RET" in lod
    # The cap lift checks the game's own lookup before it raises anything.
    assert "api->hook(LOD_SELECT_VA, NULL, level_post, 0, NULL)" in lod
    assert "game = lod_level(table, r, cap);" in lod


def test_gen_keeps_the_hooked_calls():
    """The two hooks act on one call each, keyed by its return address: a
    regen that moves either call (or drops a slot) must fail here, as must one
    that changes the gfx_lod_select frame the level-cap hook reads (D6)."""
    gen = os.path.join(ROOT, "src", "recomp", "gen")
    if not os.path.isdir(gen):
        pytest.skip("no generated code (gitignored; run analyze and recomp)")
    text = ""
    for name in sorted(os.listdir(gen)):
        if name.startswith("recomp_") and name.endswith(".c"):
            with open(os.path.join(gen, name), encoding="utf-8", errors="replace") as f:
                text += f.read()
    assert "PUSH32(esp, 0x0003B711u); RECOMP_ABI_CALL(0x0003B2D0u" in text
    assert "PUSH32(esp, 0x000E5A4Bu); RECOMP_ABI_CALL(0x0003FF50u" in text
    with open(os.path.join(gen, "recomp_hook_slots.c"), encoding="utf-8") as f:
        slots = f.read()
    for va in ("0x0003B2D0u", "0x0003FF50u", "0x0019A2C0u"):
        assert va in slots, va
    # The radius slot (lod_radius_slot) is this frame: push ebp, align to
    # 16, 0x28 of locals, esi and edi, and the radius at esp + 0x2C.
    i = text.index("void sub_0019A2C0_gen(void)")  # the hooked body (slot wraps it)
    body = text[i : text.index("\n}\n", i)]
    for line in (
        "esp = esp & 0xFFFFFFF0u;",
        "esp = esp - 0x28;",
        "MEM32(esp + 0x2C) = 0x41200000;",
        "fp_top() = RECOMP_FP_PC(fp_top() * MEMF(0x3DF020));",
        "RECOMP_FCMP(fp_top(), MEMF(esp + 0x2C))",
    ):
        assert line in body, line


def test_golden_knows_the_stock_value():
    with open(os.path.join(ROOT, "game.toml"), "rb") as f:
        stock = tomllib.load(f)["golden"]["enhance_stock"]
    # The toolkit prints "[ENHANCE] mods.lod.enable=off" for the enable setting.
    assert stock.get("mods.lod.enable") == "off"


if __name__ == "__main__":
    sys.exit(pytest.main([__file__, "-q"]))
