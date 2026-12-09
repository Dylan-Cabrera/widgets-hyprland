"""CLI argument parsing, --check, --pokedex, and live Wayland smoke tests."""

from __future__ import annotations

import os
import subprocess
import tempfile
import unittest
from datetime import date
from pathlib import Path

from constancia.cli import build_parser
from constancia.db import Database
from constancia.service import StudyService

REPO_ROOT = Path(__file__).resolve().parent.parent
RUN_SH = REPO_ROOT / "run.sh"


class TestCliSmoke(unittest.TestCase):
    def test_parser_defaults_and_options(self) -> None:
        parser = build_parser()
        args = parser.parse_args([])
        self.assertEqual(args.mode, "desktop")
        self.assertEqual(args.anchor, "top-right")
        self.assertEqual(args.margin_top, 48)
        self.assertEqual(args.margin_right, 24)
        self.assertIsNone(args.monitor)
        self.assertIsNone(args.db)
        self.assertIsNone(args.colorscripts_dir)
        self.assertFalse(args.pokedex)
        self.assertFalse(args.check)
        self.assertIsNone(args.smoke_exit_ms)

        custom = parser.parse_args(
            [
                "--mode",
                "overlay",
                "--monitor",
                "eDP-1",
                "--anchor",
                "bottom-left",
                "--margin-top",
                "32",
                "--margin-right",
                "16",
                "--db",
                ":memory:",
                "--colorscripts-dir",
                "/usr/local/opt/pokemon-colorscripts",
                "--pokedex",
                "--smoke-exit-ms",
                "500",
            ]
        )
        self.assertEqual(custom.mode, "overlay")
        self.assertEqual(custom.monitor, "eDP-1")
        self.assertEqual(custom.anchor, "bottom-left")
        self.assertEqual(custom.margin_top, 32)
        self.assertEqual(custom.margin_right, 16)
        self.assertEqual(custom.db, ":memory:")
        self.assertEqual(custom.colorscripts_dir, "/usr/local/opt/pokemon-colorscripts")
        self.assertTrue(custom.pokedex)
        self.assertEqual(custom.smoke_exit_ms, 500)

    def test_run_sh_check_exits_zero(self) -> None:
        proc = subprocess.run(
            [str(RUN_SH), "--check"],
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertEqual(
            proc.returncode,
            0,
            f"--check failed:\nSTDOUT:\n{proc.stdout}\nSTDERR:\n{proc.stderr}",
        )
        self.assertIn("[OK] Gtk 4.0", proc.stdout)
        self.assertIn("[OK] Gtk4LayerShell 1.0", proc.stdout)
        self.assertIn("[OK] CSS", proc.stdout)
        self.assertIn("[OK] SQLite", proc.stdout)
        self.assertIn("[OK] pokemon-colorscripts", proc.stdout)

    def test_run_sh_pokedex_empty_and_populated(self) -> None:
        # Empty in-memory DB
        proc_empty = subprocess.run(
            [str(RUN_SH), "--pokedex", "--db", ":memory:"],
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertEqual(proc_empty.returncode, 0, proc_empty.stderr)
        self.assertIn("CONSTANCIA · POKÉDEX RACHA", proc_empty.stdout)
        self.assertIn("Todavía no desbloqueaste ningún Pokémon", proc_empty.stdout)

        # Populated DB with 1 unlocked Pokémon -> renders ANSI sprite
        with tempfile.TemporaryDirectory() as tmpdir:
            db_path = Path(tmpdir) / "pokedex.db"
            with Database(db_path) as db:
                svc = StudyService(db)
                rid = svc.add_routine("Estudiar")
                svc.toggle_routine(rid, date.today())
                unlocked = svc.evaluate_streak_unlocks(date.today())
                self.assertEqual(len(unlocked), 1)
                expected_name = unlocked[0].display_name

            proc_pop = subprocess.run(
                [str(RUN_SH), "--pokedex", "--db", str(db_path)],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(proc_pop.returncode, 0, proc_pop.stderr)
            self.assertIn(expected_name, proc_pop.stdout)
            self.assertIn("\x1b[38;2;", proc_pop.stdout)

    def test_live_smoke_exit_when_display_available(self) -> None:
        if not os.environ.get("WAYLAND_DISPLAY") and not os.environ.get("DISPLAY"):
            self.skipTest("No Wayland/X11 display available in environment")

        with tempfile.TemporaryDirectory() as tmpdir:
            db_path = Path(tmpdir) / "smoke.db"
            for mode in ("desktop", "overlay", "window"):
                proc = subprocess.run(
                    [
                        str(RUN_SH),
                        "--mode",
                        mode,
                        "--db",
                        str(db_path),
                        "--smoke-exit-ms",
                        "400",
                    ],
                    capture_output=True,
                    text=True,
                    timeout=15,
                    check=False,
                )
                self.assertEqual(
                    proc.returncode,
                    0,
                    f"Smoke run ({mode}) failed:\nSTDOUT:\n{proc.stdout}\nSTDERR:\n{proc.stderr}",
                )
            self.assertTrue(db_path.exists())


if __name__ == "__main__":
    unittest.main()
