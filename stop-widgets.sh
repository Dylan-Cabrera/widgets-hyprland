#!/usr/bin/env bash
set -euo pipefail

pkill -f "python3 -m constancia" 2>/dev/null || true
pkill -f "pomodoro/widget.py" 2>/dev/null || true
pkill -f "rincon/widget.py" 2>/dev/null || true

echo "Widgets detenidos."
