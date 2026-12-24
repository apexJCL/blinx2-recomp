#!/usr/bin/env python3
"""Read a force-feedback recording (RECOMP_DEBUG=ffb_fake=<path.csv>).

The toolkit's recording device (src/input/ffb_rec.c, openspec change
wheel-page-ffb D11.2) writes one row per device per force tick that
changed something: the sources in force, the mutes, a game mod's request,
the output after the mapping and the strength, and where the wheel was.
This sums a run up so a no-wheel run can be judged without a wheel:

  python3 scripts/ffb_csv.py run/ffb.csv              # the summary
  python3 scripts/ffb_csv.py run/ffb.csv --player 1   # one player
  python3 scripts/ffb_csv.py run/ffb.csv --column out_constant --every 10

The summary: rows and seconds, the share of rows each source was in
(m a mod, p the pad rumble, b the base spring, t a test), the share muted,
the output's peaks, and the effect operations counted by kind.
"""

import argparse
import csv
import sys
from collections import Counter

SOURCES = {"m": "mod", "p": "pad rumble", "b": "base spring", "t": "test"}
PEAKS = ("out_constant", "out_spring_k", "out_damper", "out_vib_mag", "out_rumble_low")


def read_rows(path, player=None):
    """The rows as dicts of strings, optionally one player's (1-based)."""
    with open(path, newline="", encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    if player is not None:
        rows = [r for r in rows if int(r["player"]) == player]
    return rows


def summary(rows):
    """A dict of the run's numbers (see the module's docstring)."""
    out = {"rows": len(rows), "seconds": 0.0, "sources": {}, "muted": 0.0, "peaks": {}}
    if not rows:
        return out
    t = [int(r["t_ms"]) for r in rows]
    out["seconds"] = (max(t) - min(t)) / 1000.0
    for code, name in SOURCES.items():
        n = sum(1 for r in rows if code in r["src"])
        out["sources"][name] = n / len(rows)
    out["muted"] = sum(1 for r in rows if r["mute"] not in ("", "0")) / len(rows)
    for col in PEAKS:
        out["peaks"][col] = max(abs(float(r[col])) for r in rows)
    ops = Counter()
    for r in rows:
        for op in filter(None, r["ops"].split(";")):
            ops[op] += 1
    out["ops"] = dict(sorted(ops.items()))
    return out


def format_summary(s):
    lines = [f"{s['rows']} rows over {s['seconds']:.1f} s"]
    if s["rows"]:
        lines.append(
            "sources: " + ", ".join(f"{name} {share:.0%}" for name, share in s["sources"].items())
        )
        lines.append(f"muted: {s['muted']:.0%}")
        lines.append("peaks: " + ", ".join(f"{k} {v:.3f}" for k, v in s["peaks"].items()))
        if s["ops"]:
            lines.append("ops: " + ", ".join(f"{k} {v}" for k, v in s["ops"].items()))
    return "\n".join(lines)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("csv")
    ap.add_argument("--player", type=int, help="1 to 4: one player's rows")
    ap.add_argument("--column", help="print t_ms and this column instead of the summary")
    ap.add_argument("--every", type=int, default=1, help="with --column: every nth row")
    a = ap.parse_args(argv)
    try:
        rows = read_rows(a.csv, a.player)
    except (OSError, KeyError, ValueError) as e:
        print(f"ffb_csv: {a.csv}: {e}", file=sys.stderr)
        return 1
    if a.column:
        if rows and a.column not in rows[0]:
            print(f"ffb_csv: no column {a.column!r}", file=sys.stderr)
            return 1
        for r in rows[:: max(1, a.every)]:
            print(r["t_ms"], r[a.column])
        return 0
    print(format_summary(summary(rows)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
