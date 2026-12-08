#!/usr/bin/env python3
import csv
import os
import re
import subprocess
import sys

# ============================================================
# Per-device arguments for minimum_OSCAR_voltage
# ============================================================

DEVICE_PARAMS = {
    "Academic_ReRAM_A": {
        "load_col_state": 0,
        "V_OSCAR_start": 1.5, "V_OSCAR_end": 3, "V_OSCAR_step": 0.1,
        "V_DELTA_start": 0.6, "V_DELTA_end": 0.6, "V_DELTA_step": 0.1,
    },
    "Academic_ReRAM_B": {
        "load_col_state": 0,
        "V_OSCAR_start": 2.2, "V_OSCAR_end": 4, "V_OSCAR_step": 0.1,
        "V_DELTA_start": 0.8, "V_DELTA_end": 0.8, "V_DELTA_step": 0.1,
    },
    "Commercial_ReRAM_C": {
        "load_col_state": 0,
        "V_OSCAR_start": 4.6, "V_OSCAR_end": 7, "V_OSCAR_step": 0.1,
        "V_DELTA_start": 2, "V_DELTA_end": 2, "V_DELTA_step": 0.1,
    },
    "Academic_MTJ_A": {
        "load_col_state": 0,
        "V_OSCAR_start": 0, "V_OSCAR_end": 2, "V_OSCAR_step": 0.1,
        "V_DELTA_start": 0.4, "V_DELTA_end": 0.4, "V_DELTA_step": 0.1,
    },
    "Academic_MTJ_B": {
        "load_col_state": 0,
        "V_OSCAR_start": 0, "V_OSCAR_end": 2, "V_OSCAR_step": 0.1,
        "V_DELTA_start": 0.5, "V_DELTA_end": 0.5, "V_DELTA_step": 0.1,
    },
    "Academic_PCM_A": {
        "load_col_state": 1,
        "V_OSCAR_start": 0, "V_OSCAR_end": 2, "V_OSCAR_step": 0.1,
        "V_DELTA_start": 0.6, "V_DELTA_end": 0.6, "V_DELTA_step": 0.1,
    },
}

# Devices to simulate, in this order
DEVICES = ["Academic_ReRAM_A", "Academic_ReRAM_B", "Commercial_ReRAM_C",
           "Academic_MTJ_A", "Academic_MTJ_B", "Academic_PCM_A"]

# Order in which the binary expects the arguments after <device_model> <wire_resistance>
ARG_ORDER = ["load_col_state",
             "V_OSCAR_start", "V_OSCAR_end", "V_OSCAR_step",
             "V_DELTA_start", "V_DELTA_end", "V_DELTA_step"]

# Grid axes (must match the config files and the array-size loop in the binary)
WIRE_RESISTANCES = ["0x", "1x", "2x", "4x", "8x", "16x", "32x", "64x", "128x", "256x"]
ARRAY_SIZES = [4, 8, 16, 32, 64, 128, 256]

# CMake cache variable that selects the device model for each memory technology
CMAKE_MODEL_VARIABLE = {
    "ReRAM": "RERAM_DEVICE_MODEL",
    "MTJ": "MTJ_DEVICE_MODEL",
    "PCM": "PCM_DEVICE_MODEL",
}

BINARY = "minimum_OSCAR_voltage"

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO_DIR = os.path.join(ROOT_DIR, "MASTODON-BottomStack")
BUILD_DIR = os.path.join(REPO_DIR, "build")  # The binary opens ../config/..., so it must run from a directory directly under the repo root
CONFIG_DIR = os.path.join(REPO_DIR, "config", "minimum_OSCAR_voltage")
RESULTS_DIR = os.path.join(ROOT_DIR, "results")
LOGS_DIR = os.path.join(RESULTS_DIR, "logs", "minimum_OSCAR_voltage")  # Separate from the MAGIC logs, which use the same <device>_<wr>.log names
FIGURES_DIR = os.path.join(ROOT_DIR, "figures")
FIGURE_FILE = os.path.join(FIGURES_DIR, "figure_7.png")

NOT_VIABLE = "NV"  # Recorded when no voltage combination works

FIGURE_ROWS = [["Academic_ReRAM_A", "Academic_ReRAM_B", "Commercial_ReRAM_C"],
               ["Academic_MTJ_A", "Academic_MTJ_B", "Academic_PCM_A"]]

LOW_COLOR = "#57BB8A"
HIGH_COLOR = "#FFEB84"
NV_COLOR = "#E67C73"


def config_path(device, wire_resistance):
    return os.path.join(CONFIG_DIR, device, device + "_" + wire_resistance + ".config")


def csv_path(device):
    return os.path.join(RESULTS_DIR, device + "_min_V_OSCAR.csv")


def read_memory_type(device):
    """Read memory_type (ReRAM / MTJ / PCM) from the device's 0x config. Returns None if absent."""
    with open(config_path(device, WIRE_RESISTANCES[0])) as f:
        for line in f:
            key, _, value = line.partition("=")
            if key.strip() == "memory_type":
                return value.strip()
    return None


def check_inputs(device):
    """Return a list of problems that would stop this device from running (empty if none)."""
    if device not in DEVICE_PARAMS:
        return ["unknown device; known devices: " + ", ".join(DEVICES)]

    problems = []
    missing = [name for name in ARG_ORDER if DEVICE_PARAMS[device][name] is None]
    if missing:
        problems.append("DEVICE_PARAMS is missing " + ", ".join(missing))

    missing_configs = [config_path(device, wr) for wr in WIRE_RESISTANCES if not os.path.isfile(config_path(device, wr))]
    if missing_configs:
        problems.append("missing config files: " + ", ".join(missing_configs))
    elif read_memory_type(device) not in CMAKE_MODEL_VARIABLE:
        problems.append("memory_type in " + config_path(device, WIRE_RESISTANCES[0]) + " is not one of " + ", ".join(CMAKE_MODEL_VARIABLE))
    return problems


def build(device, memory_type):
    """Configure build/ for this device and compile the binary."""
    cmake_variable = CMAKE_MODEL_VARIABLE[memory_type]
    print("Configuring build/ with " + cmake_variable + "=" + device)
    subprocess.run(["cmake", "-S", REPO_DIR, "-B", BUILD_DIR, "-D" + cmake_variable + "=" + device],
                   check=True, stdout=subprocess.DEVNULL)

    print("Building " + BINARY)
    subprocess.run(["make", "-j" + str(os.cpu_count() or 1), BINARY], cwd=BUILD_DIR, check=True, stdout=subprocess.DEVNULL)


def run_all(device, log_dir):
    """Run one job per wire resistance in parallel. Returns {wire_resistance: (return_code, log_file)}."""
    os.makedirs(log_dir, exist_ok=True)
    args = [str(DEVICE_PARAMS[device][name]) for name in ARG_ORDER]

    jobs = {}
    for wr in WIRE_RESISTANCES:
        log_file = os.path.join(log_dir, device + "_" + wr + ".log")
        log = open(log_file, "w")
        process = subprocess.Popen([os.path.join(BUILD_DIR, BINARY), device, wr] + args,
                                   cwd=BUILD_DIR, stdout=log, stderr=subprocess.STDOUT)
        jobs[wr] = (process, log, log_file)
    print("Started " + str(len(jobs)) + " jobs. Logs: " + log_dir)

    results = {}
    try:
        for wr, (process, log, log_file) in jobs.items():
            return_code = process.wait()
            log.close()
            results[wr] = (return_code, log_file)
            print("  " + wr + " finished" + ("" if return_code == 0 else " with exit code " + str(return_code)))
    except KeyboardInterrupt:
        for process, log, _ in jobs.values():
            process.kill()
            log.close()
        sys.exit("Interrupted; all jobs killed.")
    return results


def parse_log(log_file):
    """Return {array_size: minimum V_OSCAR as printed, or 'NV'} from one binary's output."""
    with open(log_file) as f:
        text = f.read()

    column = {}
    for match in re.finditer(r"Voltage Combinations that Work for Array Size (\d+)x\d+\s+OSCAR Voltage:\s*(\S+) V", text):
        column[int(match.group(1))] = match.group(2)
    for match in re.finditer(r"No Voltage Combinations Found that Work for Array Size (\d+)", text):
        column[int(match.group(1))] = NOT_VIABLE
    return column


def simulate_device(device):
    """Build, run and write the CSV for one device. Returns a list of problems (empty if it completed)."""
    memory_type = read_memory_type(device)
    try:
        build(device, memory_type)
    except subprocess.CalledProcessError as error:
        return ["build failed: " + " ".join(error.cmd)]

    log_dir = os.path.join(LOGS_DIR, device)
    results = run_all(device, log_dir)

    # Assemble the grid: one column per wire resistance, one row per array size
    grid = {size: {} for size in ARRAY_SIZES}
    incomplete = []
    for wr in WIRE_RESISTANCES:
        return_code, log_file = results[wr]
        column = parse_log(log_file)
        for size in ARRAY_SIZES:
            if size in column:
                grid[size][wr] = column[size]
            else:
                grid[size][wr] = ""  # The run did not report this size (crashed or was killed)
                incomplete.append(wr + " " + str(size) + "x" + str(size))

    os.makedirs(RESULTS_DIR, exist_ok=True)
    csv_file = csv_path(device)
    with open(csv_file, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["Array Size"] + WIRE_RESISTANCES)
        for size in ARRAY_SIZES:
            writer.writerow([str(size)] + [grid[size][wr] for wr in WIRE_RESISTANCES])
    print("Wrote " + csv_file)

    if incomplete:
        return ["no result for " + ", ".join(incomplete) + " (see logs in " + log_dir + ")"]
    return []


def read_grid(device):
    """Return {array_size: {wire_resistance: value}} from the device's CSV, or None if there is no CSV."""
    if not os.path.isfile(csv_path(device)):
        return None
    grid = {size: {} for size in ARRAY_SIZES}
    with open(csv_path(device), newline="") as f:
        for record in csv.DictReader(f):
            size = int(record["Array Size"])
            if size in grid:
                grid[size] = {wr: (record.get(wr) or "").strip() for wr in WIRE_RESISTANCES}
    return grid


def plot_figure():
    """Draw every device's CSV as a colored table in FIGURE_FILE."""
    try:
        import matplotlib
        matplotlib.use("Agg")  # Write to a file; no display needed
        import matplotlib.pyplot as plt
        from matplotlib.colors import to_hex, to_rgb
        from matplotlib.patches import Rectangle
    except ImportError:
        print("matplotlib is not installed, so " + FIGURE_FILE + " was not made.\n"
              "Run 'python3 plot_figure7.py --plot-only' where matplotlib is available.")
        return

    label_width, size_width, value_width = 0.7, 1.0, 1.0
    header_rows = 3
    table_width = label_width + size_width + value_width * len(WIRE_RESISTANCES)
    table_height = header_rows + len(ARRAY_SIZES)
    gap_x, gap_y, margin = 0.8, 1.0, 0.1
    columns = max(len(row) for row in FIGURE_ROWS)
    total_width = columns * table_width + (columns - 1) * gap_x
    total_height = len(FIGURE_ROWS) * table_height + (len(FIGURE_ROWS) - 1) * gap_y
    inches_per_x, inches_per_y = 0.55, 0.25

    fig = plt.figure(figsize=((total_width + 2 * margin) * inches_per_x, (total_height + 2 * margin) * inches_per_y))
    ax = fig.add_axes([0, 0, 1, 1])
    ax.set_xlim(-margin, total_width + margin)
    ax.set_ylim(total_height + margin, -margin) 
    ax.axis("off")

    def cell(x, y, width, height, text="", color="white", bold=False, fontsize=10, rotation=0):
        ax.add_patch(Rectangle((x, y), width, height, facecolor=color, edgecolor="black", linewidth=1))
        if text:
            ax.text(x + width / 2, y + height / 2, text, ha="center", va="center", fontsize=fontsize,
                    fontweight="bold" if bold else "normal", rotation=rotation)

    low, high = to_rgb(LOW_COLOR), to_rgb(HIGH_COLOR)
    missing = []
    for row_index, devices in enumerate(FIGURE_ROWS):
        for column_index, device in enumerate(devices):
            x0 = column_index * (table_width + gap_x)
            y0 = row_index * (table_height + gap_y)
            values_x = x0 + label_width + size_width
            values_y = y0 + header_rows

            grid = read_grid(device)
            if grid is None:
                missing.append(device)
                grid = {size: {} for size in ARRAY_SIZES}

            # Color scale limits: this device's lowest and highest viable voltage
            voltages = [float(value) for size in ARRAY_SIZES for value in grid[size].values() if value not in ("", NOT_VIABLE)]
            lowest, highest = (min(voltages), max(voltages)) if voltages else (0, 0)

            cell(x0, y0, table_width, 1, device.replace("_", " "), bold=True, fontsize=14)
            cell(x0, y0 + 1, label_width + size_width, 2)
            cell(values_x, y0 + 1, value_width * len(WIRE_RESISTANCES), 1, "Per-Cell Wire Resistance", fontsize=11)
            for j, wr in enumerate(WIRE_RESISTANCES):
                cell(values_x + j * value_width, y0 + 2, value_width, 1, wr, bold=True)
            cell(x0, values_y, label_width, len(ARRAY_SIZES), "Array Size (N x N)", fontsize=11, rotation=90)

            for i, size in enumerate(ARRAY_SIZES):
                cell(x0 + label_width, values_y + i, size_width, 1, str(size), bold=True)
                for j, wr in enumerate(WIRE_RESISTANCES):
                    value = grid[size].get(wr, "")
                    if value == NOT_VIABLE:
                        color = NV_COLOR
                    elif value == "":
                        color = "white"  # Not run yet
                    else:
                        fraction = (float(value) - lowest) / (highest - lowest) if highest > lowest else 0
                        color = to_hex([l + fraction * (h - l) for l, h in zip(low, high)])
                    cell(values_x + j * value_width, values_y + i, value_width, 1, value, color=color)

    os.makedirs(FIGURES_DIR, exist_ok=True)
    fig.savefig(FIGURE_FILE, dpi=300)
    plt.close(fig)
    print("Wrote " + FIGURE_FILE)
    if missing:
        print("No CSV yet for " + ", ".join(missing) + "; their tables are blank.")


def main():
    if sys.argv[1:] == ["--plot-only"]:
        plot_figure()
        return
    devices = sys.argv[1:] if len(sys.argv) > 1 else DEVICES

    input_problems = {device: check_inputs(device) for device in devices}
    input_problems = {device: problems for device, problems in input_problems.items() if problems}
    if input_problems:
        sys.exit("Fix these before running:\n" + "\n".join("  " + device + ": " + "; ".join(problems)
                                                            for device, problems in input_problems.items()))

    failures = {}
    for index, device in enumerate(devices, start=1):
        print("\n===== [" + str(index) + "/" + str(len(devices)) + "] " + device + " =====")
        problems = simulate_device(device)
        if problems:
            failures[device] = problems
            print("WARNING: " + device + ": " + "; ".join(problems))

    print("\n===== Summary =====")
    for device in devices:
        print("  " + device + ": " + ("FAILED - " + "; ".join(failures[device]) if device in failures else "done"))

    plot_figure()
    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()
