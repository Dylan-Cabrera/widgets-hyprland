"""Domain logic for Constancia: routines, goals, calendar stats, streaks, and Pokédex."""

from __future__ import annotations

import calendar
import random
from collections.abc import Iterable
from dataclasses import dataclass
from datetime import date, timedelta

from .db import Database
from .pokemon import (
    TIER_LEGENDARY,
    TIER_NORMAL,
    TIER_SEMI_LEGENDARY,
    PokemonCatalog,
    format_pokemon_display_name,
)

ALL_WEEKDAYS: tuple[int, ...] = (0, 1, 2, 3, 4, 5, 6)

SHINY_ODDS_NORMAL = 64  # 1 in 64 on normal days
SHINY_ODDS_WEEKLY = 16  # 1 in 16 on weekly milestones

SPANISH_WEEKDAYS_FULL = (
    "Lunes",
    "Martes",
    "Miércoles",
    "Jueves",
    "Viernes",
    "Sábado",
    "Domingo",
)

SPANISH_WEEKDAYS_SHORT = ("L", "M", "X", "J", "V", "S", "D")

SPANISH_MONTHS_SHORT = (
    "",
    "ene",
    "feb",
    "mar",
    "abr",
    "may",
    "jun",
    "jul",
    "ago",
    "sep",
    "oct",
    "nov",
    "dic",
)

SPANISH_MONTHS_FULL = (
    "",
    "Enero",
    "Febrero",
    "Marzo",
    "Abril",
    "Mayo",
    "Junio",
    "Julio",
    "Agosto",
    "Septiembre",
    "Octubre",
    "Noviembre",
    "Diciembre",
)

STARTER_ROUTINES: tuple[tuple[str, str, tuple[int, ...]], ...] = (
    ("Bloque de estudio enfocado (45 min)", "09:00", (0, 1, 2, 3, 4, 5)),
    ("Práctica y ejercicios", "15:00", (0, 1, 2, 3, 4)),
    ("Repaso y notas del día (15 min)", "20:00", ALL_WEEKDAYS),
)


def parse_weekdays(raw: str) -> tuple[int, ...]:
    """Parse a comma-separated weekday string into a sorted unique tuple of 0..6."""
    result: set[int] = set()
    for part in raw.split(","):
        part = part.strip()
        if not part:
            continue
        day = int(part)
        if 0 <= day <= 6:
            result.add(day)
    return tuple(sorted(result))


def format_weekdays(weekdays: Iterable[int]) -> str:
    cleaned = sorted({int(d) for d in weekdays if 0 <= int(d) <= 6})
    if not cleaned:
        raise ValueError("Debe seleccionar al menos un día de la semana.")
    return ",".join(str(d) for d in cleaned)


def format_spanish_date(day: date) -> str:
    """Format e.g. 'Miércoles 9 dic'."""
    wd = SPANISH_WEEKDAYS_FULL[day.weekday()]
    month = SPANISH_MONTHS_SHORT[day.month]
    return f"{wd} {day.day} {month}"


def format_spanish_month(year: int, month: int) -> str:
    """Format e.g. 'Diciembre 2026'."""
    return f"{SPANISH_MONTHS_FULL[month]} {year}"


def tier_for_streak_day(streak_day: int) -> str:
    """Return the reward tier for a given 1-based streak day.

    - Every 7th day is a weekly milestone:
      - Odd weeks (7, 21, 35, ...): semi_legendary
      - Even weeks (14, 28, 42, ...): legendary
    - All other days: normal
    """
    if streak_day > 0 and streak_day % 7 == 0:
        week_num = streak_day // 7
        return TIER_SEMI_LEGENDARY if (week_num % 2 == 1) else TIER_LEGENDARY
    return TIER_NORMAL


@dataclass(frozen=True)
class RoutineItem:
    id: int
    title: str
    time_hint: str
    weekdays: tuple[int, ...]
    sort_order: int
    archived: bool
    done: bool = False


@dataclass(frozen=True)
class GoalItem:
    id: int
    title: str
    target_date: date
    done: bool


@dataclass(frozen=True)
class DaySummary:
    day: date
    routines_done: int
    routines_total: int
    goals_done: int
    goals_total: int
    status: str  # "none" | "partial" | "complete"

    @property
    def done_total(self) -> int:
        return self.routines_done + self.goals_done

    @property
    def items_total(self) -> int:
        return self.routines_total + self.goals_total


@dataclass(frozen=True)
class PokedexEntry:
    streak_day: int
    pokemon_name: str
    display_name: str
    dex_number: int
    tier: str  # "normal" | "semi_legendary" | "legendary"
    is_shiny: bool
    unlocked_date: date

    @property
    def is_weekly_milestone(self) -> bool:
        return self.streak_day % 7 == 0


@dataclass(frozen=True)
class WeeklyMilestoneStatus:
    current_streak: int
    week_number: int  # 1-based upcoming (or just-completed) week
    days_into_week: int  # 0..7
    days_remaining: int  # 0..7 (0 if just hit milestone today or 7 if at 0)
    next_milestone_day: int  # 7, 14, 21, ...
    next_tier: str  # "semi_legendary" | "legendary"


@dataclass(frozen=True)
class PokedexStats:
    total_unlocked: int
    max_streak_day: int
    semi_legendary_count: int
    legendary_count: int
    shiny_count: int


def _compute_status(done: int, total: int) -> str:
    if done <= 0:
        return "none"
    if total > 0 and done >= total:
        return "complete"
    return "partial"


class StudyService:
    """Application service coordinating routines, goals, streaks, and Pokédex rewards."""

    def __init__(
        self,
        db: Database,
        catalog: PokemonCatalog | None = None,
        rng: random.Random | None = None,
    ) -> None:
        self.db = db
        self.catalog = catalog if catalog is not None else PokemonCatalog()
        self._rng = rng if rng is not None else random.Random()

    # --- Routines ---

    def has_any_active_routines(self) -> bool:
        return len(self.db.fetch_active_routines()) > 0

    def list_routines_for_date(self, day: date) -> list[RoutineItem]:
        weekday = day.weekday()
        completed_ids = self.db.fetch_routine_logs_for_date(day.isoformat())
        items: list[RoutineItem] = []
        for row in self.db.fetch_active_routines():
            wds = parse_weekdays(str(row["weekdays"]))
            if weekday not in wds:
                continue
            rid = int(row["id"])
            items.append(
                RoutineItem(
                    id=rid,
                    title=str(row["title"]),
                    time_hint=str(row["time_hint"]),
                    weekdays=wds,
                    sort_order=int(row["sort_order"]),
                    archived=bool(row["archived"]),
                    done=rid in completed_ids,
                )
            )
        items.sort(key=lambda r: (r.time_hint == "", r.time_hint, r.sort_order, r.id))
        return items

    def add_routine(
        self,
        title: str,
        time_hint: str = "",
        weekdays: Iterable[int] | None = None,
    ) -> int:
        cleaned_title = title.strip()
        if not cleaned_title:
            raise ValueError("El título de la rutina no puede estar vacío.")
        cleaned_time = time_hint.strip()
        wd_str = format_weekdays(ALL_WEEKDAYS if weekdays is None else weekdays)
        return self.db.insert_routine(
            title=cleaned_title,
            time_hint=cleaned_time,
            weekdays=wd_str,
        )

    def toggle_routine(self, routine_id: int, day: date) -> bool:
        date_iso = day.isoformat()
        currently_done = self.db.is_routine_done(routine_id, date_iso)
        new_state = not currently_done
        self.db.set_routine_log(routine_id, date_iso, new_state)
        return new_state

    def archive_routine(self, routine_id: int) -> None:
        self.db.archive_routine(routine_id)

    def seed_starter_routines(self) -> list[int]:
        created_ids: list[int] = []
        for title, time_hint, weekdays in STARTER_ROUTINES:
            created_ids.append(self.add_routine(title, time_hint, weekdays))
        return created_ids

    # --- Goals ---

    def list_goals_for_date(self, day: date) -> list[GoalItem]:
        rows = self.db.fetch_goals_for_date(day.isoformat())
        return [
            GoalItem(
                id=int(r["id"]),
                title=str(r["title"]),
                target_date=date.fromisoformat(str(r["target_date"])),
                done=bool(r["done"]),
            )
            for r in rows
        ]

    def add_goal(self, title: str, target_date: date) -> int:
        cleaned_title = title.strip()
        if not cleaned_title:
            raise ValueError("La meta no puede estar vacía.")
        return self.db.insert_goal(cleaned_title, target_date.isoformat())

    def toggle_goal(self, goal_id: int) -> bool:
        return self.db.toggle_goal(goal_id)

    def delete_goal(self, goal_id: int) -> None:
        self.db.delete_goal(goal_id)

    def count_yesterday_pending_goals(self, today: date | None = None) -> int:
        ref = today or date.today()
        yesterday = ref - timedelta(days=1)
        return self.db.count_pending_goals_for_date(yesterday.isoformat())

    def carry_over_yesterday_goals(self, today: date | None = None) -> int:
        ref = today or date.today()
        yesterday = ref - timedelta(days=1)
        return self.db.move_pending_goals(yesterday.isoformat(), ref.isoformat())

    # --- Progress, Calendar & Streak ---

    def get_day_progress(self, day: date) -> tuple[int, int]:
        """Return (done_count, total_count) for the given date."""
        date_iso = day.isoformat()
        active_routines = self.list_routines_for_date(day)
        active_ids = {r.id for r in active_routines}
        logged_ids = self.db.fetch_routine_logs_for_date(date_iso)

        routines_done = len(logged_ids)
        routines_total = len(active_ids | logged_ids)

        goals = self.list_goals_for_date(day)
        goals_done = sum(1 for g in goals if g.done)
        goals_total = len(goals)

        return (routines_done + goals_done, routines_total + goals_total)

    def get_month_summary(self, year: int, month: int) -> dict[date, DaySummary]:
        """Compute completion summary for every day in the given year/month."""
        _, num_days = calendar.monthrange(year, month)
        start = date(year, month, 1)
        end = date(year, month, num_days)

        active_rows = self.db.fetch_active_routines()
        active_by_weekday: dict[int, set[int]] = {wd: set() for wd in range(7)}
        for row in active_rows:
            rid = int(row["id"])
            for wd in parse_weekdays(str(row["weekdays"])):
                active_by_weekday[wd].add(rid)

        logs_by_date = self.db.fetch_routine_logs_in_range(
            start.isoformat(), end.isoformat()
        )
        goals_by_date = self.db.fetch_goals_in_range(
            start.isoformat(), end.isoformat()
        )

        summaries: dict[date, DaySummary] = {}
        for day_num in range(1, num_days + 1):
            d = date(year, month, day_num)
            d_iso = d.isoformat()
            scheduled_ids = active_by_weekday[d.weekday()]
            logged_ids = logs_by_date.get(d_iso, set())

            routines_done = len(logged_ids)
            routines_total = len(scheduled_ids | logged_ids)
            goals_done, goals_total = goals_by_date.get(d_iso, (0, 0))

            done_total = routines_done + goals_done
            items_total = routines_total + goals_total
            summaries[d] = DaySummary(
                day=d,
                routines_done=routines_done,
                routines_total=routines_total,
                goals_done=goals_done,
                goals_total=goals_total,
                status=_compute_status(done_total, items_total),
            )
        return summaries

    def get_streak(self, today: date | None = None) -> int:
        """Count consecutive days with >=1 completed routine or goal.

        If today has no completions yet, the streak stays alive as long as
        yesterday had at least one completion.
        """
        ref = today or date.today()
        active_dates = self.db.fetch_active_dates_up_to(ref.isoformat())

        if ref.isoformat() in active_dates:
            cursor = ref
        elif (ref - timedelta(days=1)).isoformat() in active_dates:
            cursor = ref - timedelta(days=1)
        else:
            return 0

        streak = 0
        while cursor.isoformat() in active_dates:
            streak += 1
            cursor -= timedelta(days=1)
        return streak

    # --- Pokédex Streak Rewards ---

    def _row_to_pokedex_entry(self, row) -> PokedexEntry:
        slug = str(row["pokemon_name"])
        sp = self.catalog.get_species(slug)
        display_name = (
            sp.display_name if sp is not None else format_pokemon_display_name(slug)
        )
        return PokedexEntry(
            streak_day=int(row["streak_day"]),
            pokemon_name=slug,
            display_name=display_name,
            dex_number=int(row["dex_number"]),
            tier=str(row["tier"]),
            is_shiny=bool(row["is_shiny"]),
            unlocked_date=date.fromisoformat(str(row["unlocked_date"])),
        )

    def list_pokedex_entries(self) -> list[PokedexEntry]:
        return [
            self._row_to_pokedex_entry(row)
            for row in self.db.fetch_pokedex_unlocks()
        ]

    def get_pokedex_entry(self, streak_day: int) -> PokedexEntry | None:
        row = self.db.fetch_pokedex_unlock_by_day(streak_day)
        return self._row_to_pokedex_entry(row) if row is not None else None

    def get_latest_pokedex_entry(self) -> PokedexEntry | None:
        entries = self.list_pokedex_entries()
        return entries[-1] if entries else None

    def get_pokedex_stats(self) -> PokedexStats:
        entries = self.list_pokedex_entries()
        return PokedexStats(
            total_unlocked=len(entries),
            max_streak_day=entries[-1].streak_day if entries else 0,
            semi_legendary_count=sum(
                1 for e in entries if e.tier == TIER_SEMI_LEGENDARY
            ),
            legendary_count=sum(1 for e in entries if e.tier == TIER_LEGENDARY),
            shiny_count=sum(1 for e in entries if e.is_shiny),
        )

    def get_weekly_milestone_status(
        self, today: date | None = None
    ) -> WeeklyMilestoneStatus:
        streak = self.get_streak(today)
        if streak == 0:
            return WeeklyMilestoneStatus(
                current_streak=0,
                week_number=1,
                days_into_week=0,
                days_remaining=7,
                next_milestone_day=7,
                next_tier=tier_for_streak_day(7),
            )

        rem = streak % 7
        if rem == 0:
            next_milestone_day = streak + 7
            week_number = next_milestone_day // 7
            return WeeklyMilestoneStatus(
                current_streak=streak,
                week_number=week_number,
                days_into_week=7,
                days_remaining=7,
                next_milestone_day=next_milestone_day,
                next_tier=tier_for_streak_day(next_milestone_day),
            )

        next_milestone_day = ((streak // 7) + 1) * 7
        week_number = next_milestone_day // 7
        return WeeklyMilestoneStatus(
            current_streak=streak,
            week_number=week_number,
            days_into_week=rem,
            days_remaining=7 - rem,
            next_milestone_day=next_milestone_day,
            next_tier=tier_for_streak_day(next_milestone_day),
        )

    def evaluate_streak_unlocks(
        self, today: date | None = None
    ) -> list[PokedexEntry]:
        """Unlock any missing Pokédex entries for streak days 1..current_streak.

        Unlocks are permanent and keyed by streak_day. Returns newly unlocked
        entries in ascending streak_day order.
        """
        ref = today or date.today()
        current_streak = self.get_streak(ref)
        if current_streak <= 0:
            return []

        existing_rows = self.db.fetch_pokedex_unlocks()
        existing_days = {int(r["streak_day"]) for r in existing_rows}
        used_names = {str(r["pokemon_name"]) for r in existing_rows}

        newly_unlocked: list[PokedexEntry] = []
        for streak_day in range(1, current_streak + 1):
            if streak_day in existing_days:
                continue

            tier = tier_for_streak_day(streak_day)
            pool = self.catalog.get_pool(tier)
            if not pool:
                pool = self.catalog.get_pool(TIER_NORMAL)
            if not pool:
                continue

            available = [sp for sp in pool if sp.name not in used_names]
            pool_exhausted = len(available) == 0
            candidates = pool if pool_exhausted else available
            chosen = self._rng.choice(candidates)

            is_weekly = streak_day % 7 == 0
            shiny_denom = SHINY_ODDS_WEEKLY if is_weekly else SHINY_ODDS_NORMAL
            if pool_exhausted:
                shiny_denom = max(4, shiny_denom // 2)
            is_shiny = self._rng.randrange(shiny_denom) == 0

            inserted = self.db.insert_pokedex_unlock(
                streak_day=streak_day,
                pokemon_name=chosen.name,
                dex_number=chosen.dex_number,
                tier=tier,
                is_shiny=is_shiny,
                unlocked_date_iso=ref.isoformat(),
            )
            if inserted:
                used_names.add(chosen.name)
                existing_days.add(streak_day)
                newly_unlocked.append(
                    PokedexEntry(
                        streak_day=streak_day,
                        pokemon_name=chosen.name,
                        display_name=chosen.display_name,
                        dex_number=chosen.dex_number,
                        tier=tier,
                        is_shiny=is_shiny,
                        unlocked_date=ref,
                    )
                )

        return newly_unlocked
