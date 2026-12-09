#!/usr/bin/env python3
"""Pomodoro Studio — Native GTK4 + Gtk4LayerShell desktop widget for Hyprland."""

from __future__ import annotations

import argparse
import json
import math
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import wave
from dataclasses import dataclass
from datetime import date
from pathlib import Path

import gi

gi.require_version("Gdk", "4.0")
gi.require_version("Gtk", "4.0")
from gi.repository import Gdk, Gio, GLib, Gtk

STATE_PATH = Path.home() / ".local" / "share" / "pomodoro-widget" / "state.json"

PHASES = {
    "focus": {"label": "Foco", "default_min": 25, "color": (1.0, 0.42, 0.42), "hex": "#ff6b6b"},
    "short": {"label": "Corto", "default_min": 5, "color": (0.42, 0.90, 0.69), "hex": "#6ce5b1"},
    "long": {"label": "Largo", "default_min": 15, "color": (0.45, 0.73, 1.0), "hex": "#74b9ff"},
}

CSS = """
window.pomo-window {
    background-color: transparent;
}
.pomo-card {
    background-color: rgba(20, 22, 30, 0.88);
    border-radius: 16px;
    border: 1px solid rgba(255, 255, 255, 0.10);
    color: #e8ecf5;
    padding: 14px 16px;
}
.brand-label {
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 1.5px;
    color: rgba(186, 198, 224, 0.65);
}
.pomo-badge {
    background-color: rgba(255, 107, 107, 0.16);
    border: 1px solid rgba(255, 107, 107, 0.35);
    border-radius: 999px;
    padding: 2px 10px;
    font-size: 11px;
    font-weight: 700;
    color: #ff9f9f;
}
.phase-bar {
    background-color: rgba(255, 255, 255, 0.04);
    border-radius: 10px;
    padding: 3px;
}
button.phase-btn {
    background: transparent;
    border: none;
    border-radius: 8px;
    padding: 4px 8px;
    font-size: 11px;
    font-weight: 600;
    color: rgba(200, 212, 235, 0.65);
    min-height: 0;
}
button.phase-btn:hover {
    color: #f4f7ff;
    background-color: rgba(255, 255, 255, 0.06);
}
button.phase-btn.active-focus {
    background-color: rgba(255, 107, 107, 0.22);
    color: #ff9b9b;
}
button.phase-btn.active-short {
    background-color: rgba(108, 229, 177, 0.20);
    color: #7ef0bf;
}
button.phase-btn.active-long {
    background-color: rgba(116, 185, 255, 0.22);
    color: #93ccff;
}
button.primary-btn {
    background-color: rgba(255, 107, 107, 0.24);
    border: 1px solid rgba(255, 107, 107, 0.45);
    border-radius: 10px;
    padding: 7px 18px;
    font-size: 13px;
    font-weight: 700;
    color: #ffe2e2;
    min-height: 0;
}
button.primary-btn:hover {
    background-color: rgba(255, 107, 107, 0.36);
}
button.primary-btn.mode-short {
    background-color: rgba(108, 229, 177, 0.22);
    border-color: rgba(108, 229, 177, 0.45);
    color: #d8ffef;
}
button.primary-btn.mode-long {
    background-color: rgba(116, 185, 255, 0.22);
    border-color: rgba(116, 185, 255, 0.45);
    color: #dceeff;
}
button.icon-btn {
    background-color: rgba(255, 255, 255, 0.06);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 10px;
    padding: 6px 10px;
    font-size: 12px;
    font-weight: 600;
    color: rgba(220, 228, 245, 0.85);
    min-height: 0;
}
button.icon-btn:hover {
    background-color: rgba(255, 255, 255, 0.13);
}
entry.task-entry {
    background-color: rgba(255, 255, 255, 0.05);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 10px;
    padding: 6px 10px;
    font-size: 12px;
    color: #eef2fb;
    min-height: 0;
}
entry.task-entry:focus {
    border-color: rgba(116, 185, 255, 0.45);
}
.cycle-label {
    font-size: 11px;
    color: rgba(186, 198, 224, 0.72);
}
"""


@dataclass(frozen=True)
class WidgetConfig:
    mode: str = "desktop"
    monitor: str | None = None
    anchor: str = "top-right"
    margin_top: int = 48
    margin_right: int = 400
    smoke_exit_ms: int | None = None


def _try_layer_shell():
    try:
        gi.require_version("Gtk4LayerShell", "1.0")
        from gi.repository import Gtk4LayerShell

        return Gtk4LayerShell
    except (ValueError, ImportError):
        return None


def _configure_layer_shell(window: Gtk.Window, cfg: WidgetConfig) -> bool:
    if cfg.mode == "window":
        return False
    ls = _try_layer_shell()
    if ls is None or not ls.is_supported():
        return False
    ls.init_for_window(window)
    ls.set_namespace(window, "pomodoro-widget")
    ls.set_layer(window, ls.Layer.OVERLAY if cfg.mode == "overlay" else ls.Layer.BOTTOM)
    ls.set_exclusive_zone(window, 0)
    ls.set_keyboard_mode(window, ls.KeyboardMode.ON_DEMAND)
    top, bottom = "top" in cfg.anchor, "bottom" in cfg.anchor
    left, right = "left" in cfg.anchor, "right" in cfg.anchor
    ls.set_anchor(window, ls.Edge.TOP, top)
    ls.set_anchor(window, ls.Edge.BOTTOM, bottom)
    ls.set_anchor(window, ls.Edge.LEFT, left)
    ls.set_anchor(window, ls.Edge.RIGHT, right)
    if top:
        ls.set_margin(window, ls.Edge.TOP, cfg.margin_top)
    if bottom:
        ls.set_margin(window, ls.Edge.BOTTOM, cfg.margin_top)
    if right:
        ls.set_margin(window, ls.Edge.RIGHT, cfg.margin_right)
    if left:
        ls.set_margin(window, ls.Edge.LEFT, cfg.margin_right)
    if cfg.monitor:
        display = Gdk.Display.get_default()
        if display is not None:
            mons = display.get_monitors()
            for i in range(mons.get_n_items()):
                m = mons.get_item(i)
                if m is not None and m.get_connector() == cfg.monitor:
                    ls.set_monitor(window, m)
                    break
    return True


def _play_chime() -> None:
    player = shutil.which("pw-play") or shutil.which("paplay") or shutil.which("aplay")
    if not player:
        return
    try:
        chime_path = Path(tempfile.gettempdir()) / "pomodoro-chime.wav"
        if not chime_path.exists():
            sr = 22050
            dur = 0.45
            frames = bytearray()
            for freq in (523.25, 659.25):
                n = int(sr * dur)
                for i in range(n):
                    t = i / sr
                    env = math.exp(-5.0 * t)
                    sample = int(14000 * env * math.sin(2 * math.pi * freq * t))
                    frames.extend(struct.pack("<h", sample))
            with wave.open(str(chime_path), "wb") as wf:
                wf.setnchannels(1)
                wf.setsampwidth(2)
                wf.setframerate(sr)
                wf.writeframes(bytes(frames))
        subprocess.Popen([player, str(chime_path)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except Exception:
        pass


def _load_state() -> dict:
    today = date.today().isoformat()
    default = {
        "date": today,
        "completed_today": 0,
        "cycle_count": 0,
        "task": "",
        "durations": {"focus": 25, "short": 5, "long": 15},
    }
    try:
        if STATE_PATH.exists():
            data = json.loads(STATE_PATH.read_text(encoding="utf-8"))
            if data.get("date") != today:
                data["date"] = today
                data["completed_today"] = 0
            default.update(data)
    except Exception:
        pass
    return default


def _save_state(state: dict) -> None:
    try:
        STATE_PATH.parent.mkdir(parents=True, exist_ok=True)
        STATE_PATH.write_text(json.dumps(state, ensure_ascii=False, indent=2), encoding="utf-8")
    except Exception:
        pass


class PomodoroWindow(Gtk.ApplicationWindow):
    def __init__(self, app: Gtk.Application) -> None:
        super().__init__(application=app, title="Pomodoro Studio")
        self.add_css_class("pomo-window")
        self.set_decorated(False)
        self.set_resizable(False)
        self.set_default_size(320, 420)

        self.state = _load_state()
        self.phase = "focus"
        self.running = False
        self.remaining_sec = self._phase_duration_sec()
        self.target_end: float | None = None

        card = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
        card.add_css_class("pomo-card")
        card.set_size_request(320, 420)
        self.set_child(card)

        # Header
        header = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        brand = Gtk.Label(label="POMODORO STUDIO")
        brand.add_css_class("brand-label")
        brand.set_halign(Gtk.Align.START)
        brand.set_hexpand(True)
        header.append(brand)

        self.today_badge = Gtk.Label()
        self.today_badge.add_css_class("pomo-badge")
        header.append(self.today_badge)
        card.append(header)

        # Phase bar
        phase_bar = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=4)
        phase_bar.set_homogeneous(True)
        phase_bar.add_css_class("phase-bar")
        self.phase_buttons: dict[str, Gtk.Button] = {}
        for key in ("focus", "short", "long"):
            btn = Gtk.Button(label=PHASES[key]["label"])
            btn.add_css_class("phase-btn")
            btn.connect("clicked", lambda _b, k=key: self._set_phase(k))
            self.phase_buttons[key] = btn
            phase_bar.append(btn)
        card.append(phase_bar)

        # Ring DrawingArea
        self.ring = Gtk.DrawingArea()
        self.ring.set_size_request(196, 196)
        self.ring.set_halign(Gtk.Align.CENTER)
        self.ring.set_draw_func(self._draw_ring)
        card.append(self.ring)

        # Controls row
        controls = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        controls.set_halign(Gtk.Align.CENTER)

        minus_btn = Gtk.Button(label="−5")
        minus_btn.add_css_class("icon-btn")
        minus_btn.set_tooltip_text("Restar 5 minutos")
        minus_btn.connect("clicked", lambda _b: self._adjust_minutes(-5))
        controls.append(minus_btn)

        self.start_btn = Gtk.Button(label="Iniciar")
        self.start_btn.add_css_class("primary-btn")
        self.start_btn.connect("clicked", lambda _b: self._toggle_run())
        controls.append(self.start_btn)

        reset_btn = Gtk.Button(label="↺")
        reset_btn.add_css_class("icon-btn")
        reset_btn.set_tooltip_text("Reiniciar fase")
        reset_btn.connect("clicked", lambda _b: self._reset())
        controls.append(reset_btn)

        skip_btn = Gtk.Button(label="⏭")
        skip_btn.add_css_class("icon-btn")
        skip_btn.set_tooltip_text("Siguiente fase")
        skip_btn.connect("clicked", lambda _b: self._advance_phase(completed=False))
        controls.append(skip_btn)

        plus_btn = Gtk.Button(label="+5")
        plus_btn.add_css_class("icon-btn")
        plus_btn.set_tooltip_text("Sumar 5 minutos")
        plus_btn.connect("clicked", lambda _b: self._adjust_minutes(5))
        controls.append(plus_btn)
        card.append(controls)

        # Cycle indicator
        self.cycle_label = Gtk.Label()
        self.cycle_label.add_css_class("cycle-label")
        self.cycle_label.set_halign(Gtk.Align.CENTER)
        card.append(self.cycle_label)

        # Focus task entry
        self.task_entry = Gtk.Entry()
        self.task_entry.add_css_class("task-entry")
        self.task_entry.set_placeholder_text("¿En qué te enfocás ahora?")
        self.task_entry.set_text(self.state.get("task", ""))
        self.task_entry.connect("changed", self._on_task_changed)
        card.append(self.task_entry)

        self._refresh_ui()
        GLib.timeout_add(250, self._tick)

    def _phase_duration_sec(self) -> int:
        mins = int(self.state.get("durations", {}).get(self.phase, PHASES[self.phase]["default_min"]))
        return max(60, min(90 * 60, mins * 60))

    def _on_task_changed(self, entry: Gtk.Entry) -> None:
        self.state["task"] = entry.get_text()
        _save_state(self.state)

    def _set_phase(self, key: str) -> None:
        self.phase = key
        self.running = False
        self.target_end = None
        self.remaining_sec = self._phase_duration_sec()
        self._refresh_ui()

    def _adjust_minutes(self, delta: int) -> None:
        if self.running:
            return
        durs = self.state.setdefault("durations", {"focus": 25, "short": 5, "long": 15})
        cur = int(durs.get(self.phase, PHASES[self.phase]["default_min"]))
        durs[self.phase] = max(1, min(90, cur + delta))
        _save_state(self.state)
        self.remaining_sec = self._phase_duration_sec()
        self._refresh_ui()

    def _toggle_run(self) -> None:
        if self.running:
            if self.target_end is not None:
                self.remaining_sec = max(0.0, self.target_end - time.monotonic())
            self.running = False
            self.target_end = None
        else:
            if self.remaining_sec <= 0.5:
                self.remaining_sec = self._phase_duration_sec()
            self.running = True
            self.target_end = time.monotonic() + self.remaining_sec
        self._refresh_ui()

    def _reset(self) -> None:
        self.running = False
        self.target_end = None
        self.remaining_sec = self._phase_duration_sec()
        self._refresh_ui()

    def _advance_phase(self, completed: bool) -> None:
        self.running = False
        self.target_end = None
        if completed and self.phase == "focus":
            today = date.today().isoformat()
            if self.state.get("date") != today:
                self.state["date"] = today
                self.state["completed_today"] = 0
            self.state["completed_today"] = int(self.state.get("completed_today", 0)) + 1
            self.state["cycle_count"] = int(self.state.get("cycle_count", 0)) + 1
            _save_state(self.state)
            if self.state["cycle_count"] % 4 == 0:
                self.phase = "long"
            else:
                self.phase = "short"
        elif self.phase == "focus":
            self.phase = "short"
        else:
            self.phase = "focus"
        self.remaining_sec = self._phase_duration_sec()
        self._refresh_ui()

    def _tick(self) -> bool:
        if self.running and self.target_end is not None:
            rem = self.target_end - time.monotonic()
            if rem <= 0:
                self.remaining_sec = 0
                _play_chime()
                self._advance_phase(completed=True)
            else:
                self.remaining_sec = rem
                self.ring.queue_draw()
        return True

    def _refresh_ui(self) -> None:
        self.today_badge.set_text(f"🍅 {self.state.get('completed_today', 0)} hoy")
        for key, btn in self.phase_buttons.items():
            for cls in ("active-focus", "active-short", "active-long"):
                btn.remove_css_class(cls)
            if key == self.phase:
                btn.add_css_class(f"active-{key}")

        self.start_btn.set_label("Pausar" if self.running else "Iniciar")
        for cls in ("mode-short", "mode-long"):
            self.start_btn.remove_css_class(cls)
        if self.phase != "focus":
            self.start_btn.add_css_class(f"mode-{self.phase}")

        in_cycle = int(self.state.get("cycle_count", 0)) % 4
        dots = "  ".join("●" if i < in_cycle else "○" for i in range(4))
        self.cycle_label.set_text(f"Ciclo:  {dots}   ({in_cycle}/4)")
        self.ring.queue_draw()

    def _draw_ring(self, _area: Gtk.DrawingArea, cr, width: int, height: int) -> None:
        cx, cy = width / 2.0, height / 2.0
        radius = min(width, height) / 2.0 - 12.0
        total = float(self._phase_duration_sec())
        frac = max(0.0, min(1.0, self.remaining_sec / total)) if total > 0 else 0.0
        r, g, b = PHASES[self.phase]["color"]

        # Track
        cr.set_line_width(9.0)
        cr.set_source_rgba(1.0, 1.0, 1.0, 0.08)
        cr.arc(cx, cy, radius, 0, 2 * math.pi)
        cr.stroke()

        # Progress arc
        if frac > 0.001:
            start_angle = -math.pi / 2.0
            end_angle = start_angle + 2 * math.pi * frac
            cr.set_line_cap(1)  # CAIRO_LINE_CAP_ROUND
            cr.set_line_width(9.0)
            cr.set_source_rgba(r, g, b, 0.92)
            cr.arc(cx, cy, radius, start_angle, end_angle)
            cr.stroke()

        # Time text
        secs = int(math.ceil(self.remaining_sec))
        mm, ss = divmod(max(0, secs), 60)
        time_str = f"{mm:02d}:{ss:02d}"
        cr.select_font_face("Sans", 0, 1)  # bold
        cr.set_font_size(36.0)
        ext = cr.text_extents(time_str)
        cr.set_source_rgba(0.96, 0.97, 1.0, 0.96)
        cr.move_to(cx - ext.width / 2.0 - ext.x_bearing, cy + 6.0)
        cr.show_text(time_str)

        # Status subtitle
        sub = "EN CURSO" if self.running else PHASES[self.phase]["label"].upper()
        cr.set_font_size(11.0)
        ext2 = cr.text_extents(sub)
        cr.set_source_rgba(r, g, b, 0.85)
        cr.move_to(cx - ext2.width / 2.0 - ext2.x_bearing, cy + 28.0)
        cr.show_text(sub)


class PomodoroApp(Gtk.Application):
    def __init__(self, cfg: WidgetConfig) -> None:
        super().__init__(
            application_id="dev.dylan.pomodoro.widget",
            flags=Gio.ApplicationFlags.NON_UNIQUE,
        )
        self.cfg = cfg

    def do_activate(self) -> None:
        provider = Gtk.CssProvider()
        provider.load_from_string(CSS)
        display = Gdk.Display.get_default()
        if display is not None:
            Gtk.StyleContext.add_provider_for_display(
                display, provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
            )
        win = PomodoroWindow(self)
        _configure_layer_shell(win, self.cfg)
        win.present()
        if self.cfg.smoke_exit_ms is not None:
            GLib.timeout_add(self.cfg.smoke_exit_ms, lambda: (self.quit(), False)[1])


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description="Pomodoro Studio desktop widget")
    p.add_argument("--mode", choices=("desktop", "overlay", "window"), default="desktop")
    p.add_argument("--monitor", default=None)
    p.add_argument("--anchor", choices=("top-right", "top-left", "bottom-right", "bottom-left"), default="top-right")
    p.add_argument("--margin-top", type=int, default=48)
    p.add_argument("--margin-right", type=int, default=400)
    p.add_argument("--check", action="store_true")
    p.add_argument("--smoke-exit-ms", type=int, default=None)
    args = p.parse_args(argv)

    if args.check:
        ls = _try_layer_shell()
        print(f"[OK] Gtk 4.0 · Gtk4LayerShell={'OK' if ls else 'MISSING'} · state={STATE_PATH}")
        return 0

    cfg = WidgetConfig(
        mode=args.mode,
        monitor=args.monitor,
        anchor=args.anchor,
        margin_top=args.margin_top,
        margin_right=args.margin_right,
        smoke_exit_ms=args.smoke_exit_ms,
    )
    app = PomodoroApp(cfg)
    return app.run(None)


if __name__ == "__main__":
    raise SystemExit(main())
