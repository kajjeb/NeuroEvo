"""Compare the stall modes off / A / B from one saved champion, on the PC.

Usage (after `pio run -e stall_bench`):
    python tools/stall_compare.py champion.txt [gens] [seeds] [warm]

champion.txt holds one NEVO line: copy it from the Cardputer's serial monitor
after pressing X (the line after "[snapshot] "), or make one on the PC with
    .pio/build/stall_bench/program make 1 10000 600000 > champion.txt

Every mode runs from the same champion with the same seeds (1..seeds), so the
only difference between the runs is the stall mode. The runs are spread over
the PC's cores. Results, not speed, carry over to the device.

warm (default 10000): each run first trains with mode off until the stall
reaches this again, then switches to its mode. Loading a champion rebuilds
the population, and that alone often ends a stall, so without the warm-up
"off" looks as good as the stall-breakers. 0 = no warm-up.
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

LINE = re.compile(r"\[end\] (\S+) seed (\d+) gen (\d+) fitness (-?\d+) loss ([\d.]+)% random ([\d.]+)% "
                  r"restarts (\d+) first_improve (-?\d+)")


def program():
    base = os.path.join(".pio", "build", "stall_bench", "program")
    return base + ".exe" if os.name == "nt" else base


def run(args):
    champ, mode, seed, gens, warm = args
    out = subprocess.run([program(), "run", champ, mode, str(seed), str(gens), str(gens), str(warm)],
                         capture_output=True, text=True, check=True).stdout
    m = LINE.search(out)
    return mode, seed, float(m.group(5)), float(m.group(6)), int(m.group(4)), int(m.group(8))


def main():
    champ = sys.argv[1]
    gens = int(sys.argv[2]) if len(sys.argv) > 2 else 20000
    seeds = int(sys.argv[3]) if len(sys.argv) > 3 else 5
    warm = int(sys.argv[4]) if len(sys.argv) > 4 else 10000
    jobs = [(champ, mode, s, gens, warm) for mode in ("off", "A", "B") for s in range(1, seeds + 1)]
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
        results = list(pool.map(run, jobs))
    print(f"{gens} generations per run after a warm-up to stall {warm}, seeds 1..{seeds}")
    print("mode  seed  lose vs perfect  random score  fitness  first improvement")
    for mode, seed, loss, rnd, fit, first in results:
        print(f"{mode:4}  {seed:4}  {loss:14.2f}%  {rnd:11.1f}%  {fit:7}  {first if first >= 0 else 'none':>8}")
    print("\nmode  mean fitness  mean lose%  mean random%  runs improved")
    for mode in ("off", "A", "B"):
        r = [x for x in results if x[0] == mode]
        n = len(r)
        print(f"{mode:4}  {sum(x[4] for x in r) / n:12.1f}  {sum(x[2] for x in r) / n:10.2f}  "
              f"{sum(x[3] for x in r) / n:12.1f}  {sum(1 for x in r if x[5] >= 0)}/{n}")


if __name__ == "__main__":
    main()
