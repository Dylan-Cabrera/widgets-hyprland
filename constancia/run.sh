#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

for candidate in \
    /usr/lib/libgtk4-layer-shell.so \
    /usr/lib/libgtk4-layer-shell.so.0 \
    /usr/lib64/libgtk4-layer-shell.so \
    /usr/lib64/libgtk4-layer-shell.so.0 \
    /usr/lib/x86_64-linux-gnu/libgtk4-layer-shell.so \
    /usr/lib/x86_64-linux-gnu/libgtk4-layer-shell.so.0 \
    /usr/local/lib/libgtk4-layer-shell.so; do
    if [[ -f "$candidate" ]]; then
        export LD_PRELOAD="${candidate}${LD_PRELOAD:+:${LD_PRELOAD}}"
        break
    fi
done

export PYTHONPATH="${SCRIPT_DIR}/src${PYTHONPATH:+:${PYTHONPATH}}"
exec python3 -m constancia "$@"
