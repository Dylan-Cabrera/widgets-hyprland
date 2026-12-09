"""SQLite persistence layer for Constancia (routines, goals, and Pokédex unlocks)."""

from __future__ import annotations

import os
import sqlite3
from datetime import datetime
from pathlib import Path

DEFAULT_DB_PATH = Path.home() / ".local" / "share" / "constancia" / "constancia.db"

SCHEMA_SQL = """
CREATE TABLE IF NOT EXISTS routines (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    title TEXT NOT NULL,
    time_hint TEXT NOT NULL DEFAULT '',
    weekdays TEXT NOT NULL DEFAULT '0,1,2,3,4,5,6',
    sort_order INTEGER NOT NULL DEFAULT 0,
    archived INTEGER NOT NULL DEFAULT 0,
    created_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS routine_logs (
    routine_id INTEGER NOT NULL,
    log_date TEXT NOT NULL,
    completed_at TEXT NOT NULL,
    PRIMARY KEY (routine_id, log_date),
    FOREIGN KEY (routine_id) REFERENCES routines(id)
);

CREATE TABLE IF NOT EXISTS goals (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    title TEXT NOT NULL,
    target_date TEXT NOT NULL,
    done INTEGER NOT NULL DEFAULT 0,
    completed_at TEXT,
    created_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS pokedex_unlocks (
    streak_day INTEGER PRIMARY KEY,
    pokemon_name TEXT NOT NULL,
    dex_number INTEGER NOT NULL,
    tier TEXT NOT NULL CHECK (tier IN ('normal', 'semi_legendary', 'legendary')),
    is_shiny INTEGER NOT NULL DEFAULT 0,
    unlocked_date TEXT NOT NULL,
    unlocked_at TEXT NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_routine_logs_date ON routine_logs (log_date);
CREATE INDEX IF NOT EXISTS idx_goals_target_date ON goals (target_date);
"""


def resolve_db_path(path: str | Path | None = None) -> Path | str:
    """Resolve the database path from explicit argument, env var, or default."""
    if path is not None:
        if str(path) == ":memory:":
            return ":memory:"
        return Path(path).expanduser()
    env_path = os.environ.get("CONSTANCIA_DB")
    if env_path:
        if env_path == ":memory:":
            return ":memory:"
        return Path(env_path).expanduser()
    return DEFAULT_DB_PATH


def _now_iso() -> str:
    return datetime.now().isoformat(timespec="seconds")


class Database:
    """Thin wrapper around SQLite for Constancia tables."""

    def __init__(self, path: str | Path | None = None) -> None:
        resolved = resolve_db_path(path)
        self.path = resolved
        if isinstance(resolved, Path):
            resolved.parent.mkdir(parents=True, exist_ok=True)
        self.conn = sqlite3.connect(str(resolved))
        self.conn.row_factory = sqlite3.Row
        self.conn.execute("PRAGMA foreign_keys = ON")
        if resolved != ":memory:":
            self.conn.execute("PRAGMA journal_mode = WAL")
        self.init_schema()

    def init_schema(self) -> None:
        with self.conn:
            self.conn.executescript(SCHEMA_SQL)

    def close(self) -> None:
        self.conn.close()

    def __enter__(self) -> Database:
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    # --- Routines ---

    def insert_routine(
        self,
        title: str,
        time_hint: str = "",
        weekdays: str = "0,1,2,3,4,5,6",
        sort_order: int | None = None,
    ) -> int:
        if sort_order is None:
            row = self.conn.execute(
                "SELECT COALESCE(MAX(sort_order), -1) + 1 AS next_order FROM routines"
            ).fetchone()
            sort_order = int(row["next_order"])
        with self.conn:
            cur = self.conn.execute(
                """
                INSERT INTO routines (title, time_hint, weekdays, sort_order, archived, created_at)
                VALUES (?, ?, ?, ?, 0, ?)
                """,
                (title, time_hint, weekdays, sort_order, _now_iso()),
            )
            return int(cur.lastrowid)

    def fetch_active_routines(self) -> list[sqlite3.Row]:
        return list(
            self.conn.execute(
                """
                SELECT id, title, time_hint, weekdays, sort_order, archived, created_at
                FROM routines
                WHERE archived = 0
                ORDER BY sort_order ASC, id ASC
                """
            ).fetchall()
        )

    def archive_routine(self, routine_id: int) -> None:
        with self.conn:
            self.conn.execute(
                "UPDATE routines SET archived = 1 WHERE id = ?",
                (routine_id,),
            )

    def fetch_routine_logs_for_date(self, date_iso: str) -> set[int]:
        rows = self.conn.execute(
            "SELECT routine_id FROM routine_logs WHERE log_date = ?",
            (date_iso,),
        ).fetchall()
        return {int(r["routine_id"]) for r in rows}

    def fetch_routine_logs_in_range(
        self, start_iso: str, end_iso: str
    ) -> dict[str, set[int]]:
        rows = self.conn.execute(
            """
            SELECT log_date, routine_id
            FROM routine_logs
            WHERE log_date >= ? AND log_date <= ?
            """,
            (start_iso, end_iso),
        ).fetchall()
        result: dict[str, set[int]] = {}
        for r in rows:
            result.setdefault(str(r["log_date"]), set()).add(int(r["routine_id"]))
        return result

    def set_routine_log(self, routine_id: int, date_iso: str, done: bool) -> None:
        with self.conn:
            if done:
                self.conn.execute(
                    """
                    INSERT OR IGNORE INTO routine_logs (routine_id, log_date, completed_at)
                    VALUES (?, ?, ?)
                    """,
                    (routine_id, date_iso, _now_iso()),
                )
            else:
                self.conn.execute(
                    "DELETE FROM routine_logs WHERE routine_id = ? AND log_date = ?",
                    (routine_id, date_iso),
                )

    def is_routine_done(self, routine_id: int, date_iso: str) -> bool:
        row = self.conn.execute(
            "SELECT 1 FROM routine_logs WHERE routine_id = ? AND log_date = ?",
            (routine_id, date_iso),
        ).fetchone()
        return row is not None

    # --- Goals ---

    def insert_goal(self, title: str, target_date_iso: str) -> int:
        with self.conn:
            cur = self.conn.execute(
                """
                INSERT INTO goals (title, target_date, done, completed_at, created_at)
                VALUES (?, ?, 0, NULL, ?)
                """,
                (title, target_date_iso, _now_iso()),
            )
            return int(cur.lastrowid)

    def fetch_goals_for_date(self, date_iso: str) -> list[sqlite3.Row]:
        return list(
            self.conn.execute(
                """
                SELECT id, title, target_date, done, completed_at, created_at
                FROM goals
                WHERE target_date = ?
                ORDER BY done ASC, id ASC
                """,
                (date_iso,),
            ).fetchall()
        )

    def fetch_goals_in_range(
        self, start_iso: str, end_iso: str
    ) -> dict[str, tuple[int, int]]:
        """Return {date_iso: (done_count, total_count)} for goals in range."""
        rows = self.conn.execute(
            """
            SELECT target_date,
                   SUM(CASE WHEN done = 1 THEN 1 ELSE 0 END) AS done_count,
                   COUNT(*) AS total_count
            FROM goals
            WHERE target_date >= ? AND target_date <= ?
            GROUP BY target_date
            """,
            (start_iso, end_iso),
        ).fetchall()
        return {
            str(r["target_date"]): (int(r["done_count"] or 0), int(r["total_count"]))
            for r in rows
        }

    def toggle_goal(self, goal_id: int) -> bool:
        row = self.conn.execute(
            "SELECT done FROM goals WHERE id = ?",
            (goal_id,),
        ).fetchone()
        if row is None:
            raise KeyError(f"Goal {goal_id} not found")
        new_done = 0 if int(row["done"]) else 1
        completed_at = _now_iso() if new_done else None
        with self.conn:
            self.conn.execute(
                "UPDATE goals SET done = ?, completed_at = ? WHERE id = ?",
                (new_done, completed_at, goal_id),
            )
        return bool(new_done)

    def delete_goal(self, goal_id: int) -> None:
        with self.conn:
            self.conn.execute("DELETE FROM goals WHERE id = ?", (goal_id,))

    def count_pending_goals_for_date(self, date_iso: str) -> int:
        row = self.conn.execute(
            "SELECT COUNT(*) AS cnt FROM goals WHERE target_date = ? AND done = 0",
            (date_iso,),
        ).fetchone()
        return int(row["cnt"])

    def move_pending_goals(self, from_date_iso: str, to_date_iso: str) -> int:
        with self.conn:
            cur = self.conn.execute(
                """
                UPDATE goals
                SET target_date = ?
                WHERE target_date = ? AND done = 0
                """,
                (to_date_iso, from_date_iso),
            )
            return int(cur.rowcount)

    # --- Activity / Streak ---

    def fetch_active_dates_up_to(self, end_iso: str) -> set[str]:
        """Return all ISO date strings <= end_iso with >=1 completed routine or goal."""
        rows = self.conn.execute(
            """
            SELECT log_date AS d FROM routine_logs WHERE log_date <= ?
            UNION
            SELECT target_date AS d FROM goals WHERE done = 1 AND target_date <= ?
            """,
            (end_iso, end_iso),
        ).fetchall()
        return {str(r["d"]) for r in rows}

    # --- Pokédex Unlocks ---

    def insert_pokedex_unlock(
        self,
        streak_day: int,
        pokemon_name: str,
        dex_number: int,
        tier: str,
        is_shiny: bool,
        unlocked_date_iso: str,
    ) -> bool:
        """Insert a Pokédex unlock for streak_day. Returns True if newly inserted."""
        with self.conn:
            cur = self.conn.execute(
                """
                INSERT OR IGNORE INTO pokedex_unlocks (
                    streak_day, pokemon_name, dex_number, tier,
                    is_shiny, unlocked_date, unlocked_at
                )
                VALUES (?, ?, ?, ?, ?, ?, ?)
                """,
                (
                    streak_day,
                    pokemon_name,
                    dex_number,
                    tier,
                    1 if is_shiny else 0,
                    unlocked_date_iso,
                    _now_iso(),
                ),
            )
            return cur.rowcount > 0

    def fetch_pokedex_unlocks(self) -> list[sqlite3.Row]:
        return list(
            self.conn.execute(
                """
                SELECT streak_day, pokemon_name, dex_number, tier,
                       is_shiny, unlocked_date, unlocked_at
                FROM pokedex_unlocks
                ORDER BY streak_day ASC
                """
            ).fetchall()
        )

    def fetch_pokedex_unlock_by_day(self, streak_day: int) -> sqlite3.Row | None:
        return self.conn.execute(
            """
            SELECT streak_day, pokemon_name, dex_number, tier,
                   is_shiny, unlocked_date, unlocked_at
            FROM pokedex_unlocks
            WHERE streak_day = ?
            """,
            (streak_day,),
        ).fetchone()

    def fetch_unlocked_pokemon_names(self) -> set[str]:
        rows = self.conn.execute(
            "SELECT pokemon_name FROM pokedex_unlocks"
        ).fetchall()
        return {str(r["pokemon_name"]) for r in rows}
