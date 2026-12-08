#!/usr/bin/env bash

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."  # repo root (this script lives in scripts/)

CONTAINER="${CONTAINER:-mastodon-ae}"
CONFIG_DIR="configs/Figure15"
PROGRAM_BIN="programs/bin"
OUTPUT_DIR="MASTODON_PAPER_OUTPUT/Figure15"
SIM_PATTERN='[b]in/mastodon configs/Figure15'
RUNNER_PATTERN='[r]unFrontEndAnalysis.sh --foreground'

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
    for d in "${OUTPUT_DIR}"/*-sweep; do
        [ -d "${d}" ] || continue
        total="$(find "${d}" -name '*.out' | wc -l)"
        finished="$( (grep -l 'Simulated Cycles' "${d}"/*.out 2>/dev/null || true) | wc -l)"
        echo "  $(basename "${d}"): ${finished} finished, $((total - finished)) started but not finished"
    done
    latest_log="$(ls -t "${OUTPUT_DIR}"/sweep-*.log 2>/dev/null | head -1 || true)"
    [ -n "${latest_log}" ] && echo "Latest log: ${latest_log}"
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
            echo "runFrontEndAnalysis.sh: container '${CONTAINER}' does not exist. From the repository root, create it with:" >&2
            echo "  docker run -dit --name ${CONTAINER} -v \"\$(pwd)\":/home -w /home mastodon-ae" >&2
            echo "Then open a shell in it any time with: docker exec -it ${CONTAINER} bash" >&2
            exit 1
        fi
        # Run the sweep in the container as root, like the README's commands. The sweep builds MASTODON first.
        docker exec -w /home/MASTODON "${CONTAINER}" mkdir -p "${OUTPUT_DIR}"
        docker exec -d -w /home/MASTODON \
            -e OPS -e LANES -e ISSUE_WIDTHS -e JOBS -e SKIP_BUILD \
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
read -r -a lanes  <<< "${LANES:-1 2 4 8 16 32 64 128 256 512}"
read -r -a widths <<< "${ISSUE_WIDTHS:-1 2 4 8 16 32 64 128 256 512}"
read -r -a ops    <<< "${OPS:-ADD SUB MUL16 QRDIV16}"
JOBS="${JOBS:-$(nproc)}"

echo "[$(date '+%F %T')] sweep started (pid $$): OPS='${ops[*]}' LANES='${lanes[*]}' ISSUE_WIDTHS='${widths[*]}' JOBS=${JOBS}"

if [ "${SKIP_BUILD:-0}" != "1" ]; then
    cmake -DCMAKE_BUILD_TYPE=Release -DNOSST=TRUE -DCMAKE_CXX_FLAGS=-DDISABLE_SST -DCMAKE_CXX_COMPILER=clang++ .
    make -j"$(nproc)"
fi

# 1. Compile programs/Figure15/**/*.erc -> programs/bin/*.rc
programs/compile.sh Figure15

# 2. Build the job list (most lanes and narrowest width first, so the slowest runs start
#    earliest), checking every input exists before launching anything
jobs_file="$(mktemp)"
trap 'rm -f "${jobs_file}"' EXIT
for op in "${ops[@]}"; do
    mkdir -p "${OUTPUT_DIR}/${op}-sweep"
done
for n in $(printf '%s\n' "${lanes[@]}" | sort -rn); do
    config="${CONFIG_DIR}/DigitalGeneral-1C-${n}L.config"
    for iw in $(printf '%s\n' "${widths[@]}" | sort -n); do
        for op in "${ops[@]}"; do
            program="${PROGRAM_BIN}/${op}-${n}L.rc"
            for f in "${config}" "${program}"; do
                if [ ! -f "${f}" ]; then
                    echo "runFrontEndAnalysis.sh: missing ${f}" >&2
                    exit 1
                fi
            done
            printf '%s\t%s\t%s\t%s\n' "${config}" "${program}" "${iw}" \
                "${OUTPUT_DIR}/${op}-sweep/${op}-${n}L-iw${iw}.out" >> "${jobs_file}"
        done
    done
done

total="$(wc -l < "${jobs_file}")"
echo "[$(date '+%F %T')] running ${total} simulations, ${JOBS} at a time -> ${OUTPUT_DIR}"

# 3. Run them in parallel; a failed run is reported but doesn't stop the others
failed=0
while IFS=$'\t' read -r config program iw out; do
    printf '%s\0%s\0%s\0%s\0' "${config}" "${program}" "${iw}" "${out}"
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
