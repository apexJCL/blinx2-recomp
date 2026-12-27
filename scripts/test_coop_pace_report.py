#!/usr/bin/env python3
"""Tests for scripts/coop_pace_report.py, the netplay pacing table
(openspec coop-pacing D1): the summary line parses, the per-poll trace
overrides the summary's intervals from --skip on, a desync line sets the
exit code, a log with nothing to read exits 2, the audio queue's
high-water mark comes from the trace's hw field, else the summary, and
the trace's audio counters (coop-audio) give the change over play.

  uv run pytest scripts/test_coop_pace_report.py
"""

import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import coop_pace_report  # noqa: E402

SUMMARY = (
    "[NETPACE] end, polls 5400: interval p50 33.3 p95 35.1 p99 41.0 max 312 ms;"
    " waits 812 (2.1 s), >50 ms 6, >100 ms 4, >250 ms 1; slack 18.2 ms (spread 6.1),"
    " partner 17.9; delay 2 (2-3) auto; rate +0.4%; audio underruns 0, starved 12 ms,"
    " tails 3, refused 0, ratio 1.0010\n"
)


def trace(g, iv, wait):
    return (
        f"[NETPACE] g {g} t {1000 + g * 33} iv {iv:.2f} wait {wait:.2f} slack 10.00"
        f" peer 9.00 rate 0 d 2 aq 2300\n"
    )


def test_summary():
    r = coop_pace_report.parse(["[NET] poll 1800: 59 checks in step, round trip 12 ms\n", SUMMARY])
    s = r["summary"]
    assert s["polls"] == 5400 and s["p99"] == 41.0 and s["stall250"] == 1
    assert s["delay"] == 2 and s["delay_hi"] == 3 and s["rate"] == 0.4
    assert s["starved_ms"] == 12 and s["tails"] == 3
    assert r["checks"] == 59 and r["desync"] is None


def test_partner_unknown():
    r = coop_pace_report.parse([SUMMARY.replace("partner 17.9", "partner ~0.0")])
    assert r["summary"]["partner"] == 0.0


def test_trace_from_skip():
    lines = [trace(g, 300.0, 280.0) for g in range(10)]
    lines += [trace(g, 33.0 + (g % 3), 0.0) for g in range(10, 110)]
    lines.append(trace(110, 120.0, 90.0))
    r = coop_pace_report.parse(lines, skip=10)
    t = r["trace"]
    assert t["polls"] == 101 and t["max"] == 120.0 and t["p50"] == 34.0
    assert t["stall50"] == 1 and t["stall250"] == 0 and t["waits"] == 1


def test_queue_marks():
    new = SUMMARY.replace("refused 0, ratio", "refused 0, dropped 14, queue max 190 ms, ratio")
    lines = [new] + [
        trace(g, 33.0, 0.0).replace("aq 2300", f"aq 2300 hw {2400 + g}") for g in range(5)
    ]
    r = coop_pace_report.parse(lines)
    assert r["summary"]["dropped"] == 14 and r["summary"]["queue_max_ms"] == 190
    assert r["trace"]["queue_hw_ms"] == 2404 // 48
    assert coop_pace_report.queue_max(r) == 50
    old = coop_pace_report.parse([SUMMARY, trace(1, 33.0, 0.0)])
    assert old["summary"]["dropped"] is None and coop_pace_report.queue_max(old) == "-"
    assert coop_pace_report.queue_max(coop_pace_report.parse([new])) == 190


def test_play_audio():
    def line(g, tails, starved, tempo):
        return trace(g, 33.0, 0.0).replace(
            "aq 2300",
            f"aq 2300 hw 2400 ar 0.9800 tails {tails} starved {starved} drop 1 tempo {tempo:.3f} spl 3",
        )

    lines = [line(g, 50, 48000, 1.0) for g in range(10)]
    lines += [
        line(g, 50 + g // 100, 48000 + 48 * g, 0.7 + (g % 10) * 0.01) for g in range(10, 1830)
    ]
    r = coop_pace_report.parse(lines, skip=10)
    p = r["trace"]["play"]
    assert abs(p["minutes"] - 1.0) < 0.01 and p["tails"] == 18 and p["dropped"] == 0
    assert abs(p["starved_ms"] - 1819) < 1 and abs(p["ratio_off_p95"] - 0.02) < 1e-9
    assert p["tempo_p5"] == 0.7 and p["tempo_p95"] == 0.79
    assert coop_pace_report.play(r).endswith("/0.0; 2.0%; 0.70-0.79")
    assert coop_pace_report.play(coop_pace_report.parse([trace(1, 33.0, 0.0)])) == "-"


def test_main_exit_codes(capsys):
    with tempfile.TemporaryDirectory() as d:
        ok = os.path.join(d, "ok.log")
        bad = os.path.join(d, "bad.log")
        empty = os.path.join(d, "empty.log")
        with open(ok, "w") as f:
            f.write(SUMMARY)
        with open(bad, "w") as f:
            f.write(SUMMARY + "[NET] desync: window 12 differs\n")
        with open(empty, "w") as f:
            f.write("[NET] nothing here\n")
        assert coop_pace_report.main([f"mac={ok}"]) == 0
        out = capsys.readouterr().out
        assert "| mac | 5400 | 33.3/35.1/41.0/312 |" in out
        assert coop_pace_report.main([f"deck={bad}"]) == 1
        assert coop_pace_report.main([f"x={empty}"]) == 2
