#!/usr/bin/env python3
"""Sums up tournaments from gateway serial logs (step 1e board test).

Reads the gateway's "[tournament N] over after G games: A w wins, B w wins, d draws"
lines from one or more log files (e.g. from `pio device monitor -f log2file`),
and prints each tournament and the totals per node, one block per file, so a
baseline log and a test log can be compared side by side.

    python3 tools/tournament_log.py baseline.log test.log
    python3 tools/tournament_log.py ~/dev/NeuroEvo-logs/gateway    # a folder: every .log in it, oldest first

With no argument it reads ~/dev/NeuroEvo-logs/gateway (where tools/monitor.sh writes).
"""
import glob
import os
import re
import sys

# The gateway's end-of-tournament line (src/gateway/main.cpp, tournamentEnded).
LINE = re.compile(
    r"\[tournament (\d+)\] (over|stopped) after (\d+) games: (.+?) (\d+) wins, (.+?) (\d+) wins, (\d+) draws")


def summarize(path):
    totals = {}   # name -> [games, wins, draws, losses]
    rows = []
    with open(path, errors="replace") as f:
        for text in f:
            m = LINE.search(text)
            if not m:
                continue
            tid, state, games = m.group(1), m.group(2), int(m.group(3))
            a, aw, b, bw, draws = m.group(4), int(m.group(5)), m.group(6), int(m.group(7)), int(m.group(8))
            rows.append((tid, state, games, a, aw, b, bw, draws))
            for name, w, l in ((a, aw, bw), (b, bw, aw)):
                t = totals.setdefault(name, [0, 0, 0, 0])
                t[0] += games
                t[1] += w
                t[2] += draws
                t[3] += l
    print(f"== {path}: {len(rows)} tournaments")
    for tid, state, games, a, aw, b, bw, draws in rows:
        print(f"  #{tid:>3} {state:7} {games:5} games  {a} {aw}  {b} {bw}  draws {draws}")
    for name, (games, w, d, l) in totals.items():
        if games:
            print(f"  {name:12} {games:6} games  wins {100 * w / games:5.1f}%  draws {100 * d / games:5.1f}%"
                  f"  losses {100 * l / games:5.1f}%  net {w - l:+d}")
    print()


if __name__ == "__main__":
    args = sys.argv[1:] or [os.path.expanduser("~/dev/NeuroEvo-logs/gateway")]
    files = []
    for a in args:
        a = os.path.expanduser(a)
        if os.path.isdir(a):
            files += sorted(glob.glob(os.path.join(a, "**", "*.log"), recursive=True), key=os.path.getmtime)
        else:
            files.append(a)
    if not files:
        print("No .log files found in", args)
        sys.exit(1)
    for p in files:
        summarize(p)
