"""CLI entry point, terminal Pokédex output, and environment health check."""

from __future__ import annotations

import argparse
import sys
from collections.abc import Sequence
from pathlib import Path

from .db import Database
from .pokemon import (
    TIER_LABELS_ES,
    TIER_LEGENDARY,
    TIER_SEMI_LEGENDARY,
    PokemonCatalog,
)
from .service import StudyService


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="constancia",
        description=(
            "Constancia: agenda diaria, rutina de estudio y Pokédex por racha "
            "pineada al escritorio."
        ),
    )
    parser.add_argument(
        "--mode",
        choices=("desktop", "overlay", "window"),
        default="desktop",
        help="Modo de visualización (default: desktop).",
    )
    parser.add_argument(
        "--monitor",
        default=None,
        help="Conector Wayland opcional (ej: eDP-1, HDMI-A-1).",
    )
    parser.add_argument(
        "--anchor",
        choices=("top-right", "top-left", "bottom-right", "bottom-left"),
        default="top-right",
        help="Esquina donde fijar la tarjeta (default: top-right).",
    )
    parser.add_argument(
        "--margin-top",
        type=int,
        default=48,
        help="Margen vertical en píxeles desde el borde anclado (default: 48).",
    )
    parser.add_argument(
        "--margin-right",
        type=int,
        default=24,
        help="Margen horizontal en píxeles desde el borde anclado (default: 24).",
    )
    parser.add_argument(
        "--db",
        default=None,
        help="Ruta alternativa para la base SQLite (o :memory:).",
    )
    parser.add_argument(
        "--colorscripts-dir",
        default=None,
        help="Ruta opcional a la carpeta de pokemon-colorscripts.",
    )
    parser.add_argument(
        "--pokedex",
        action="store_true",
        help="Muestra el resumen de tu racha y tu Pokédex en la terminal.",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help=(
            "Verifica GTK4, Gtk4LayerShell, CSS, SQLite y pokemon-colorscripts, "
            "luego sale con código 0."
        ),
    )
    parser.add_argument(
        "--smoke-exit-ms",
        type=int,
        default=None,
        help="Cierra la app automáticamente tras N ms (para pruebas de arranque).",
    )
    return parser


def run_check(
    db_path: str | None = None,
    colorscripts_dir: str | None = None,
) -> int:
    """Verify GTK4, Gtk4LayerShell, CSS syntax, SQLite, and pokemon-colorscripts."""
    errors: list[str] = []

    try:
        import gi

        gi.require_version("Gtk", "4.0")
        from gi.repository import Gtk

        gtk_ver = (
            f"{Gtk.get_major_version()}.{Gtk.get_minor_version()}.{Gtk.get_micro_version()}"
        )
        print(f"[OK] Gtk 4.0 ({gtk_ver})")
    except Exception as exc:
        errors.append(f"Gtk 4.0: {exc}")
        print(f"[FAIL] Gtk 4.0: {exc}", file=sys.stderr)
        return 1

    try:
        gi.require_version("Gtk4LayerShell", "1.0")
        from gi.repository import Gtk4LayerShell

        supported = bool(Gtk4LayerShell.is_supported())
        print(f"[OK] Gtk4LayerShell 1.0 (layer_shell_supported={supported})")
    except Exception as exc:
        errors.append(f"Gtk4LayerShell 1.0: {exc}")
        print(f"[FAIL] Gtk4LayerShell 1.0: {exc}", file=sys.stderr)

    # Check CSS parsing
    css_path = Path(__file__).parent / "ui" / "style.css"
    css_errors: list[str] = []
    try:
        provider = Gtk.CssProvider()

        def _on_parsing_error(_prov, _section, err):
            css_errors.append(str(err))

        provider.connect("parsing-error", _on_parsing_error)
        provider.load_from_path(str(css_path))
        if css_errors:
            errors.extend(css_errors)
            print(f"[FAIL] CSS ({css_path.name}): {css_errors}", file=sys.stderr)
        else:
            print(f"[OK] CSS ({css_path.name})")
    except Exception as exc:
        errors.append(f"CSS: {exc}")
        print(f"[FAIL] CSS: {exc}", file=sys.stderr)

    # Check SQLite initialization (use :memory: when --db not explicitly passed)
    check_db = db_path if db_path is not None else ":memory:"
    try:
        with Database(check_db) as db:
            svc = StudyService(db, catalog=PokemonCatalog(colorscripts_dir))
            _ = svc.get_streak()
            _ = svc.get_pokedex_stats()
        print(f"[OK] SQLite ({check_db})")
    except Exception as exc:
        errors.append(f"SQLite: {exc}")
        print(f"[FAIL] SQLite: {exc}", file=sys.stderr)

    # Check pokemon-colorscripts + ANSI sprite decoding + Cairo surface
    try:
        import cairo

        catalog = PokemonCatalog(colorscripts_dir)
        if catalog.using_fallback:
            print(
                f"[WARN] pokemon-colorscripts no encontrado "
                f"(usando respaldo de {catalog.total_species} especies)"
            )
        else:
            sprite = catalog.load_sprite("pikachu", shiny=False)
            if sprite is None or sprite.width <= 0 or sprite.height <= 0:
                raise RuntimeError("No se pudo decodificar el sprite de pikachu")
            buf = sprite.to_cairo_argb32()
            stride = cairo.ImageSurface.format_stride_for_width(
                cairo.FORMAT_ARGB32, sprite.width
            )
            _surf = cairo.ImageSurface.create_for_data(
                buf, cairo.FORMAT_ARGB32, sprite.width, sprite.height, stride
            )
            print(
                f"[OK] pokemon-colorscripts ({catalog.total_species} especies, "
                f"dir={catalog.base_dir}, sprite_test={sprite.width}x{sprite.height})"
            )
    except Exception as exc:
        errors.append(f"pokemon-colorscripts: {exc}")
        print(f"[FAIL] pokemon-colorscripts: {exc}", file=sys.stderr)

    return 1 if errors else 0


def run_pokedex_cli(
    db_path: str | None = None,
    colorscripts_dir: str | None = None,
) -> int:
    """Print streak status, Pokédex collection, and latest Pokémon ANSI art."""
    catalog = PokemonCatalog(colorscripts_dir)
    with Database(db_path) as db:
        svc = StudyService(db, catalog=catalog)
        svc.evaluate_streak_unlocks()
        streak = svc.get_streak()
        ms = svc.get_weekly_milestone_status()
        stats = svc.get_pokedex_stats()
        entries = svc.list_pokedex_entries()

    day_word = "día" if streak == 1 else "días"
    next_icon = "♛" if ms.next_tier == TIER_LEGENDARY else "★"
    next_label = TIER_LABELS_ES[ms.next_tier]

    print("╔══════════════════════════════════════════╗")
    print("║        CONSTANCIA · POKÉDEX RACHA        ║")
    print("╚══════════════════════════════════════════╝")
    print(f"Racha actual : 🔥 {streak} {day_word}")
    print(
        f"Meta semanal : Semana {ms.week_number} ({ms.days_into_week}/7) · "
        f"Día {ms.next_milestone_day} -> {next_icon} {next_label}"
    )
    print(
        f"Colección    : {stats.total_unlocked} capturados · "
        f"★ {stats.semi_legendary_count} Semi-Leg. · "
        f"♛ {stats.legendary_count} Leg. · "
        f"✨ {stats.shiny_count} Shiny"
    )

    if not entries:
        print("")
        print("Todavía no desbloqueaste ningún Pokémon.")
        print("Completá 1 rutina o meta hoy en Constancia para desbloquear tu Día 1.")
        return 0

    latest = entries[-1]
    tier_tag = ""
    if latest.tier == TIER_LEGENDARY:
        tier_tag = " [♛ Legendario]"
    elif latest.tier == TIER_SEMI_LEGENDARY:
        tier_tag = " [★ Semi-Legendario]"
    shiny_tag = " ✨ Shiny" if latest.is_shiny else ""

    print("")
    print(
        f"Último desbloqueo (Día {latest.streak_day}): "
        f"#{latest.dex_number:03d} {latest.display_name}{tier_tag}{shiny_tag}"
    )

    raw_ansi = catalog.read_raw_ansi(latest.pokemon_name, shiny=latest.is_shiny)
    if raw_ansi:
        print("")
        print(raw_ansi.rstrip("\n"))

    print("")
    print("Entradas desbloqueadas:")
    for e in entries[-10:]:
        mark = ""
        if e.tier == TIER_LEGENDARY:
            mark = " ♛"
        elif e.tier == TIER_SEMI_LEGENDARY:
            mark = " ★"
        if e.is_shiny:
            mark += " ✨"
        print(
            f"  Día {e.streak_day:>2} · #{e.dex_number:03d} "
            f"{e.display_name}{mark} ({e.unlocked_date.isoformat()})"
        )
    if len(entries) > 10:
        print(f"  ... y {len(entries) - 10} entradas anteriores.")

    return 0


def main(argv: Sequence[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    if args.check:
        return run_check(
            db_path=args.db,
            colorscripts_dir=args.colorscripts_dir,
        )

    if args.pokedex:
        return run_pokedex_cli(
            db_path=args.db,
            colorscripts_dir=args.colorscripts_dir,
        )

    from .ui.app import AppConfig, ConstanciaApp

    config = AppConfig(
        mode=args.mode,
        monitor=args.monitor,
        anchor=args.anchor,
        margin_top=args.margin_top,
        margin_right=args.margin_right,
        db_path=args.db,
        colorscripts_dir=args.colorscripts_dir,
        smoke_exit_ms=args.smoke_exit_ms,
    )
    app = ConstanciaApp(config)
    return int(app.run([]))
