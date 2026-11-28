#!/usr/bin/env python3
"""Tests for the shipped pad setups, config/pad-setups/*.pad (openspec
change pad-recording-ui R6, task 3.4).

The CLI stages them beside the exe and the Recordings page trusts their
!<action> steps, so each is held to what the page reads: the pad export
marker, kind = "setup", origin = "session" (the menu plays without a boot
count), this title's id, requires naming keys that exist (a mod switch in
game.toml's enhance_stock), and steps on the poll clock that only press
buttons, fire actions the game's mods make pad-fireable, or end.

  uv run pytest scripts/test_pad_setups.py
"""

import os
import re

import tomllib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SETUPS = os.path.join(ROOT, "config", "pad-setups")
HDR = re.compile(r"^# xbr-pad: ([a-z_]+) = (.*)$")
STEP = re.compile(r"^g(\d+):(?:!([a-z_]+\.[a-z_]+)|@end|[a-z0-9+=-]+(?::\d+)?)$")
# The actions a BLiNX 2 mod marks pad-fireable (src/debug_menu.c).
FIREABLE = {"debug_menu.open"}


def setups():
    return sorted(f for f in os.listdir(SETUPS) if f.endswith(".pad"))


def parse(name):
    with open(os.path.join(SETUPS, name), "rb") as f:
        data = f.read()
    assert b"\r" not in data, "%s: LF line ends only" % name
    text = data.decode("utf-8")
    lines = text.split("\n")
    assert lines[0] == "# xbr-export: pad 1", name
    hdr, steps = {}, []
    for line in lines[1:]:
        m = HDR.match(line)
        if m:
            hdr[m.group(1)] = tomllib.loads("v = " + m.group(2))["v"]
        elif line and not line.startswith("#"):
            steps.append(line)
    return hdr, steps


def test_there_is_a_setup():
    assert "stage-select.pad" in setups()


def test_headers():
    with open(os.path.join(ROOT, "game.toml"), "rb") as f:
        game = tomllib.load(f)
    tid = "%08x" % game["xbe"]["title_id"]
    keys = set(_stock(game))
    assert "mods.debug_menu.enable" in keys
    for name in setups():
        hdr, _ = parse(name)
        assert hdr["kind"] == "setup", name
        assert hdr["origin"] == "session", name
        assert hdr["clock"] == "poll", name
        assert hdr["title_id"] == tid, name
        assert hdr["name"] + ".pad" == name, name
        for key in hdr.get("requires", []):
            assert key in keys, "%s: requires %s, not a key of enhance_stock" % (name, key)


def _stock(game):
    """Every enhance_stock table in game.toml, wherever it sits."""
    out = {}

    def walk(t):
        for k, v in t.items():
            if k == "enhance_stock" and isinstance(v, dict):
                out.update(v)
            elif isinstance(v, dict):
                walk(v)

    walk(game)
    return out


def test_steps():
    for name in setups():
        hdr, steps = parse(name)
        assert steps and steps[-1].endswith(":@end"), name
        last = -1
        fired = set()
        for s in steps:
            m = STEP.match(s)
            assert m, "%s: %r is not a poll step this test knows" % (name, s)
            at = int(m.group(1))
            assert at >= last, "%s: %r goes back in time" % (name, s)
            last = at
            if m.group(2):
                fired.add(m.group(2))
        assert fired <= FIREABLE, name
        if fired:
            assert hdr.get("requires"), "%s fires a mod's action: it needs requires" % name
