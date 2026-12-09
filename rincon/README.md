# Rincón

Una compañía tranquila para tener **al lado del Pomodoro**.

Es una ventanita viva con cielo dinámico (sincronizado con la hora local o con el clima que elijas), lluvia, lámpara de escritorio, un mate humeando, un gato durmiendo y una planta que crece despacito mientras trabajás — todo acompañado por un mezclador de sonido ambiente 100% generado en tiempo real con Web Audio API y un modo **Recreo** con respiración 4-7-8 y tarjetitas de pausa.

Sin dependencias, sin internet, sin procesos en segundo plano y cuidando los recursos del sistema (tope de 30 FPS, pausa automática al ocultar la pestaña y suspensión del audio cuando está en silencio).

## Cómo abrirlo

Directo en Zen Browser (o cualquier navegador):

```bash
zen-browser index.html
```

O si preferís abrirlo por `localhost` (sin instalar nada):

```bash
node serve.mjs
```

Y abrí `http://127.0.0.1:4173`. Queda ideal en un panel angosto (~360px) al costado de tu Pomodoro.

## Cositas para probar

- **Tocá el mate:** larga vapor extra y tira un mensajito corto.
- **Tocá el gato:** se despierta un ratito con un corazón (y ronronea suave si el sonido está prendido).
- **Tocá la lámpara:** prende o apaga la luz cálida del escritorio.
- **Tocá la ventana:** si llueve, cae una gota por el vidrio; si está despejado, cruza una estrella fugaz.
- **Modo Recreo (`R`):** baja suave el volumen, cambia a tonos salvia y muestra la **respiración 4-7-8** y las **tarjetitas de recreo**.

## Atajos

- `Espacio`: prender / pausar sonido
- `R`: alternar Foco / Recreo
- `L`: prender / apagar lámpara
- `M`: abrir / cerrar mezclador
- `1`–`4`: cambiar entre *Lluvia de madrugada*, *Mate y código*, *Noche tranquila* y *Silencio*
