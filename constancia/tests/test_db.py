"""Tests for SQLite schema and persistence layer (routines, goals, Pokédex)."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from constancia.db import Database


class TestDatabase(unittest.TestCase):
    def test_schema_and_persistence_across_reopen(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            db_path = Path(tmpdir) / "nested" / "constancia.db"
            with Database(db_path) as db:
                rid = db.insert_routine("Estudiar Rust", "09:00", "0,1,2,3,4")
                db.set_routine_log(rid, "2026-12-09", True)
                gid = db.insert_goal("Terminar capítulo 4", "2026-12-09")
                db.toggle_goal(gid)
                inserted = db.insert_pokedex_unlock(
                    streak_day=1,
                    pokemon_name="pikachu",
                    dex_number=25,
                    tier="normal",
                    is_shiny=False,
                    unlocked_date_iso="2026-12-09",
                )
                self.assertTrue(inserted)

            with Database(db_path) as db:
                routines = db.fetch_active_routines()
                self.assertEqual(len(routines), 1)
                self.assertEqual(routines[0]["title"], "Estudiar Rust")
                self.assertTrue(db.is_routine_done(rid, "2026-12-09"))
                goals = db.fetch_goals_for_date("2026-12-09")
                self.assertEqual(len(goals), 1)
                self.assertEqual(goals[0]["done"], 1)
                self.assertIsNotNone(goals[0]["completed_at"])
                unlocks = db.fetch_pokedex_unlocks()
                self.assertEqual(len(unlocks), 1)
                self.assertEqual(unlocks[0]["pokemon_name"], "pikachu")
                self.assertEqual(unlocks[0]["dex_number"], 25)

    def test_pokedex_unlock_idempotent_per_streak_day(self) -> None:
        with Database(":memory:") as db:
            first = db.insert_pokedex_unlock(
                streak_day=7,
                pokemon_name="dragonite",
                dex_number=149,
                tier="semi_legendary",
                is_shiny=True,
                unlocked_date_iso="2026-12-09",
            )
            second = db.insert_pokedex_unlock(
                streak_day=7,
                pokemon_name="garchomp",
                dex_number=445,
                tier="semi_legendary",
                is_shiny=False,
                unlocked_date_iso="2026-12-10",
            )
            self.assertTrue(first)
            self.assertFalse(second)
            row = db.fetch_pokedex_unlock_by_day(7)
            self.assertIsNotNone(row)
            self.assertEqual(row["pokemon_name"], "dragonite")
            self.assertEqual(row["is_shiny"], 1)
            self.assertEqual(db.fetch_unlocked_pokemon_names(), {"dragonite"})

    def test_soft_delete_preserves_routine_logs(self) -> None:
        with Database(":memory:") as db:
            rid = db.insert_routine("Lectura técnica", "20:00", "0,1,2,3,4,5,6")
            db.set_routine_log(rid, "2026-12-08", True)
            db.archive_routine(rid)

            self.assertEqual(db.fetch_active_routines(), [])
            self.assertIn(rid, db.fetch_routine_logs_for_date("2026-12-08"))
            self.assertIn("2026-12-08", db.fetch_active_dates_up_to("2026-12-09"))

    def test_toggle_goal_and_delete(self) -> None:
        with Database(":memory:") as db:
            gid = db.insert_goal("Resolver 3 ejercicios", "2026-12-09")
            self.assertTrue(db.toggle_goal(gid))
            self.assertFalse(db.toggle_goal(gid))
            db.delete_goal(gid)
            self.assertEqual(db.fetch_goals_for_date("2026-12-09"), [])

    def test_toggle_missing_goal_raises(self) -> None:
        with Database(":memory:") as db:
            with self.assertRaises(KeyError):
                db.toggle_goal(9999)


if __name__ == "__main__":
    unittest.main()
