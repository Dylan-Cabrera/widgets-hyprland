# `deskwidgets` — Suite Nativa Ultraliviana de Widgets de Escritorio

Reescritura completa en **C++20 nativo** (GTK4 + `gtk4-layer-shell` + Cairo + SQLite3 + `json-glib`) de los tres widgets de escritorio pineados en Hyprland en **un único proceso**:

1. **Constancia + Pokédex** (`360×680`, `margin-right=24`): rutinas diarias, metas, carry-over de ayer, mini-calendario en español, racha, premios Pokédex (Normal / ★ Semi-Legendario / ♛ Legendario / ✨ Shiny) + CLI `--pokedex`.
2. **Pomodoro Studio** (`320×420`, `margin-right=400`): anillo Cairo de progreso, fases `Foco`/`Corto`/`Largo`, ciclos `n/4`, tarea persistente y campana WAV asíncrona.
3. **Rincón** (`300×420`, `margin-right=736`): escena Cairo interactiva (ventana con climas, lámpara, mate, gato Mishi, plantita de 5 etapas), Modo Recreo 4-7-8 y tarjetitas.

---

## Ahorro Real Medido (`/proc/<pid>/smaps_rollup`, RAM + SwapPss)

| Métrica | 3 procesos Python + Vulkan | 1 proceso `deskwidgets` (C++20 + Cairo) | Ahorro |
|---|---:|---:|---:|
| **Total RSS (RAM + SwapPss)** | 289.7 MB | **77.2 MB** | **-73.4%** |
| **Total PSS (RAM + SwapPss)** | 260.0 MB | **59.2 MB** | **-77.2%** |
| **Private Dirty (+ SwapPss)** | 253.3 MB | **28.2 MB** | **-88.9%** |
| **Drivers Vulkan/Mesa GPU** | 3× `libvulkan_intel` | **0** (`GSK_RENDERER=cairo`, `GDK_DISABLE=vulkan,gl`) | **-100%** |
| **Timers en reposo** | ~16 wakeups/s constantes | **0/s** Constancia & Pomodoro; adaptativo (o **0 FPS** con `--eco`) en Rincón | — |
| **`LD_PRELOAD` hack** | Requerido en los 3 | **Ninguno** (`libgtk4-layer-shell` enlazado antes de `libgtk-4`) | — |

---

## Compilar y Probar

```bash
# Compilar versión release
meson setup build --buildtype=release
ninja -C build

# Correr tests unitarios (80 assertions)
meson test -C build --verbose

# Verificar dependencias y sprites
./build/deskwidgets --check

# Ver tu Pokédex en la terminal
./build/deskwidgets --pokedex

# Benchmark real contra los widgets Python corriendo
./scripts/benchmark.sh
```

## Ejecutar

```bash
# Lanzar los 3 widgets pineados al escritorio
./run.sh

# Modo ultra-ahorro (0 FPS en reposo en Rincón, solo anima al hacer click o en Modo Recreo)
./run.sh --eco

# Lanzar solo un subconjunto
./run.sh --only constancia,pomodoro
```

## Switchover en Hyprland (`~/.config/caelestia/hypr-user.lua`)

Reemplazá las 3 líneas `hl.exec_cmd(...)` actuales por la única línea en `hypr-user.lua.snippet`:

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd(os.getenv("HOME") .. "/.local/bin/start-widgets")
end)
```

Todos los datos existentes se reutilizan sin migrar nada:
- `~/.local/share/constancia/constancia.db`
- `~/.local/share/pomodoro-widget/state.json`
- `~/.local/share/rincon-widget/state.json`
- `/usr/local/opt/pokemon-colorscripts/`
