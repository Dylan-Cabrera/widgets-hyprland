#!/usr/bin/env bash
set -euo pipefail

SCRIPT_PATH="$(readlink -f -- "${BASH_SOURCE[0]}")"
REPO_DIR="$(cd -- "$(dirname -- "${SCRIPT_PATH}")" && pwd)"

pkill -f "python3 -m constancia" 2>/dev/null || true
pkill -f "pomodoro/widget.py" 2>/dev/null || true
pkill -f "rincon/widget.py" 2>/dev/null || true

setsid -f "${REPO_DIR}/constancia/run.sh" >/dev/null 2>&1 < /dev/null
setsid -f "${REPO_DIR}/pomodoro/run-widget.sh" >/dev/null 2>&1 < /dev/null
setsid -f "${REPO_DIR}/rincon/run-widget.sh" >/dev/null 2>&1 < /dev/null

sleep 1
pgrep -fa "constancia|pomodoro/widget.py|rincon/widget.py" || true
