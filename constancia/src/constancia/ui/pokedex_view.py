"""Dedicated Pokédex tab showing streak rewards, showcase card, and 3-column grid."""

from __future__ import annotations

import gi

gi.require_version("Gtk", "4.0")
from gi.repository import Gtk, Pango

from ..pokemon import (
    TIER_LABELS_ES,
    TIER_LEGENDARY,
    TIER_NORMAL,
    TIER_SEMI_LEGENDARY,
)
from ..service import (
    SPANISH_MONTHS_SHORT,
    PokedexEntry,
    StudyService,
    tier_for_streak_day,
)
from .sprite_widget import PokemonSpriteWidget

_LOCKED_SILHOUETTE_BY_TIER: dict[str, str] = {
    TIER_NORMAL: "pikachu",
    TIER_SEMI_LEGENDARY: "dragonite",
    TIER_LEGENDARY: "mewtwo",
}

_SILHOUETTE_RGB_BY_TIER: dict[str, tuple[int, int, int]] = {
    TIER_NORMAL: (82, 96, 126),
    TIER_SEMI_LEGENDARY: (132, 108, 66),
    TIER_LEGENDARY: (126, 92, 166),
}


def _tier_icon(tier: str) -> str:
    if tier == TIER_LEGENDARY:
        return "♛"
    if tier == TIER_SEMI_LEGENDARY:
        return "★"
    return ""


def _tier_css_class(tier: str) -> str:
    if tier == TIER_LEGENDARY:
        return "tier-legendary"
    if tier == TIER_SEMI_LEGENDARY:
        return "tier-semi-legendary"
    return "tier-normal"


class PokedexView(Gtk.Box):
    """Collection stats, selected Pokémon showcase card, and scrollable 3-col grid."""

    def __init__(self, service: StudyService) -> None:
        super().__init__(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        self.service = service
        self._entries_by_day: dict[int, PokedexEntry] = {}
        self._selected_day: int = 1
        self._total_slots: int = 14

        self._build_ui()

    def _build_ui(self) -> None:
        # --- Stats strip ---
        stats_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self._stat_total = Gtk.Label()
        self._stat_total.add_css_class("pokedex-stat-pill")

        self._stat_semi = Gtk.Label()
        self._stat_semi.add_css_class("pokedex-stat-pill")
        self._stat_semi.add_css_class("tier-semi-legendary")

        self._stat_leg = Gtk.Label()
        self._stat_leg.add_css_class("pokedex-stat-pill")
        self._stat_leg.add_css_class("tier-legendary")

        self._stat_shiny = Gtk.Label()
        self._stat_shiny.add_css_class("pokedex-stat-pill")
        self._stat_shiny.add_css_class("pill-shiny")

        stats_row.append(self._stat_total)
        stats_row.append(self._stat_semi)
        stats_row.append(self._stat_leg)
        stats_row.append(self._stat_shiny)
        self.append(stats_row)

        # --- Showcase Card ---
        self._showcase_card = Gtk.Box(
            orientation=Gtk.Orientation.HORIZONTAL, spacing=12
        )
        self._showcase_card.add_css_class("pokedex-showcase")

        self._showcase_sprite = PokemonSpriteWidget(size=82)
        self._showcase_card.append(self._showcase_sprite)

        info_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4)
        info_box.set_hexpand(True)
        info_box.set_valign(Gtk.Align.CENTER)

        self._showcase_title = Gtk.Label()
        self._showcase_title.add_css_class("showcase-title")
        self._showcase_title.set_halign(Gtk.Align.START)
        self._showcase_title.set_ellipsize(Pango.EllipsizeMode.END)

        self._showcase_badges = Gtk.Box(
            orientation=Gtk.Orientation.HORIZONTAL, spacing=5
        )

        self._showcase_meta = Gtk.Label()
        self._showcase_meta.add_css_class("showcase-meta")
        self._showcase_meta.set_halign(Gtk.Align.START)
        self._showcase_meta.set_wrap(True)
        self._showcase_meta.set_xalign(0.0)

        info_box.append(self._showcase_title)
        info_box.append(self._showcase_badges)
        info_box.append(self._showcase_meta)
        self._showcase_card.append(info_box)
        self.append(self._showcase_card)

        # --- Grid Header ---
        grid_hdr = Gtk.Label(label="Entradas por día de racha")
        grid_hdr.add_css_class("section-header")
        grid_hdr.set_halign(Gtk.Align.START)
        self.append(grid_hdr)

        # --- Scrollable 3-column grid ---
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        scroll.set_vexpand(True)

        self._grid = Gtk.Grid()
        self._grid.set_column_homogeneous(True)
        self._grid.set_column_spacing(6)
        self._grid.set_row_spacing(6)
        self._grid.set_margin_bottom(4)
        scroll.set_child(self._grid)
        self.append(scroll)

    def select_day(self, streak_day: int) -> None:
        self._selected_day = max(1, streak_day)
        self.refresh()

    def refresh(self) -> None:
        entries = self.service.list_pokedex_entries()
        self._entries_by_day = {e.streak_day: e for e in entries}
        stats = self.service.get_pokedex_stats()

        # Stats pills
        self._stat_total.set_text(f"📖 {stats.total_unlocked}")
        self._stat_total.set_tooltip_text(
            f"{stats.total_unlocked} Pokémon desbloqueados"
        )
        self._stat_semi.set_text(f"★ {stats.semi_legendary_count}")
        self._stat_semi.set_tooltip_text(
            f"{stats.semi_legendary_count} Semi-Legendarios"
        )
        self._stat_leg.set_text(f"♛ {stats.legendary_count}")
        self._stat_leg.set_tooltip_text(
            f"{stats.legendary_count} Legendarios"
        )
        self._stat_shiny.set_text(f"✨ {stats.shiny_count}")
        self._stat_shiny.set_tooltip_text(f"{stats.shiny_count} Shinies")

        # Determine number of visible slots: at least 14, expanding by +7 past max
        max_day = stats.max_streak_day
        self._total_slots = max(14, ((max_day // 7) + 1) * 7)

        # Default selection: if selected_day is beyond range, snap to latest unlocked or 1
        if self._selected_day > self._total_slots:
            self._selected_day = max_day if max_day > 0 else 1

        self._render_showcase()
        self._render_grid()

    @staticmethod
    def _clear_box(box: Gtk.Box) -> None:
        child = box.get_first_child()
        while child is not None:
            nxt = child.get_next_sibling()
            box.remove(child)
            child = nxt

    def _clear_grid(self) -> None:
        child = self._grid.get_first_child()
        while child is not None:
            nxt = child.get_next_sibling()
            self._grid.remove(child)
            child = nxt

    def _render_showcase(self) -> None:
        for cls in ("tier-normal", "tier-semi-legendary", "tier-legendary"):
            self._showcase_card.remove_css_class(cls)
        self._clear_box(self._showcase_badges)

        day = self._selected_day
        entry = self._entries_by_day.get(day)
        tier = entry.tier if entry is not None else tier_for_streak_day(day)
        self._showcase_card.add_css_class(_tier_css_class(tier))

        if entry is not None:
            sprite = self.service.catalog.load_sprite(
                entry.pokemon_name, shiny=entry.is_shiny
            )
            self._showcase_sprite.set_sprite(sprite, silhouette=False)
            self._showcase_title.set_text(
                f"#{entry.dex_number:03d} {entry.display_name}"
            )

            icon = _tier_icon(entry.tier)
            tier_text = (
                f"{icon} {TIER_LABELS_ES[entry.tier]}"
                if icon
                else TIER_LABELS_ES[entry.tier]
            )
            tier_pill = Gtk.Label(label=tier_text)
            tier_pill.add_css_class("tier-pill")
            tier_pill.add_css_class(_tier_css_class(entry.tier))
            self._showcase_badges.append(tier_pill)

            if entry.is_shiny:
                shiny_pill = Gtk.Label(label="✨ Shiny")
                shiny_pill.add_css_class("tier-pill")
                shiny_pill.add_css_class("pill-shiny")
                self._showcase_badges.append(shiny_pill)

            d = entry.unlocked_date
            date_str = f"{d.day} {SPANISH_MONTHS_SHORT[d.month]} {d.year}"
            self._showcase_meta.set_text(
                f"Día {entry.streak_day} de racha · Capturado el {date_str}"
            )
        else:
            sil_name = _LOCKED_SILHOUETTE_BY_TIER.get(tier, "pikachu")
            sil_sprite = self.service.catalog.load_sprite(sil_name, shiny=False)
            self._showcase_sprite.set_sprite(
                sil_sprite,
                silhouette=True,
                silhouette_rgb=_SILHOUETTE_RGB_BY_TIER.get(tier, (82, 96, 126)),
                placeholder="?",
            )
            self._showcase_title.set_text(f"Día {day} · ???")

            icon = _tier_icon(tier)
            if tier != TIER_NORMAL:
                pill = Gtk.Label(label=f"{icon} Meta: {TIER_LABELS_ES[tier]}")
                pill.add_css_class("tier-pill")
                pill.add_css_class(_tier_css_class(tier))
                self._showcase_badges.append(pill)
            else:
                pill = Gtk.Label(label="Bloqueado")
                pill.add_css_class("tier-pill")
                pill.add_css_class("tier-normal")
                self._showcase_badges.append(pill)

            if tier == TIER_SEMI_LEGENDARY:
                hint = f"Alcanzá {day} días de racha para un Semi-Legendario."
            elif tier == TIER_LEGENDARY:
                hint = f"Alcanzá {day} días de racha para un Legendario."
            else:
                hint = f"Alcanzá {day} días de racha para desbloquear."
            self._showcase_meta.set_text(hint)

    def _render_grid(self) -> None:
        self._clear_grid()
        cols = 3
        for idx in range(self._total_slots):
            day = idx + 1
            row = idx // cols
            col = idx % cols
            cell = self._make_cell(day)
            self._grid.attach(cell, col, row, 1, 1)

    def _make_cell(self, streak_day: int) -> Gtk.Button:
        entry = self._entries_by_day.get(streak_day)
        tier = entry.tier if entry is not None else tier_for_streak_day(streak_day)

        btn = Gtk.Button()
        btn.add_css_class("pokedex-cell")
        btn.add_css_class("is-unlocked" if entry is not None else "is-locked")
        btn.add_css_class(_tier_css_class(tier))
        if streak_day == self._selected_day:
            btn.add_css_class("is-selected")

        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        box.set_halign(Gtk.Align.FILL)

        top = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=2)
        day_lbl = Gtk.Label(label=f"D{streak_day}")
        day_lbl.add_css_class("cell-day-label")
        day_lbl.set_halign(Gtk.Align.START)
        day_lbl.set_hexpand(True)
        top.append(day_lbl)

        marker = ""
        if entry is not None and entry.is_shiny:
            marker += "✨"
        icon = _tier_icon(tier)
        if icon:
            marker += icon
        if marker:
            m_lbl = Gtk.Label(label=marker)
            m_lbl.add_css_class("cell-marker")
            top.append(m_lbl)

        box.append(top)

        sprite_w = PokemonSpriteWidget(size=42)
        if entry is not None:
            sprite = self.service.catalog.load_sprite(
                entry.pokemon_name, shiny=entry.is_shiny
            )
            sprite_w.set_sprite(sprite, silhouette=False)
            name_text = entry.display_name
        else:
            placeholder = icon if icon else "?"
            sprite_w.set_sprite(None, placeholder=placeholder)
            if tier == TIER_LEGENDARY:
                name_text = "Legendario"
            elif tier == TIER_SEMI_LEGENDARY:
                name_text = "Semi-Leg."
            else:
                name_text = "???"

        box.append(sprite_w)

        name_lbl = Gtk.Label(label=name_text)
        name_lbl.add_css_class("cell-name-label")
        name_lbl.set_ellipsize(Pango.EllipsizeMode.END)
        name_lbl.set_max_width_chars(10)
        box.append(name_lbl)

        btn.set_child(box)
        btn.connect("clicked", lambda _b, d=streak_day: self._on_select_cell(d))
        return btn

    def _on_select_cell(self, streak_day: int) -> None:
        self._selected_day = streak_day
        self._render_showcase()
        self._render_grid()
