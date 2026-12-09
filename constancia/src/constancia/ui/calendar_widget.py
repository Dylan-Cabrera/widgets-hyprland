"""Monthly mini-calendar widget with completion indicators."""

from __future__ import annotations

import calendar
from collections.abc import Callable
from datetime import date

import gi

gi.require_version("Gtk", "4.0")
from gi.repository import Gtk

from ..service import (
    SPANISH_WEEKDAYS_SHORT,
    DaySummary,
    format_spanish_month,
)


class CalendarWidget(Gtk.Box):
    """7-column Spanish monthly calendar with completion status dots."""

    def __init__(self, on_select_date: Callable[[date], None]) -> None:
        super().__init__(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        self._on_select_date = on_select_date
        today = date.today()
        self._year = today.year
        self._month = today.month
        self._selected = today
        self._today = today
        self._summaries: dict[date, DaySummary] = {}

        # Month navigation bar
        nav = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self._prev_btn = Gtk.Button(label="‹")
        self._prev_btn.add_css_class("icon-btn")
        self._prev_btn.connect("clicked", self._on_prev_month)

        self._month_label = Gtk.Label()
        self._month_label.add_css_class("calendar-month-label")
        self._month_label.set_hexpand(True)

        self._next_btn = Gtk.Button(label="›")
        self._next_btn.add_css_class("icon-btn")
        self._next_btn.connect("clicked", self._on_next_month)

        nav.append(self._prev_btn)
        nav.append(self._month_label)
        nav.append(self._next_btn)
        self.append(nav)

        # Weekday header row
        wd_grid = Gtk.Grid()
        wd_grid.set_column_homogeneous(True)
        wd_grid.set_column_spacing(2)
        for col, short_name in enumerate(SPANISH_WEEKDAYS_SHORT):
            lbl = Gtk.Label(label=short_name)
            lbl.add_css_class("calendar-wd-header")
            wd_grid.attach(lbl, col, 0, 1, 1)
        self.append(wd_grid)

        # Days grid
        self._grid = Gtk.Grid()
        self._grid.set_column_homogeneous(True)
        self._grid.set_row_homogeneous(True)
        self._grid.set_column_spacing(2)
        self._grid.set_row_spacing(2)
        self.append(self._grid)

        self._on_month_changed: Callable[[int, int], None] | None = None

    @property
    def year(self) -> int:
        return self._year

    @property
    def month(self) -> int:
        return self._month

    def set_month_changed_callback(self, cb: Callable[[int, int], None]) -> None:
        self._on_month_changed = cb

    def set_month(self, year: int, month: int) -> None:
        self._year = year
        self._month = month

    def update_view(
        self,
        selected: date,
        today: date,
        summaries: dict[date, DaySummary],
    ) -> None:
        self._selected = selected
        self._today = today
        self._summaries = summaries
        self._render()

    def _on_prev_month(self, _btn: Gtk.Button) -> None:
        if self._month == 1:
            self._year -= 1
            self._month = 12
        else:
            self._month -= 1
        if self._on_month_changed:
            self._on_month_changed(self._year, self._month)

    def _on_next_month(self, _btn: Gtk.Button) -> None:
        if self._month == 12:
            self._year += 1
            self._month = 1
        else:
            self._month += 1
        if self._on_month_changed:
            self._on_month_changed(self._year, self._month)

    def _clear_grid(self) -> None:
        child = self._grid.get_first_child()
        while child is not None:
            nxt = child.get_next_sibling()
            self._grid.remove(child)
            child = nxt

    def _render(self) -> None:
        self._month_label.set_text(format_spanish_month(self._year, self._month))
        self._clear_grid()

        first_weekday, num_days = calendar.monthrange(self._year, self._month)
        row = 0
        col = first_weekday

        for day_num in range(1, num_days + 1):
            d = date(self._year, self._month, day_num)
            summary = self._summaries.get(d)
            status = summary.status if summary else "none"

            btn = Gtk.Button()
            btn.add_css_class("cal-day-btn")
            if d == self._today:
                btn.add_css_class("is-today")
            if d == self._selected:
                btn.add_css_class("is-selected")

            cell_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
            cell_box.set_halign(Gtk.Align.CENTER)
            cell_box.set_valign(Gtk.Align.CENTER)

            num_lbl = Gtk.Label(label=str(day_num))
            dot = Gtk.Box()
            dot.set_halign(Gtk.Align.CENTER)
            dot.add_css_class("cal-dot")
            if status == "complete":
                dot.add_css_class("status-complete")
            elif status == "partial":
                dot.add_css_class("status-partial")

            cell_box.append(num_lbl)
            cell_box.append(dot)
            btn.set_child(cell_box)

            if summary and summary.items_total > 0:
                btn.set_tooltip_text(
                    f"{day_num}: {summary.done_total}/{summary.items_total} completadas"
                )

            btn.connect("clicked", lambda _b, target=d: self._on_select_date(target))
            self._grid.attach(btn, col, row, 1, 1)

            col += 1
            if col == 7:
                col = 0
                row += 1
