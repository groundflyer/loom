#!/usr/bin/env bash

# Bindist demo selection.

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
        echo "Your CPU is too old! The demo requires at least AVX support."
        exit 2
    fi
fi

if [[ ! -d "$BIN_DIR" ]]; then
    echo "Error: binary directory not found: $BIN_DIR"
    exit 1
fi

echo "Detected level: $LEVEL -> $BIN_DIR"

"$BIN_DIR/loom_pt_demo" $@
