#!/usr/bin/env bash
# Compile EasyRACER (.erc) programs with util/ezpim.py and collect the .rc output in bin/.
#
# Usage: ./compile.sh [dir ...]
#   With no arguments, compiles everything under Figure15/ (searched recursively).
#   Pass one or more directories (relative to programs/) to compile those instead.
set -euo pipefail

PROGRAMS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EZPIM="${PROGRAMS_DIR}/../util/ezpim.py"
BIN_DIR="${PROGRAMS_DIR}/bin"

cd "${PROGRAMS_DIR}"
mkdir -p "${BIN_DIR}"

if [ "$#" -gt 0 ]; then
    dirs=("$@")
else
    dirs=(Figure15)
fi

count=0
for dir in "${dirs[@]}"; do
    if [ ! -d "${dir}" ]; then
        echo "compile.sh: no such directory: ${dir}" >&2
        exit 1
    fi
    while IFS= read -r -d '' app; do
        base="${app%.erc}"
        echo "Compiling ${app}"
        python3 "${EZPIM}" "${app}"
        # ezpim writes <name>.rc, or <name>_<mpuIdx>.rc when mpuNum is set
        shopt -s nullglob
        outputs=("${base}.rc" "${base}"_[0-9]*.rc)
        shopt -u nullglob
        moved=0
        for out in "${outputs[@]}"; do
            if [ -f "${out}" ]; then
                mv -f "${out}" "${BIN_DIR}/"
                moved=$((moved + 1))
            fi
        done
        if [ "${moved}" -eq 0 ]; then
            echo "compile.sh: ezpim produced no .rc for ${app}" >&2
            exit 1
        fi
        count=$((count + 1))
    done < <(find "${dir}" -name '*.erc' -print0 | sort -z)
done

echo "Compiled ${count} program(s) into ${BIN_DIR}"
