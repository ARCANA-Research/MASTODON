#!/usr/bin/env python3

import argparse
import csv
import os
import re
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.ticker import FixedLocator, NullLocator, FuncFormatter, MaxNLocator
from matplotlib.transforms import ScaledTranslation

import mastodon_sweep

# Traces are read from MASTODON/MASTODON_PAPER_OUTPUT/Figure15
ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.join(ROOT_DIR, "MASTODON")
RESULTS_DIR = os.path.join(ROOT_DIR, "results")
FIGURES_DIR = os.path.join(ROOT_DIR, "figures")
HERE = os.path.join(REPO, "MASTODON_PAPER_OUTPUT", "Figure15")
OUT_STEM = os.path.join(FIGURES_DIR, "figure_15")

# Lane counts and issue widths that runFrontEndAnalysis.sh simulates
SWEEP_VALUES = [1, 2, 4, 8, 16, 32, 64, 128, 256, 512]

# Issue widths drawn as lines, in legend order. IW=512 is the normalization baseline.
BASE_IW = 512
LINE_IWS = [256, 128, 64, 32, 16, 8, 4, 2, 1]

# One panel per operation: (operation in the traces, CSV name, caption)
PANELS = [("ADD", "figure_15a", "(a)"), ("QRDIV16", "figure_15b", "(b)")]

COLORS = {
    256: "#7030a0", 128: "#002060", 64: "#0070c0", 32: "#00b0f0", 16: "#00b050",
    8: "#92d050", 4: "#ffc000", 2: "#ff0000", 1: "#c00000",
}
AXES_WIDTH, AXES_HEIGHT = 4.04, 2.0  # Plot area of each panel
PANEL_SPACING = 6.14                 # From the left edge of (a)'s plot area to the left edge of (b)'s
LINE_WIDTH = 2.3                     # Issue-width lines
THIN_LINE = 0.72                     # Plot area border, ticks and gridlines
GRID_COLOR = "#d9d9d9"


TRACE_RE = re.compile(r"^(?P<op>[A-Z0-9]+)-(?P<lanes>\d+)L-iw(?P<iw>\d+)\.out$")


def read_tail(path, nbytes=200_000):
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        f.seek(max(0, size - nbytes))
        return f.read().decode("latin1")


def ensure_traces(ops):
    """Run runFrontEndAnalysis.sh for the ops whose traces are missing or unfinished."""
    traces = [os.path.join(HERE, f"{op}-sweep", f"{op}-{lanes}L-iw{iw}.out")
              for op in ops for lanes in SWEEP_VALUES for iw in SWEEP_VALUES]

    def sweep_env(missing):
        missing_sweeps = {os.path.basename(os.path.dirname(path)) for path in missing}
        return {"OPS": " ".join(op for op in ops if f"{op}-sweep" in missing_sweeps)}

    mastodon_sweep.ensure_traces("runFrontEndAnalysis.sh", traces, sweep_env)


def collect_traces(root):
    """Parse every <OP>-sweep/*.out under root. Returns {op: {(iw, lanes): cycles}}."""
    if not os.path.isdir(root):
        raise SystemExit(f"{root} does not exist; run scripts/plot_figure15.py without --no-traces")
    rows, problems = [], []
    sweeps = sorted(d for d in os.listdir(root)
                    if d.endswith("-sweep") and os.path.isdir(os.path.join(root, d)))
    if not sweeps:
        raise SystemExit(f"no <OP>-sweep folders in {root}; use --no-traces to plot the CSVs")
    for sweep in sweeps:
        for fname in sorted(os.listdir(os.path.join(root, sweep))):
            m = TRACE_RE.match(fname)
            if not m:
                continue
            op, lanes, iw = m["op"], int(m["lanes"]), int(m["iw"])
            path = os.path.join(root, sweep, fname)
            tail = read_tail(path)
            cyc = re.search(r"Simulated Cycles: (\d+)", tail)
            if not cyc:
                problems.append(f"{sweep}/{fname}: no 'Simulated Cycles' (unfinished or crashed)")
                continue
            got_iw = re.search(r"ISSUE_WIDTH = (\d+)", tail)
            got_cfg = re.search(r"Config: \S*-(\d+)L\.config", tail)
            if got_iw and int(got_iw.group(1)) != iw:
                problems.append(f"{sweep}/{fname}: ran at ISSUE_WIDTH={got_iw.group(1)}, name says {iw}")
                continue
            if got_cfg and int(got_cfg.group(1)) != lanes:
                problems.append(f"{sweep}/{fname}: config has {got_cfg.group(1)} lanes, name says {lanes}")
                continue
            rows.append((iw, lanes, op, int(cyc.group(1))))

    print(f"read {len(rows)} traces from {', '.join(sweeps)}")
    for p in problems:
        print(f"  skipped {p}")
    data = defaultdict(dict)
    for iw, lanes, op, cyc in rows:
        data[op][(iw, lanes)] = cyc
    return data


def write_csv(path, op, cycles):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Issue Width", "Lanes", "Operation", "Cycles", "Normalized"])
        for (iw, lanes) in sorted(cycles):
            base = cycles.get((BASE_IW, lanes))
            w.writerow([iw, lanes, op, cycles[(iw, lanes)],
                        f"{cycles[(iw, lanes)] / base:.4f}" if base else ""])
    print(f"wrote {path}")


def load(path):
    cycles = {}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            cycles[(int(row["Issue Width"]), int(row["Lanes"]))] = int(row["Cycles"])
    return cycles


def plot_panel(fig, ax, op, caption, cycles, log_y):
    lanes = sorted({l for (_, l) in cycles})
    missing = [l for l in lanes if (BASE_IW, l) not in cycles]
    if missing:
        raise SystemExit(f"{op}: no IW={BASE_IW} run for lanes {missing}")

    max_y = 1.0
    for iw in LINE_IWS:
        xs = [l for l in lanes if (iw, l) in cycles]
        ys = [cycles[(iw, l)] / cycles[(BASE_IW, l)] for l in xs]
        max_y = max([max_y] + ys)
        ax.plot(xs, ys, color=COLORS[iw], linewidth=LINE_WIDTH, solid_joinstyle="round")

    ax.set_xscale("log", base=2)
    ax.set_xlim(min(lanes), max(lanes))
    ax.xaxis.set_major_locator(FixedLocator(lanes))
    ax.xaxis.set_minor_locator(NullLocator())
    ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{int(v)}"))

    if log_y:
        ax.set_yscale("log", base=2)
        # Powers of two starting at 1 (the ideal); every other power if the range is tall.
        ticks = [2 ** e for e in range(0, 12) if 2 ** e <= max_y * 1.05]
        if len(ticks) > 6:
            ticks = ticks[::2]
        ax.yaxis.set_major_locator(FixedLocator(ticks))
        ax.yaxis.set_minor_locator(NullLocator())
    else:
        # At most 5 gridline steps of 1, 2 or 5 times a power of ten, with the top gridline above the data
        y_locator = MaxNLocator(nbins=5, steps=[1, 2, 5, 10])
        ax.set_ylim(0, y_locator.tick_values(0, max_y)[-1])
        ax.yaxis.set_major_locator(y_locator)
    ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))

    ax.grid(True, axis="y", color=GRID_COLOR, linewidth=THIN_LINE)
    ax.set_axisbelow(True)
    for spine in ax.spines.values():
        spine.set_linewidth(THIN_LINE)
    ax.tick_params(axis="x", labelrotation=90, length=4.7, width=THIN_LINE, pad=6)
    ax.tick_params(axis="y", length=6.2, width=THIN_LINE, pad=10)

    # Titles are placed in inches from the bottom-left corner of the plot area
    from_axes = fig.dpi_scale_trans + ScaledTranslation(0, 0, ax.transAxes)
    title = dict(fontsize=19, transform=from_axes)

    # The y-axis title sits 0.18 in left of the tick labels, whose width depends on the data
    fig.canvas.draw()
    labels_left = min(label.get_window_extent().x0 for label in ax.get_yticklabels() if label.get_text())
    labels_left = (labels_left - ax.get_window_extent().x0) / fig.dpi
    fig.text(labels_left - 0.18, 0.72, "(normalized to Ideal)", rotation=90,
             rotation_mode="anchor", ha="center", va="bottom", **title)
    fig.text(labels_left - 0.18 - 0.37, 0.72, "Number of Cycles", fontweight="bold", rotation=90,
             rotation_mode="anchor", ha="center", va="bottom", **title)

    fig.text(AXES_WIDTH / 2, -0.87, "Number of Datapaths", fontweight="bold", ha="center",
             va="center", **title)
    fig.text(AXES_WIDTH / 2, -1.26, caption, fontsize=20, fontweight="bold", ha="center",
             va="center", transform=from_axes)


def plot(panels, log_y):
    plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 17})
    fig_width, fig_height = PANEL_SPACING + AXES_WIDTH + 4, AXES_HEIGHT + 4
    axes_left, axes_bottom = 2, 2  # Inches from the bottom-left corner of the figure
    fig = plt.figure(figsize=(fig_width, fig_height))

    axes = []
    for i, (op, caption, cycles) in enumerate(panels):
        ax = fig.add_axes([(axes_left + i * PANEL_SPACING) / fig_width, axes_bottom / fig_height,
                           AXES_WIDTH / fig_width, AXES_HEIGHT / fig_height])
        plot_panel(fig, ax, op, caption, cycles, log_y)
        axes.append(ax)

    # One legend for both panels, above the plots. Its center is given in inches from (a)'s plot area.
    from_axes_a = fig.dpi_scale_trans + ScaledTranslation(0, 0, axes[0].transAxes)
    handles = [Line2D([], [], color=COLORS[iw], linewidth=LINE_WIDTH) for iw in LINE_IWS]
    fig.legend(handles, [f"IW={iw}" for iw in LINE_IWS], ncol=len(LINE_IWS), frameon=False,
               loc="center", bbox_to_anchor=(4.43, AXES_HEIGHT + 0.40), bbox_transform=from_axes_a,
               handlelength=1.26, handletextpad=0.1, columnspacing=0.55, borderpad=0, borderaxespad=0)

    os.makedirs(FIGURES_DIR, exist_ok=True)
    fig.savefig(f"{OUT_STEM}.png", dpi=300, bbox_inches="tight", pad_inches=0.05)
    plt.close(fig)
    print(f"wrote {OUT_STEM}.png")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--log", action="store_true", help="log2 y-axis (default linear)")
    ap.add_argument("--no-traces", action="store_true",
                    help="plot the existing CSVs instead of re-reading the .out traces")
    args = ap.parse_args()

    if not args.no_traces:
        ensure_traces([op for op, _, _ in PANELS])
    data = None if args.no_traces else collect_traces(HERE)

    panels = []
    for op, csv_name, caption in PANELS:
        path = os.path.join(RESULTS_DIR, csv_name + ".csv")
        if data is None:
            if not os.path.exists(path):
                raise SystemExit(f"{path} not found; run without --no-traces first")
            cycles = load(path)
        else:
            if op not in data:
                raise SystemExit(f"no {op}-sweep traces in {HERE}")
            cycles = data[op]
            write_csv(path, op, cycles)
        panels.append((op, caption, cycles))
    plot(panels, log_y=args.log)


if __name__ == "__main__":
    main()
