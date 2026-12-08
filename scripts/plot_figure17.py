#!/usr/bin/env python3
import csv
import os
import re
import subprocess
import sys
import time

# Device name used in the config file names -> (CMake cache variable, device model compiled), in CSV row order
DEVICES = {
    "Academic_MTJ_B": ("MTJ_DEVICE_MODEL", "Academic_MTJ_B_1ns"),
    "Commercial_ReRAM_C": ("RERAM_DEVICE_MODEL", "Commercial_ReRAM_C_1ns"),
}

YIELD_STAGES = [
    ("99%", "yield_99"),
    ("99.9%", "yield_99,9"),
    ("99.99%", "yield_99,99"),
]
IDEAL_STAGE = ("ideal", "ideal")

PARTS = {
    "part_a": [IDEAL_STAGE],
    "part_b": YIELD_STAGES,
    "both": [IDEAL_STAGE] + YIELD_STAGES,
}

ARRAY_SIZES = [32, 64, 128, 256, 512, 1024, 2048, 4096]

NOT_SIMULATED = "-"  # No config at any yield target

BINARY = "OSCAR_NOR_energy"

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO_DIR = os.path.join(ROOT_DIR, "MASTODON-BottomStack")
BUILD_DIR = os.path.join(REPO_DIR, "build")
CONFIG_DIR = os.path.join(REPO_DIR, "config", "oscar_nor_energy")
RESULTS_DIR = os.path.join(ROOT_DIR, "results")
FIGURES_DIR = os.path.join(ROOT_DIR, "figures")
LOGS_DIR = os.path.join(RESULTS_DIR, "logs", "figure_17")
IDEAL_CSV_FILE = os.path.join(RESULTS_DIR, "figure_17a_OSCAR_NOR_energies.csv")
YIELD_CSV_FILE = os.path.join(RESULTS_DIR, "figure_17b_OSCAR_NOR_energies.csv")
POINTS_CSV_FILE = os.path.join(RESULTS_DIR, "figure_17_pareto_points.csv")
FIGURE_FILE = os.path.join(FIGURES_DIR, "figure_17.png")

POLL_SECONDS = 5 

CONTROLLERS = ["FIW", "1:1", "1:N"]

DEVICE_TECH = {"Academic_MTJ_B": "MTJ", "Commercial_ReRAM_C": "ReRAM"}

MASTODON_DIR = os.path.join(ROOT_DIR, "MASTODON")
MASTODON_SCRIPT = os.path.join(MASTODON_DIR, "scripts", "runCrossStackAnalysis.sh")
MASTODON_OUTPUT_DIR = os.path.join(MASTODON_DIR, "MASTODON_PAPER_OUTPUT", "Figure17")
MASTODON_CMAKE_OPTIONS = ["-DNOSST=TRUE", "-DCMAKE_CXX_FLAGS=-DDISABLE_SST", "-DCMAKE_CXX_COMPILER=clang++",
                          "-DCMAKE_BUILD_TYPE=Release"]
MASTODON_SWEEPS = {"FIW": "iw8", "1:1": "iwlanes"}  # Controller -> sweep of runCrossStackAnalysis.sh
MASTODON_POLL_SECONDS = 10

MASTODON_ARRAY_SIZES = [32, 64, 128, 256, 512, 1024, 2048, 4096]
MASTODON_NUM_LANES = [128, 64, 32, 16, 8, 4, 2, 1]
MASTODON_SINGLE_ARRAY_AREA = [0.925, 3.7, 14.8, 59.2, 236.8, 947.2, 3788.8, 15155.2]  # um^2 per array
# runCrossStackAnalysis.sh does not simulate 1:N; these 1:N values come from MASTODON runs
MASTODON_1N_COUNTS = {
    "cycles": [34304.9981, 21170.1811, 11347.8949, 10625, 10609, 10601, 10597, 10595],
    "nor": [33.5544, 16.7772, 8.38861, 4.1943, 2.09715, 1.04858, 0.524288, 0.262144],  # Millions
    "or": [2.09715, 1.04858, 0.524288, 0.262144, 0.131072, 0.065536, 0.032768, 0.016384],  # Millions
}
MASTODON_NUM_FRONT_ENDS = {
    "FIW": [1, 1, 1, 1, 1, 1, 1, 1],
    "1:1": [128, 64, 32, 16, 8, 4, 2, 1],
    "1:N": [1, 1, 1, 1, 1, 1, 1, 1],
}
MASTODON_FRONT_END_POWER_MW = 71.72      
MASTODON_FRONT_END_AREA_MM2 = 0.123      
MASTODON_PIPELINE_DEPTH = 64
MASTODON_PERIPHERAL_AREA_UM2 = 74000 + 9600 

MAX_FREQUENCY_MHZ = {
    "MTJ": {
        "ideal": {size: 1000 for size in ARRAY_SIZES},
        "99%": {32: 1028.8065843621, 64: 958.77277085331, 128: 649.77257959714, 256: 240.96385542169,
                512: 11.574, 1024: 1.305},
        "99.9%": {32: 1016.2601626016, 64: 902.52707581227, 128: 625, 256: 228.20629849384, 512: 10.854},
        "99.99%": {32: 953.2888465205, 64: 897.66606822262, 128: 616.14294516328, 256: 219.63540522732},
    },
    "ReRAM": {
        "ideal": {size: 1000 for size in ARRAY_SIZES},
        "99%": {32: 577.03404500866, 64: 565.61085, 128: 521.10474205315, 256: 274.42371020856,
                512: 10.33, 1024: 29.14, 2048: 79.7},
        "99.9%": {32: 398.56516540454, 64: 386.6976, 128: 329.70656116057, 256: 6.26},
        "99.99%": {32: 259.33609958506, 64: 250.941, 128: 175.22340984756},
    },
}

PANEL_B_SIZES = [32, 64, 128, 256, 512, 1024]

PARETO_FRONT_IDEAL_RERAM = [("1:N", 32), ("1:1", 32), ("1:1", 64), ("1:1", 128), ("1:N", 256), ("1:N", 512), ("1:N", 4096)]
PARETO_FRONTS_YIELD = {
    ("99%", "ReRAM"): [("1:N", 32), ("1:1", 32)],
    ("99%", "MTJ"): [("1:N", 32), ("1:1", 32)],
    ("99.9%", "ReRAM"): [("1:N", 32), ("1:1", 32)],
    ("99.9%", "MTJ"): [("1:N", 32), ("1:1", 32)],
    ("99.99%", "ReRAM"): [("1:N", 32), ("1:N", 64), ("1:1", 32)],
    ("99.99%", "MTJ"): [("1:N", 32), ("1:1", 32)],
}


SIZE_COLORS = {32: "#0072B2", 64: "#E69F00", 128: "#009E73", 256: "#D55E00",
               512: "#56B4E9", 1024: "#CC79A7", 2048: "#F0E442", 4096: "#8C564B"}
CONTROLLER_MARKERS = {"FIW": "s", "1:1": "D", "1:N": "o"}
CONTROLLER_BAR_COLORS = {"FIW": "#00B0F0", "1:1": "#FFC000", "1:N": "#C00000"}
PANEL_B_BLACK_POINTS = {("ReRAM", 512), ("ReRAM", 1024), ("MTJ", 1024)}
FRONT_COLOR_YIELD = "#E97132"
CALLOUT_COLOR = "#C00000"
FRONT_LABEL_POSITIONS = {
    "ideal": (55, 5000),
    ("99%", "ReRAM"): (62, 4500),
    ("99.9%", "ReRAM"): (40, 7000),
    ("99.99%", "ReRAM"): (8, 6000),
    ("99%", "MTJ"): (62, 800),
    ("99.9%", "MTJ"): (85, 550),
    ("99.99%", "MTJ"): (75, 50),
}
BEST_LABEL_POSITION = (62, 110)
CALLOUT_POINTS_B = [(256, "99.9%"), (512, "99%"), (1024, "99%")]


def config_path(device, stage, size):
    return os.path.join(CONFIG_DIR, stage[1], device + "_" + str(size) + ".config")


def has_config(device, stage, size):
    return os.path.isfile(config_path(device, stage, size))


def row_label(device):
    """CSV device label: the device model that is compiled, e.g. Commercial_ReRAM_C_1ns."""
    return DEVICES[device][1]


def build():
    """Configure build/ with both 1 ns device models and compile the binary."""
    options = ["-D" + variable + "=" + model for variable, model in DEVICES.values()]
    print("Configuring build/ with " + ", ".join(option[2:] for option in options))
    subprocess.run(["cmake", "-S", REPO_DIR, "-B", BUILD_DIR] + options, check=True, stdout=subprocess.DEVNULL)

    print("Building " + BINARY)
    subprocess.run(["make", "-j" + str(os.cpu_count() or 1), BINARY], cwd=BUILD_DIR, check=True, stdout=subprocess.DEVNULL)


def start_stage(device, stage):
    """Launch every array size of this stage that has a config. Returns {size: (process, log, log_file)}."""
    log_dir = os.path.join(LOGS_DIR, device, stage[1])
    os.makedirs(log_dir, exist_ok=True)

    jobs = {}
    for size in ARRAY_SIZES:
        if not has_config(device, stage, size):
            continue
        log_file = os.path.join(log_dir, device + "_" + str(size) + ".log")
        log = open(log_file, "w")
        process = subprocess.Popen([os.path.join(BUILD_DIR, BINARY), config_path(device, stage, size)],
                                   cwd=BUILD_DIR, stdout=log, stderr=subprocess.STDOUT)
        jobs[size] = (process, log, log_file)
    print(row_label(device) + " " + stage[0] + ": started " + str(len(jobs)) + " jobs (sizes "
          + ", ".join(str(size) for size in jobs) + ")")
    return jobs


def finish_stage(device, stage, table):
    print(row_label(device) + " " + stage[0] + ": all sizes finished")
    if stage not in YIELD_STAGES:
        return
    row = table[device][stage[0]]
    position = YIELD_STAGES.index(stage)
    lower = table[device][YIELD_STAGES[position - 1][0]] if position > 0 else {}
    for size in ARRAY_SIZES:
        if size not in row:
            row[size] = lower.get(size, NOT_SIMULATED)


def next_stage(device, stages, stage_index, table):
    """Start the first stage from stage_index on that has something to run. Returns (stage_index, jobs)."""
    while stage_index < len(stages):
        jobs = start_stage(device, stages[stage_index])
        if jobs:
            return stage_index, jobs
        finish_stage(device, stages[stage_index], table)  # Nothing to run: every size reuses the lower yield or is "-"
        stage_index += 1
    return stage_index, {}


def run_all(stages, table):
    """Run every device's stages in order; the devices run in parallel. Records each energy in table."""
    stage_index, jobs = {}, {}
    for device in DEVICES:
        stage_index[device], jobs[device] = next_stage(device, stages, 0, table)

    try:
        while any(jobs.values()):
            for device in DEVICES:
                if not jobs[device]:
                    continue  # This device has finished all its stages
                stage = stages[stage_index[device]]
                for size, (process, log, log_file) in list(jobs[device].items()):
                    return_code = process.poll()
                    if return_code is None:
                        continue
                    log.close()
                    del jobs[device][size]
                    energy = parse_log(log_file)
                    table[device][stage[0]][size] = energy
                    if return_code != 0 or not energy:
                        print("  " + row_label(device) + " " + stage[0] + " " + str(size) + "x" + str(size)
                              + " failed (exit code " + str(return_code) + "), see " + log_file)
                    if jobs[device]:  # When none are left, finish_stage prints "all sizes finished"
                        running = len(jobs[device])
                        print("  " + row_label(device) + " " + stage[0] + ": " + str(running)
                              + (" run" if running == 1 else " runs") + " still running")
                    if not jobs[device]:
                        finish_stage(device, stage, table)
                        stage_index[device], jobs[device] = next_stage(device, stages, stage_index[device] + 1, table)
                    write_tables(stages, table)  # Save after every run, so finished runs survive a later crash or Ctrl-C
            if any(jobs.values()):
                time.sleep(POLL_SECONDS)
    except KeyboardInterrupt:
        for device_jobs in jobs.values():
            for process, log, _ in device_jobs.values():
                process.kill()
                log.close()
        sys.exit("\nInterrupted; all jobs killed. Results so far are in " + " and ".join(csv_files(stages)))


def parse_log(log_file):
    """Return the energy in nJ as printed by the binary, or '' if the run did not report one."""
    with open(log_file, errors="replace") as f:
        match = re.search(r"Energy consumed for OSCAR_NOR:\s*(\S+) nJ", f.read())
    return match.group(1) if match else ""


def csv_files(stages):
    """The CSV files written for these stages: ideal and/or yield-aware."""
    files = []
    if IDEAL_STAGE in stages:
        files.append(IDEAL_CSV_FILE)
    if any(stage in YIELD_STAGES for stage in stages):
        files.append(YIELD_CSV_FILE)
    return files


def write_tables(stages, table):
    """Write the ideal CSV (device, sizes) and/or the yield-aware CSV (device, target yield, sizes)."""
    os.makedirs(RESULTS_DIR, exist_ok=True)
    if IDEAL_CSV_FILE in csv_files(stages):
        with open(IDEAL_CSV_FILE, "w", newline="") as f:
            writer = csv.writer(f)
            writer.writerow(["Device"] + [str(size) for size in ARRAY_SIZES])
            for device in DEVICES:
                row = table[device][IDEAL_STAGE[0]]
                writer.writerow([row_label(device)] + [row.get(size, "") for size in ARRAY_SIZES])

    if YIELD_CSV_FILE in csv_files(stages):
        with open(YIELD_CSV_FILE, "w", newline="") as f:
            writer = csv.writer(f)
            writer.writerow(["Device", "Target Yield"] + [str(size) for size in ARRAY_SIZES])
            for device in DEVICES:
                for label, _ in YIELD_STAGES:
                    row = table[device][label]
                    writer.writerow([row_label(device), label] + [row.get(size, "") for size in ARRAY_SIZES])


def read_tables():
    """Read the energy CSVs in results/. Returns {device: {stage label: {size: energy in nJ}}}; missing values are left out."""
    devices_by_label = {row_label(device): device for device in DEVICES}
    table = {device: {stage[0]: {} for stage in [IDEAL_STAGE] + YIELD_STAGES} for device in DEVICES}

    def store(device, stage_label, row):
        for size in ARRAY_SIZES:
            try:
                table[device][stage_label][size] = float(row[str(size)])
            except (KeyError, ValueError):
                pass  # Not run yet, failed, or "-"

    if os.path.isfile(IDEAL_CSV_FILE):
        with open(IDEAL_CSV_FILE, newline="") as f:
            for row in csv.DictReader(f):
                if row["Device"] in devices_by_label:
                    store(devices_by_label[row["Device"]], IDEAL_STAGE[0], row)
    if os.path.isfile(YIELD_CSV_FILE):
        with open(YIELD_CSV_FILE, newline="") as f:
            for row in csv.DictReader(f):
                if row["Device"] in devices_by_label:
                    store(devices_by_label[row["Device"]], row["Target Yield"], row)
    return table


def mastodon_output_file(controller, size):
    lanes = MASTODON_NUM_LANES[MASTODON_ARRAY_SIZES.index(size)]
    return os.path.join(MASTODON_OUTPUT_DIR, MASTODON_SWEEPS[controller],
                        "Cross-Stack-" + str(lanes) + "-" + str(size) + ".out")


def parse_mastodon_output(path, not_before):
    """Return (sim cycles, NOR ops in millions, OR ops in millions) from a finished run written after
    not_before, or None if the run has not finished (or the file is left over from an older sweep)."""
    if not os.path.isfile(path) or os.path.getmtime(path) < not_before:
        return None
    with open(path, "rb") as f:
        f.seek(max(0, os.path.getsize(path) - 300000))  # The report is at the end of a long trace
        text = f.read().decode(errors="replace")
    cycles = re.search(r"Simulated Cycles:\s*(\d+)", text)
    nor = re.search(r"\|- NOR\s*:\s*(\S+)", text)
    or_ = re.search(r"\|- OR\s*:\s*(\S+)", text)
    if not (cycles and nor and or_):
        return None
    return int(cycles.group(1)), float(nor.group(1)), float(or_.group(1))


def build_mastodon():
    """Configure MASTODON in place and rebuild it from scratch. The old CMake cache is removed first, so
    the build works wherever the MASTODON folder is mounted."""
    cache = os.path.join(MASTODON_DIR, "CMakeCache.txt")
    if os.path.isfile(cache):
        os.remove(cache)
    print("Configuring MASTODON with CMake")
    subprocess.run(["cmake", "-S", MASTODON_DIR, "-B", MASTODON_DIR] + MASTODON_CMAKE_OPTIONS, check=True,
                   stdout=subprocess.DEVNULL)

    print("Building MASTODON")
    subprocess.run(["make", "clean"], cwd=MASTODON_DIR, check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["make", "-j" + str(os.cpu_count() or 1)], cwd=MASTODON_DIR, check=True, stdout=subprocess.DEVNULL)


def run_mastodon():
    """Run MASTODON's cross-stack sweep (FIW and 1:1) and wait for it to finish.
    Returns {controller: {"cycles": [...], "nor": [...], "or": [...]}}, indexed like MASTODON_ARRAY_SIZES."""
    started = time.time()
    print("Starting the MASTODON cross-stack sweep: " + MASTODON_SCRIPT)
    # build_mastodon() has already built MASTODON, so the sweep skips its own build
    subprocess.run([MASTODON_SCRIPT], cwd=MASTODON_DIR, check=True, env=dict(os.environ, SKIP_BUILD="1"))

    files = [mastodon_output_file(controller, size) for controller in MASTODON_SWEEPS for size in MASTODON_ARRAY_SIZES]
    inactive_polls, reported = 0, -1
    try:
        while inactive_polls < 2:  # The runner is checked twice, so a single missed pgrep can't end the wait
            time.sleep(MASTODON_POLL_SECONDS)
            status = subprocess.run([MASTODON_SCRIPT, "--status"], cwd=MASTODON_DIR, check=True,
                                    capture_output=True, text=True).stdout
            inactive_polls = inactive_polls + 1 if "Sweep runner active: no" in status else 0
            finished = sum(parse_mastodon_output(path, started) is not None for path in files)
            if finished != reported:
                print("  MASTODON: " + str(finished) + " of " + str(len(files)) + " runs finished")
                reported = finished
    except KeyboardInterrupt:
        subprocess.run([MASTODON_SCRIPT, "--stop"], cwd=MASTODON_DIR)
        sys.exit("\nInterrupted; the MASTODON sweep was stopped.")

    counts = {"1:N": MASTODON_1N_COUNTS}
    missing = []
    for controller in MASTODON_SWEEPS:
        counts[controller] = {"cycles": [], "nor": [], "or": []}
        for size in MASTODON_ARRAY_SIZES:
            result = parse_mastodon_output(mastodon_output_file(controller, size), started)
            if result is None:
                missing.append(mastodon_output_file(controller, size))
                continue
            for key, value in zip(("cycles", "nor", "or"), result):
                counts[controller][key].append(value)
    if missing:
        sys.exit("The MASTODON sweep ended without results for:\n" + "\n".join("  " + path for path in missing)
                 + "\nSee the sweep log in " + MASTODON_OUTPUT_DIR)
    print("MASTODON sweep finished\n")
    return counts


def system_point(mastodon, controller, tech, stage_label, size, energy_nj):
    i = MASTODON_ARRAY_SIZES.index(size)
    counts = mastodon[controller]
    # Each OR becomes an OR followed by a NOR. The lanes run in parallel, so the extra cycles
    # come from the OR operations of one lane (the 4096x4096 count, where there is one lane).
    cycles = counts["cycles"][i] + counts["or"][-1] * 1e6 / MASTODON_PIPELINE_DEPTH
    exec_time_ns = cycles * 1000 / MAX_FREQUENCY_MHZ[tech][stage_label][size]

    nor_ops = (counts["nor"][i] + 2 * counts["or"][i]) * 1e6  # Every OR costs two NORs
    front_end_energy = (MASTODON_FRONT_END_POWER_MW * 1e-3 * MASTODON_NUM_FRONT_ENDS[controller][i]
                        * exec_time_ns * 1e-9)
    back_end_energy = nor_ops * energy_nj * 1e-9
    return exec_time_ns, front_end_energy + back_end_energy


def total_area(controller, size):
    i = MASTODON_ARRAY_SIZES.index(size)
    front_end = MASTODON_NUM_FRONT_ENDS[controller][i] * MASTODON_FRONT_END_AREA_MM2
    back_end = (MASTODON_NUM_LANES[i] * MASTODON_SINGLE_ARRAY_AREA[i] * MASTODON_PIPELINE_DEPTH
                + MASTODON_PERIPHERAL_AREA_UM2) / 1e6
    return front_end + back_end


def pareto_points(energies, mastodon):
    """Every point of panels (a) and (b): a list of dicts. Points without an energy are left out."""
    points = []
    for device in DEVICES:
        tech = DEVICE_TECH[device]
        for stage in [IDEAL_STAGE] + YIELD_STAGES:
            sizes = ARRAY_SIZES if stage == IDEAL_STAGE else [size for size in PANEL_B_SIZES if has_config(device, stage, size)]
            for size in sizes:
                energy_nj = energies[device][stage[0]].get(size)
                if energy_nj is None:
                    continue
                for controller in CONTROLLERS:
                    exec_time_ns, energy_j = system_point(mastodon, controller, tech, stage[0], size, energy_nj)
                    i = MASTODON_ARRAY_SIZES.index(size)
                    points.append({"panel": "a" if stage == IDEAL_STAGE else "b", "controller": controller,
                                   "device": tech, "stage": stage[0], "size": size,
                                   "sim_cycles": mastodon[controller]["cycles"][i],
                                   "nor_ops_mil": mastodon[controller]["nor"][i],
                                   "or_ops_mil": mastodon[controller]["or"][i], "energy_nj": energy_nj,
                                   "exec_time_ns": exec_time_ns, "energy_j": energy_j,
                                   "inv_exec_time": 1e6 / exec_time_ns, "inv_energy": 1 / energy_j})
    return points


def write_points(points):
    os.makedirs(RESULTS_DIR, exist_ok=True)
    columns = [("Panel", "panel"), ("Controller", "controller"), ("Device", "device"), ("Target Yield", "stage"),
               ("Array Size", "size"), ("Sim Cycles", "sim_cycles"), ("NOR Ops (Mil)", "nor_ops_mil"),
               ("OR Ops (Mil)", "or_ops_mil"), ("Energy per NOR (nJ)", "energy_nj"), ("Execution Time (ns)", "exec_time_ns"),
               ("Total Energy (J)", "energy_j"), ("1/Execution Time (ms^-1)", "inv_exec_time"),
               ("1/Energy (J^-1)", "inv_energy")]
    with open(POINTS_CSV_FILE, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow([name for name, _ in columns])
        for point in points:
            writer.writerow([point[key] for _, key in columns])
    print("Wrote " + POINTS_CSV_FILE)


def plot(points):
    """Draw panels (a), (b) and (c) to FIGURE_FILE."""
    try:
        import matplotlib
        matplotlib.use("Agg")  # Write to a file; no display needed
        import matplotlib.pyplot as plt
        from matplotlib.lines import Line2D
        from matplotlib.patches import Ellipse, Patch
        from matplotlib.ticker import FuncFormatter
    except ImportError:
        print("matplotlib is not installed, so " + FIGURE_FILE + " was not made.")
        return

    plt.rcParams["hatch.linewidth"] = 1.5
    fig, axes = plt.subplots(1, 3, figsize=(30, 8.5), gridspec_kw={"width_ratios": [1, 1, 0.9]})
    lookup = {(p["panel"], p["controller"], p["device"], p["stage"], p["size"]): p for p in points}

    def draw_point(ax, point, color, size):
        x, y = point["inv_exec_time"], point["inv_energy"]
        marker = CONTROLLER_MARKERS[point["controller"]]
        if point["device"] == "MTJ":  # MTJ: hatched in the size color on white
            ax.scatter(x, y, s=size, marker=marker, facecolor="white", edgecolor=color, hatch="////",
                       linewidth=0, zorder=3)
            ax.scatter(x, y, s=size, marker=marker, facecolor="none", edgecolor="black", linewidth=1, zorder=4)
        else:  # ReRAM: solid size color
            ax.scatter(x, y, s=size, marker=marker, facecolor=color, edgecolor="black", linewidth=1, zorder=3)

    def draw_front(ax, members, color, width, style, label, label_position):
        front = [p for p in members if p is not None]
        if len(front) != len(members):
            return  # Some front points are missing (not run yet)
        front.sort(key=lambda p: p["inv_exec_time"])
        xs, ys = [p["inv_exec_time"] for p in front], [p["inv_energy"] for p in front]
        ax.plot(xs, ys, color=color, linewidth=width, linestyle=style, zorder=5)
        # The arrow points at the middle of the front's longest segment (on screen, so the log axis counts)
        to_axes = ax.transData + ax.transAxes.inverted()
        corners = to_axes.transform(list(zip(xs, ys)))
        k = max(range(len(xs) - 1), key=lambda j: sum((corners[j + 1] - corners[j]) ** 2))
        target = ((xs[k] + xs[k + 1]) / 2, (ys[k] * ys[k + 1]) ** 0.5)
        ax.annotate(label, xy=target, xytext=label_position, fontsize=16, ha="center", va="center", zorder=6,
                    arrowprops=dict(arrowstyle="->", color="#404040", linewidth=1.2, shrinkA=4, shrinkB=2))

    def plain_number(value, _):
        return "{:g}".format(value)

    def style_axes(ax, y_min, x_step, caption):
        ax.set_xlim(0, 100)
        ax.set_xticks(range(0, 101, x_step))
        ax.set_yscale("log")
        ax.set_ylim(y_min, 10000)
        ax.yaxis.set_major_formatter(FuncFormatter(plain_number))
        ax.tick_params(axis="both", which="major", labelsize=18)
        ax.set_xlabel("1/Execution Time (ms$^{-1}$)    higher is better", fontsize=20, fontweight="bold")
        ax.set_ylabel("1/Energy (J$^{-1}$)    higher is better", fontsize=20, fontweight="bold")
        ax.grid(True, which="major", color="#D9D9D9", linewidth=1)
        ax.set_axisbelow(True)
        ax.set_title(caption, y=-0.2, fontsize=22)

    # (a) Ideal: every controller, device and size, with the ReRAM Pareto front
    ax = axes[0]
    for point in points:
        if point["panel"] == "a":
            draw_point(ax, point, SIZE_COLORS[point["size"]], 225 if point["device"] == "ReRAM" else 100)
    draw_front(ax, [lookup.get(("a", controller, "ReRAM", "ideal", size)) for controller, size in PARETO_FRONT_IDEAL_RERAM],
               "black", 2.75, "-", "PF (Yield-Agnostic - ReRAM)", FRONT_LABEL_POSITIONS["ideal"])
    best = lookup.get(("a", "1:N", "MTJ", "ideal", 4096))
    if best:
        ax.annotate("Best Yield-Agnostic\nConfigurations: FIW/1:1/1:N - MTJ - 4096",
                    xy=(best["inv_exec_time"], best["inv_energy"]), xytext=BEST_LABEL_POSITION, fontsize=15,
                    color=CALLOUT_COLOR, ha="center", va="center", zorder=6,
                    arrowprops=dict(arrowstyle="->", color=CALLOUT_COLOR, linewidth=1.5, shrinkA=4, shrinkB=6))
    style_axes(ax, 10, 20, "(a)")
    # Three legends side by side along the bottom: shape, fill and color
    legend_groups = [
        ("Control Path (shape)", 1,
         [Line2D([], [], linestyle="none", marker=CONTROLLER_MARKERS[c], markersize=12, markerfacecolor="white",
                 markeredgecolor="black", label=c) for c in CONTROLLERS]),
        ("Device Tech (fill)", 1,
         [Patch(facecolor="#595959", edgecolor="black", label="ReRAM"),
          Patch(facecolor="white", edgecolor="#595959", hatch="////", label="MTJ")]),
        ("N×N Array Size (color)", 4,
         [Patch(facecolor=SIZE_COLORS[size], edgecolor="black", label=str(size)) for size in ARRAY_SIZES]),
    ]
    for (title, columns, handles), x in zip(legend_groups, [0.03, 0.25, 0.47]):
        legend = ax.legend(handles=handles, loc="lower left", bbox_to_anchor=(x, 0.02), ncol=columns, fontsize=13,
                           title=title, title_fontsize=13, framealpha=1, edgecolor="black", columnspacing=1.0)
        legend.set_zorder(7)
        ax.add_artist(legend)

    # (b) Yield-aware: the 99%, 99.9% and 99.99% points, with a Pareto front per target and device
    ax = axes[1]
    for point in points:
        if point["panel"] == "b":
            black = (point["device"], point["size"]) in PANEL_B_BLACK_POINTS
            draw_point(ax, point, "black" if black else SIZE_COLORS[point["size"]], 225)
    for (stage_label, tech), members in PARETO_FRONTS_YIELD.items():
        draw_front(ax, [lookup.get(("b", controller, tech, stage_label, size)) for controller, size in members],
                   FRONT_COLOR_YIELD, 3.5, "-" if tech == "ReRAM" else ":",
                   "PF (" + stage_label + " - " + tech + ")", FRONT_LABEL_POSITIONS[(stage_label, tech)])
    style_axes(ax, 1, 10, "(b)")
    callout = [lookup.get(("b", c, "ReRAM", stage_label, size)) for c in CONTROLLERS for size, stage_label in CALLOUT_POINTS_B]
    callout = [p for p in callout if p]
    if callout:
        # Ellipse around these points, drawn in axes coordinates so it stays round on the log axis
        to_axes = ax.transData + ax.transAxes.inverted()
        corners = to_axes.transform([(min(p["inv_exec_time"] for p in callout), min(p["inv_energy"] for p in callout)),
                                     (max(p["inv_exec_time"] for p in callout), max(p["inv_energy"] for p in callout))])
        (x0, y0), (x1, y1) = corners
        ax.add_patch(Ellipse(((x0 + x1) / 2, (y0 + y1) / 2), x1 - x0 + 0.05, y1 - y0 + 0.08, transform=ax.transAxes,
                             fill=False, edgecolor=CALLOUT_COLOR, linewidth=2.5, zorder=6))
        ax.text(0.005, y0 - 0.06, "Best Yield-Agnostic\nConfigs Are Now Here", transform=ax.transAxes, fontsize=15,
                color=CALLOUT_COLOR, ha="left", va="top", zorder=6)

    # (c) Total area of each controller vs. array size
    ax = axes[2]
    width = 0.27
    for k, controller in enumerate(CONTROLLERS):
        ax.bar([i + (k - 1) * width for i in range(len(ARRAY_SIZES))],
               [total_area(controller, size) for size in ARRAY_SIZES], width, color=CONTROLLER_BAR_COLORS[controller],
               edgecolor="black", linewidth=0.8, label=controller, zorder=3)
    ax.set_yscale("log")
    ax.set_ylim(0.1, 100)
    ax.yaxis.set_major_formatter(FuncFormatter(plain_number))
    ax.set_xticks(range(len(ARRAY_SIZES)))
    ax.set_xticklabels([str(size) for size in ARRAY_SIZES])
    ax.tick_params(axis="both", which="major", labelsize=18)
    ax.set_xlabel("Array Size", fontsize=20, fontweight="bold")
    ax.set_ylabel("Area (mm$^2$)", fontsize=20, fontweight="bold")
    ax.grid(True, axis="y", which="major", color="#D9D9D9", linewidth=1)
    ax.set_axisbelow(True)
    ax.legend(loc="upper left", ncol=3, fontsize=16, frameon=False)
    ax.set_title("(c)", y=-0.2, fontsize=22)

    fig.tight_layout()
    os.makedirs(FIGURES_DIR, exist_ok=True)
    fig.savefig(FIGURE_FILE, dpi=300)
    plt.close(fig)
    print("Wrote " + FIGURE_FILE)


def make_figure(mastodon):
    """Compute the Pareto points from the energy CSVs and the MASTODON counts, save them, and plot the figure."""
    points = pareto_points(read_tables(), mastodon)
    write_points(points)
    plot(points)


def main():
    usage = ("Usage: python3 plot_figure17.py <part_a | part_b | both>\n"
             "  part_a: ideal\n"
             "  part_b: 99%, 99.9%, 99.99%\n"
             "  both:   ideal, then 99%, 99.9%, 99.99%")
    if len(sys.argv) != 2 or sys.argv[1] not in PARTS:
        sys.exit(usage)
    stages = PARTS[sys.argv[1]]

    missing = [os.path.join(CONFIG_DIR, stage[1]) for stage in stages if not os.path.isdir(os.path.join(CONFIG_DIR, stage[1]))]
    if IDEAL_STAGE in stages:
        missing += [config_path(device, IDEAL_STAGE, size) for device in DEVICES for size in ARRAY_SIZES
                    if not has_config(device, IDEAL_STAGE, size)]
    if not os.path.isfile(MASTODON_SCRIPT):
        missing.append(MASTODON_SCRIPT)
    if missing:
        sys.exit("Missing config files or directories:\n" + "\n".join("  " + path for path in missing))

    try:
        build_mastodon()
    except subprocess.CalledProcessError as error:
        sys.exit("MASTODON build failed: " + " ".join(error.cmd))

    try:
        mastodon = run_mastodon()
    except subprocess.CalledProcessError as error:
        sys.exit("MASTODON sweep failed: " + " ".join(error.cmd))

    try:
        build()
    except subprocess.CalledProcessError as error:
        sys.exit("Build failed: " + " ".join(error.cmd))

    table = {device: {stage[0]: {} for stage in [IDEAL_STAGE] + YIELD_STAGES} for device in DEVICES}
    run_all(stages, table)
    print("")
    for csv_file in csv_files(stages):
        print("Wrote " + csv_file)

    failed = [row_label(device) + " " + stage[0] + " " + str(size) + "x" + str(size)
              for device in DEVICES for stage in stages for size in ARRAY_SIZES
              if has_config(device, stage, size) and table[device][stage[0]].get(size, "") == ""]

    print("")
    make_figure(mastodon)

    if failed:
        sys.exit("\nNo energy for: " + ", ".join(failed) + " (see logs in " + LOGS_DIR + ")")


if __name__ == "__main__":
    main()
