#!/usr/bin/env bash

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."  # repo root (this script lives in scripts/)

CONTAINER="${CONTAINER:-mastodon-ae}"
CONFIG_DIR="configs/Cross-Stack"
PROGRAM_SRC="programs/Cross-Stack"
PROGRAM_BIN="programs/bin"
OUTPUT_DIR="MASTODON_PAPER_OUTPUT/Figure17"
DEFAULT_SHAPES="128:32 64:64 32:128 16:256 8:512 4:1024 2:2048 1:4096"
DEFAULT_SWEEPS="iw8 iwlanes"

# Issue width for a sweep and a lane count
sweep_iw() {
    case "$1" in
        iw8) echo 8 ;;
        iwlanes) echo "$2" ;;
        *) echo "runCrossStackAnalysis.sh: unknown sweep '$1' (expected iw8 or iwlanes)" >&2; return 1 ;;
    esac
}
SIM_PATTERN="[b]in/mastodon ${CONFIG_DIR}/"
RUNNER_PATTERN='[r]unCrossStackAnalysis.sh --foreground'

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
    for sweep in ${SWEEPS:-${DEFAULT_SWEEPS}}; do
      echo "  ${sweep}:"
      for shape in ${SHAPES:-${DEFAULT_SHAPES}}; do
        lanes="${shape%%:*}"; as="${shape##*:}"
        out="${OUTPUT_DIR}/${sweep}/Cross-Stack-${lanes}-${as}.out"
        if [ ! -f "${out}" ]; then
            state="not started"
        elif cycles="$(tail -c 300000 "${out}" | grep -a 'Simulated Cycles' | awk '{print $3}')" && [ -n "${cycles}" ]; then
            state="done, ${cycles} cycles"
        else
            state="running, $(tail -c 3000 "${out}" | grep -ao 'CYCLE:[0-9]*' | tail -1 || true)"
        fi
        printf '    %4sL x %4sAS  iw%-4s %s\n' "${lanes}" "${as}" "$(sweep_iw "${sweep}" "${lanes}")" "${state}"
      done
    done
    latest_log="$(ls -t "${OUTPUT_DIR}"/sweep-*.log 2>/dev/null | head -1 || true)"
    [ -n "${latest_log}" ] && echo "Latest log: ${latest_log}"
    latest_mem="$(ls -t "${OUTPUT_DIR}"/memory-*.log 2>/dev/null | head -1 || true)"
    [ -n "${latest_mem}" ] && echo "Memory log: ${latest_mem}" && echo "  $(tail -1 "${latest_mem}")"
    exit 0
    ;;
--memlog)
    memlog="${2:?usage: $0 --memlog <file>}"
    interval="${MEMLOG_INTERVAL:-60}"
    printf '%-19s  %4s  %12s  %14s  %13s  %s\n' time sims total_rss_gb largest_rss_gb host_avail_gb largest_run >> "${memlog}"
    while :; do
        sims="$(ps -eo rss=,args= | grep "${SIM_PATTERN}" || true)"
        n="$(printf '%s' "${sims}" | grep -c . || true)"
        total="$(printf '%s\n' "${sims}" | awk '{s+=$1} END {printf "%.2f", s/1048576}')"
        largest="$(printf '%s\n' "${sims}" | sort -rn | head -1)"
        largest_gb="$(printf '%s\n' "${largest}" | awk 'NF {printf "%.2f", $1/1048576} !NF {printf "0.00"}')"
        largest_run="$(printf '%s\n' "${largest}" | awk 'NF {print $3}')"
        avail="$(awk '/^MemAvailable:/ {printf "%.1f", $2/1048576}' /proc/meminfo)"
        printf '%-19s  %4s  %12s  %14s  %13s  %s\n' "$(date '+%F %T')" "${n}" "${total}" "${largest_gb}" "${avail}" "${largest_run}" >> "${memlog}"
        if [ "${n}" -eq 0 ] && ! pgrep -f "${RUNNER_PATTERN}" > /dev/null; then
            break
        fi
        sleep "${interval}"
    done
    exit 0
    ;;
--stop)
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
            echo "Starting stopped container ${CONTAINER}..."
            docker start "${CONTAINER}" > /dev/null
        elif [ "${state}" != "true" ]; then
            echo "runCrossStackAnalysis.sh: container '${CONTAINER}' does not exist. From the repository root, create it with:" >&2
            echo "  docker run -dit --name ${CONTAINER} -v \"\$(pwd)\":/home -w /home mastodon-ae" >&2
            exit 1
        fi
        # Run the sweep in the container as root, like the README's commands. The sweep builds MASTODON first.
        docker exec -w /home/MASTODON "${CONTAINER}" mkdir -p "${OUTPUT_DIR}"
        docker exec -d -w /home/MASTODON \
            -e SWEEPS -e SHAPES -e JOBS -e SKIP_BUILD \
            "${CONTAINER}" bash -c "./scripts/$(basename "$0") --foreground > '${log}' 2>&1"
    fi
    echo "Sweep started detached $(in_container && echo "(setsid/nohup)" || echo "in container ${CONTAINER}")."
    echo "  Log:      ${log}"
    echo "  Progress: ./scripts/$(basename "$0") --status"
    echo "  Stop:     ./scripts/$(basename "$0") --stop"
    exit 0
    ;;
--foreground)
    ;;
*)
    echo "Usage: $0 [--status | --stop]" >&2
    exit 1
    ;;
esac

# ---------------------------------------------------------------------------
# --foreground: the sweep itself (runs inside the container)
# ---------------------------------------------------------------------------
read -r -a shapes <<< "${SHAPES:-${DEFAULT_SHAPES}}"
read -r -a sweeps <<< "${SWEEPS:-${DEFAULT_SWEEPS}}"
JOBS="${JOBS:-16}"

echo "[$(date '+%F %T')] sweep started (pid $$): SWEEPS='${sweeps[*]}' SHAPES='${shapes[*]}' JOBS=${JOBS}"

mkdir -p "${OUTPUT_DIR}"
memlog="${OUTPUT_DIR}/memory-$(date +%Y%m%d-%H%M%S).log"
setsid nohup "./scripts/$(basename "$0")" --memlog "${memlog}" > /dev/null 2>&1 < /dev/null &
echo "[$(date '+%F %T')] memory log: ${memlog}"

if [ "${SKIP_BUILD:-0}" != "1" ]; then
    cmake -DCMAKE_BUILD_TYPE=Release -DNOSST=TRUE -DCMAKE_CXX_FLAGS=-DDISABLE_SST -DCMAKE_CXX_COMPILER=clang++ .
    make -j"$(nproc)"
fi

# 1. Compile the Cross-Stack programs -> programs/bin/*.rc
programs/compile.sh "${PROGRAM_SRC#programs/}"

# 2. Build the job list, checking every input exists before launching anything
jobs_file="$(mktemp)"
trap 'rm -f "${jobs_file}"' EXIT
for sweep in "${sweeps[@]}"; do
    mkdir -p "${OUTPUT_DIR}/${sweep}"
    for shape in "${shapes[@]}"; do
        lanes="${shape%%:*}"; as="${shape##*:}"
        config="${CONFIG_DIR}/Digital-CrossStack-${lanes}L-${as}AS.config"
        program="${PROGRAM_BIN}/Cross-Stack-1M-${lanes}L-${as}AS.rc"
        for f in "${config}" "${program}"; do
            [ -f "${f}" ] || { echo "runCrossStackAnalysis.sh: missing ${f}" >&2; exit 1; }
        done
        iw="$(sweep_iw "${sweep}" "${lanes}")"
        printf '%s\t%s\t%s\t%s\n' "${config}" "${program}" "${iw}" "${OUTPUT_DIR}/${sweep}/Cross-Stack-${lanes}-${as}.out" >> "${jobs_file}"
    done
done

total="$(wc -l < "${jobs_file}")"
echo "[$(date '+%F %T')] running ${total} simulations, ${JOBS} at a time -> ${OUTPUT_DIR}"

# 3. Run them in parallel; a failed run is reported but doesn't stop the others.
failed=0
while IFS=$'\t' read -r config program iw out; do
    printf '%s\0%s\0%s\0%s\0' "${config}" "${program}" "${iw}" "${out}"
done < "${jobs_file}" \
  | xargs -0 -n 4 -P "${JOBS}" bash -c '
        ./bin/mastodon "$1" "$2" "$3" > "$4" 2>&1
        rc=$?
        if [ "${rc}" -eq 0 ]; then
            echo "[$(date "+%F %T")] done   $4"
        else
            echo "[$(date "+%F %T")] FAILED $4 (exit ${rc})" >&2
            exit 1
        fi' _ \
  || failed=1

if [ "${failed}" -ne 0 ]; then
    echo "[$(date '+%F %T')] some simulations failed; see FAILED lines above." >&2
    exit 1
fi
echo "[$(date '+%F %T')] all ${total} simulations finished."
