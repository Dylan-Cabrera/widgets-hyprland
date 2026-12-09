# sleepy-widgets

Colección unificada de los widgets de escritorio Wayland/Hyprland hechos con `sleepytoken`, listos para clonar y levantar en cualquier distro Linux.

## Qué incluye

| Carpeta | Widget | Descripción |
|---|---|---|
| [`constancia/`](constancia/) | **Constancia + Pokédex** | Rutinas diarias, metas, calendario mensual, rachas y premios Pokédex (`pokemon-colorscripts`) en GTK 4 + `Gtk4LayerShell` + SQLite. |
| [`pomodoro/`](pomodoro/) | **Calendario & Pomodoro Studio** | Widget GTK 4 + `Gtk4LayerShell` (`widget.py`) y versión web offline (`index.html` / `server.js`) con calendario y temporizador Pomodoro. |
| [`rincon/`](rincon/) | **Rincón** | Compañero cozy de escritorio en GTK 4 + `Gtk4LayerShell` (`widget.py`) y versión web offline (`index.html` / `serve.mjs`) con escena animada, mate, gato, planta y modo recreo. |

## Dependencias del sistema (al cambiar de SO)

Los widgets nativos usan **Python 3 + GTK 4 + PyGObject + `gtk4-layer-shell`** (y opcionalmente `pokemon-colorscripts` para los sprites de Constancia).

- **Arch / CachyOS / EndeavourOS:**
  ```bash
  sudo pacman -S python python-gobject python-cairo gtk4 gtk4-layer-shell
  ```
- **Fedora:**
  ```bash
  sudo dnf install python3 python3-gobject python3-cairo gtk4 gtk4-layer-shell
  ```
- **Debian / Ubuntu:**
  ```bash
  sudo apt install python3 python3-gi python3-gi-cairo gir1.2-gtk-4.0 libgtk4-layer-shell0
  ```

> **Opcional (sprites Pokédex en Constancia):** instalar [`pokemon-colorscripts`](https://gitlab.com/phoneybadger/pokemon-colorscripts) en `/usr/local/opt/pokemon-colorscripts` (o pasar `--colorscripts-dir`).

## Uso rápido

```bash
# 1. Instalar symlinks en ~/.local/bin (start-widgets y stop-widgets)
./install.sh

# 2. Iniciar los 3 widgets
start-widgets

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
# Constancia
PYTHONPATH=constancia/src python3 -m unittest discover -s constancia/tests -v

# Pomodoro (versión web)
node --test pomodoro/tests/*.test.js

# Rincón (versión web)
node --test rincon/tests/*.test.mjs
```
