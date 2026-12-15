#!/usr/bin/env bash

# Bindist benchmark selection.

# This script is part of
# Loom: a proof-of-concept virtual machine for SPMD execution
# Copyright (C) 2026 Roman Saldygashev (sldg.roman@gmail.com)

# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.

# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.

# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: $0 <LOG_DIR> <CLASS> [bm_args...]"
    echo -e "\tLOG_DIR\tdirectory for benchmark logs"
    echo -e "\tCLASS\tbenchmark class: all, light, render"
    echo -e "\tbm_args...\targuments to pass to the benchmarks, e.g. -n20 -s100000"
    exit 1
fi

LOG_DIR="$1"
CLASS="$2"
shift 2

ROOT=`cd "$(dirname "${BASH_SOURCE[0]}")" && pwd`
LEVEL=`$ROOT/scripts/x86-64-level`

if [[ "$LEVEL" -ge 4 ]]; then
    BIN_DIR="$ROOT/x86-64-v4"
elif [[ "$LEVEL" -ge 3 ]]; then
    BIN_DIR="$ROOT/x86-64-v3"
else
    if grep -qw 'avx' /proc/cpuinfo 2>/dev/null; then
        BIN_DIR="$ROOT/x86-64-v2-avx"
    else
        BIN_DIR="$ROOT/x86-64-v2"
    fi
fi

if [[ ! -d "$BIN_DIR" ]]; then
    echo "Error: binary directory not found: $BIN_DIR"
    exit 1
fi

echo "Detected level: $LEVEL -> $BIN_DIR"

"$ROOT/scripts/benchmark" "$BIN_DIR" "$LOG_DIR" "$CLASS" $@

"$ROOT/scripts/report.py" "$LOG_DIR"
