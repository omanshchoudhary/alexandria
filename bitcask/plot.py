import csv
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

DATA = "#257de0"
HINTS = "#f47230"
INK = "#191919"
MUTED = "#666666"
AXIS = "#c2c2c2"
MB = 1_000_000


def main(source, target):
    with open(source, newline="") as f:
        rows = list(csv.DictReader(f))

    sizes = {(int(r["bytes_before"]), int(r["data_bytes_after"]), int(r["hint_bytes_after"])) for r in rows}
    if len(sizes) != 1:
        sys.exit("the runs have different disk sizes")
    before, data, hints = (size / MB for size in sizes.pop())

    fig, ax = plt.subplots(figsize=(7, 2.9), layout="constrained")
    bar = {"height": 0.5, "edgecolor": "white", "linewidth": 1.5}
    ax.barh(["Before merge", "After merge"], [before, data], color=DATA, label="Data files", **bar)
    ax.barh(["After merge"], [hints], left=[data], color=HINTS, label="Hint files", **bar)

    ax.text(before + 1.5, 0, f"{before:.1f} MB", va="center", color=INK)
    ax.text(data + hints + 1.5, 1, f"{data + hints:.1f} MB  ({data:.1f} data + {hints:.1f} hints)", va="center", color=INK)

    ax.invert_yaxis()
    ax.set_xlim(0, before * 1.14)
    ax.set_xticks(range(0, int(before) + 1, 20))
    ax.set_xlabel("Disk size in MB (lower is better)", color=MUTED)
    ax.set_title("Disk size after 1M writes to 100k keys", color=INK, loc="left")
    ax.tick_params(axis="x", colors=MUTED, length=0)
    ax.tick_params(axis="y", colors=INK, length=0)
    ax.spines[["top", "right", "bottom"]].set_visible(False)
    ax.spines["left"].set_color(AXIS)
    ax.legend(frameon=False, labelcolor=MUTED, loc="lower right", bbox_to_anchor=(1, 0.08))
    fig.savefig(target, dpi=200)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: plot.py <input.csv> <output.png>")
    main(sys.argv[1], sys.argv[2])
