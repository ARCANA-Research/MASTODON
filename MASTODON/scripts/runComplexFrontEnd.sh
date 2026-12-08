#!/usr/bin/env bash

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."  # repo root (this script lives in scripts/)

CONTAINER="${CONTAINER:-mastodon-ae}"
CONFIG="configs/DigitalGeneral_Complex.config"
PROGRAM_SRC="programs/Complex"
PROGRAM_BIN="programs/bin"
OUTPUT_DIR="MASTODON_PAPER_OUTPUT/Figure16"
SIM_PATTERN="[b]in/mastodon ${CONFIG}"
RUNNER_PATTERN='[r]unComplexFrontEnd.sh --foreground'

in_container() { [ -f /.dockerenv ]; }

# Run a command inside the container when called from the host, directly when already inside.
in_ctr() {
    if in_container; then "$@"; else docker exec -w /home/MASTODON "${CONTAINER}" "$@"; fi
}

mode="${1:-launch}"

case "${mode}" in
--status)
    running="$(in_ctr pgrep -fc "${SIM_PATTERN}" || true)"
    runner="$(in_ctr pgrep -fc "${RUNNER_PATTERN}" || true)"
    echo "Sweep runner active: $([ "${runner:-0}" -gt 0 ] && echo yes || echo no); simulations running: ${running:-0}"
    # One line per application: which issue widths have finished
    for src in "${PROGRAM_SRC}"/*.erc; do
        app="$(basename "${src}" .erc)"
        done_iws=""
        for f in "${OUTPUT_DIR}"/iw*/"${app}.out"; do
            [ -f "${f}" ] || continue
            if grep -q 'Simulated Cycles' "${f}"; then
                done_iws+=" $(basename "$(dirname "${f}")")"
            fi
        done
        n="$(echo ${done_iws} | wc -w)"
        printf '  %-15s %d finished:%s\n' "${app}" "${n}" "${done_iws:- none}"
    done
    latest_log="$(ls -t "${OUTPUT_DIR}"/sweep-*.log 2>/dev/null | head -1 || true)"
    [ -n "${latest_log}" ] && echo "Latest log: ${latest_log}"
    latest_mem="$(ls -t "${OUTPUT_DIR}"/memory-*.log 2>/dev/null | head -1 || true)"
    if [ -n "${latest_mem}" ]; then
        echo "Memory log: ${latest_mem}"
        echo "  $(head -1 "${latest_mem}")"
        echo "  $(tail -1 "${latest_mem}")"
    fi
    exit 0
    ;;
--memlog)
    # Append one line per MEMLOG_INTERVAL seconds (default 60) to $2 until the sweep is over:
    # running sims, their total and largest resident memory, and the host's available memory.
    memlog="${2:?usage: $0 --memlog <file>}"
    interval="${MEMLOG_INTERVAL:-60}"
    printf '%-19s  %4s  %12s  %14s  %13s  %s\n' time sims total_rss_gb largest_rss_gb host_avail_gb largest_run >> "${memlog}"
    while :; do
        sims="$(ps -eo rss=,args= | grep '[b]in/mastodon '"${CONFIG}" || true)"
        n="$(printf '%s' "${sims}" | grep -c . || true)"
        total="$(printf '%s\n' "${sims}" | awk '{s+=$1} END {printf "%.2f", s/1048576}')"
        largest="$(printf '%s\n' "${sims}" | sort -rn | head -1)"
        largest_gb="$(printf '%s\n' "${largest}" | awk 'NF {printf "%.2f", $1/1048576} !NF {printf "0.00"}')"
        largest_run="$(printf '%s\n' "${largest}" | awk 'NF {print $(NF-1) " iw" $NF}')"
        avail="$(awk '/^MemAvailable:/ {printf "%.1f", $2/1048576}' /proc/meminfo)"
        printf '%-19s  %4s  %12s  %14s  %13s  %s\n' "$(date '+%F %T')" "${n}" "${total}" "${largest_gb}" "${avail}" "${largest_run}" >> "${memlog}"
        if [ "${n}" -eq 0 ] && ! pgrep -f "${RUNNER_PATTERN}" > /dev/null; then
            break  # sweep finished or stopped
        fi
        sleep "${interval}"
    done
    exit 0
    ;;
--stop)
    # Kill the runner's xargs first: once orphaned it keeps launching the remaining runs.
    in_ctr bash -c 'for r in $(pgrep -f "$1"); do pkill -P "$r" -x xargs; done' _ "${RUNNER_PATTERN}" || true
    in_ctr pkill -f "${RUNNER_PATTERN}" || true
    in_ctr pkill -f "${SIM_PATTERN}" || true
    echo "Stopped the sweep runner and its simulations in ${CONTAINER}."
    exit 0
    ;;
launch)
    log="${OUTPUT_DIR}/sweep-$(date +%Y%m%d-%H%M%S).log"
    if in_container; then
        mkdir -p "${OUTPUT_DIR}"
        setsid nohup "./scripts/$(basename "$0")" --foreground > "${log}" 2>&1 < /dev/null &
    else
        state="$(docker inspect -f '{{.State.Running}}' "${CONTAINER}" 2>/dev/null || true)"
        if [ "${state}" = "false" ]; then
            # Container exists but is stopped: start it in the background (no terminal attached)
            echo "Starting stopped container ${CONTAINER}..."
            docker start "${CONTAINER}" > /dev/null
        elif [ "${state}" != "true" ]; then
            echo "runComplexFrontEnd.sh: container '${CONTAINER}' does not exist. From the repository root, create it with:" >&2
            echo "  docker run -dit --name ${CONTAINER} -v \"\$(pwd)\":/home -w /home mastodon-ae" >&2
            echo "Then open a shell in it any time with: docker exec -it ${CONTAINER} bash" >&2
            exit 1
        fi
        # Run the sweep in the container as root, like the README's commands. The sweep builds MASTODON first.
        docker exec -w /home/MASTODON "${CONTAINER}" mkdir -p "${OUTPUT_DIR}"
        docker exec -d -w /home/MASTODON \
            -e APPS -e ISSUE_WIDTHS -e JOBS -e SKIP_BUILD \
            "${CONTAINER}" bash -c "./scripts/$(basename "$0") --foreground > '${log}' 2>&1"
    fi
    echo "Sweep started detached $(in_container && echo "(setsid/nohup)" || echo "in container ${CONTAINER}")."
    echo "  Log:      ${log}"
    echo "  Progress: ./scripts/$(basename "$0") --status"
    echo "  Stop:     ./scripts/$(basename "$0") --stop"
    exit 0
    ;;
--foreground)
    ;;  # fall through to the actual sweep below
*)
    echo "Usage: $0 [--status | --stop]" >&2
    exit 1
    ;;
esac

# ---------------------------------------------------------------------------
# --foreground: the sweep itself (runs inside the container)
# ---------------------------------------------------------------------------
read -r -a widths <<< "${ISSUE_WIDTHS:-4 8 16 32 64 128}"
if [ -n "${APPS:-}" ]; then
    read -r -a apps <<< "${APPS}"
else
    apps=()
    for src in "${PROGRAM_SRC}"/*.erc; do
        apps+=("$(basename "${src}" .erc)")
    done
fi
MAX_JOBS=7  # each 128-lane run grows to ~28 GB; 48 at once took the host down, 10 nearly did
JOBS="${JOBS:-${MAX_JOBS}}"
if [ "${JOBS}" -gt "${MAX_JOBS}" ]; then
    echo "runComplexFrontEnd.sh: JOBS=${JOBS} capped to ${MAX_JOBS}" >&2
    JOBS="${MAX_JOBS}"
fi

echo "[$(date '+%F %T')] sweep started (pid $$): APPS='${apps[*]}' ISSUE_WIDTHS='${widths[*]}' JOBS=${JOBS}"

# Track memory for the whole sweep (one line a minute; stops by itself when the sweep ends)
mkdir -p "${OUTPUT_DIR}"
memlog="${OUTPUT_DIR}/memory-$(date +%Y%m%d-%H%M%S).log"
setsid nohup "./scripts/$(basename "$0")" --memlog "${memlog}" > /dev/null 2>&1 < /dev/null &
echo "[$(date '+%F %T')] memory log: ${memlog}"

if [ "${SKIP_BUILD:-0}" != "1" ]; then
    cmake -DCMAKE_BUILD_TYPE=Release -DNOSST=TRUE -DCMAKE_CXX_FLAGS=-DDISABLE_SST -DCMAKE_CXX_COMPILER=clang++ .
    make -j"$(nproc)"
fi

# 1. Compile programs/Complex/*.erc -> programs/bin/*.rc
programs/compile.sh Complex

# 2. Build the job list one application at a time (all of its issue widths, narrowest
#    first, before the next application), checking every input exists before launching anything
jobs_file="$(mktemp)"
trap 'rm -f "${jobs_file}"' EXIT
[ -f "${CONFIG}" ] || { echo "runComplexFrontEnd.sh: missing ${CONFIG}" >&2; exit 1; }
for app in "${apps[@]}"; do
    program="${PROGRAM_BIN}/${app}.rc"
    if [ ! -f "${program}" ]; then
        echo "runComplexFrontEnd.sh: missing ${program}" >&2
        exit 1
    fi
    for iw in $(printf '%s\n' "${widths[@]}" | sort -n); do
        mkdir -p "${OUTPUT_DIR}/iw${iw}"
        printf '%s\t%s\t%s\n' "${program}" "${iw}" "${OUTPUT_DIR}/iw${iw}/${app}.out" >> "${jobs_file}"
    done
done

total="$(wc -l < "${jobs_file}")"
echo "[$(date '+%F %T')] running ${total} simulations, ${JOBS} at a time -> ${OUTPUT_DIR}"

# 3. Run them in parallel; a failed run is reported but doesn't stop the others
failed=0
while IFS=$'\t' read -r program iw out; do
    printf '%s\0%s\0%s\0%s\0' "${CONFIG}" "${program}" "${iw}" "${out}"
done < "${jobs_file}" \
  | xargs -0 -n 4 -P "${JOBS}" bash -c '
        if ./bin/mastodon "$1" "$2" "$3" > "$4" 2>&1; then
            echo "[$(date "+%F %T")] done   $4"
        else
            echo "[$(date "+%F %T")] FAILED $4 (exit $?)" >&2
            exit 1
        fi' _ \
  || failed=1

if [ "${failed}" -ne 0 ]; then
    echo "[$(date '+%F %T')] some simulations failed; see FAILED lines above." >&2
    exit 1
fi
echo "[$(date '+%F %T')] all ${total} simulations finished."
