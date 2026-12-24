#!/usr/bin/env python3
"""Tests for scripts/ffb_csv.py, on a recording written the way the
toolkit's ffb_rec.c writes one (its 27-column header).

  python3 scripts/test_ffb_csv.py
  uv run pytest scripts/test_ffb_csv.py
"""

import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import ffb_csv  # noqa: E402

HEADER = (
    "t_ms,player,src,mute,req_force,req_spring,req_centre,req_damper,req_vib,"
    "req_vib_hz,jolt,pad_low,pad_high,out_constant,out_spring_k,out_spring_c,"
    "out_damper,out_vib_mag,out_vib_hz,out_lr_low,out_lr_high,out_rumble_low,"
    "out_rumble_high,angle_deg,steer,rate_dps,ops\n"
)


def row(t, player, src, mute, out_constant, ops=""):
    vals = [t, player, src, mute] + ["0"] * 9 + [out_constant] + ["0"] * 12 + [ops]
    return ",".join(str(v) for v in vals) + "\n"


def write(text):
    f = tempfile.NamedTemporaryFile("w", suffix=".csv", delete=False)
    f.write(text)
    f.close()
    return f.name


def test_summary_counts_sources_mutes_and_ops():
    path = write(
        HEADER
        + row(1000, 1, "b", 0, "0.1", "create:constant;run:constant")
        + row(1010, 1, "mb", 0, "-0.6", "update:constant")
        + row(1500, 1, "m", 1, "0.0", "update:constant")
        + row(1500, 2, "p", 0, "0.3")
    )
    try:
        s = ffb_csv.summary(ffb_csv.read_rows(path, player=1))
    finally:
        os.unlink(path)
    assert s["rows"] == 3
    assert abs(s["seconds"] - 0.5) < 1e-9
    assert abs(s["sources"]["mod"] - 2 / 3) < 1e-9
    assert abs(s["sources"]["base spring"] - 2 / 3) < 1e-9
    assert s["sources"]["pad rumble"] == 0
    assert abs(s["muted"] - 1 / 3) < 1e-9
    assert abs(s["peaks"]["out_constant"] - 0.6) < 1e-9
    assert s["ops"] == {"create:constant": 1, "run:constant": 1, "update:constant": 2}
    text = ffb_csv.format_summary(s)
    assert text.startswith("3 rows over 0.5 s") and "mod 67%" in text


def test_empty_and_column(capsys):
    path = write(HEADER + row(5, 1, "b", 0, "0.25") + row(15, 1, "b", 0, "0.5"))
    try:
        assert ffb_csv.summary(ffb_csv.read_rows(path, player=3))["rows"] == 0
        assert ffb_csv.main([path, "--column", "out_constant", "--every", "2"]) == 0
        assert capsys.readouterr().out == "5 0.25\n"
        assert ffb_csv.main([path, "--column", "nope"]) == 1
    finally:
        os.unlink(path)


if __name__ == "__main__":
    import pytest

    sys.exit(pytest.main([__file__, "-q"]))
