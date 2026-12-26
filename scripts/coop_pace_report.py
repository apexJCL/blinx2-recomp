#!/usr/bin/env python3
"""coop_pace_report.py LABEL=LOG [LABEL=LOG ...] [--json]: one table of a
netplay session's pacing from each peer's stdio log (openspec coop-pacing
D1).

Reads, per log:
- the last "[NETPACE] end, polls N: ..." summary (else the last
  "[NETPACE] polls N: ..."): poll intervals (p50, p95, p99, max), waits,
  blocked seconds, stalls over 50/100/250 ms, slack, the partner's slack,
  the input delay (live and range), the time sync's rate and the audio
  counters (underruns, starved ms, tails, refused, and since the queue
  ceiling, dropped periods and the queue's high-water mark);
- the per-poll trace (RECOMP_TRACE=net_pace, "[NETPACE] g N t ... iv ...")
  when present: the interval percentiles are then taken from it exactly,
  from poll --skip on (the boot and the menus are not play), and its
  "aq Q hw H" fields give the audio queue's high-water mark in play (ms);
- "[NET] poll N: C checks in step" lines and "[NET] desync:" lines.

Prints a markdown table, or JSON with --json. Exit 0, or 1 when a log
reports a desync, 2 when a log has neither a summary nor a trace.
"""

import argparse
import json
import re
import sys

SUMMARY = re.compile(
    r"^\[NETPACE\] (?:end, )?polls (\d+): interval p50 ([\d.]+) p95 ([\d.]+) p99 ([\d.]+)"
    r" max ([\d.]+) ms; waits (\d+) \(([\d.]+) s\), >50 ms (\d+), >100 ms (\d+),"
    r" >250 ms (\d+); slack (-?[\d.]+) ms \(spread ([\d.]+)\), partner ~?(-?[\d.]+);"
    r" delay (\d+) \((\d+)-(\d+)\)(?: auto)?; rate ([+-]?[\d.]+)%; audio underruns (\d+),"
    r" starved (\d+) ms, tails (\d+), refused (\d+)"
    r"(?:, dropped (\d+), queue max (\d+) ms)?"
)
TRACE = re.compile(
    r"^\[NETPACE\] g (\d+) t (\d+) iv (-?[\d.]+) wait ([\d.]+) slack (-?[\d.]+)"
    r" peer (-?[\d.]+) rate (-?\d+) d (\d+)(?: aq (-?\d+)(?: hw (\d+))?)?"
)
CHECKS = re.compile(r"^\[NET\] poll (\d+): (\d+) checks in step")
DESYNC = re.compile(r"^\[NET\] desync: (.*)")


def pct(values, p):
    if not values:
        return None
    s = sorted(values)
    k = max(0, min(len(s) - 1, int(round(p / 100.0 * len(s) + 0.5)) - 1))
    return s[k]


def parse(lines, skip=0):
    """A dict of what the log says; 'summary' None when it has none."""
    out = {"summary": None, "trace": None, "checks": 0, "desync": None}
    iv, waits, hw = [], [], []
    for line in lines:
        m = SUMMARY.match(line)
        if m:
            g = m.groups()
            out["summary"] = {
                "polls": int(g[0]),
                "p50": float(g[1]),
                "p95": float(g[2]),
                "p99": float(g[3]),
                "max": float(g[4]),
                "waits": int(g[5]),
                "blocked_s": float(g[6]),
                "stall50": int(g[7]),
                "stall100": int(g[8]),
                "stall250": int(g[9]),
                "slack": float(g[10]),
                "spread": float(g[11]),
                "partner": float(g[12]),
                "delay": int(g[13]),
                "delay_lo": int(g[14]),
                "delay_hi": int(g[15]),
                "rate": float(g[16]),
                "underruns": int(g[17]),
                "starved_ms": int(g[18]),
                "tails": int(g[19]),
                "refused": int(g[20]),
                "dropped": int(g[21]) if g[21] is not None else None,
                "queue_max_ms": int(g[22]) if g[22] is not None else None,
            }
            continue
        m = TRACE.match(line)
        if m:
            g = int(m.group(1))
            if g >= skip:
                v = float(m.group(3))
                if v >= 0:
                    iv.append(v)
                waits.append(float(m.group(4)))
                if m.group(10) is not None:
                    hw.append(int(m.group(10)))
            continue
        m = CHECKS.match(line)
        if m:
            out["checks"] = int(m.group(2))
            continue
        m = DESYNC.match(line)
        if m:
            out["desync"] = m.group(1)
    if iv:
        out["trace"] = {
            "polls": len(iv),
            "p50": pct(iv, 50),
            "p95": pct(iv, 95),
            "p99": pct(iv, 99),
            "max": max(iv),
            "waits": sum(1 for w in waits if w >= 1.0),
            "blocked_s": sum(waits) / 1000.0,
            "stall50": sum(1 for w in waits if w > 50),
            "stall100": sum(1 for w in waits if w > 100),
            "stall250": sum(1 for w in waits if w > 250),
            "queue_hw_ms": max(hw) // 48 if hw else None,
        }
    return out


COLS = [
    ("peer", "{label}"),
    ("polls", "{polls}"),
    ("interval p50/p95/p99/max ms", "{p50:.1f}/{p95:.1f}/{p99:.1f}/{max:.0f}"),
    ("waits", "{waits}"),
    ("blocked s", "{blocked_s:.1f}"),
    (">50/>100/>250 ms", "{stall50}/{stall100}/{stall250}"),
    ("slack/partner ms", "{slack}"),
    ("delay", "{delay}"),
    ("rate", "{rate}"),
    ("audio under/starved ms/tails/refused/dropped", "{audio}"),
    ("audio queue max ms", "{qmax}"),
    ("checks", "{checks}"),
    ("desync", "{desync}"),
]


def row(label, r):
    s = r["summary"] or {}
    t = r["trace"] or s
    v = {
        "label": label,
        "polls": t.get("polls", "-"),
        "p50": t.get("p50") or 0,
        "p95": t.get("p95") or 0,
        "p99": t.get("p99") or 0,
        "max": t.get("max") or 0,
        "waits": t.get("waits", "-"),
        "blocked_s": t.get("blocked_s", 0.0),
        "stall50": t.get("stall50", "-"),
        "stall100": t.get("stall100", "-"),
        "stall250": t.get("stall250", "-"),
        "slack": f"{s['slack']:.1f}/{s['partner']:.1f}" if s else "-",
        "delay": f"{s['delay']} ({s['delay_lo']}-{s['delay_hi']})" if s else "-",
        "rate": f"{s['rate']:+.1f}%" if s else "-",
        "audio": (
            f"{s['underruns']}/{s['starved_ms']}/{s['tails']}/{s['refused']}"
            + (f"/{s['dropped']}" if s.get("dropped") is not None else "/-")
            if s
            else "-"
        ),
        "qmax": queue_max(r),
        "checks": r["checks"],
        "desync": r["desync"] or "no",
    }
    return "| " + " | ".join(fmt.format(**v) for _, fmt in COLS) + " |"


def queue_max(r):
    """The audio queue's high-water mark: in play from the trace, else the
    summary's (the whole session)."""
    t, s = r["trace"] or {}, r["summary"] or {}
    if t.get("queue_hw_ms") is not None:
        return t["queue_hw_ms"]
    if s.get("queue_max_ms") is not None:
        return s["queue_max_ms"]
    return "-"


def table(results):
    head = "| " + " | ".join(name for name, _ in COLS) + " |"
    sep = "|" + "---|" * len(COLS)
    return "\n".join([head, sep] + [row(label, r) for label, r in results])


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("logs", nargs="+", help="LABEL=PATH")
    ap.add_argument("--skip", type=int, default=0, help="trace polls before this are left out")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    results = []
    for spec in a.logs:
        label, _, path = spec.partition("=")
        if not path:
            label, path = path or spec, spec
        with open(path, encoding="utf-8", errors="replace") as f:
            results.append((label, parse(f, a.skip)))
    if a.json:
        print(json.dumps({label: r for label, r in results}, indent=1))
    else:
        print(table(results))
    if any(r["summary"] is None and r["trace"] is None for _, r in results):
        return 2
    return 1 if any(r["desync"] for _, r in results) else 0


if __name__ == "__main__":
    sys.exit(main())
