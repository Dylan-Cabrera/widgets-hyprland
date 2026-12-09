"""Tests for Constancia core domain service."""

from __future__ import annotations

import unittest
from datetime import date

from constancia.db import Database
from constancia.service import (
    StudyService,
    format_spanish_date,
    format_spanish_month,
)


class TestStudyService(unittest.TestCase):
    def setUp(self) -> None:
        self.db = Database(":memory:")
        self.svc = StudyService(self.db)

    def tearDown(self) -> None:
        self.db.close()

    def test_weekday_filtering_and_time_ordering(self) -> None:
        # 2026-12-09 is Wednesday (weekday == 2)
        wed = date(2026, 12, 9)
        sun = date(2026, 12, 13)

        self.svc.add_routine("Repaso libre", "", [0, 1, 2, 3, 4, 5, 6])
        self.svc.add_routine("Práctica tarde", "15:00", [2])
        self.svc.add_routine("Bloque mañana", "09:00", [0, 2, 4])
        self.svc.add_routine("Solo domingo", "11:00", [6])

        wed_items = self.svc.list_routines_for_date(wed)
        self.assertEqual(
            [r.title for r in wed_items],
            ["Bloque mañana", "Práctica tarde", "Repaso libre"],
        )

        sun_items = self.svc.list_routines_for_date(sun)
        self.assertEqual(
            [r.title for r in sun_items],
            ["Solo domingo", "Repaso libre"],
        )

    def test_validation_errors(self) -> None:
        with self.assertRaises(ValueError):
            self.svc.add_routine("   ")
        with self.assertRaises(ValueError):
            self.svc.add_routine("Algo", weekdays=[])
        with self.assertRaises(ValueError):
            self.svc.add_goal("   ", date(2026, 12, 9))

    def test_yesterday_carry_over(self) -> None:
        yesterday = date(2026, 12, 8)
        today = date(2026, 12, 9)

        g1 = self.svc.add_goal("Leer capítulo 1", yesterday)
        g2 = self.svc.add_goal("Hacer resumen", yesterday)
        self.svc.toggle_goal(g1)  # completed yesterday

        self.assertEqual(self.svc.count_yesterday_pending_goals(today), 1)
        moved = self.svc.carry_over_yesterday_goals(today)
        self.assertEqual(moved, 1)
        self.assertEqual(self.svc.count_yesterday_pending_goals(today), 0)

        yesterday_goals = self.svc.list_goals_for_date(yesterday)
        today_goals = self.svc.list_goals_for_date(today)
        self.assertEqual([g.id for g in yesterday_goals], [g1])
        self.assertEqual([g.id for g in today_goals], [g2])

    def test_streak_edge_cases(self) -> None:
        today = date(2026, 12, 9)
        rid = self.svc.add_routine("Estudio diario")

        # Empty -> 0
        self.assertEqual(self.svc.get_streak(today), 0)

        # Yesterday and day before active, today not yet -> streak stays alive (2)
        self.svc.toggle_routine(rid, date(2026, 12, 7))
        self.svc.toggle_routine(rid, date(2026, 12, 8))
        self.assertEqual(self.svc.get_streak(today), 2)

        # Completing a goal today increments streak to 3
        gid = self.svc.add_goal("Completar guía", today)
        self.svc.toggle_goal(gid)
        self.assertEqual(self.svc.get_streak(today), 3)

        # Gap breaks streak: 2026-12-05 is not contiguous with 2026-12-07
        self.svc.toggle_routine(rid, date(2026, 12, 5))
        self.assertEqual(self.svc.get_streak(today), 3)

        # If neither today nor yesterday has activity -> 0
        self.assertEqual(self.svc.get_streak(date(2026, 12, 11)), 0)

    def test_month_summary_and_archived_history(self) -> None:
        r1 = self.svc.add_routine("R1", "09:00", [0, 1, 2, 3, 4, 5, 6])
        r2 = self.svc.add_routine("R2", "18:00", [0, 1, 2, 3, 4, 5, 6])

        # Day 1: partial (1 of 2)
        self.svc.toggle_routine(r1, date(2026, 12, 1))
        # Day 2: complete (2 of 2)
        self.svc.toggle_routine(r1, date(2026, 12, 2))
        self.svc.toggle_routine(r2, date(2026, 12, 2))
        # Archive r2; Day 2 still has historical logs and remains complete
        self.svc.archive_routine(r2)

        # Day 3: goal only, pending -> none
        g3 = self.svc.add_goal("Meta día 3", date(2026, 12, 3))
        # Day 4: r1 done + goal done -> complete
        self.svc.toggle_routine(r1, date(2026, 12, 4))
        g4 = self.svc.add_goal("Meta día 4", date(2026, 12, 4))
        self.svc.toggle_goal(g4)

        summary = self.svc.get_month_summary(2026, 12)
        self.assertEqual(summary[date(2026, 12, 1)].status, "complete")
        self.assertEqual(summary[date(2026, 12, 2)].status, "complete")
        self.assertEqual(summary[date(2026, 12, 2)].routines_done, 2)
        self.assertEqual(summary[date(2026, 12, 3)].status, "none")
        self.assertEqual(summary[date(2026, 12, 4)].status, "complete")
        self.assertEqual(summary[date(2026, 12, 5)].status, "none")

        # Mark g3 done -> Day 3 becomes partial (1 goal done, 1 routine pending)
        self.svc.toggle_goal(g3)
        summary2 = self.svc.get_month_summary(2026, 12)
        self.assertEqual(summary2[date(2026, 12, 3)].status, "partial")

    def test_seed_starter_routines(self) -> None:
        self.assertFalse(self.svc.has_any_active_routines())
        ids = self.svc.seed_starter_routines()
        self.assertEqual(len(ids), 3)
        self.assertTrue(self.svc.has_any_active_routines())

    def test_spanish_formatting(self) -> None:
        self.assertEqual(format_spanish_date(date(2026, 12, 9)), "Miércoles 9 dic")
        self.assertEqual(format_spanish_month(2026, 12), "Diciembre 2026")


if __name__ == "__main__":
    unittest.main()
