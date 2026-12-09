#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BIN_DIR="${HOME}/.local/bin"

mkdir -p "${BIN_DIR}"
ln -sf "${SCRIPT_DIR}/start-widgets.sh" "${BIN_DIR}/start-widgets"
ln -sf "${SCRIPT_DIR}/stop-widgets.sh" "${BIN_DIR}/stop-widgets"

echo "Comandos instalados en ${BIN_DIR}:"
echo "  start-widgets -> ${SCRIPT_DIR}/start-widgets.sh"
echo "  stop-widgets  -> ${SCRIPT_DIR}/stop-widgets.sh"
echo ""
echo "Para autostart en Hyprland, agregá esta línea en ~/.config/hypr/hyprland.conf:"
echo "  exec-once = ${BIN_DIR}/start-widgets"
