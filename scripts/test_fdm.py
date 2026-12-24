#!/usr/bin/env python3
"""Tests for the fdm mod, Full Diagonal Movement (mods."fdm.enable", openspec
change b2-full-diagonal-movement).

Compiles a driver against src/fdm_logic.h and checks the speed factor: 1 on
a straight line and inside the unit circle, BLiNX 1's 1.690 at a square
stick's corner with the walk's 0.4 deadzone, 1 in the 0.6 mode (y forced to
0), stock for a NaN stick or a deadzone of 1 or more, and a small gain just
past the circle. Then BLiNX 1's read of the left stick (openspec change
fdm-forgiveness): the per-axis deadzone of 0.25 against the game's 0.4, and
the check that the walk's stick is the game's read of the pad. Then the walk
constants against the design, the env rows,
the docs/env.md rows, the descriptor (off by default), the golden check's
stock value and the hook slots.

  python3 scripts/test_fdm.py
  uv run pytest scripts/test_fdm.py

The C tests skip when no C compiler is on PATH.
"""

import json
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

import pytest
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
SRC = os.path.join(ROOT, "src")

# One "x y dz" per line on stdin; prints the factor. "p pad base" lines
# print fdm_live_pad instead, "a v dz" fdm_axis, "w rx ry px py fx fy sl"
# fdm_walk_stick with square_left sl (its result, then x and y), and "q x y"
# the square function (the toolkit's when built with FDM_TOOLKIT_SQUARE).
DRIVER = r"""
#include <stdio.h>
#include "fdm_logic.h"

#ifdef FDM_TOOLKIT_SQUARE
typedef int16_t SHORT;
#include "square.inc"
static const fdm_square_fn k_square = xbox_InputSquareStick;
#else
/* No toolkit at hand: a stand-in stretch to the corner, enough to see
 * whether fdm_walk_stick calls it. */
static void corner(int16_t *x, int16_t *y)
{
    *x = *x < 0 ? -32767 : 32767;
    *y = *y < 0 ? -32767 : 32767;
}
static const fdm_square_fn k_square = corner;
#endif

int main(void)
{
    float x, y, dz, fx, fy, px, py;
    unsigned pad, base;
    int v, rx, ry, sl;
    char k[32];

    while (scanf("%31s", k) == 1) {
        if (k[0] == 'a') {
            if (scanf("%d %f", &v, &dz) != 2)
                return 1;
            printf("%.6f\n", (double)fdm_axis((int16_t)v, dz));
            continue;
        }
        if (k[0] == 'w') {
            if (scanf("%d %d %f %f %f %f %d", &rx, &ry, &px, &py, &fx, &fy, &sl) != 7)
                return 1;
            x = y = -9.0f;
            v = fdm_walk_stick((int16_t)rx, (int16_t)ry, px, py, fx, fy, sl, k_square, &x, &y);
            printf("%d %.6f %.6f\n", v, (double)x, (double)y);
            continue;
        }
        if (k[0] == 'q') {
            int16_t qx, qy;

            if (scanf("%d %d", &rx, &ry) != 2 || !k_square)
                return 1;
            qx = (int16_t)rx;
            qy = (int16_t)ry;
            k_square(&qx, &qy);
            printf("%d %d\n", qx, qy);
            continue;
        }
        if (k[0] == 'p') {
            if (scanf("%x %x", &pad, &base) != 2)
                return 1;
            printf("%d\n", fdm_live_pad(pad, base));
            continue;
        }
        if (sscanf(k, "%f", &x) != 1 || scanf("%f %f", &y, &dz) != 2)
            return 1;
        printf("%.6f\n", (double)fdm_factor(x, y, dz));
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
    flags = []
    square = _toolkit_square()
    if square:
        with open(os.path.join(d, "square.inc"), "w") as f:
            f.write(square)
        flags = ["-DFDM_TOOLKIT_SQUARE", "-I", d]
    subprocess.run(
        [cc, "-std=c11", "-Wall", "-Werror", "-I", SRC, *flags, c, "-lm", "-o", exe], check=True
    )

    def run(x, y, dz=0.4):
        out = subprocess.run(
            [exe], input=f"{x} {y} {dz}\n", capture_output=True, text=True, check=True
        )
        return float(out.stdout.split()[0])

    def live(pad, base=PAD_BASE):
        out = subprocess.run(
            [exe], input=f"p {pad:x} {base:x}\n", capture_output=True, text=True, check=True
        )
        return out.stdout.split()[0] == "1"

    def raw(line):
        out = subprocess.run([exe], input=line + "\n", capture_output=True, text=True, check=True)
        return out.stdout.split()

    run.live = live
    run.raw = raw
    run.square = bool(square)
    yield run
    shutil.rmtree(d)


def _toolkit_square():
    """The toolkit's xbox_InputSquareStick and its helpers, cut from
    src/input/pad_map.c, or None when no toolkit checkout is at hand
    (XBOXRECOMP_DIR, else ../xboxrecomp)."""
    tk = os.environ.get("XBOXRECOMP_DIR") or os.path.join(ROOT, "..", "xboxrecomp")
    path = os.path.join(tk, "src", "input", "pad_map.c")
    if not os.path.isfile(path):
        return None
    with open(path, encoding="utf-8") as f:
        text = f.read()
    parts = [
        re.search(r"static SHORT clamp16\(double v\)\n\{.*?\n\}\n", text, re.S),
        re.search(r"#define SQUARE_RIM_LO [0-9.]+\n", text),
        re.search(r"void xbox_InputSquareStick\(SHORT \*x, SHORT \*y\)\n\{.*?\n\}\n", text, re.S),
    ]
    if not all(parts):
        return None
    return "\n".join(m.group(0) for m in parts)


def _square(x, y, rim=0.7):
    # A port of the toolkit's xbox_InputSquareStick (pad_map.c), checked
    # against it when the toolkit is at hand.
    mx = max(abs(x), abs(y))
    m = min(math.hypot(x, y), 32767.0)
    if mx == 0:
        return x, y
    k = m / mx
    t = (m / 32767.0 - rim) / (1.0 - rim)
    if k <= 1 or t <= 0:
        return x, y
    if t < 1:
        k = 1 + (k - 1) * t * t * (3 - 2 * t)

    def c16(v):
        v = math.ceil(v - 0.5) if v < 0 else math.floor(v + 0.5)
        return int(max(-32768, min(32767, v)))

    return c16(x * k), c16(y * k)


def _walk(drv, rx, ry, sl, fx=None, fy=None):
    """fdm_walk_stick on a pad whose floats are the game's read of rx, ry;
    the walk's x, y are those floats unless given."""
    px, py = _axis(rx, 0.4), _axis(ry, 0.4)
    fx = px if fx is None else fx
    fy = py if fy is None else fy
    ok, x, y = drv.raw(f"w {rx} {ry} {px} {py} {fx} {fy} {sl}")
    return ok, float(x), float(y)


def _read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


PAD_BASE = 0xEBD278  # [0xADC794] as one Mac run saw it; any base will do
PAD_SIZE = 0x1E4


def test_live_pads_are_the_four_slots(drv):
    for i in range(4):
        assert drv.live(PAD_BASE + i * PAD_SIZE)
    assert not drv.live(PAD_BASE + 4 * PAD_SIZE)
    assert not drv.live(PAD_BASE - PAD_SIZE)
    # Inside a pad but not at its start.
    assert not drv.live(PAD_BASE + 4)
    assert not drv.live(PAD_BASE + PAD_SIZE + 0x14)
    # No pads yet.
    assert not drv.live(0, 0)


def test_other_pad_sources_keep_the_stock_walk(drv):
    # REC playback, the CPU input array and the [0xEC4B6C] array (0x176FB0).
    for pad in (0xDD5B28, 0x5F0760, 0x5F0760 + PAD_SIZE, 0xCCCE00, 0xCCCE00 + 3 * PAD_SIZE):
        assert not drv.live(pad)


def test_straight_line_is_stock(drv):
    assert drv(1.0, 0.0) == 1.0
    assert drv(0.0, -1.0) == 1.0


def test_inside_the_circle_is_stock(drv):
    # A round pad's diagonal: L = 1 at most.
    assert drv(0.7071, 0.7071) == 1.0
    assert drv(0.3, 0.2) == 1.0
    assert drv(0.0, 0.0) == 1.0


def test_square_corner_is_blinx1(drv):
    want = (math.sqrt(2) - 0.4) / 0.6
    assert abs(drv(1.0, 1.0) - want) < 1e-4
    assert abs(drv(-1.0, 1.0) - 1.690) < 1e-3


def test_part_way_past_the_circle(drv):
    length = math.hypot(1.0, 0.5)
    assert abs(drv(1.0, 0.5) - (length - 0.4) / 0.6) < 1e-4


def test_never_past_the_corner(drv):
    assert abs(drv(2.0, 2.0) - drv(1.0, 1.0)) < 1e-6


def test_mode_with_y_forced_to_zero(drv):
    # The 0.6 deadzone mode zeroes y before the clamp: L = |x| <= 1.
    assert drv(1.0, 0.0, 0.6) == 1.0


def test_nan_is_stock(drv):
    assert drv("nan", 1.0) == 1.0
    assert drv(1.0, 1.0, "nan") == 1.0


def test_no_deadzone(drv):
    # dz = 0: s is L itself, so the corner gives sqrt(2).
    assert abs(drv(1.0, 1.0, 0.0) - math.sqrt(2)) < 1e-5
    assert drv(1.0, 0.0, 0.0) == 1.0


def test_deadzone_of_one_or_more_is_stock(drv):
    # (L - dz) / (1 - dz) has no meaning there; the walk's own s is 0 or
    # negative, so the mod leaves it alone.
    assert drv(1.0, 1.0, 1.0) == 1.0
    assert drv(1.0, 1.0, 1.5) == 1.0


def test_just_past_the_circle(drv):
    # An SDL pad can report a little outside the circle: a small gain only.
    length = math.hypot(1.0, 0.01)
    got = drv(1.0, 0.01)
    assert got > 1.0
    assert abs(got - (length - 0.4) / 0.6) < 1e-5


def _f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def _axis(v, dz):
    # The pad read at single precision, then the live pad's cut to
    # hundredths toward zero.
    f = _f32(_f32(v + 0.5) * _f32(3.051804378628731e-05))
    if abs(f) < _f32(dz):
        return 0.0
    return _f32(int(_f32(f * 100.0)) / 100.0)


def test_axis_is_the_pad_read(drv):
    for v in (32767, -32768, 0, 13106, 13107, -13107, 8191, 8192, 20000):
        for dz in (0.4, 0.25):
            got = float(drv.raw(f"a {v} {dz}")[0])
            assert abs(got - _axis(v, dz)) < 1e-5, (v, dz)
    # A full push reads 1.00 (player +0xAC 1.0 on a straight run), a round
    # pad's full diagonal 0.70, as the walk saw it.
    assert float(drv.raw("a 32767 0.4")[0]) == 1.0
    assert float(drv.raw("a 23170 0.4")[0]) == pytest.approx(0.70, abs=1e-6)
    # Under the game's 0.4 but over BLiNX 1's 0.25.
    assert float(drv.raw("a 11926 0.4")[0]) == 0.0
    assert float(drv.raw("a 11926 0.25")[0]) == pytest.approx(0.36, abs=1e-6)


def test_walk_stick_reads_like_blinx1(drv):
    # 20 degrees off a straight line with Square left stick on (the
    # toolkit squared it already): the game zeroes the small axis
    # (0.364 < 0.4), BLiNX 1 keeps it.
    rx, ry = 32767, 11926
    ok, x, y = _walk(drv, rx, ry, 1)
    assert ok == "1"
    assert abs(x - _axis(rx, 0.25)) < 1e-5 and abs(y - _axis(ry, 0.25)) < 1e-5
    length = math.hypot(x, y)
    assert abs((length - 0.4) / 0.6 - 1.107) < 0.02  # BLiNX 1's speed there


def test_boundary_cuts(drv):
    # The hundredths cut at its edges: a round pad's full diagonal and the
    # small axis 20 degrees off a straight line.
    assert float(drv.raw("a 23170 0.25")[0]) == pytest.approx(0.70, abs=1e-6)
    assert float(drv.raw("a 11926 0.25")[0]) == pytest.approx(0.36, abs=1e-6)


def test_square_port_matches_the_toolkit(drv):
    if not drv.square:
        pytest.skip("no toolkit checkout (XBOXRECOMP_DIR)")
    for x, y in (
        (23170, 23170),
        (-23170, 23170),
        (30791, 11207),
        (22011, 22011),
        (16219, 16219),
        (32767, 0),
        (0, -32768),
        (-25101, -21062),
        (19864, -11468),
    ):
        qx, qy = (int(v) for v in drv.raw(f"q {x} {y}"))
        assert (qx, qy) == _square(x, y), (x, y)


def test_squaring_only_when_square_left_is_off(drv):
    # A round pad's full diagonal: squared by the mod (the toolkit's
    # stretch, or the stand-in), the full corner.
    ok, x, y = _walk(drv, 23170, 23170, 0)
    assert ok == "1" and x == y == 1.0
    # Square left stick on: the toolkit squared it, so the mod must not
    # stretch it again; and unknown (-1) leaves it too.
    for sl in (1, -1):
        ok, x, y = _walk(drv, 23170, 23170, sl)
        assert ok == "1" and x == y == pytest.approx(0.70, abs=1e-6)


def test_toolkit_squaring_through_the_walk(drv):
    if not drv.square:
        pytest.skip("no toolkit checkout (XBOXRECOMP_DIR)")
    # 20 degrees on a round pad, through the toolkit's stretch.
    rx, ry = 30791, 11207
    sx, sy = _square(rx, ry)
    ok, x, y = _walk(drv, rx, ry, 0)
    assert ok == "1"
    assert x == pytest.approx(_axis(sx, 0.25), abs=1e-6)
    assert y == pytest.approx(_axis(sy, 0.25), abs=1e-6)
    assert abs((math.hypot(x, y) - 0.4) / 0.6 - 1.107) < 0.02


def test_walk_stick_leaves_a_foreign_stick(drv):
    # The walk's x and y are not the pad record's floats (zeroed by the
    # walk, or another source): its own values stand.
    for fx, fy in ((0.0, 0.0), (0.5, 0.5), ("nan", 0.0)):
        ok, x, y = _walk(drv, 32767, 32767, 1, fx, fy)
        assert ok == "0" and x == -9.0
    # Off by less than the cut's hundredth is still another value.
    px = _axis(23170, 0.4)
    for fx, fy in ((px + 0.009, px), (px, px - 0.009)):
        ok, x, y = _walk(drv, 23170, 23170, 1, fx, fy)
        assert ok == "0" and x == -9.0


def test_walk_stick_inside_the_deadzone(drv):
    # Drift under 0.25 per axis reads 0 in both games.
    ok, x, y = _walk(drv, 5000, -6000, 1)
    assert ok == "1" and x == 0.0 and y == 0.0


def test_mod_reads_like_blinx1_only_in_the_walk():
    text = _read("src", "fdm_mod.c")
    body = re.search(r"static void blinx1_read\(.*?\n\}", text, re.S).group(0)
    # The toolkit's own stretch, and Square left stick's state.
    assert "square = xbox_InputSquareStick;" in body and "square_left()" in body
    # The guard reads the pad record's floats.
    assert "rdf(pad + FDM_PAD_FX)" in body and "rdf(pad + FDM_PAD_FY)" in body
    # Normal mode only, and not while the walk ignores the stick.
    assert "rdf(f + W_DZ) != FDM_DZ_GAME" in body
    assert "rd32(f + W_IGNORE_A) || rd32(f + W_IGNORE_B)" in body
    # Writes only the walk's frame, never the pad record or the deadzone.
    assert re.findall(r"wrf\(([^,]*),", body) == ["f + W_X", "f + W_Y"]
    assert "0x3DED60" not in re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    assert re.search(r"#define W_IGNORE_A\s+0x44u\b", text)
    assert re.search(r"#define W_IGNORE_B\s+0x188u\b", text)
    logic = _read("src", "fdm_logic.h")
    assert re.search(r"#define FDM_PAD_LX\s+0x0Au\b", logic)
    assert re.search(r"#define FDM_PAD_LY\s+0x0Cu\b", logic)
    assert re.search(r"#define FDM_DZ_BLINX1\s+0\.25f\b", logic)
    assert re.search(r"#define FDM_PAD_FX\s+0x14u\b", logic)
    assert re.search(r"#define FDM_PAD_FY\s+0x18u\b", logic)


def test_walk_constants_match_the_design():
    text = _read("src", "fdm_mod.c")
    design = _read(
        "openspec",
        "changes",
        "archive",
        "2026-12-03-b2-full-diagonal-movement",
        "design.md",
    )
    for name, val in (
        ("RET_WALK", "0x0017C8FCu"),
        ("VA_CALL_POW", "0x0017C8F7u"),
        ("VA_MAX_READ", "0x0017D301u"),
        ("VA_PADS", "0x00ADC794u"),
        ("W_X", "0x18u"),
        ("W_Y", "0x38u"),
        ("W_DZ", "0x28u"),
        ("W_PAD", "0x20u"),
    ):
        assert re.search(rf"#define {name}\s+{val}\b", text), name
    logic = _read("src", "fdm_logic.h")
    assert re.search(r"#define FDM_PAD_SIZE\s+0x1E4u\b", logic)
    assert re.search(r"#define FDM_N_PADS\s+4u\b", logic)
    assert "return address is 0x17C8FC" in design
    assert "`+0x18`, `+0x38`, `+0x28`" in design
    assert "`[f+0x20]`" in design and "`[0xADC794]` + slot × 0x1E4" in design
    # The XBE guard's bytes: the call of pow and the table's one read.
    assert "0xE8, 0x60, 0x9E, 0x15, 0x00" in text
    assert "0xD8, 0x8B, 0x84, 0x0A, 0x45, 0x00" in text
    assert "`E8 60 9E 15 00`" in design and "`D8 8B 84 0A 45 00`" in design


def test_env_rows():
    text = _read("src", "env", "recomp_env_game.h")
    m = re.search(r'X\(FDM,\s*CONFIG,\s*"RECOMP_FDM",\s*NULL,\s*"([^"]*)"', text)
    assert m and "mods.fdm.enable" in m.group(1)


def test_env_doc_rows():
    doc = _read("docs", "env.md")
    assert "| `RECOMP_FDM` | `RECOMP_FDM`" in doc
    assert '| `mods."fdm.enable"` |' in doc


# The player-facing texts, plain and ASCII only (the user, 2026-11-05).
HELP = (
    "Diagonals run up to 1.69x as fast as straight, as in BLiNX 1, on any pad and on the keyboard."
)
ABOUT = (
    "Stock BLiNX 2 caps diagonal speed at straight speed. This mod lifts the"
    " cap: diagonals run up to 1.69x as fast, as in BLiNX 1. For running it"
    " also reads the left stick as BLiNX 1 does, squared at the rim and with"
    " BLiNX 1's smaller deadzone, so a round pad and the keyboard reach the"
    " full corner. The camera stick and the menus are unchanged."
)
SQUARE_HELP = (
    "Not needed here: the mod squares the stick for running itself. The"
    " same switch as Controls > Sticks."
)


def test_descriptor():
    text = _read("src", "fdm_mod.c")
    m = re.search(r'\{ "enable", NULL, "RECOMP_FDM".*?\}', text, re.S)
    assert m
    assert "XBOX_SET_ENUM" in m.group(0) and "XBOX_SET_ENABLE" in m.group(0)
    # Off by default: the setting's def field is 0.
    assert "XBOX_SET_ENABLE, 0," in m.group(0)
    assert '"Full Diagonal Movement"' in m.group(0)
    # The menu's tooltip holds 159 bytes; the full text is the About.
    help_text = "".join(re.findall(r'"([^"]*)"', m.group(0))[3:5])
    assert help_text == HELP
    assert len(help_text.encode()) <= 159 and help_text.isascii()
    about = re.search(r'sizeof k_desc, "Full Diagonal Movement",(.*?)NULL, "1"', text, re.S)
    about = "".join(re.findall(r'"([^"]*)"', about.group(1)))
    assert about == ABOUT and about.isascii()
    row = re.search(r'"mods\.fdm\.status".*?\};', text, re.S)
    row_help = "".join(re.findall(r'"([^"]*)"', row.group(0))[2:])
    assert len(row_help.encode()) <= 159
    assert '{ "fdm", init, NULL, &k_desc' in text


def test_square_left_row():
    """The toolkit's Square left stick as a link row after Enabled: the
    same value as Controls > Sticks, with the item's own label."""
    text = _read("src", "fdm_mod.c")
    m = re.search(r'\[SET_SQUARE\] = \{ "square_left", "input\.pad_square_left".*?\}', text, re.S)
    assert m
    assert "XBOX_SET_LINK" in m.group(0)
    # No env, aliases or label of its own: the item's.
    assert '"input.pad_square_left", NULL, NULL, NULL,' in m.group(0)
    help_text = "".join(re.findall(r'"([^"]*)"', m.group(0))[2:])
    assert help_text == SQUARE_HELP
    assert len(help_text.encode()) <= 159 and help_text.isascii()
    # Listed after Enabled, and only with a toolkit that has links.
    assert text.index("[SET_ENABLE] =") < m.start()
    guard = text.rfind("#ifdef FDM_SQUARE_ROW", 0, m.start())
    assert guard > text.index("[SET_ENABLE] =")
    # The mod squares the walk's stick itself: no hint to turn it on.
    assert "FDM_SQUARE_HINT" not in text


def test_golden_knows_the_stock_value():
    with open(os.path.join(ROOT, "game.toml"), "rb") as f:
        stock = tomllib.load(f)["golden"]["enhance_stock"]
    assert stock.get("mods.fdm.enable") == "off"


def test_hook_slots():
    with open(os.path.join(ROOT, "game.toml"), "rb") as f:
        mods = tomllib.load(f)["mods"]
    with open(os.path.join(ROOT, "config", "hook_functions.json"), encoding="utf-8") as f:
        cfg = json.load(f)["mods"]
    for va in ("0x00176150", "0x002D675C"):
        assert va in mods["hook_functions"]
        assert va in cfg["hook_functions"]
    # pow returns its float in st0; ent_player_update returns none.
    assert "0x002D675C" in mods["st0"] and "0x002D675C" in cfg["st0"]
    assert "0x00176150" in mods["no_st0"] and "0x00176150" in cfg["no_st0"]


if __name__ == "__main__":
    sys.exit(pytest.main([__file__, "-q"]))
