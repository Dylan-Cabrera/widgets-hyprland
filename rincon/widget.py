#!/usr/bin/env python3
"""Rincón — Cozy native GTK4 + Gtk4LayerShell desk-nook companion widget for Hyprland."""

from __future__ import annotations

import argparse
import json
import math
import random
import time
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path

import gi

gi.require_version("Gdk", "4.0")
gi.require_version("Gtk", "4.0")
from gi.repository import Gdk, Gio, GLib, Gtk

STATE_PATH = Path.home() / ".local" / "share" / "rincon-widget" / "state.json"

PLANT_STAGES = ["Semilla", "Brote", "Hoja nueva", "Pimpollo", "En flor"]

MATE_NOTES = [
    "Un matecito y seguimos. Paso a paso.",
    "Agua a 75° y código limpio.",
    "Tranca, lo difícil se aprende haciéndolo.",
    "Constancia gana a intensidad. Un bloque más.",
    "Buen ritmo. Hidratate un poco también.",
]

CAT_NOTES = [
    "Mishi ronronea bajito y te hace compañía.",
    "Mishi se estiró y aprobó tu progreso.",
    "Pausa de 5 segundos para acariciar al michi.",
    "Mishi confía en que hoy sumás racha.",
]

BREAK_CARDS = [
    "Regla 20-20-20: mirá algo a 6 metros durante 20 segundos.",
    "Soltá el mouse, girá los hombros hacia atrás 5 veces.",
    "Parate, estirá la espalda y tomá un vaso de agua.",
    "Cerrá los ojos 30 segundos y escuchá el ambiente.",
    "Anotá en 1 línea qué te trabó antes de volver.",
]

CSS = """
window.rincon-window {
    background-color: transparent;
}
.rincon-card {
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
.plant-pill {
    background-color: rgba(108, 229, 177, 0.14);
    border: 1px solid rgba(108, 229, 177, 0.30);
    border-radius: 999px;
    padding: 2px 9px;
    font-size: 11px;
    font-weight: 600;
    color: #8bf0c4;
}
.sky-bar {
    background-color: rgba(255, 255, 255, 0.04);
    border-radius: 10px;
    padding: 3px;
}
button.sky-btn {
    background: transparent;
    border: none;
    border-radius: 8px;
    padding: 4px 6px;
    font-size: 11px;
    font-weight: 600;
    color: rgba(200, 212, 235, 0.65);
    min-height: 0;
}
button.sky-btn:hover {
    color: #f4f7ff;
    background-color: rgba(255, 255, 255, 0.06);
}
button.sky-btn.active {
    background-color: rgba(116, 185, 255, 0.20);
    color: #9dd0ff;
}
button.action-btn {
    background-color: rgba(255, 255, 255, 0.06);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 10px;
    padding: 5px 10px;
    font-size: 11px;
    font-weight: 600;
    color: #dce4f5;
    min-height: 0;
}
button.action-btn:hover {
    background-color: rgba(255, 255, 255, 0.13);
}
button.action-btn.recreo-on {
    background-color: rgba(108, 229, 177, 0.20);
    border-color: rgba(108, 229, 177, 0.42);
    color: #b7ffdf;
}
.note-box {
    background-color: rgba(255, 255, 255, 0.04);
    border: 1px solid rgba(255, 255, 255, 0.07);
    border-radius: 10px;
    padding: 8px 10px;
    font-size: 11px;
    color: rgba(220, 230, 248, 0.86);
}
.breath-label {
    font-size: 12px;
    font-weight: 700;
    color: #8bf0c4;
}
"""


@dataclass(frozen=True)
class WidgetConfig:
    mode: str = "desktop"
    monitor: str | None = None
    anchor: str = "top-right"
    margin_top: int = 48
    margin_right: int = 736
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
    ls.set_namespace(window, "rincon-widget")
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


def _load_state() -> dict:
    default = {"sky": "auto", "lamp": True, "focus_minutes": 0}
    try:
        if STATE_PATH.exists():
            default.update(json.loads(STATE_PATH.read_text(encoding="utf-8")))
    except Exception:
        pass
    return default


def _save_state(state: dict) -> None:
    try:
        STATE_PATH.parent.mkdir(parents=True, exist_ok=True)
        STATE_PATH.write_text(json.dumps(state, ensure_ascii=False, indent=2), encoding="utf-8")
    except Exception:
        pass


class RinconWindow(Gtk.ApplicationWindow):
    def __init__(self, app: Gtk.Application) -> None:
        super().__init__(application=app, title="Rincón")
        self.add_css_class("rincon-window")
        self.set_decorated(False)
        self.set_resizable(False)
        self.set_default_size(300, 420)

        self.state = _load_state()
        self.recreo = False
        self.recreo_start = time.monotonic()
        self.t = 0.0
        self.cat_awake_until = 0.0
        self.mate_boost_until = 0.0
        self.star_until = 0.0
        self.stars = [(random.uniform(26, 240), random.uniform(18, 96), random.uniform(0, 6.28)) for _ in range(22)]
        self.drops = [(random.uniform(22, 246), random.uniform(14, 114), random.uniform(35, 70)) for _ in range(24)]

        card = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        card.add_css_class("rincon-card")
        card.set_size_request(300, 420)
        self.set_child(card)

        # Header
        header = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        brand = Gtk.Label(label="RINCÓN")
        brand.add_css_class("brand-label")
        brand.set_halign(Gtk.Align.START)
        brand.set_hexpand(True)
        header.append(brand)

        self.plant_pill = Gtk.Label()
        self.plant_pill.add_css_class("plant-pill")
        header.append(self.plant_pill)
        card.append(header)

        # Living Scene Canvas
        self.canvas = Gtk.DrawingArea()
        self.canvas.set_size_request(268, 196)
        self.canvas.set_halign(Gtk.Align.CENTER)
        self.canvas.set_draw_func(self._draw_scene)
        click = Gtk.GestureClick.new()
        click.connect("pressed", self._on_scene_click)
        self.canvas.add_controller(click)
        card.append(self.canvas)

        # Sky mood bar
        sky_bar = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=3)
        sky_bar.set_homogeneous(True)
        sky_bar.add_css_class("sky-bar")
        self.sky_buttons: dict[str, Gtk.Button] = {}
        for key, label in (("auto", "Auto"), ("lluvia", "Lluvia"), ("tarde", "Tarde"), ("noche", "Noche")):
            btn = Gtk.Button(label=label)
            btn.add_css_class("sky-btn")
            btn.connect("clicked", lambda _b, k=key: self._set_sky(k))
            self.sky_buttons[key] = btn
            sky_bar.append(btn)
        card.append(sky_bar)

        # Action buttons row
        actions = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        actions.set_homogeneous(True)

        self.recreo_btn = Gtk.Button(label="Modo Recreo 4-7-8")
        self.recreo_btn.add_css_class("action-btn")
        self.recreo_btn.connect("clicked", lambda _b: self._toggle_recreo())
        actions.append(self.recreo_btn)

        card_btn = Gtk.Button(label="Tarjetita ✦")
        card_btn.add_css_class("action-btn")
        card_btn.connect("clicked", lambda _b: self._show_note(random.choice(BREAK_CARDS)))
        actions.append(card_btn)
        card.append(actions)

        # Breathing cue (shown in recreo mode)
        self.breath_label = Gtk.Label()
        self.breath_label.add_css_class("breath-label")
        self.breath_label.set_halign(Gtk.Align.CENTER)
        self.breath_label.set_visible(False)
        card.append(self.breath_label)

        # Micro-note box
        self.note_label = Gtk.Label(
            label="Tocá el mate, el michi, la lámpara o la ventana."
        )
        self.note_label.add_css_class("note-box")
        self.note_label.set_wrap(True)
        self.note_label.set_xalign(0.0)
        card.append(self.note_label)

        self._refresh_controls()
        GLib.timeout_add(85, self._animate)
        GLib.timeout_add_seconds(60, self._grow_tick)

    def _plant_stage_idx(self) -> int:
        mins = int(self.state.get("focus_minutes", 0))
        if mins >= 120:
            return 4
        if mins >= 75:
            return 3
        if mins >= 35:
            return 2
        if mins >= 10:
            return 1
        return 0

    def _grow_tick(self) -> bool:
        if not self.recreo:
            self.state["focus_minutes"] = int(self.state.get("focus_minutes", 0)) + 1
            _save_state(self.state)
            self._refresh_controls()
        return True

    def _set_sky(self, key: str) -> None:
        self.state["sky"] = key
        _save_state(self.state)
        self._refresh_controls()

    def _toggle_recreo(self) -> None:
        self.recreo = not self.recreo
        self.recreo_start = time.monotonic()
        if self.recreo:
            self._show_note(random.choice(BREAK_CARDS))
        else:
            self._show_note("De vuelta al foco. Tu plantita sigue creciendo.")
        self._refresh_controls()

    def _show_note(self, text: str) -> None:
        self.note_label.set_text(text)

    def _refresh_controls(self) -> None:
        stage = PLANT_STAGES[self._plant_stage_idx()]
        self.plant_pill.set_text(f"🌱 {stage}")
        for k, btn in self.sky_buttons.items():
            if k == self.state.get("sky", "auto"):
                btn.add_css_class("active")
            else:
                btn.remove_css_class("active")
        if self.recreo:
            self.recreo_btn.add_css_class("recreo-on")
            self.recreo_btn.set_label("Volver a Foco")
            self.breath_label.set_visible(True)
        else:
            self.recreo_btn.remove_css_class("recreo-on")
            self.recreo_btn.set_label("Modo Recreo 4-7-8")
            self.breath_label.set_visible(False)

    def _effective_sky(self) -> str:
        sky = self.state.get("sky", "auto")
        if sky != "auto":
            return sky
        hr = datetime.now().hour
        if 17 <= hr <= 20:
            return "tarde"
        if 6 <= hr < 17:
            return "lluvia"
        return "noche"

    def _on_scene_click(self, _gesture, _n_press: int, x: float, y: float) -> None:
        now = time.monotonic()
        # Lamp (top-left of desk)
        if x < 75 and y > 85:
            self.state["lamp"] = not self.state.get("lamp", True)
            _save_state(self.state)
            self._show_note("Lámpara encendida — luz cálida." if self.state["lamp"] else "Lámpara apagada.")
        # Mate (center-left on desk)
        elif 75 <= x <= 128 and y > 115:
            self.mate_boost_until = now + 4.0
            self._show_note(random.choice(MATE_NOTES))
        # Cat (center-right on desk)
        elif 128 < x <= 205 and y > 115:
            self.cat_awake_until = now + 4.5
            self._show_note(random.choice(CAT_NOTES))
        # Plant (far right on desk)
        elif x > 205 and y > 105:
            mins = int(self.state.get("focus_minutes", 0))
            stage = PLANT_STAGES[self._plant_stage_idx()]
            self._show_note(f"Plantita: {stage} ({mins} min de compañía).")
        # Window / Sky
        else:
            self.star_until = now + 2.0
            self._show_note("Pedí un deseo rápido y seguí con lo tuyo ✦")

    def _animate(self) -> bool:
        self.t += 0.085
        if self.recreo:
            cycle = (time.monotonic() - self.recreo_start) % 19.0
            if cycle < 4.0:
                self.breath_label.set_text(f"● Inhalá suave… ({int(4 - cycle) + 1}s)")
            elif cycle < 11.0:
                self.breath_label.set_text(f"◉ Sostené… ({int(11 - cycle) + 1}s)")
            else:
                self.breath_label.set_text(f"○ Exhalá lento… ({int(19 - cycle) + 1}s)")
        self.canvas.queue_draw()
        return True

    def _rounded_rect(self, cr, x: float, y: float, w: float, h: float, r: float) -> None:
        cr.new_sub_path()
        cr.arc(x + w - r, y + r, r, -math.pi / 2, 0)
        cr.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
        cr.arc(x + r, y + h - r, r, math.pi / 2, math.pi)
        cr.arc(x + r, y + r, r, math.pi, 3 * math.pi / 2)
        cr.close_path()

    def _draw_scene(self, _area: Gtk.DrawingArea, cr, w: int, h: int) -> None:
        now = time.monotonic()
        sky = self._effective_sky()
        lamp_on = bool(self.state.get("lamp", True))

        # Clip to rounded frame
        self._rounded_rect(cr, 0, 0, w, h, 12)
        cr.clip()

        # Room wall background
        cr.set_source_rgb(0.11, 0.12, 0.17)
        cr.rectangle(0, 0, w, h)
        cr.fill()

        # Window frame & sky
        wx, wy, ww, wh = 20, 12, w - 40, 114
        if sky == "tarde":
            cr.set_source_rgb(0.32, 0.20, 0.34)
        elif sky == "lluvia":
            cr.set_source_rgb(0.13, 0.18, 0.27)
        else:
            cr.set_source_rgb(0.07, 0.09, 0.18)
        self._rounded_rect(cr, wx, wy, ww, wh, 8)
        cr.fill()

        # Horizon glow for sunset
        if sky == "tarde":
            cr.set_source_rgba(0.95, 0.55, 0.36, 0.45)
            cr.rectangle(wx, wy + wh - 34, ww, 34)
            cr.fill()
            cr.set_source_rgba(1.0, 0.78, 0.45, 0.9)
            cr.arc(wx + ww * 0.72, wy + wh - 26, 13, 0, 2 * math.pi)
            cr.fill()
        elif sky == "noche":
            # Stars & moon
            for sx, sy, phase in self.stars:
                alpha = 0.35 + 0.55 * (0.5 + 0.5 * math.sin(self.t * 2.0 + phase))
                cr.set_source_rgba(0.92, 0.95, 1.0, alpha)
                cr.arc(sx, sy, 1.2, 0, 2 * math.pi)
                cr.fill()
            cr.set_source_rgba(0.96, 0.92, 0.74, 0.92)
            cr.arc(wx + ww - 36, wy + 28, 11, 0, 2 * math.pi)
            cr.fill()
            cr.set_source_rgb(0.07, 0.09, 0.18)
            cr.arc(wx + ww - 31, wy + 25, 9.5, 0, 2 * math.pi)
            cr.fill()
        else:
            # Rain streaks
            cr.set_line_width(1.1)
            cr.set_source_rgba(0.68, 0.82, 1.0, 0.42)
            for rx, ry, spd in self.drops:
                dy = (ry + self.t * spd) % wh
                cr.move_to(rx, wy + dy)
                cr.line_to(rx - 3, wy + dy + 8)
                cr.stroke()

        # Shooting star on click
        if now < self.star_until:
            prog = 1.0 - (self.star_until - now) / 2.0
            sx = wx + 30 + prog * 150
            sy = wy + 22 + prog * 36
            cr.set_line_width(1.8)
            cr.set_source_rgba(1.0, 0.96, 0.78, 1.0 - prog)
            cr.move_to(sx, sy)
            cr.line_to(sx - 24, sy - 6)
            cr.stroke()

        # Window mullions & border
        cr.set_line_width(2.0)
        cr.set_source_rgba(0.20, 0.22, 0.30, 0.95)
        self._rounded_rect(cr, wx, wy, ww, wh, 8)
        cr.stroke()
        cr.move_to(wx + ww / 2, wy)
        cr.line_to(wx + ww / 2, wy + wh)
        cr.stroke()

        # Desk surface
        cr.set_source_rgb(0.18, 0.15, 0.16)
        cr.rectangle(0, 144, w, h - 144)
        cr.fill()
        cr.set_source_rgba(1.0, 1.0, 1.0, 0.08)
        cr.rectangle(0, 144, w, 1.5)
        cr.fill()

        # Warm lamp glow
        if lamp_on:
            cr.set_source_rgba(1.0, 0.80, 0.42, 0.14)
            cr.arc(52, 140, 72, 0, 2 * math.pi)
            cr.fill()

        # Desk Lamp (left)
        cr.set_source_rgb(0.32, 0.34, 0.42)
        cr.rectangle(26, 152, 24, 5)
        cr.fill()
        cr.set_line_width(3.0)
        cr.move_to(38, 152)
        cr.line_to(30, 114)
        cr.line_to(48, 102)
        cr.stroke()
        cr.set_source_rgb(0.88, 0.70, 0.36) if lamp_on else cr.set_source_rgb(0.35, 0.37, 0.44)
        cr.move_to(40, 104)
        cr.line_to(58, 104)
        cr.line_to(54, 94)
        cr.line_to(44, 94)
        cr.close_path()
        cr.fill()

        # Mate (center-left)
        mx, my = 100, 149
        cr.set_source_rgb(0.54, 0.34, 0.24)
        cr.arc(mx, my, 12, 0, 2 * math.pi)
        cr.fill()
        cr.set_source_rgb(0.76, 0.78, 0.82)
        cr.rectangle(mx - 9, my - 13, 18, 4)
        cr.fill()
        # Bombilla
        cr.set_line_width(2.0)
        cr.set_source_rgb(0.82, 0.85, 0.90)
        cr.move_to(mx + 4, my - 12)
        cr.line_to(mx + 12, my - 26)
        cr.stroke()
        # Steam wisps
        steam_amp = 1.6 if now < self.mate_boost_until else 0.75
        cr.set_line_width(1.3)
        cr.set_source_rgba(0.92, 0.96, 1.0, 0.45 * min(1.3, steam_amp))
        for i in range(3):
            sx = mx - 5 + i * 5 + math.sin(self.t * 2.5 + i) * 2.5
            sy = my - 18 - ((self.t * 14 * steam_amp + i * 7) % 20)
            cr.arc(sx, sy, 2.0, 0, 2 * math.pi)
            cr.stroke()

        # Sleeping / Awake Cat (center-right)
        cx, cy = 166, 152
        cr.set_source_rgb(0.86, 0.62, 0.38)
        cr.save()
        cr.translate(cx, cy)
        cr.scale(1.4, 0.85)
        cr.arc(0, 0, 15, 0, 2 * math.pi)
        cr.fill()
        cr.restore()
        # Head & ears
        cr.arc(cx - 14, cy - 8, 9, 0, 2 * math.pi)
        cr.fill()
        cr.move_to(cx - 21, cy - 13)
        cr.line_to(cx - 19, cy - 23)
        cr.line_to(cx - 13, cy - 16)
        cr.close_path()
        cr.fill()
        cr.move_to(cx - 12, cy - 16)
        cr.line_to(cx - 7, cy - 23)
        cr.line_to(cx - 5, cy - 13)
        cr.close_path()
        cr.fill()
        # Eyes
        cr.set_source_rgb(0.12, 0.12, 0.16)
        if now < self.cat_awake_until:
            cr.arc(cx - 17, cy - 8, 1.5, 0, 2 * math.pi)
            cr.arc(cx - 11, cy - 8, 1.5, 0, 2 * math.pi)
            cr.fill()
            # Floating heart
            cr.set_source_rgba(1.0, 0.46, 0.58, 0.9)
            cr.select_font_face("Sans", 0, 1)
            cr.set_font_size(12)
            cr.move_to(cx - 18, cy - 26 - math.sin(self.t * 5) * 3)
            cr.show_text("♥")
        else:
            cr.set_line_width(1.3)
            cr.move_to(cx - 19, cy - 8)
            cr.line_to(cx - 15, cy - 8)
            cr.move_to(cx - 13, cy - 8)
            cr.line_to(cx - 9, cy - 8)
            cr.stroke()

        # Potted Plant (right)
        px, py = 232, 154
        cr.set_source_rgb(0.72, 0.38, 0.28)
        cr.move_to(px - 11, py - 10)
        cr.line_to(px + 11, py - 10)
        cr.line_to(px + 8, py + 6)
        cr.line_to(px - 8, py + 6)
        cr.close_path()
        cr.fill()
        stage = self._plant_stage_idx()
        cr.set_source_rgb(0.42, 0.86, 0.62)
        cr.set_line_width(2.2)
        stem_h = 8 + stage * 7
        cr.move_to(px, py - 10)
        cr.line_to(px, py - 10 - stem_h)
        cr.stroke()
        if stage >= 1:
            cr.arc(px - 6, py - 16, 4.5, 0, 2 * math.pi)
            cr.fill()
        if stage >= 2:
            cr.arc(px + 6, py - 22, 5.0, 0, 2 * math.pi)
            cr.fill()
        if stage >= 3:
            cr.arc(px - 5, py - 28, 4.5, 0, 2 * math.pi)
            cr.fill()
        if stage >= 4:
            cr.set_source_rgb(1.0, 0.78, 0.42)
            cr.arc(px, py - 12 - stem_h, 5.5, 0, 2 * math.pi)
            cr.fill()


class RinconApp(Gtk.Application):
    def __init__(self, cfg: WidgetConfig) -> None:
        super().__init__(
            application_id="dev.dylan.rincon.widget",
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
        win = RinconWindow(self)
        _configure_layer_shell(win, self.cfg)
        win.present()
        if self.cfg.smoke_exit_ms is not None:
            GLib.timeout_add(self.cfg.smoke_exit_ms, lambda: (self.quit(), False)[1])


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description="Rincón cozy desktop companion widget")
    p.add_argument("--mode", choices=("desktop", "overlay", "window"), default="desktop")
    p.add_argument("--monitor", default=None)
    p.add_argument("--anchor", choices=("top-right", "top-left", "bottom-right", "bottom-left"), default="top-right")
    p.add_argument("--margin-top", type=int, default=48)
    p.add_argument("--margin-right", type=int, default=736)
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
    app = RinconApp(cfg)
    return app.run(None)


if __name__ == "__main__":
    raise SystemExit(main())
