# sleepy-widgets

Colección unificada de los widgets de escritorio Wayland/Hyprland hechos con `sleepytoken`, listos para clonar y levantar en cualquier distro Linux.

## Qué incluye

| Carpeta | Widget | Descripción |
|---|---|---|
| [`deskwidgets/`](deskwidgets/) | **Suite nativa C++20 (`deskwidgets`)** | Reescritura unificada de los 3 widgets en un único binario C++20 (GTK 4 + `gtk4-layer-shell` + Cairo + SQLite3 + `json-glib`), sin `LD_PRELOAD` ni Vulkan/GPU bloat (-77% PSS vs Python). |
| [`constancia/`](constancia/) | **Constancia + Pokédex** | Versión Python/GTK 4 de rutinas diarias, metas, calendario mensual, rachas y premios Pokédex (`pokemon-colorscripts`). |
| [`pomodoro/`](pomodoro/) | **Calendario & Pomodoro Studio** | Versión Python/GTK 4 (`widget.py`) y versión web offline (`index.html` / `server.js`) con calendario y temporizador Pomodoro. |
| [`rincon/`](rincon/) | **Rincón** | Versión Python/GTK 4 (`widget.py`) y versión web offline (`index.html` / `serve.mjs`) con escena animada, mate, gato, planta y modo recreo. |

## Dependencias del sistema (al cambiar de SO)

La suite nativa (`deskwidgets/`) usa **C++20 + Meson/Ninja + GTK 4 + `gtk4-layer-shell` + Cairo + SQLite3 + `json-glib`**. Los widgets legacy en `constancia/`, `pomodoro/` y `rincon/` usan **Python 3 + PyGObject**.

- **Arch / CachyOS / EndeavourOS:**
  ```bash
  sudo pacman -S meson ninja gcc gtk4 gtk4-layer-shell cairo sqlite json-glib
  # Opcional (solo para los widgets Python legacy):
  sudo pacman -S python python-gobject python-cairo
  ```
- **Fedora:**
  ```bash
  sudo dnf install meson ninja-build gcc-c++ gtk4-devel gtk4-layer-shell-devel cairo-devel sqlite-devel json-glib-devel
  ```
- **Debian / Ubuntu:**
  ```bash
  sudo apt install meson ninja-build g++ libgtk-4-dev libgtk4-layer-shell-dev libcairo2-dev libsqlite3-dev libjson-glib-dev
  ```

> **Opcional (sprites Pokédex en Constancia):** instalar [`pokemon-colorscripts`](https://gitlab.com/phoneybadger/pokemon-colorscripts) en `/usr/local/opt/pokemon-colorscripts` (o pasar `--colorscripts-dir`).

## Uso rápido

```bash
# 1. Instalar symlinks en ~/.local/bin (start-widgets y stop-widgets)
./install.sh

# 2. Iniciar los 3 widgets con el binario nativo C++20 (compila automáticamente la primera vez)
start-widgets

# Modo ultra-ahorro (0 FPS en reposo en Rincón)
start-widgets --eco

# Fallback a los 3 procesos Python legacy
start-widgets --python

# Detenerlos
stop-widgets
```

También podés iniciarlos directamente desde el repo sin instalar symlinks:

```bash
./start-widgets.sh
```

### Autostart en Hyprland

Agregá a `~/.config/hypr/hyprland.conf`:

```ini
exec-once = ~/.local/bin/start-widgets
```

## Datos locales (para migrar al cambiar de SO)

Si querés conservar tus rachas, Pokédex y estado de los widgets al cambiar de sistema operativo, respaldá estas carpetas:

- `~/.local/share/constancia/` (base SQLite `constancia.db`)
- `~/.local/share/pomodoro-widget/` (`state.json`)
- `~/.local/share/rincon-widget/` (`state.json`)

## Tests

```bash
# Suite nativa C++20 (80 assertions)
meson setup deskwidgets/build deskwidgets --buildtype=release
ninja -C deskwidgets/build
meson test -C deskwidgets/build --verbose

# Constancia (Python)
PYTHONPATH=constancia/src python3 -m unittest discover -s constancia/tests -v

# Pomodoro (versión web)
node --test pomodoro/tests/*.test.js

# Rincón (versión web)
node --test rincon/tests/*.test.mjs
```
