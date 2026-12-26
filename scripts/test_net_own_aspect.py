"""Each netplay player's own aspect (B): the wiring the session
relies on to keep display.aspect and the HUD keys out of guest state."""

import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GEN = os.path.join(ROOT, "src", "recomp", "gen", "recomp_0002.c")


def _read(*p):
    with open(os.path.join(ROOT, *p), encoding="utf-8") as f:
        return f.read()


def test_blinx2_opts_in():
    env = _read("src", "env", "recomp_env_game.h")
    assert 'D(NET_OWN_SCALE, "1") D(NET_OWN_ASPECT, "1")' in env
    assert "RECOMP_ENV_HAVE_NET_OWN_ASPECT_ROW" in env


def test_guest_widening_follows_the_session_aspect():
    # The main view's planes (sub_0003B750's logic culls read them), the
    # split detail restore and side planes, and the far sea fan.
    manual = _read("src", "recomp_manual.c")
    lod = _read("src", "lod_scale.c")
    assert "lod_guest_aspect(&aw, &ah);\n    s_cull_scale = lod_side_scale(aw, ah);" in manual
    assert "enhance_net_sim_aspect(w, h);" in lod
    assert (
        "lod_guest_aspect(&aw, &ah);\n    restore = lod_split_restore(scale, aw, ah, s_force);"
        in lod
    )
    # Nothing else of the aspect reaches the guest: no other reader of the
    # display aspect in these two files.
    assert "o->aspect_w" not in manual
    assert lod.count("o->aspect_w") == 1  # lod_guest_aspect's own fallback


def _gen_addresses():
    """Constants the generated code uses as guest addresses: memory operands
    (indexed ones too), pushed pointers and loaded pointers (masks and
    colours are not)."""
    gen_dir = os.path.join(ROOT, "src", "recomp", "gen")
    pat = re.compile(
        r"MEM(?:8|16|32|F|D)?\((?:[^()]*? \+ )?(0x[0-9A-Fa-f]+)u?\)"
        r"|PUSH32\(esp, (0x[0-9A-Fa-f]+)\)"
        r"|\b(?:e[a-d]x|e[sd]i|ebp) = (0x[0-9A-Fa-f]+);"
    )
    out = set()
    for name in os.listdir(gen_dir):
        if name.endswith(".c"):
            with open(os.path.join(gen_dir, name), encoding="utf-8") as f:
                for m in pat.finditer(f.read()):
                    out.add(int(next(g for g in m.groups() if g), 16))
    return out


# Pushed constants inside the queues that are not addresses: sub_00135580's
# colour arguments to sub_001B7DF0.
NOT_ADDRESSES = {0x909090}


def test_hud_queues_are_declared():
    src = _read("src", "hud_mod.c")
    lo0 = int(re.search(r"#define HUD_QUEUE0_LO\s+(0x[0-9A-Fa-f]+)u", src).group(1), 16)
    n0 = int(re.search(r"HUD_QUEUE0_LO \+ (0x[0-9A-Fa-f]+)u \* 0x34u", src).group(1), 16)
    lo1 = int(re.search(r"#define HUD_QUEUE1_LO\s+(0x[0-9A-Fa-f]+)u", src).group(1), 16)
    n1 = int(re.search(r"HUD_QUEUE1_LO \+ (0x[0-9A-Fa-f]+)u \* 0x34u", src).group(1), 16)
    hi0, hi1 = lo0 + n0 * 0x34, lo1 + n1 * 0x34
    assert hi0 <= lo1, "the queues do not overlap"
    assert "enhance_net_exclude_aspect(HUD_QUEUE0_LO, HUD_QUEUE0_HI);" in src
    assert "enhance_net_exclude_aspect(HUD_QUEUE1_LO, HUD_QUEUE1_HI);" in src
    if not os.path.exists(GEN):
        return  # the generated code is not in the repo: checked where it is built
    gen = _read("src", "recomp", "gen", "recomp_0002.c")
    body = gen[gen.index("void sub_00042190_gen(void)") :]
    body = body[: body.index("\n}\n")]
    addrs = _gen_addresses() - NOT_ADDRESSES
    for lo, n, hi in ((lo0, n0, hi0), (lo1, n1, hi1)):
        # The add's capacity test: (wp - base) / 0x34 against an index that
        # leaves room for one call's header, vertices and trailer.
        assert "edx = edx - 0x%X;" % lo in body
        last = int(
            re.search(
                r"edx = edx - 0x%X;.*?cmp edx, (0x[0-9A-F]+) \(32-bit\)" % lo, body, re.S
            ).group(1),
            16,
        )
        assert n - last > 16, "the slack past the capacity test"
        # The range is the whole array: nothing the code addresses lies
        # inside it, and the next global it uses starts at its end.
        inside = sorted(a for a in addrs if lo < a < hi)
        assert not inside, [hex(a) for a in inside]
        assert min(a for a in addrs if a >= hi) == hi
