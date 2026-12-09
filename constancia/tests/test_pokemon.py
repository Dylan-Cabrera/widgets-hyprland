"""Tests for pokemon-colorscripts discovery, tier pools, and ANSI sprite parser."""

from __future__ import annotations

import unittest

from constancia.pokemon import (
    LEGENDARY_NAMES,
    SEMI_LEGENDARY_NAMES,
    TIER_LEGENDARY,
    TIER_NORMAL,
    TIER_SEMI_LEGENDARY,
    PokemonCatalog,
    format_pokemon_display_name,
    parse_ansi_halfblocks,
)


class TestPokemonModule(unittest.TestCase):
    def test_ansi_halfblock_decoding_and_cropping(self) -> None:
        # 2 columns padded by spaces:
        # col 0: '▀' with fg=(255,0,0), bg=(0,255,0) -> top=red, bot=green
        # col 1: '▄' with fg=(0,0,255), bg=None -> top=transparent, bot=blue
        ansi = (
            "   \n"
            " \x1b[38;2;255;0;0m\x1b[48;2;0;255;0m▀\x1b[0m"
            "\x1b[38;2;0;0;255m▄  \n"
            "   \n"
        )
        img = parse_ansi_halfblocks(ansi, crop=True)
        self.assertEqual((img.width, img.height), (2, 2))

        def px(x: int, y: int) -> tuple[int, int, int, int]:
            i = (y * img.width + x) * 4
            return (img.rgba[i], img.rgba[i + 1], img.rgba[i + 2], img.rgba[i + 3])

        self.assertEqual(px(0, 0), (255, 0, 0, 255))
        self.assertEqual(px(0, 1), (0, 255, 0, 255))
        self.assertEqual(px(1, 0), (0, 0, 0, 0))
        self.assertEqual(px(1, 1), (0, 0, 255, 255))

        # Silhouette preserves alpha mask and replaces opaque RGB
        sil = img.to_silhouette(rgb=(50, 60, 70), alpha=255)
        self.assertEqual((sil.width, sil.height), (2, 2))
        self.assertEqual(sil.rgba[0:4], bytes([50, 60, 70, 255]))
        self.assertEqual(sil.rgba[4:8], bytes([0, 0, 0, 0]))

        # Cairo ARGB32 conversion produces exact buffer size
        argb = img.to_cairo_argb32()
        self.assertEqual(len(argb), 2 * 2 * 4)

    def test_display_name_formatting(self) -> None:
        self.assertEqual(format_pokemon_display_name("pikachu"), "Pikachu")
        self.assertEqual(format_pokemon_display_name("ho-oh"), "Ho-Oh")
        self.assertEqual(format_pokemon_display_name("mr-mime"), "Mr. Mime")
        self.assertEqual(format_pokemon_display_name("tapu-koko"), "Tapu Koko")
        self.assertEqual(format_pokemon_display_name("nidoran-m"), "Nidoran♂")
        self.assertEqual(format_pokemon_display_name("kommo-o"), "Kommo-o")

    def test_local_catalog_and_curated_pools(self) -> None:
        catalog = PokemonCatalog()
        self.assertFalse(
            catalog.using_fallback,
            "Expected local pokemon-colorscripts to be discovered",
        )
        self.assertEqual(catalog.total_species, 905)

        # Ensure zero overlap and every curated name exists in pokemon.json
        self.assertEqual(SEMI_LEGENDARY_NAMES & LEGENDARY_NAMES, set())
        for name in SEMI_LEGENDARY_NAMES:
            sp = catalog.get_species(name)
            self.assertIsNotNone(sp, f"Missing semi-legendary: {name}")
            self.assertEqual(sp.tier, TIER_SEMI_LEGENDARY)
        for name in LEGENDARY_NAMES:
            sp = catalog.get_species(name)
            self.assertIsNotNone(sp, f"Missing legendary: {name}")
            self.assertEqual(sp.tier, TIER_LEGENDARY)

        normal_pool = catalog.get_pool(TIER_NORMAL)
        semi_pool = catalog.get_pool(TIER_SEMI_LEGENDARY)
        leg_pool = catalog.get_pool(TIER_LEGENDARY)
        self.assertEqual(
            len(normal_pool) + len(semi_pool) + len(leg_pool),
            catalog.total_species,
        )
        self.assertGreater(len(normal_pool), 800)

        # Regular and shiny sprites decode cleanly and differ in color
        reg = catalog.load_sprite("pikachu", shiny=False)
        sh = catalog.load_sprite("pikachu", shiny=True)
        self.assertIsNotNone(reg)
        self.assertIsNotNone(sh)
        self.assertGreater(reg.width, 5)
        self.assertGreater(reg.height, 5)
        self.assertNotEqual(reg.rgba, sh.rgba)

    def test_fallback_when_directory_missing(self) -> None:
        cat = PokemonCatalog(base_dir="/nonexistent/pokemon-colorscripts-path")
        # If local install exists on PATH, discovery falls back to PATH;
        # verify catalog still loads cleanly without raising.
        self.assertGreater(cat.total_species, 0)


if __name__ == "__main__":
    unittest.main()
