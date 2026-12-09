#!/usr/bin/env bash
set -euo pipefail

DRY_RUN=0
TARGET="${XDG_CONFIG_HOME:-$HOME/.config}/hypr/hyprland.conf"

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
            echo "Opción desconocida: $1" >&2
            exit 1
            ;;
    esac
done

START_MARKER="# >>> constancia autostart >>>"
END_MARKER="# <<< constancia autostart <<<"

if [[ ! -f "$TARGET" ]]; then
    echo "No existe ${TARGET}; nada para quitar."
    exit 0
fi

if ! grep -Fq "$START_MARKER" "$TARGET"; then
    echo "No se encontró el bloque de Constancia en ${TARGET}."
    exit 0
fi

if [[ "$DRY_RUN" -eq 1 ]]; then
    echo "[dry-run] Quitaría el bloque de Constancia de ${TARGET}."
    exit 0
fi

TMP_FILE="$(mktemp)"
awk -v start="$START_MARKER" -v end="$END_MARKER" '
    $0 == start { skip = 1; next }
    $0 == end { skip = 0; next }
    !skip { print }
' "$TARGET" > "$TMP_FILE"
mv "$TMP_FILE" "$TARGET"
echo "Bloque de Constancia eliminado de ${TARGET}."
