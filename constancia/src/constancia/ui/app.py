"""Gtk.Application bootstrap with Gtk4LayerShell pinning and midnight rollover."""

from __future__ import annotations

import sys
from dataclasses import dataclass
from datetime import date
from pathlib import Path

import gi

gi.require_version("Gdk", "4.0")
gi.require_version("Gtk", "4.0")
from gi.repository import Gdk, Gio, GLib, Gtk

from ..db import Database
from ..pokemon import PokemonCatalog
from ..service import StudyService
from .window import ConstanciaWindow

CSS_PATH = Path(__file__).with_name("style.css")


@dataclass(frozen=True)
class AppConfig:
    mode: str = "desktop"  # "desktop" | "overlay" | "window"
    monitor: str | None = None
    anchor: str = "top-right"  # "top-right" | "top-left" | "bottom-right" | "bottom-left"
    margin_top: int = 48
    margin_right: int = 24
    db_path: str | None = None
    colorscripts_dir: str | None = None
    smoke_exit_ms: int | None = None


def _try_import_layer_shell():
    try:
        gi.require_version("Gtk4LayerShell", "1.0")
        from gi.repository import Gtk4LayerShell

        return Gtk4LayerShell
    except (ValueError, ImportError):
        return None


def _find_monitor_by_connector(connector: str) -> Gdk.Monitor | None:
    display = Gdk.Display.get_default()
    if display is None:
        return None
    monitors = display.get_monitors()
    for i in range(monitors.get_n_items()):
        mon = monitors.get_item(i)
        if mon is not None and mon.get_connector() == connector:
            return mon
    return None


def configure_layer_shell(window: Gtk.Window, config: AppConfig) -> bool:
    """Configure Gtk4LayerShell on the window if requested and supported."""
    if config.mode == "window":
        return False

    ls = _try_import_layer_shell()
    if ls is None or not ls.is_supported():
        print(
            "Constancia: Gtk4LayerShell no disponible; usando ventana normal.",
            file=sys.stderr,
        )
        return False

    ls.init_for_window(window)
    ls.set_namespace(window, "constancia")

    layer = (
        ls.Layer.OVERLAY if config.mode == "overlay" else ls.Layer.BOTTOM
    )
    ls.set_layer(window, layer)
    ls.set_exclusive_zone(window, 0)
    ls.set_keyboard_mode(window, ls.KeyboardMode.ON_DEMAND)

    top = "top" in config.anchor
    bottom = "bottom" in config.anchor
    left = "left" in config.anchor
    right = "right" in config.anchor

    ls.set_anchor(window, ls.Edge.TOP, top)
    ls.set_anchor(window, ls.Edge.BOTTOM, bottom)
    ls.set_anchor(window, ls.Edge.LEFT, left)
    ls.set_anchor(window, ls.Edge.RIGHT, right)

    if top:
        ls.set_margin(window, ls.Edge.TOP, config.margin_top)
    if bottom:
        ls.set_margin(window, ls.Edge.BOTTOM, config.margin_top)
    if right:
        ls.set_margin(window, ls.Edge.RIGHT, config.margin_right)
    if left:
        ls.set_margin(window, ls.Edge.LEFT, config.margin_right)

    if config.monitor:
        mon = _find_monitor_by_connector(config.monitor)
        if mon is not None:
            ls.set_monitor(window, mon)
        else:
            print(
                f"Constancia: monitor '{config.monitor}' no encontrado; usando predeterminado.",
                file=sys.stderr,
            )

    return True


def load_css() -> Gtk.CssProvider:
    provider = Gtk.CssProvider()
    provider.load_from_path(str(CSS_PATH))
    display = Gdk.Display.get_default()
    if display is not None:
        Gtk.StyleContext.add_provider_for_display(
            display, provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
        )
    return provider


class ConstanciaApp(Gtk.Application):
    """Main GTK 4 application for Constancia."""

    def __init__(self, config: AppConfig) -> None:
        # Use NON_UNIQUE when running smoke tests so parallel/custom instances work cleanly
        flags = (
            Gio.ApplicationFlags.NON_UNIQUE
            if config.smoke_exit_ms is not None or config.db_path is not None
            else Gio.ApplicationFlags.DEFAULT_FLAGS
        )
        super().__init__(application_id="dev.constancia.Widget", flags=flags)
        self.config = config
        self._db: Database | None = None
        self._window: ConstanciaWindow | None = None
        self._last_today = date.today()
        self._rollover_source_id: int | None = None

    def do_activate(self) -> None:
        if self._window is not None:
            self._window.present()
            return

        load_css()
        self._db = Database(self.config.db_path)
        catalog = PokemonCatalog(self.config.colorscripts_dir)
        service = StudyService(self._db, catalog=catalog)

        win = ConstanciaWindow(self, service)
        configure_layer_shell(win, self.config)
        self._window = win
        win.present()

        self._rollover_source_id = GLib.timeout_add_seconds(
            60, self._check_midnight_rollover
        )

        if self.config.smoke_exit_ms is not None:
            GLib.timeout_add(self.config.smoke_exit_ms, self._smoke_exit)

    def _check_midnight_rollover(self) -> bool:
        now_today = date.today()
        if now_today != self._last_today:
            self._last_today = now_today
            if self._window is not None:
                self._window.handle_midnight_rollover(now_today)
        return True

    def _smoke_exit(self) -> bool:
        self.quit()
        return False

    def do_shutdown(self) -> None:
        if self._rollover_source_id is not None:
            GLib.source_remove(self._rollover_source_id)
            self._rollover_source_id = None
        if self._db is not None:
            self._db.close()
            self._db = None
        Gtk.Application.do_shutdown(self)
