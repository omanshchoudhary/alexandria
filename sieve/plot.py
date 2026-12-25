import csv
import sys
from collections import defaultdict

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

COLORS = {"SIEVE": "#257de0", "LRU": "#f47230"}
INK = "#191919"
MUTED = "#666666"
GRID = "#e7e7e7"
AXIS = "#c2c2c2"


def main(source, target):
    series = defaultdict(list)
    with open(source, newline="") as f:
        for row in csv.DictReader(f):
            point = (float(row["cache_percent"]), float(row["miss_ratio"]))
            series[row["algorithm"]].append(point)

    fig, ax = plt.subplots(figsize=(7, 4.5), layout="constrained")
    for name, points in series.items():
        xs, ys = zip(*sorted(points))
        ax.plot(xs, ys, color=COLORS[name], linewidth=2, marker="o", markersize=8,
                markeredgecolor="white", markeredgewidth=2, label=name)

    ticks = sorted({x for points in series.values() for x, _ in points})
    ax.set_xscale("log")
    ax.set_xticks(ticks, [f"{x:g}%" for x in ticks])
    ax.minorticks_off()
    ax.set_ylim(0, 1)
    ax.set_xlabel("Cache size (% of keys, log scale)", color=MUTED)
    ax.set_ylabel("Miss ratio (lower is better)", color=MUTED)
    ax.set_title("Miss ratio on a synthetic Zipf workload", color=INK, loc="left")
    ax.tick_params(colors=MUTED, length=0)
    ax.grid(axis="y", color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.spines[["top", "right", "left"]].set_visible(False)
    ax.spines["bottom"].set_color(AXIS)
    ax.legend(frameon=False, labelcolor=MUTED)
    fig.savefig(target, dpi=200)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: plot.py <input.csv> <output.png>")
    main(sys.argv[1], sys.argv[2])
