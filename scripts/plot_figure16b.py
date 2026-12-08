#!/usr/bin/env python3

import csv
import glob
import os
import re

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle
from matplotlib.ticker import MultipleLocator, PercentFormatter
from matplotlib.transforms import ScaledTranslation

import mastodon_sweep

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.join(ROOT_DIR, "MASTODON")
RESULTS_DIR = os.path.join(ROOT_DIR, "results")
FIGURES_DIR = os.path.join(ROOT_DIR, "figures")
HERE = os.path.join(REPO, "MASTODON_PAPER_OUTPUT", "Figure16")
CSV = os.path.join(RESULTS_DIR, "figure_16b.csv")
OUT_STEM = os.path.join(FIGURES_DIR, "figure_16b")
TRACE_RE = re.compile(r"iw(\d+)/IMG_GRAYSCALE\.out$")
ISSUE_WIDTHS = [4, 8, 16, 32, 64, 128]  # Issue widths that runComplexFrontEnd.sh simulates

COLORS = {"Issue": "#fbbc04", "Flush": "#ea4335", "Stall": "#4285f4", "Execute": "#34a853"}  # Legend order
AXES_WIDTH, AXES_HEIGHT = 3.48, 1.37  # Plot area
BAR_WIDTH = 0.4                       # Fraction of the space for one bar
THIN_LINE = 0.72                      # Bar edges, plot area border, ticks and gridlines
GRID_COLOR = "#d9d9d9"


def read_tail(path, nbytes=200_000):
    """Last nbytes of the file, grown until the stats block is included."""
    size = os.path.getsize(path)
    while True:
        with open(path, "rb") as f:
            f.seek(max(0, size - nbytes))
            text = f.read().decode("utf-8", "replace")
        if "Front-End Stall Cycles" in text or nbytes >= size:
            return text
        nbytes *= 4


def stat(text, label, path):
    m = re.search(re.escape(label) + r"\s*(?:=|:)\s*(\d+)", text)
    if not m:
        raise ValueError(f"{os.path.relpath(path, HERE)}: no '{label}'")
    return int(m.group(1))


def lane0(text, label, path):
    m = re.search(re.escape(label) + r":[ \t]*(\d+)?[ \t]*\n(?:\t0: (\d+))?", text)
    if not m or not (m.group(1) or m.group(2)):
        raise ValueError(f"{os.path.relpath(path, HERE)}: no lane-0 value for '{label}'")
    return int(m.group(1) or m.group(2))


def num_lanes(text, path):
    m = re.search(r"^Config: (\S+)", text, re.M)
    if not m:
        raise ValueError(f"{os.path.relpath(path, HERE)}: no 'Config:' line")
    with open(os.path.join(REPO, m.group(1))) as f:
        for line in f:
            line = line.split("//")[0]
            if re.match(r"\s*num_lane\s*=", line):
                return int(line.split("=")[1])
    raise ValueError(f"{m.group(1)}: no num_lane")


def ensure_traces():
    """Run runComplexFrontEnd.sh for IMG_GRAYSCALE if any of its traces is missing or unfinished."""
    traces = [os.path.join(HERE, f"iw{iw}", "IMG_GRAYSCALE.out") for iw in ISSUE_WIDTHS]
    mastodon_sweep.ensure_traces("runComplexFrontEnd.sh", traces, lambda missing: {"APPS": "IMG_GRAYSCALE"})


def collect():
    rows = []
    for path in sorted(glob.glob(os.path.join(HERE, "iw*", "IMG_GRAYSCALE.out"))):
        m = TRACE_RE.search(path)
        if not m:
            continue
        iw = int(m.group(1))
        text = read_tail(path)
        try:
            if stat(text, "ISSUE_WIDTH", path) != iw:
                raise ValueError(f"{os.path.relpath(path, HERE)}: ISSUE_WIDTH does not match file name")
            r = {
                "Num_Lanes": num_lanes(text, path),
                "IW": iw,
                "Exec Time": stat(text, "Simulated Cycles", path),
                "Front-End Stall": stat(text, "Decoder Stall Cycles", path),
                "Decoder-Flush": stat(text, "Decoder Flush Cycles", path),
                "Back-End Stall": lane0(text, "Back-End Stall Cycles", path),
            }
        except ValueError as e:
            print(f"skipped: {e}")
            continue
        r["uops/lane"] = r["Exec Time"] - r["Back-End Stall"]
        r["FE-Issue"] = r["uops/lane"] * r["Num_Lanes"] // iw
        r["Control Flow"] = r["Exec Time"] - r["Front-End Stall"] - r["Decoder-Flush"] - r["FE-Issue"]
        t = r["Exec Time"]
        r["Stall %"] = r["Front-End Stall"] / t
        r["Control Flow %"] = r["Control Flow"] / t
        r["Flush %"] = r["Decoder-Flush"] / t
        r["Issue %"] = r["FE-Issue"] / t
        r["Execute %"] = r["Issue %"] / (r["Num_Lanes"] / iw)
        r["CP Sum %"] = r["Stall %"] + r["Flush %"] + r["Issue %"]
        rows.append(r)
    return sorted(rows, key=lambda r: -r["IW"])


COLUMNS = ["Num_Lanes", "IW", "Exec Time", "Front-End Stall", "Control Flow",
           "Decoder-Flush", "FE-Issue", "Back-End Stall", "uops/lane",
           "Stall %", "Control Flow %", "Flush %", "Issue %", "Execute %", "CP Sum %"]


def write_csv(rows):
    os.makedirs(RESULTS_DIR, exist_ok=True)
    with open(CSV, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(COLUMNS)
        for r in rows:
            w.writerow([f"{r[c] * 100:.2f}%" if c.endswith("%") else r[c] for c in COLUMNS])


def plot(rows):
    plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 15})
    fig_width, fig_height = AXES_WIDTH + 4, AXES_HEIGHT + 4
    axes_left, axes_bottom = 2, 2  # Inches from the bottom-left corner of the figure
    fig = plt.figure(figsize=(fig_width, fig_height))
    ax = fig.add_axes([axes_left / fig_width, axes_bottom / fig_height,
                       AXES_WIDTH / fig_width, AXES_HEIGHT / fig_height])
    from_axes = fig.dpi_scale_trans + ScaledTranslation(0, 0, ax.transAxes)

    xs_cp = [2 * i for i in range(len(rows))]
    xs_dp = [2 * i + 1 for i in range(len(rows))]
    edge = dict(edgecolor="black", linewidth=THIN_LINE)
    stack_bottom = [0.0] * len(rows)
    for name, key in (("Issue", "Issue %"), ("Flush", "Flush %"), ("Stall", "Stall %")):
        vals = [r[key] for r in rows]
        ax.bar(xs_cp, vals, BAR_WIDTH, bottom=stack_bottom, color=COLORS[name], **edge)
        stack_bottom = [b + v for b, v in zip(stack_bottom, vals)]
    ax.bar(xs_dp, [r["Execute %"] for r in rows], BAR_WIDTH, color=COLORS["Execute"], **edge)
    ax.set_xlim(-0.5, 2 * len(rows) - 0.5)

    ax.set_xticks(xs_cp + xs_dp)
    ax.set_xticklabels(["CP"] * len(rows) + ["DP"] * len(rows), rotation=90, fontsize=14)
    ax.tick_params(axis="x", which="major", length=0, pad=9)
    ax.set_xticks([2 * i - 0.5 for i in range(len(rows) + 1)], minor=True)
    ax.tick_params(axis="x", which="minor", length=59.6, width=THIN_LINE)
    for x, r in zip(xs_cp, rows):
        ax.annotate(str(r["IW"]), xy=(x + 0.5, 0), xycoords=("data", "axes fraction"),
                    xytext=(0, -54.3), textcoords="offset points",
                    fontsize=14, ha="center", va="baseline")

    ax.set_ylim(0, 1)
    ax.yaxis.set_major_locator(MultipleLocator(0.2))
    ax.yaxis.set_major_formatter(PercentFormatter(1.0, decimals=0))
    ax.tick_params(axis="y", length=5.6, width=THIN_LINE, pad=7)
    ax.grid(True, axis="y", color=GRID_COLOR, linewidth=THIN_LINE)
    ax.set_axisbelow(True)
    for spine in ax.spines.values():
        spine.set_linewidth(THIN_LINE)

    # Legend above the plot
    for x, name in zip((-0.73, 0.27, 1.29, 2.21), COLORS):
        fig.add_artist(Rectangle((x, 1.68), 0.137, 0.137, transform=from_axes,
                                 facecolor=COLORS[name], **edge))
        fig.text(x + 0.2, 1.747, name, va="center", transform=from_axes)

    title = dict(fontsize=19, fontweight="bold", ha="center", va="baseline", transform=from_axes)
    fig.text(-1.04, 0.30, "Percent Activity", rotation=90, rotation_mode="anchor", **title)
    fig.text(AXES_WIDTH / 2, -1.16, "Issue Width", **title)
    fig.text(AXES_WIDTH / 2, -1.55, "(b)", **dict(title, fontsize=20))

    os.makedirs(FIGURES_DIR, exist_ok=True)
    fig.savefig(f"{OUT_STEM}.png", dpi=300, bbox_inches="tight", pad_inches=0.05)
    plt.close(fig)
    print(f"wrote {OUT_STEM}.png")


def main():
    ensure_traces()
    rows = collect()
    if not rows:
        raise SystemExit(f"no iw<W>/IMG_GRAYSCALE.out traces in {HERE}")
    write_csv(rows)
    print(f"wrote {CSV} ({len(rows)} issue widths)")
    for r in rows:
        print(f"  IW {r['IW']:>3}: exec {r['Exec Time']:>9}  stall {r['Stall %']:6.2%}  "
              f"flush {r['Flush %']:5.2%}  issue {r['Issue %']:6.2%}  execute {r['Execute %']:6.2%}")
    plot(rows)


if __name__ == "__main__":
    main()
