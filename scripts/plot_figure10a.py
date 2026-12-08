#!/usr/bin/env python3

import csv
import os
import re
import subprocess
import sys

DEVICE = "Commercial_ReRAM_C"
CMAKE_VARIABLE = "RERAM_DEVICE_MODEL"

VARIATIONS = ["1%", "2%", "4%", "8%", "10%", "20%", "30%", "40%", "50%"]  # Valid variations; also the run, CSV column and legend order
SUBARRAY_SIZES = [0, 64, 32, 16, 8, 4, 2, 1]   # Run in this order; also the CSV row order
NO_TUNING_LABEL = "w/o tuning"                 # CSV label for subarray size 0

BINARY = "dynamic_voltage_tuning"

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO_DIR = os.path.join(ROOT_DIR, "MASTODON-BottomStack")
BUILD_DIR = os.path.join(REPO_DIR, "build")  # The binary opens ../config/..., so it must run from a directory directly under the repo root
CONFIG_DIR = os.path.join(REPO_DIR, "config", "dynamic_voltage_tuning", DEVICE)
RESULTS_DIR = os.path.join(ROOT_DIR, "results")
LOGS_DIR = os.path.join(RESULTS_DIR, "logs", "figure_10a")
CSV_FILE = os.path.join(RESULTS_DIR, "figure_10a_total_BER.csv")
FIGURES_DIR = os.path.join(ROOT_DIR, "figures")
FIGURE_FILE = os.path.join(FIGURES_DIR, "figure_10a.png")

LINE_COLORS = {
    "1%": "#7030A0",
    "2%": "#002060",
    "4%": "#0070C0",
    "8%": "#00B0F0",
    "10%": "#00B050",
    "20%": "#92D050",
    "30%": "#FFC000",
    "40%": "#FF0000",
    "50%": "#C00000",
}

Y_MIN, Y_MAX = 1e-6, 1
Y_TICKS = [1e-6, 1e-4, 1e-2, 1]
Y_TICK_LABELS = ["0.000001", "0.0001", "0.01", "1"]
ZERO_BER = 1e-12 

USAGE = ("Usage: python3 plot_figure10a.py <variation> [<variation> ...] | all | --plot-only\n"
         "  variations: " + ", ".join(VARIATIONS))


def config_path(size, variation):
    return os.path.join(CONFIG_DIR, str(size) + "_" + variation + ".config")


def row_label(size):
    return NO_TUNING_LABEL if size == 0 else str(size)


def parse_arguments(argv):
    """Return the variations to run, lowest first, or exit with a usage message."""
    if not argv:
        sys.exit(USAGE)

    requested = []
    for arg in argv:
        if arg == "all":
            requested.extend(VARIATIONS)
            continue
        variation = arg.rstrip("%") + "%"
        if variation not in VARIATIONS:
            sys.exit("Unknown variation: " + arg + "\n" + USAGE)
        requested.append(variation)
    return [variation for variation in VARIATIONS if variation in requested] 


def build():
    """Configure build/ for the device and compile the binary."""
    print("Configuring build/ with " + CMAKE_VARIABLE + "=" + DEVICE)
    subprocess.run(["cmake", "-S", REPO_DIR, "-B", BUILD_DIR, "-D" + CMAKE_VARIABLE + "=" + DEVICE],
                   check=True, stdout=subprocess.DEVNULL)

    print("Building " + BINARY)
    subprocess.run(["make", "-j" + str(os.cpu_count() or 1), BINARY], cwd=BUILD_DIR, check=True, stdout=subprocess.DEVNULL)


def run(size, variation):
    """Run one configuration and wait for it. Returns the total BER as printed, or '' if none was reported."""
    os.makedirs(LOGS_DIR, exist_ok=True)
    log_file = os.path.join(LOGS_DIR, DEVICE + "_" + str(size) + "_" + variation + ".log")

    with open(log_file, "w") as log:
        process = subprocess.Popen([os.path.join(BUILD_DIR, BINARY), DEVICE, str(size), variation],
                                   cwd=BUILD_DIR, stdout=log, stderr=subprocess.STDOUT)
        try:
            return_code = process.wait()
        except KeyboardInterrupt:
            process.kill()
            process.wait()
            sys.exit("\nInterrupted; run killed. Results so far are in " + CSV_FILE)

    ber = parse_log(log_file)
    status = "" if return_code == 0 else " with exit code " + str(return_code)
    print("  finished" + status + ": " + ("Total BER = " + ber if ber else "no total BER reported, see " + log_file))
    return ber


def parse_log(log_file):
    """Return the final total BER as printed by the binary, or '' if the run did not report one."""
    with open(log_file, errors="replace") as f:
        match = re.search(r"Total Bit Error Rate \(BER\):\s*(\S+)", f.read())
    return match.group(1) if match else ""


def write_table(table):
    """Write {variation: {size: BER}}, one column per variation in the table; missing entries are left empty."""
    variations = [variation for variation in VARIATIONS if variation in table]
    os.makedirs(RESULTS_DIR, exist_ok=True)
    with open(CSV_FILE, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["Subarray Size"] + variations)
        for size in SUBARRAY_SIZES:
            writer.writerow([row_label(size)] + [table[variation].get(size, "") for variation in variations])


def read_table():
    """Return {variation: {size: BER string}} for every variation column in the CSV (empty if there is no CSV)."""
    table = {}
    if not os.path.isfile(CSV_FILE):
        return table
    labels = {row_label(size): size for size in SUBARRAY_SIZES}
    with open(CSV_FILE, newline="") as f:
        reader = csv.DictReader(f)
        for variation in VARIATIONS:
            if variation in (reader.fieldnames or []):
                table[variation] = {}
        for record in reader:
            size = labels.get(record["Subarray Size"])
            if size is not None:
                for variation in table:
                    table[variation][size] = record.get(variation) or ""
    return table


def plot(table):
    """Plot total BER vs. subarray size, one line per variation, to FIGURE_FILE."""
    try:
        import matplotlib
        matplotlib.use("Agg") 
        import matplotlib.pyplot as plt
        from matplotlib.ticker import FixedLocator, LogLocator, NullFormatter
    except ImportError:
        print("matplotlib is not installed, so " + FIGURE_FILE + " was not made.\n"
              "Run 'python3 plot_figure10a.py --plot-only' where matplotlib is available.")
        return

    x = list(range(len(SUBARRAY_SIZES)))
    fig, ax = plt.subplots(figsize=(9.4, 5.3))
    for variation in VARIATIONS:
        values = table.get(variation, {})
        points = [(i, float(values[size])) for i, size in enumerate(SUBARRAY_SIZES) if values.get(size, "") != ""]
        if not points:
            continue
        ax.plot([i for i, _ in points], [max(ber, ZERO_BER) for _, ber in points],
                color=LINE_COLORS[variation], linewidth=2.5, label=variation)

    ax.set_yscale("log")
    ax.set_ylim(Y_MIN, Y_MAX)
    ax.yaxis.set_major_locator(FixedLocator(Y_TICKS))
    ax.set_yticklabels(Y_TICK_LABELS)
    ax.yaxis.set_minor_locator(LogLocator(base=10, subs=range(2, 10), numticks=100))
    ax.yaxis.set_minor_formatter(NullFormatter())

    ax.set_xlim(x[0], x[-1])
    ax.set_xticks(x)
    ax.set_xticklabels(["w/o\ntuning" if size == 0 else str(size) for size in SUBARRAY_SIZES],
                       rotation=45, ha="right", rotation_mode="anchor")

    ax.tick_params(axis="both", which="major", labelsize=22)
    ax.set_xlabel("Subarray Size (s)", fontsize=24, fontweight="bold")
    ax.set_ylabel("Total BER", fontsize=24, fontweight="bold")
    ax.grid(True, which="major", color="#D9D9D9", linewidth=1)
    for spine in ax.spines.values():
        spine.set_color("#BFBFBF")

    lines = len(ax.get_lines())
    if lines:
        ax.legend(loc="lower center", bbox_to_anchor=(0.5, 1.0), ncol=lines, frameon=False,
                  fontsize=20 if lines <= 4 else 15, handlelength=1.5 if lines <= 4 else 1.0,
                  columnspacing=1.0 if lines <= 4 else 0.6, handletextpad=0.4)

    fig.tight_layout()
    os.makedirs(FIGURES_DIR, exist_ok=True)
    fig.savefig(FIGURE_FILE, dpi=300)
    plt.close(fig)
    print("Wrote " + FIGURE_FILE)


def main():
    if sys.argv[1:] == ["--plot-only"]:
        if not os.path.isfile(CSV_FILE):
            sys.exit("No results to plot: " + CSV_FILE + " does not exist.")
        plot(read_table())
        return
    variations = parse_arguments(sys.argv[1:])

    missing = [config_path(size, variation) for variation in variations for size in SUBARRAY_SIZES
               if not os.path.isfile(config_path(size, variation))]
    if missing:
        sys.exit("Missing config files:\n" + "\n".join("  " + path for path in missing))

    try:
        build()
    except subprocess.CalledProcessError as error:
        sys.exit("Build failed: " + " ".join(error.cmd))

    table = read_table() 
    total_runs = len(variations) * len(SUBARRAY_SIZES)
    index = 0
    for variation in variations:
        table[variation] = {}
        for size in SUBARRAY_SIZES:
            index += 1
            print("\n===== [" + str(index) + "/" + str(total_runs) + "] variation " + variation
                  + ", subarray size " + row_label(size) + " =====")
            table[variation][size] = run(size, variation)
            write_table(table) 
    print("\nWrote " + CSV_FILE)
    plot(table)

    failed = [variation + " " + row_label(size) for variation in variations for size in SUBARRAY_SIZES if table[variation][size] == ""]
    if failed:
        sys.exit("No total BER for: " + ", ".join(failed) + " (see logs in " + LOGS_DIR + ")")


if __name__ == "__main__":
    main()
