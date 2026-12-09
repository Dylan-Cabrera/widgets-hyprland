"""Tests for Pokédex streak-reward mechanics in StudyService."""

from __future__ import annotations

import random
import unittest
from datetime import date, timedelta

from constancia.db import Database
from constancia.pokemon import (
    TIER_LEGENDARY,
    TIER_NORMAL,
    TIER_SEMI_LEGENDARY,
    PokemonCatalog,
)
from constancia.service import StudyService, tier_for_streak_day


class _AlwaysZeroRng(random.Random):
    """Deterministic RNG that always rolls 0 (triggers shiny)."""

    def randrange(self, *args, **kwargs):
        return 0

    def choice(self, seq):
        return seq[0]


class TestPokedexService(unittest.TestCase):
    def setUp(self) -> None:
        self.db = Database(":memory:")
        self.catalog = PokemonCatalog()
        self.svc = StudyService(self.db, catalog=self.catalog, rng=random.Random(42))

    def tearDown(self) -> None:
        self.db.close()

    def test_tier_schedule(self) -> None:
        self.assertEqual(tier_for_streak_day(1), TIER_NORMAL)
        self.assertEqual(tier_for_streak_day(6), TIER_NORMAL)
        self.assertEqual(tier_for_streak_day(7), TIER_SEMI_LEGENDARY)
        self.assertEqual(tier_for_streak_day(13), TIER_NORMAL)
        self.assertEqual(tier_for_streak_day(14), TIER_LEGENDARY)
        self.assertEqual(tier_for_streak_day(21), TIER_SEMI_LEGENDARY)
        self.assertEqual(tier_for_streak_day(28), TIER_LEGENDARY)

    def test_fourteen_day_streak_unlocks_milestones_without_duplicates(self) -> None:
        rid = self.svc.add_routine("Estudiar")
        start = date(2026, 12, 1)

        for offset in range(14):
            d = start + timedelta(days=offset)
            self.svc.toggle_routine(rid, d)
            newly = self.svc.evaluate_streak_unlocks(d)
            self.assertEqual(len(newly), 1)
            self.assertEqual(newly[0].streak_day, offset + 1)

        entries = self.svc.list_pokedex_entries()
        self.assertEqual(len(entries), 14)

        # Zero duplicate Pokémon names
        names = [e.pokemon_name for e in entries]
        self.assertEqual(len(names), len(set(names)))

        # Verify tiers
        for e in entries:
            if e.streak_day == 7:
                self.assertEqual(e.tier, TIER_SEMI_LEGENDARY)
            elif e.streak_day == 14:
                self.assertEqual(e.tier, TIER_LEGENDARY)
            else:
                self.assertEqual(e.tier, TIER_NORMAL)

        stats = self.svc.get_pokedex_stats()
        self.assertEqual(stats.total_unlocked, 14)
        self.assertEqual(stats.max_streak_day, 14)
        self.assertEqual(stats.semi_legendary_count, 1)
        self.assertEqual(stats.legendary_count, 1)

    def test_unlocks_persist_after_uncheck_and_streak_break(self) -> None:
        rid = self.svc.add_routine("Práctica")
        d1 = date(2026, 12, 1)
        d2 = date(2026, 12, 2)

        self.svc.toggle_routine(rid, d1)
        self.svc.evaluate_streak_unlocks(d1)
        self.svc.toggle_routine(rid, d2)
        self.svc.evaluate_streak_unlocks(d2)

        original_entries = self.svc.list_pokedex_entries()
        self.assertEqual(len(original_entries), 2)

        # Unchecking d2 does NOT revoke Day 2 Pokémon
        self.svc.toggle_routine(rid, d2)
        self.assertEqual(self.svc.list_pokedex_entries(), original_entries)

        # Streak breaks completely (jump to Dec 10) -> Day 1..2 remain permanent
        d10 = date(2026, 12, 10)
        self.svc.toggle_routine(rid, d10)
        newly_on_restart = self.svc.evaluate_streak_unlocks(d10)
        self.assertEqual(newly_on_restart, [])  # Day 1 already unlocked
        self.assertEqual(self.svc.list_pokedex_entries(), original_entries)

        # Reaching a new record (Day 3: Dec 10, 11, 12) unlocks Day 3!
        self.svc.toggle_routine(rid, date(2026, 12, 11))
        self.assertEqual(self.svc.evaluate_streak_unlocks(date(2026, 12, 11)), [])
        self.svc.toggle_routine(rid, date(2026, 12, 12))
        newly_day3 = self.svc.evaluate_streak_unlocks(date(2026, 12, 12))
        self.assertEqual(len(newly_day3), 1)
        self.assertEqual(newly_day3[0].streak_day, 3)

    def test_multi_day_backfill_unlocks_all_missing_days(self) -> None:
        rid = self.svc.add_routine("Repaso")
        for day_num in (1, 2, 3):
            self.svc.toggle_routine(rid, date(2026, 12, day_num))

        newly = self.svc.evaluate_streak_unlocks(date(2026, 12, 3))
        self.assertEqual([e.streak_day for e in newly], [1, 2, 3])
        # Second evaluation is idempotent
        self.assertEqual(self.svc.evaluate_streak_unlocks(date(2026, 12, 3)), [])

    def test_shiny_roll_persists(self) -> None:
        svc = StudyService(self.db, catalog=self.catalog, rng=_AlwaysZeroRng())
        rid = svc.add_routine("Estudiar")
        today = date(2026, 12, 9)
        svc.toggle_routine(rid, today)
        newly = svc.evaluate_streak_unlocks(today)
        self.assertEqual(len(newly), 1)
        self.assertTrue(newly[0].is_shiny)
        self.assertEqual(svc.get_pokedex_stats().shiny_count, 1)

    def test_weekly_milestone_status_countdown(self) -> None:
        rid = self.svc.add_routine("Estudio")
        start = date(2026, 12, 1)

        ms0 = self.svc.get_weekly_milestone_status(start)
        self.assertEqual(ms0.current_streak, 0)
        self.assertEqual(ms0.next_milestone_day, 7)
        self.assertEqual(ms0.next_tier, TIER_SEMI_LEGENDARY)
        self.assertEqual(ms0.days_remaining, 7)

        for i in range(3):
            self.svc.toggle_routine(rid, start + timedelta(days=i))
        ms3 = self.svc.get_weekly_milestone_status(start + timedelta(days=2))
        self.assertEqual(ms3.current_streak, 3)
        self.assertEqual(ms3.days_into_week, 3)
        self.assertEqual(ms3.days_remaining, 4)
        self.assertEqual(ms3.next_milestone_day, 7)
        self.assertEqual(ms3.next_tier, TIER_SEMI_LEGENDARY)

        for i in range(3, 7):
            self.svc.toggle_routine(rid, start + timedelta(days=i))
        ms7 = self.svc.get_weekly_milestone_status(start + timedelta(days=6))
        self.assertEqual(ms7.current_streak, 7)
        self.assertEqual(ms7.days_into_week, 7)
        self.assertEqual(ms7.next_milestone_day, 14)
        self.assertEqual(ms7.next_tier, TIER_LEGENDARY)


if __name__ == "__main__":
    unittest.main()
