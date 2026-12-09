#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
RUN_SH="${PROJECT_DIR}/run.sh"

DRY_RUN=0
TARGET="${XDG_CONFIG_HOME:-$HOME/.config}/hypr/hyprland.conf"
EXTRA_ARGS=()

while [[ $# -gt 0 ]]; do
    case "$1" in
        --dry-run)
            DRY_RUN=1
            shift
            ;;
        --target)
            TARGET="$2"
            shift 2
            ;;
        *)
            EXTRA_ARGS+=("$1")
            shift
            ;;
    esac
done

START_MARKER="# >>> constancia autostart >>>"
END_MARKER="# <<< constancia autostart <<<"

EXEC_LINE="exec-once = ${RUN_SH}"
if [[ ${#EXTRA_ARGS[@]} -gt 0 ]]; then
    EXEC_LINE="${EXEC_LINE} ${EXTRA_ARGS[*]}"
fi

BLOCK="${START_MARKER}
${EXEC_LINE}
${END_MARKER}"

if [[ "$DRY_RUN" -eq 1 ]]; then
    echo "[dry-run] Target: ${TARGET}"
    echo "[dry-run] Would ensure the following block is present:"
    echo ""
    echo "${BLOCK}"
    exit 0
fi

mkdir -p "$(dirname -- "$TARGET")"
touch "$TARGET"

if grep -Fq "$START_MARKER" "$TARGET"; then
    echo "Constancia autostart ya está instalado en ${TARGET}."
    echo "Si querés actualizarlo, ejecutá primero ./scripts/uninstall-autostart.sh."
    exit 0
fi

printf '\n%s\n' "$BLOCK" >> "$TARGET"
echo "Instalado en ${TARGET}:"
echo "  ${EXEC_LINE}"
echo "Recargá Hyprland o reiniciá sesión para que arranque automáticamente."
