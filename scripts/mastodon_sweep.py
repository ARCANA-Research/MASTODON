"""Shared by plot_figure15.py, plot_figure16a.py and plot_figure16b.py: run a MASTODON sweep script
when some of its traces are missing, and wait for it to finish.

Only the missing ops (Figure 15) or applications (Figure 16) are simulated. If the sweep is already
running (started earlier, e.g. before an SSH session dropped), it is waited for instead of started again.
Ctrl-C stops the sweep.
"""
import os
import subprocess
import sys
import time

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MASTODON_DIR = os.path.join(ROOT_DIR, "MASTODON")
CMAKE_OPTIONS = ["-DNOSST=TRUE", "-DCMAKE_CXX_FLAGS=-DDISABLE_SST", "-DCMAKE_CXX_COMPILER=clang++",
                 "-DCMAKE_BUILD_TYPE=Release"]
POLL_SECONDS = 30


def is_finished(path, nbytes=400_000):
    """True if the trace exists and ends with MASTODON's report."""
    if not os.path.isfile(path):
        return False
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        f.seek(max(0, size - nbytes))
        return b"Simulated Cycles" in f.read()


def build():
    """Configure MASTODON in place and rebuild it from scratch. The old CMake cache is removed first, so
    the build works wherever the MASTODON folder is mounted."""
    cache = os.path.join(MASTODON_DIR, "CMakeCache.txt")
    if os.path.isfile(cache):
        os.remove(cache)
    print("Configuring MASTODON with CMake", flush=True)
    subprocess.run(["cmake", "-S", MASTODON_DIR, "-B", MASTODON_DIR] + CMAKE_OPTIONS, check=True,
                   stdout=subprocess.DEVNULL)

    print("Building MASTODON", flush=True)
    subprocess.run(["make", "clean"], cwd=MASTODON_DIR, check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["make", "-j" + str(os.cpu_count() or 1)], cwd=MASTODON_DIR, check=True, stdout=subprocess.DEVNULL)


def is_active(script):
    status = subprocess.run([script, "--status"], cwd=MASTODON_DIR, check=True, capture_output=True, text=True).stdout
    return "Sweep runner active: yes" in status


def wait(script, traces):
    """Wait until the sweep runner has ended, printing how many traces are finished."""
    inactive_polls, reported = 0, -1
    try:
        while inactive_polls < 2:  # The runner is checked twice, so a single missed pgrep can't end the wait
            time.sleep(POLL_SECONDS)
            inactive_polls = 0 if is_active(script) else inactive_polls + 1
            finished = sum(is_finished(path) for path in traces)
            if finished != reported:
                print("  " + str(finished) + " of " + str(len(traces)) + " runs finished", flush=True)
                reported = finished
    except KeyboardInterrupt:
        subprocess.run([script, "--stop"], cwd=MASTODON_DIR)
        sys.exit("\nInterrupted; the sweep was stopped.")


def ensure_traces(script_name, traces, sweep_env):
    """Make sure every trace in traces is finished, running MASTODON/scripts/<script_name> if not.

    sweep_env(missing traces) returns the environment variables (e.g. {"OPS": "ADD"}) that limit the
    sweep to what is missing. Traces that are still missing after the sweep are listed; the caller
    then plots what there is."""
    script = os.path.join(MASTODON_DIR, "scripts", script_name)
    started = False
    while True:
        missing = [path for path in traces if not is_finished(path)]
        if not missing:
            return
        if is_active(script):
            print(script_name + " is already running; waiting for it to finish", flush=True)
        elif started:
            print("The sweep ended without finishing " + str(len(missing)) + " of " + str(len(traces))
                  + " runs; see the sweep log in " + os.path.dirname(os.path.dirname(missing[0])))
            return
        else:
            print(str(len(missing)) + " of " + str(len(traces)) + " traces are missing or unfinished", flush=True)
            try:
                build()
            except subprocess.CalledProcessError as error:
                sys.exit("MASTODON build failed: " + " ".join(error.cmd))
            env = sweep_env(missing)
            print("Starting " + script_name + " " + " ".join(key + "=" + repr(value) for key, value in env.items()), flush=True)
            # build() has already built MASTODON, so the sweep skips its own build
            subprocess.run([script], cwd=MASTODON_DIR, check=True, env=dict(os.environ, SKIP_BUILD="1", **env))
            started = True
        wait(script, traces)
