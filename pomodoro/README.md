# Calendario & Pomodoro Studio

Espacio de trabajo offline y sin dependencias que combina un **Calendario mensual con agenda diaria** a la izquierda y un **Pomodoro Focus Studio** directamente al lado, en español (`es-AR`).

## Arrancar en 1 comando

```bash
npm start
```

Abrí `http://127.0.0.1:3000` (podés cambiar el puerto con `PORT=8080 npm start`).

## Funcionalidades principales

- **Calendario mensual interactivo (panel izquierdo):**
  - Semanas comenzando en lunes (`Lun`–`Dom`), navegación `‹` / `Hoy` / `›`, resaltado de hoy y día seleccionado.
  - Indicadores por día de tareas/eventos (puntos de color) y Pomodoros completados (`🍅`).
  - **Agenda del día:** alta rápida con título, hora opcional (`24h`) y etiqueta de color, tachado de completadas, borrado y registro de sesiones de foco del día.
- **Pomodoro Focus Studio (panel derecho, al lado del calendario):**
  - Anillo circular SVG animado con acentos reactivos por fase (**Foco** coral, **Descanso corto** esmeralda, **Descanso largo** índigo) y contador monospace tabular (`MM:SS`).
  - Fijado de tareas desde el calendario (**Enfocar**): al terminar una sesión de foco, se suma automáticamente al contador de esa tarea, al calendario del día y a las estadísticas diarias.
  - Temporizador basado en reloj real (`targetEndTime - now()`), inmune al throttling de pestañas en segundo plano y persistente entre recargas.
  - Ajustes integrados (`1–90` min por fase, auto-inicio, sonido sintetizado Web Audio 100% offline, notificaciones opcionales) + selector de tema **Oscuro / Claro**.

## Atajos de teclado

| Tecla | Acción |
|---|---|
| `Espacio` | Iniciar / Pausar |
| `R` | Reiniciar fase actual |
| `S` | Saltar a la siguiente fase |
| `1` / `2` / `3` | Cambiar a Foco / Corto / Largo |

*(Los atajos se desactivan automáticamente mientras escribís en un campo de texto.)*

## Verificación y tests

```bash
# Chequeo de sintaxis de todos los módulos JS
node --check server.js src/*.js tests/*.js

# Tests unitarios (calendario, Pomodoro, persistencia)
npm test
```

## Estructura del proyecto

- `index.html`, `styles.css` — Maquetado y diseño responsive (2 columnas en desktop, apilado en móvil).
- `server.js` — Servidor HTTP estático en Node puro (sin `npm install`).
- `src/calendar.js` — Lógica pura del calendario (grilla de 42 días, fechas locales `YYYY-MM-DD`, ordenamiento).
- `src/pomodoro.js` — Máquina de estados del Pomodoro (reutilizable de forma independiente).
- `src/storage.js` — Persistencia versionada en `localStorage` (`cal_pomodoro_v1`) con recuperación ante datos corruptos.
- `src/audio.js` — Sonido de finalización sintetizado con Web Audio API.
- `src/app.js` — Controlador de interfaz.
- `tests/*.test.js` — Suite de pruebas con `node:test`.
