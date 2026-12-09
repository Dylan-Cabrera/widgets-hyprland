"""Main desktop card window for Constancia with Pokédex streak rewards."""

from __future__ import annotations

from datetime import date

import gi

gi.require_version("Gtk", "4.0")
from gi.repository import Gtk, Pango

from ..pokemon import (
    TIER_LABELS_ES,
    TIER_LEGENDARY,
    TIER_SEMI_LEGENDARY,
)
from ..service import (
    SPANISH_WEEKDAYS_SHORT,
    GoalItem,
    PokedexEntry,
    RoutineItem,
    StudyService,
    format_spanish_date,
)
from .calendar_widget import CalendarWidget
from .pokedex_view import PokedexView
from .sprite_widget import PokemonSpriteWidget


def _pick_celebration_entry(entries: list[PokedexEntry]) -> PokedexEntry | None:
    if not entries:
        return None
    weekly = [e for e in entries if e.is_weekly_milestone]
    if weekly:
        return weekly[-1]
    return entries[-1]


class ConstanciaWindow(Gtk.ApplicationWindow):
    """Desktop-pinned daily study routine, goals, calendar, and Pokédex card."""

    def __init__(self, app: Gtk.Application, service: StudyService) -> None:
        super().__init__(application=app, title="Constancia")
        self.service = service
        self._today = date.today()
        self._selected_date = self._today
        self._celebration_entry: PokedexEntry | None = None

        self.add_css_class("constancia-window")
        self.set_default_size(360, 680)
        self.set_resizable(False)
        self.set_decorated(False)

        self._build_ui()
        # Sync any existing streak days into Pokédex on startup
        self._check_and_celebrate_unlocks()
        self.refresh()

    def _build_ui(self) -> None:
        card = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        card.add_css_class("constancia-card")
        card.set_size_request(360, 680)
        self.set_child(card)

        # --- Header ---
        top_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        brand = Gtk.Label(label="CONSTANCIA")
        brand.add_css_class("brand-label")
        brand.set_halign(Gtk.Align.START)
        brand.set_hexpand(True)

        self._today_btn = Gtk.Button(label="Hoy")
        self._today_btn.add_css_class("today-btn")
        self._today_btn.connect("clicked", self._on_jump_today)
        self._today_btn.set_visible(False)

        self._streak_lbl = Gtk.Label()
        self._streak_lbl.add_css_class("streak-pill")

        top_row.append(brand)
        top_row.append(self._today_btn)
        top_row.append(self._streak_lbl)
        card.append(top_row)

        self._date_title = Gtk.Label()
        self._date_title.add_css_class("date-title")
        self._date_title.set_halign(Gtk.Align.START)
        card.append(self._date_title)

        # Progress bar + counter
        prog_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        self._progress_bar = Gtk.ProgressBar()
        self._progress_bar.add_css_class("constancia-progress")
        self._progress_bar.set_hexpand(True)
        self._progress_bar.set_valign(Gtk.Align.CENTER)

        self._progress_lbl = Gtk.Label()
        self._progress_lbl.add_css_class("progress-counter")

        prog_row.append(self._progress_bar)
        prog_row.append(self._progress_lbl)
        card.append(prog_row)

        # --- Segmented View Switcher (Hoy | Pokédex) ---
        tab_bar = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        tab_bar.add_css_class("tab-bar")
        tab_bar.set_homogeneous(True)

        self._tab_today_btn = Gtk.Button(label="Hoy")
        self._tab_today_btn.add_css_class("tab-btn")
        self._tab_today_btn.add_css_class("is-active")
        self._tab_today_btn.connect("clicked", lambda _b: self._switch_view("today"))

        self._tab_pokedex_btn = Gtk.Button(label="Pokédex (0)")
        self._tab_pokedex_btn.add_css_class("tab-btn")
        self._tab_pokedex_btn.connect(
            "clicked", lambda _b: self._switch_view("pokedex")
        )

        tab_bar.append(self._tab_today_btn)
        tab_bar.append(self._tab_pokedex_btn)
        card.append(tab_bar)

        # --- View Stack ---
        self._stack = Gtk.Stack()
        self._stack.set_transition_type(Gtk.StackTransitionType.CROSSFADE)
        self._stack.set_transition_duration(140)
        self._stack.set_vexpand(True)
        card.append(self._stack)

        today_page = self._build_today_page()
        self._pokedex_view = PokedexView(self.service)

        self._stack.add_named(today_page, "today")
        self._stack.add_named(self._pokedex_view, "pokedex")
        self._stack.set_visible_child_name("today")

    def _build_today_page(self) -> Gtk.Box:
        page = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        page.set_vexpand(True)

        # --- Companion & Weekly Progress Strip ---
        self._companion_btn = Gtk.Button()
        self._companion_btn.add_css_class("companion-card")
        self._companion_btn.set_tooltip_text("Abrir Pokédex")
        self._companion_btn.connect("clicked", self._on_open_pokedex_latest)

        comp_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        self._companion_sprite = PokemonSpriteWidget(size=42)
        comp_row.append(self._companion_sprite)

        comp_text = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        comp_text.set_hexpand(True)
        comp_text.set_valign(Gtk.Align.CENTER)

        self._companion_title = Gtk.Label()
        self._companion_title.add_css_class("companion-title")
        self._companion_title.set_halign(Gtk.Align.START)
        self._companion_title.set_ellipsize(Pango.EllipsizeMode.END)

        self._companion_sub = Gtk.Label()
        self._companion_sub.add_css_class("companion-sub")
        self._companion_sub.set_halign(Gtk.Align.START)
        self._companion_sub.set_ellipsize(Pango.EllipsizeMode.END)

        comp_text.append(self._companion_title)
        comp_text.append(self._companion_sub)
        comp_row.append(comp_text)

        chevron = Gtk.Label(label="›")
        chevron.add_css_class("companion-chevron")
        comp_row.append(chevron)

        self._companion_btn.set_child(comp_row)
        page.append(self._companion_btn)

        # --- Unlock Celebration Banner (hidden by default) ---
        self._unlock_banner = Gtk.Box(
            orientation=Gtk.Orientation.HORIZONTAL, spacing=8
        )
        self._unlock_banner.add_css_class("unlock-banner")
        self._unlock_banner.set_visible(False)

        self._unlock_sprite = PokemonSpriteWidget(size=48)
        self._unlock_banner.append(self._unlock_sprite)

        u_text = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        u_text.set_hexpand(True)
        u_text.set_valign(Gtk.Align.CENTER)

        self._unlock_headline = Gtk.Label()
        self._unlock_headline.add_css_class("unlock-headline")
        self._unlock_headline.set_halign(Gtk.Align.START)
        self._unlock_headline.set_ellipsize(Pango.EllipsizeMode.END)

        self._unlock_sub = Gtk.Label()
        self._unlock_sub.add_css_class("unlock-sub")
        self._unlock_sub.set_halign(Gtk.Align.START)
        self._unlock_sub.set_ellipsize(Pango.EllipsizeMode.END)

        u_text.append(self._unlock_headline)
        u_text.append(self._unlock_sub)
        self._unlock_banner.append(u_text)

        u_actions = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4)
        u_actions.set_valign(Gtk.Align.CENTER)

        u_view_btn = Gtk.Button(label="Ver")
        u_view_btn.add_css_class("unlock-view-btn")
        u_view_btn.connect("clicked", self._on_view_celebration_pokemon)

        u_close_btn = Gtk.Button(label="×")
        u_close_btn.add_css_class("row-delete-btn")
        u_close_btn.set_tooltip_text("Cerrar aviso")
        u_close_btn.connect("clicked", self._on_dismiss_celebration)

        u_actions.append(u_view_btn)
        u_actions.append(u_close_btn)
        self._unlock_banner.append(u_actions)
        page.append(self._unlock_banner)

        # --- Scrollable middle content (Routine + Goals) ---
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        scroll.set_vexpand(True)
        page.append(scroll)

        body = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        body.set_margin_top(2)
        body.set_margin_bottom(2)
        scroll.set_child(body)

        # Routine section
        routine_hdr = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        r_title = Gtk.Label(label="Rutina diaria")
        r_title.add_css_class("section-header")
        r_title.set_halign(Gtk.Align.START)
        r_title.set_hexpand(True)

        self._add_routine_toggle = Gtk.Button(label="+")
        self._add_routine_toggle.add_css_class("icon-btn")
        self._add_routine_toggle.set_tooltip_text("Agregar rutina diaria")
        self._add_routine_toggle.connect("clicked", self._on_toggle_routine_creator)

        routine_hdr.append(r_title)
        routine_hdr.append(self._add_routine_toggle)
        body.append(routine_hdr)

        # Inline routine creator (hidden until '+' clicked)
        self._creator_box = self._build_routine_creator()
        self._creator_box.set_visible(False)
        body.append(self._creator_box)

        self._routine_list = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        body.append(self._routine_list)

        # Goals section
        goals_hdr = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self._goals_header_lbl = Gtk.Label(label="Metas de hoy")
        self._goals_header_lbl.add_css_class("section-header")
        self._goals_header_lbl.set_halign(Gtk.Align.START)
        self._goals_header_lbl.set_hexpand(True)
        goals_hdr.append(self._goals_header_lbl)
        body.append(goals_hdr)

        # Yesterday carry-over banner
        self._carryover_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        self._carryover_box.add_css_class("carryover-banner")
        self._carryover_lbl = Gtk.Label()
        self._carryover_lbl.add_css_class("carryover-label")
        self._carryover_lbl.set_halign(Gtk.Align.START)
        self._carryover_lbl.set_hexpand(True)

        carryover_btn = Gtk.Button(label="Mover a hoy")
        carryover_btn.add_css_class("carryover-btn")
        carryover_btn.connect("clicked", self._on_carry_over_goals)

        self._carryover_box.append(self._carryover_lbl)
        self._carryover_box.append(carryover_btn)
        self._carryover_box.set_visible(False)
        body.append(self._carryover_box)

        self._goals_list = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        body.append(self._goals_list)

        # Always-visible inline goal input
        goal_input_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self._goal_entry = Gtk.Entry()
        self._goal_entry.add_css_class("constancia-entry")
        self._goal_entry.set_placeholder_text("Agregar meta...")
        self._goal_entry.set_hexpand(True)
        self._goal_entry.connect("activate", self._on_add_goal)

        goal_add_btn = Gtk.Button(label="+")
        goal_add_btn.add_css_class("icon-btn")
        goal_add_btn.set_tooltip_text("Agregar meta")
        goal_add_btn.connect("clicked", self._on_add_goal)

        goal_input_row.append(self._goal_entry)
        goal_input_row.append(goal_add_btn)
        body.append(goal_input_row)

        # --- Bottom Mini-Calendar ---
        divider = Gtk.Box()
        divider.add_css_class("section-divider")
        page.append(divider)

        self._calendar = CalendarWidget(on_select_date=self._on_select_date)
        self._calendar.set_month_changed_callback(self._on_calendar_month_changed)
        page.append(self._calendar)

        return page

    def _build_routine_creator(self) -> Gtk.Box:
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        box.add_css_class("creator-box")

        self._routine_title_entry = Gtk.Entry()
        self._routine_title_entry.add_css_class("constancia-entry")
        self._routine_title_entry.set_placeholder_text("Ej: Estudio enfocado (45 min)")
        self._routine_title_entry.connect("activate", self._on_save_routine)
        box.append(self._routine_title_entry)

        row2 = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self._routine_time_entry = Gtk.Entry()
        self._routine_time_entry.add_css_class("constancia-entry")
        self._routine_time_entry.set_placeholder_text("Hora (ej. 09:00)")
        self._routine_time_entry.set_hexpand(True)
        self._routine_time_entry.connect("activate", self._on_save_routine)

        save_btn = Gtk.Button(label="Guardar")
        save_btn.add_css_class("save-btn")
        save_btn.connect("clicked", self._on_save_routine)

        row2.append(self._routine_time_entry)
        row2.append(save_btn)
        box.append(row2)

        wd_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=4)
        wd_row.set_homogeneous(True)
        self._wd_toggles: list[Gtk.ToggleButton] = []
        for short_name in SPANISH_WEEKDAYS_SHORT:
            tb = Gtk.ToggleButton(label=short_name)
            tb.add_css_class("weekday-pill")
            tb.set_active(True)
            self._wd_toggles.append(tb)
            wd_row.append(tb)
        box.append(wd_row)

        return box

    # --- View switching ---

    def _switch_view(self, name: str) -> None:
        self._stack.set_visible_child_name(name)
        if name == "today":
            self._tab_today_btn.add_css_class("is-active")
            self._tab_pokedex_btn.remove_css_class("is-active")
        else:
            self._tab_pokedex_btn.add_css_class("is-active")
            self._tab_today_btn.remove_css_class("is-active")
            self._pokedex_view.refresh()

    # --- Public refresh / rollover ---

    def handle_midnight_rollover(self, new_today: date) -> None:
        was_viewing_today = self._selected_date == self._today
        self._today = new_today
        if was_viewing_today:
            self._selected_date = new_today
            self._calendar.set_month(new_today.year, new_today.month)
        self.refresh()

    def refresh(self) -> None:
        is_today = self._selected_date == self._today
        self._date_title.set_text(format_spanish_date(self._selected_date))
        self._today_btn.set_visible(not is_today)

        # Streak badge
        streak = self.service.get_streak(self._today)
        day_word = "día" if streak == 1 else "días"
        self._streak_lbl.set_text(f"🔥 {streak} {day_word}")
        if streak == 0:
            self._streak_lbl.add_css_class("streak-zero")
        else:
            self._streak_lbl.remove_css_class("streak-zero")

        # Progress bar
        done, total = self.service.get_day_progress(self._selected_date)
        fraction = (done / total) if total > 0 else 0.0
        self._progress_bar.set_fraction(min(1.0, max(0.0, fraction)))
        suffix = " hoy" if is_today else ""
        self._progress_lbl.set_text(f"{done} / {total}{suffix}")

        # Pokédex tab counter + companion strip + celebration banner
        stats = self.service.get_pokedex_stats()
        self._tab_pokedex_btn.set_label(f"Pokédex ({stats.total_unlocked})")
        self._render_companion()
        self._render_celebration_banner()

        # Routines
        self._render_routines()

        # Goals
        self._goals_header_lbl.set_text("Metas de hoy" if is_today else "Metas del día")
        self._render_carryover(is_today)
        self._render_goals()

        # Calendar
        summaries = self.service.get_month_summary(
            self._calendar.year, self._calendar.month
        )
        self._calendar.update_view(self._selected_date, self._today, summaries)

        # Keep Pokédex tab synced if visible
        if self._stack.get_visible_child_name() == "pokedex":
            self._pokedex_view.refresh()

    # --- Pokédex Companion & Celebration ---

    def _check_and_celebrate_unlocks(self) -> None:
        newly = self.service.evaluate_streak_unlocks(self._today)
        picked = _pick_celebration_entry(newly)
        if picked is not None:
            self._celebration_entry = picked

    def _render_companion(self) -> None:
        latest = self.service.get_latest_pokedex_entry()
        ms = self.service.get_weekly_milestone_status(self._today)
        next_icon = "♛" if ms.next_tier == TIER_LEGENDARY else "★"
        next_label = TIER_LABELS_ES[ms.next_tier]

        if latest is not None:
            sprite = self.service.catalog.load_sprite(
                latest.pokemon_name, shiny=latest.is_shiny
            )
            self._companion_sprite.set_sprite(sprite, silhouette=False)
            shiny_tag = " ✨" if latest.is_shiny else ""
            self._companion_title.set_text(
                f"{latest.display_name}{shiny_tag} · Día {latest.streak_day}"
            )
            self._companion_sub.set_text(
                f"Sem. {ms.week_number}: {ms.days_into_week}/7 · Próx: {next_icon} {next_label}"
            )
        else:
            sil = self.service.catalog.load_sprite("pikachu", shiny=False)
            self._companion_sprite.set_sprite(sil, silhouette=True, placeholder="?")
            self._companion_title.set_text("Tu Pokédex te espera")
            self._companion_sub.set_text(
                f"Completá 1 tarea hoy · D7: {next_icon} {next_label}"
            )

    def _render_celebration_banner(self) -> None:
        entry = self._celebration_entry
        if entry is None:
            self._unlock_banner.set_visible(False)
            return

        for cls in ("tier-normal", "tier-semi-legendary", "tier-legendary"):
            self._unlock_banner.remove_css_class(cls)

        if entry.tier == TIER_LEGENDARY:
            self._unlock_banner.add_css_class("tier-legendary")
            headline = f"¡META SEMANAL! ♛ Legendario (D{entry.streak_day})"
        elif entry.tier == TIER_SEMI_LEGENDARY:
            self._unlock_banner.add_css_class("tier-semi-legendary")
            headline = f"¡META SEMANAL! ★ Semi-Legendario (D{entry.streak_day})"
        else:
            self._unlock_banner.add_css_class("tier-normal")
            headline = f"¡Nuevo Pokémon! Día {entry.streak_day}"

        sprite = self.service.catalog.load_sprite(
            entry.pokemon_name, shiny=entry.is_shiny
        )
        self._unlock_sprite.set_sprite(sprite, silhouette=False)
        self._unlock_headline.set_text(headline)

        shiny_suffix = " · ✨ Shiny" if entry.is_shiny else ""
        self._unlock_sub.set_text(
            f"#{entry.dex_number:03d} {entry.display_name}{shiny_suffix}"
        )
        self._unlock_banner.set_visible(True)

    # --- Rendering helpers ---

    @staticmethod
    def _clear_box(box: Gtk.Box) -> None:
        child = box.get_first_child()
        while child is not None:
            nxt = child.get_next_sibling()
            box.remove(child)
            child = nxt

    def _render_routines(self) -> None:
        self._clear_box(self._routine_list)

        if not self.service.has_any_active_routines():
            empty = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
            empty.add_css_class("empty-box")
            msg = Gtk.Label(
                label="Todavía no tenés una rutina de estudio cargada."
            )
            msg.add_css_class("muted-hint")
            msg.set_wrap(True)
            msg.set_xalign(0.0)

            starter_btn = Gtk.Button(label="Cargar rutina de estudio ejemplo")
            starter_btn.add_css_class("starter-btn")
            starter_btn.connect("clicked", self._on_seed_starter)

            empty.append(msg)
            empty.append(starter_btn)
            self._routine_list.append(empty)
            return

        items = self.service.list_routines_for_date(self._selected_date)
        if not items:
            lbl = Gtk.Label(label="Sin rutinas programadas para este día.")
            lbl.add_css_class("muted-hint")
            lbl.set_halign(Gtk.Align.START)
            self._routine_list.append(lbl)
            return

        for item in items:
            self._routine_list.append(self._make_routine_row(item))

    def _make_routine_row(self, item: RoutineItem) -> Gtk.Box:
        row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        row.add_css_class("item-row")

        check = Gtk.CheckButton()
        check.set_active(item.done)
        check.connect(
            "toggled",
            lambda _cb, rid=item.id: self._on_toggle_routine(rid),
        )

        title = Gtk.Label(label=item.title)
        title.add_css_class("item-title")
        if item.done:
            title.add_css_class("done")
        title.set_halign(Gtk.Align.START)
        title.set_hexpand(True)
        title.set_ellipsize(Pango.EllipsizeMode.END)

        row.append(check)
        row.append(title)

        if item.time_hint:
            t_lbl = Gtk.Label(label=item.time_hint)
            t_lbl.add_css_class("time-pill")
            row.append(t_lbl)

        del_btn = Gtk.Button(label="×")
        del_btn.add_css_class("row-delete-btn")
        del_btn.set_tooltip_text("Archivar rutina")
        del_btn.connect(
            "clicked",
            lambda _b, rid=item.id: self._on_archive_routine(rid),
        )
        row.append(del_btn)
        return row

    def _render_carryover(self, is_today: bool) -> None:
        if not is_today:
            self._carryover_box.set_visible(False)
            return
        pending = self.service.count_yesterday_pending_goals(self._today)
        if pending <= 0:
            self._carryover_box.set_visible(False)
            return
        word = "pendiente" if pending == 1 else "pendientes"
        self._carryover_lbl.set_text(f"{pending} {word} de ayer")
        self._carryover_box.set_visible(True)

    def _render_goals(self) -> None:
        self._clear_box(self._goals_list)
        goals = self.service.list_goals_for_date(self._selected_date)
        if not goals:
            lbl = Gtk.Label(label="Sin metas para este día.")
            lbl.add_css_class("muted-hint")
            lbl.set_halign(Gtk.Align.START)
            self._goals_list.append(lbl)
            return

        for goal in goals:
            self._goals_list.append(self._make_goal_row(goal))

    def _make_goal_row(self, goal: GoalItem) -> Gtk.Box:
        row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        row.add_css_class("item-row")

        check = Gtk.CheckButton()
        check.set_active(goal.done)
        check.connect(
            "toggled",
            lambda _cb, gid=goal.id: self._on_toggle_goal(gid),
        )

        title = Gtk.Label(label=goal.title)
        title.add_css_class("item-title")
        if goal.done:
            title.add_css_class("done")
        title.set_halign(Gtk.Align.START)
        title.set_hexpand(True)
        title.set_ellipsize(Pango.EllipsizeMode.END)

        del_btn = Gtk.Button(label="×")
        del_btn.add_css_class("row-delete-btn")
        del_btn.set_tooltip_text("Eliminar meta")
        del_btn.connect(
            "clicked",
            lambda _b, gid=goal.id: self._on_delete_goal(gid),
        )

        row.append(check)
        row.append(title)
        row.append(del_btn)
        return row

    # --- Event handlers ---

    def _on_open_pokedex_latest(self, _btn: Gtk.Button) -> None:
        latest = self.service.get_latest_pokedex_entry()
        if latest is not None:
            self._pokedex_view.select_day(latest.streak_day)
        self._switch_view("pokedex")

    def _on_view_celebration_pokemon(self, _btn: Gtk.Button) -> None:
        entry = self._celebration_entry
        self._celebration_entry = None
        if entry is not None:
            self._pokedex_view.select_day(entry.streak_day)
        self._switch_view("pokedex")
        self.refresh()

    def _on_dismiss_celebration(self, _btn: Gtk.Button) -> None:
        self._celebration_entry = None
        self._unlock_banner.set_visible(False)

    def _on_jump_today(self, _btn: Gtk.Button) -> None:
        self._selected_date = self._today
        self._calendar.set_month(self._today.year, self._today.month)
        self._switch_view("today")
        self.refresh()

    def _on_select_date(self, target: date) -> None:
        self._selected_date = target
        self.refresh()

    def _on_calendar_month_changed(self, _year: int, _month: int) -> None:
        self.refresh()

    def _on_toggle_routine_creator(self, _btn: Gtk.Button) -> None:
        visible = not self._creator_box.get_visible()
        self._creator_box.set_visible(visible)
        if visible:
            self._routine_title_entry.grab_focus()

    def _on_save_routine(self, _widget: Gtk.Widget) -> None:
        title = self._routine_title_entry.get_text().strip()
        if not title:
            return
        time_hint = self._routine_time_entry.get_text().strip()
        weekdays = [i for i, tb in enumerate(self._wd_toggles) if tb.get_active()]
        if not weekdays:
            weekdays = list(range(7))
        self.service.add_routine(title, time_hint=time_hint, weekdays=weekdays)
        self._routine_title_entry.set_text("")
        self._routine_time_entry.set_text("")
        for tb in self._wd_toggles:
            tb.set_active(True)
        self._creator_box.set_visible(False)
        self.refresh()

    def _on_seed_starter(self, _btn: Gtk.Button) -> None:
        self.service.seed_starter_routines()
        self.refresh()

    def _on_toggle_routine(self, routine_id: int) -> None:
        done = self.service.toggle_routine(routine_id, self._selected_date)
        if done:
            self._check_and_celebrate_unlocks()
        self.refresh()

    def _on_archive_routine(self, routine_id: int) -> None:
        self.service.archive_routine(routine_id)
        self.refresh()

    def _on_add_goal(self, _widget: Gtk.Widget) -> None:
        title = self._goal_entry.get_text().strip()
        if not title:
            return
        self.service.add_goal(title, self._selected_date)
        self._goal_entry.set_text("")
        self.refresh()

    def _on_toggle_goal(self, goal_id: int) -> None:
        done = self.service.toggle_goal(goal_id)
        if done:
            self._check_and_celebrate_unlocks()
        self.refresh()

    def _on_delete_goal(self, goal_id: int) -> None:
        self.service.delete_goal(goal_id)
        self.refresh()

    def _on_carry_over_goals(self, _btn: Gtk.Button) -> None:
        self.service.carry_over_yesterday_goals(self._today)
        self.refresh()
