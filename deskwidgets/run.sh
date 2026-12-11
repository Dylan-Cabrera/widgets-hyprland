#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BIN="$DIR/build/deskwidgets"

if [[ ! -x "$BIN" ]]; then
    if [[ ! -d "$DIR/build" ]]; then
        meson setup "$DIR/build" "$DIR" --buildtype=release
    fi
    ninja -C "$DIR/build"
fi

# No LD_PRELOAD needed: libgtk4-layer-shell is linked before libgtk-4.
exec "$BIN" "$@"
