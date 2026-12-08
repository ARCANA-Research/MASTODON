#!/usr/bin/env python3

import argparse
import csv
import math
import os
import re
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.ticker import FixedLocator, NullLocator, FuncFormatter, MultipleLocator
from matplotlib.transforms import ScaledTranslation

import mastodon_sweep

# Traces are read from MASTODON/MASTODON_PAPER_OUTPUT/Figure16
ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.join(ROOT_DIR, "MASTODON")
RESULTS_DIR = os.path.join(ROOT_DIR, "results")
FIGURES_DIR = os.path.join(ROOT_DIR, "figures")
HERE = os.path.join(REPO, "MASTODON_PAPER_OUTPUT", "Figure16")
CSV = os.path.join(RESULTS_DIR, "figure_16a.csv")
OUT_STEM = os.path.join(FIGURES_DIR, "figure_16a")
BASE_IW = 128
ISSUE_WIDTHS = [4, 8, 16, 32, 64, 128]  # Issue widths that runComplexFrontEnd.sh simulates

KERNELS = {
    "DB_SEARCH": "SEARCH",
    "DIS_HAMMING": "HAMMING",
    "IMG_BRIGHTNESS": "BRIGHTNESS",
    "IMG_CONV": "CONV",
    "IMG_GRAYSCALE": "GREYSCALE",
    "IMG_INVERT": "INVERT",
    "IMG_MAXPOOL": "MAXPOOL",
    "LIN_MMUL": "MMUL",
    "LIN_MVMUL": "MVMUL",
}

COLORS = {
    "SEARCH": "#4285f4", "HAMMING": "#ea4335", "BRIGHTNESS": "#fbbc04",
    "CONV": "#34a853", "GREYSCALE": "#ff6d01", "INVERT": "#46bdc6",
    "MAXPOOL": "#0a49b0", "MMUL": "#9c1b10", "MVMUL": "#977102",
}
AXES_WIDTH, AXES_HEIGHT = 3.24, 1.69  # Plot area
LINE_WIDTH = 2.3                      # Kernel lines
THIN_LINE = 0.72                      # Plot area border, ticks and gridlines
GRID_COLOR = "#d9d9d9"


def read_tail(path, nbytes=400_000):
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        f.seek(max(0, size - nbytes))
        return f.read().decode("latin1")


def ensure_traces():
    """Run runComplexFrontEnd.sh for the kernels whose traces are missing or unfinished."""
    traces = [os.path.join(HERE, f"iw{iw}", f"{trace}.out") for trace in KERNELS for iw in ISSUE_WIDTHS]

    def sweep_env(missing):
        missing_files = {os.path.basename(path) for path in missing}
        return {"APPS": " ".join(trace for trace in KERNELS if f"{trace}.out" in missing_files)}

    mastodon_sweep.ensure_traces("runComplexFrontEnd.sh", traces, sweep_env)


def collect_traces(root, out_csv):
    """Parse every iw<W>/<KERNEL>.out under root and rewrite out_csv."""
    if not os.path.isdir(root):
        raise SystemExit(f"{root} does not exist; run scripts/plot_figure16a.py without --no-traces")
    rows, problems = [], []
    iw_dirs = sorted((d for d in os.listdir(root)
                      if re.fullmatch(r"iw\d+", d) and os.path.isdir(os.path.join(root, d))),
                     key=lambda d: int(d[2:]))
    if not iw_dirs:
        raise SystemExit(f"no iw<W> folders in {root}; use --no-traces to plot the CSV")
    for d in iw_dirs:
        iw = int(d[2:])
        for trace, label in KERNELS.items():
            path = os.path.join(root, d, f"{trace}.out")
            if not os.path.exists(path):
                problems.append(f"{d}/{trace}.out: missing")
                continue
            tail = read_tail(path)
            cyc = re.search(r"Simulated Cycles: (\d+)", tail)
            if not cyc:
                problems.append(f"{d}/{trace}.out: no 'Simulated Cycles' (unfinished or crashed)")
                continue
            got_iw = re.search(r"ISSUE_WIDTH = (\d+)", tail)
            if got_iw and int(got_iw.group(1)) != iw:
                problems.append(f"{d}/{trace}.out: ran at ISSUE_WIDTH={got_iw.group(1)}, folder says {iw}")
                continue
            rows.append((iw, label, int(cyc.group(1))))

    os.makedirs(os.path.dirname(os.path.abspath(out_csv)), exist_ok=True)
    with open(out_csv, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Issue Width", "Kernel", "Cycles"])
        w.writerows(rows)
    print(f"read {len(rows)} traces from {', '.join(iw_dirs)} -> {os.path.basename(out_csv)}")
    for p in problems:
        print(f"  skipped {p}")


def load(path):
    data = defaultdict(dict)  # kernel -> {iw: cycles}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            data[row["Kernel"]][int(row["Issue Width"])] = int(row["Cycles"])
    return data


def plot(data, log_y):
    plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 17})
    fig_width, fig_height = AXES_WIDTH + 4, AXES_HEIGHT + 4
    axes_left, axes_bottom = 2, 2  
    fig = plt.figure(figsize=(fig_width, fig_height))
    ax = fig.add_axes([axes_left / fig_width, axes_bottom / fig_height,
                       AXES_WIDTH / fig_width, AXES_HEIGHT / fig_height])
    
    from_axes = fig.dpi_scale_trans + ScaledTranslation(0, 0, ax.transAxes)

    all_iws, max_y = set(), 1.0
    for i, label in enumerate(KERNELS.values()):
        cyc = data.get(label, {})
        if BASE_IW not in cyc:
            print(f"  {label}: no IW={BASE_IW} run, left out of the plot")
            continue
        xs = sorted(cyc)
        all_iws.update(xs)
        ys = [cyc[iw] / cyc[BASE_IW] for iw in xs]
        max_y = max(max_y, max(ys))
        ax.plot(xs, ys, color=COLORS[label], linewidth=LINE_WIDTH,
                solid_capstyle="round", solid_joinstyle="round")

        # Legend above the plot, three kernels per row
        row, col = divmod(i, 3)
        x, y = -1.50 + 1.81 * col, AXES_HEIGHT + 0.92 - 0.29 * row
        fig.add_artist(Line2D([x, x + 0.27], [y, y], transform=from_axes, color=COLORS[label],
                              linewidth=LINE_WIDTH, solid_capstyle="round"))
        fig.text(x + 0.30, y, label, fontsize=15, va="center", transform=from_axes)

    ax.set_xscale("log", base=2)
    ax.set_xlim(max(all_iws), min(all_iws))  # Largest IW on the left
    ax.xaxis.set_major_locator(FixedLocator(sorted(all_iws)))
    ax.xaxis.set_minor_locator(NullLocator())
    ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{int(v)}"))

    if log_y:
        ax.set_yscale("log", base=2)
        ax.yaxis.set_minor_locator(NullLocator())
        ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
    else:
        ax.set_ylim(0, 4 * math.ceil(max_y / 4))
        ax.yaxis.set_major_locator(MultipleLocator(4))
        ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))

    ax.grid(True, axis="y", color=GRID_COLOR, linewidth=THIN_LINE)
    ax.set_axisbelow(True)
    for spine in ax.spines.values():
        spine.set_linewidth(THIN_LINE)
    ax.tick_params(axis="x", length=4.7, width=THIN_LINE, pad=12)
    ax.tick_params(axis="y", length=6.2, width=THIN_LINE, pad=10)

    title = dict(fontsize=19, transform=from_axes, va="baseline")
    
    fig.text(-1.19, 0.62, "Execution Time", fontweight="bold", rotation=90,
             rotation_mode="anchor", ha="center", **title)
    fig.text(-0.81, 0.62, f"(norm. to IW={BASE_IW})", rotation=90,
             rotation_mode="anchor", ha="center", **title)
    fig.text(AXES_WIDTH / 2, -0.83, "Issue Width", fontweight="bold", ha="center", **title)
    fig.text(AXES_WIDTH / 2, -1.21, "(a)", fontsize=20, fontweight="bold", ha="center",
             va="baseline", transform=from_axes)

    os.makedirs(FIGURES_DIR, exist_ok=True)
    fig.savefig(f"{OUT_STEM}.png", dpi=300, bbox_inches="tight", pad_inches=0.05)
    plt.close(fig)
    print(f"wrote {OUT_STEM}.png")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--log", action="store_true", help="log2 y-axis (default linear)")
    ap.add_argument("--csv", default=CSV)
    ap.add_argument("--no-traces", action="store_true",
                    help="plot the existing CSV instead of re-reading the .out traces")
    args = ap.parse_args()

    if not args.no_traces:
        ensure_traces()
        collect_traces(HERE, args.csv)
    plot(load(args.csv), log_y=args.log)


if __name__ == "__main__":
    main()
