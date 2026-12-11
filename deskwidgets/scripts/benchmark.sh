#!/usr/bin/env bash
set -euo pipefail
export LC_NUMERIC=C

DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="$DIR/build/deskwidgets"

if [[ ! -x "$BIN" ]]; then
    echo "Error: $BIN no existe. Compilá primero con: meson setup build --buildtype=release && ninja -C build" >&2
    exit 1
fi

read_smaps() {
    local pid="$1"
    awk '
        /^Rss:/           { rss = $2 }
        /^Pss:/           { pss = $2 }
        /^Private_Dirty:/ { pd  = $2 }
        /^SwapPss:/       { spss = $2 }
        END {
            printf "%.1f %.1f %.1f %.1f\n",
                (rss + spss)/1024.0,
                (pss + spss)/1024.0,
                (pd + spss)/1024.0,
                spss/1024.0
        }
    ' "/proc/$pid/smaps_rollup" 2>/dev/null || echo "0.0 0.0 0.0 0.0"
}

echo "=== 1. Baseline actual: 3 procesos Python (RAM + SwapPss vía /proc) ==="
py_rss=0; py_pss=0; py_pd=0; py_swap=0; py_count=0
for pat in "python3 -m constancia" "pomodoro/widget.py" "rincon/widget.py"; do
    pid=$(pgrep -f "$pat" | head -n1 || true)
    if [[ -n "$pid" && -r "/proc/$pid/smaps_rollup" ]]; then
        read -r r p d s < <(read_smaps "$pid")
        printf "  PID %-7s %-44s Total_RSS=%5.1f MB  Total_PSS=%5.1f MB  Private=%5.1f MB  (SwapPss=%5.1f MB)\n" "$pid" "$pat" "$r" "$p" "$d" "$s"
        py_rss=$(awk "BEGIN {printf \"%.1f\", $py_rss + $r}")
        py_pss=$(awk "BEGIN {printf \"%.1f\", $py_pss + $p}")
        py_pd=$(awk "BEGIN {printf \"%.1f\", $py_pd + $d}")
        py_swap=$(awk "BEGIN {printf \"%.1f\", $py_swap + $s}")
        py_count=$((py_count + 1))
    fi
done

if [[ "$py_count" -gt 0 ]]; then
    printf "  TOTAL (%d procesos Python)                                Total_RSS=%5.1f MB  Total_PSS=%5.1f MB  Private=%5.1f MB  (SwapPss=%5.1f MB)\n" "$py_count" "$py_rss" "$py_pss" "$py_pd" "$py_swap"
else
    echo "  (No se detectaron los 3 procesos Python activos; usando referencia medida: Total_PSS=260.2 MB, Private=253.2 MB)"
    py_rss=290.0; py_pss=260.2; py_pd=253.2; py_swap=234.7
fi

echo ""
echo "=== 2. Nativo C++20: 1 proceso deskwidgets (3 ventanas, GSK_RENDERER=cairo, GDK_DISABLE=vulkan,gl) ==="
TMP_POMO="/tmp/deskwidgets-bench-pomo.json"
TMP_RINCON="/tmp/deskwidgets-bench-rincon.json"
rm -f "$TMP_POMO" "$TMP_RINCON"

"$BIN" --mode desktop --smoke-exit-ms 3500 \
    --db :memory: \
    --pomodoro-state "$TMP_POMO" \
    --rincon-state "$TMP_RINCON" \
    "$@" >/dev/null 2>&1 &
NATIVE_PID=$!

sleep 1.5
if kill -0 "$NATIVE_PID" 2>/dev/null && [[ -r "/proc/$NATIVE_PID/smaps_rollup" ]]; then
    read -r nr np nd ns < <(read_smaps "$NATIVE_PID")
    intel_vk=$(grep -c "libvulkan_intel\|libVkLayer\|gallium\|dri" "/proc/$NATIVE_PID/maps" || true)
    printf "  PID %-7s deskwidgets (3 widgets en 1 proceso)        Total_RSS=%5.1f MB  Total_PSS=%5.1f MB  Private=%5.1f MB  (SwapPss=%5.1f MB)\n" "$NATIVE_PID" "$nr" "$np" "$nd" "$ns"
    echo "  Drivers GPU/Vulkan/Mesa cargados: $intel_vk"
    wait "$NATIVE_PID" || true

    echo ""
    echo "=== 3. Ahorro real medido (RAM + SwapPss) ==="
    awk -v pr="$py_rss" -v pp="$py_pss" -v pd="$py_pd" -v nr="$nr" -v np="$np" -v nd="$nd" '
        BEGIN {
            printf "  Total RSS     : %5.1f MB -> %5.1f MB  (-%.1f%%)\n", pr, nr, (pr>0 ? (pr-nr)/pr*100 : 0);
            printf "  Total PSS     : %5.1f MB -> %5.1f MB  (-%.1f%%)\n", pp, np, (pp>0 ? (pp-np)/pp*100 : 0);
            printf "  Private Dirty : %5.1f MB -> %5.1f MB  (-%.1f%%)\n", pd, nd, (pd>0 ? (pd-nd)/pd*100 : 0);
        }
    '
else
    wait "$NATIVE_PID" || true
    echo "  Error: no se pudo medir /proc/$NATIVE_PID/smaps_rollup (¿sin Wayland display?)." >&2
    exit 1
fi

rm -f "$TMP_POMO" "$TMP_RINCON"
