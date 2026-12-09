# Constancia + Pokédex por Racha

Widget local de estudio para **Hyprland / Wayland** (Python 3 + GTK 4 + `Gtk4LayerShell` + SQLite) con un sistema de **recompensas por racha estilo Pokédex** conectado directamente a tu instalación local de `pokemon-colorscripts`.

## Cómo funciona la Pokédex

- **1 día de racha = 1 entrada en tu Pokédex (`Día 1`, `Día 2`, `Día 3`, ...):** al completar al menos una rutina o meta del día y avanzar tu racha, desbloqueás un Pokémon al azar (sin repetidos) usando los 905 sprites locales de `pokemon-colorscripts`.
- **Metas semanales exclusivas:**
  - **Semanas impares (Día 7, 21, 35, ...):** garantizado un **★ Semi-Legendario** (pseudo-legendarios y sub-legendarios como Dragonite, Tyranitar, Garchomp, Metagross, Articuno, Zapdos, Moltres, Suicune, Latios, etc.).
  - **Semanas pares (Día 14, 28, 42, ...):** garantizado un **♛ Legendario** (Mewtwo, Lugia, Rayquaza, Dialga, Giratina, Arceus, Reshiram, Zacian, etc.).
- **Probabilidad de ✨ Shiny:** `1/64` en días normales y `1/16` en metas semanales, cargando directamente los sprites `shiny` de `pokemon-colorscripts`.
- **Colección permanente:** si algún día se corta la racha, nunca perdés los Pokémon que ya capturaste; al superar tu mejor racha seguís desbloqueando nuevas entradas.
- **Pixel art nítido:** los sprites ANSI de `pokemon-colorscripts` se decodifican a píxeles RGBA y se renderizan con `FILTER_NEAREST` en GTK 4 (sin líneas rotas ni dependencia de fuentes).

## Uso rápido

```bash
# Arrancar el widget pineado al escritorio (modo desktop por defecto)
./run.sh

# Ver tu racha y tu Pokédex en la terminal (con el sprite ANSI de tu último Pokémon)
./run.sh --pokedex

# Verificar dependencias (GTK4, Gtk4LayerShell, CSS, SQLite y pokemon-colorscripts)
./run.sh --check
```

## Opciones de línea de comandos

- `--mode {desktop,overlay,window}`: modo de ventana (`desktop` = capa inferior pineada al fondo, `overlay` = sobre otras ventanas, `window` = ventana normal).
- `--monitor CONECTOR`: fijar a un monitor específico (ej: `eDP-1`, `HDMI-A-1`).
- `--anchor {top-right,top-left,bottom-right,bottom-left}`: esquina de anclaje.
- `--db RUTA`: base SQLite alternativa (default: `~/.local/share/constancia/constancia.db`, compatible con la versión anterior de Constancia).
- `--colorscripts-dir RUTA`: carpeta alternativa de `pokemon-colorscripts` (por defecto se autodetecta en `PATH` y `/usr/local/opt/pokemon-colorscripts`).
- `--pokedex`: imprime tu racha, progreso semanal y último Pokémon en la terminal.
- `--check`: corre verificación de entorno.

## Autostart en Hyprland (opcional)

```bash
# Probar sin modificar nada
./scripts/install-autostart.sh --dry-run

# Instalar bloque en ~/.config/hypr/hyprland.conf
./scripts/install-autostart.sh

# Quitarlo en cualquier momento
./scripts/uninstall-autostart.sh
```

## Tests

```bash
PYTHONPATH=src python3 -m unittest discover -s tests -v
```
