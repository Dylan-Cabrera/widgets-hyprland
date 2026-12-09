"""Local pokemon-colorscripts catalog and ANSI half-block sprite decoder."""

from __future__ import annotations

import json
import os
import re
import shutil
import sys
from dataclasses import dataclass
from pathlib import Path

TIER_NORMAL = "normal"
TIER_SEMI_LEGENDARY = "semi_legendary"
TIER_LEGENDARY = "legendary"

TIER_LABELS_ES: dict[str, str] = {
    TIER_NORMAL: "Normal",
    TIER_SEMI_LEGENDARY: "Semi-Legendario",
    TIER_LEGENDARY: "Legendario",
}

# Curated pseudo-legendaries & sub-legendaries (verified against pokemon.json)
SEMI_LEGENDARY_NAMES: frozenset[str] = frozenset(
    {
        "dragonite",
        "tyranitar",
        "salamence",
        "metagross",
        "garchomp",
        "hydreigon",
        "goodra",
        "kommo-o",
        "dragapult",
        "articuno",
        "zapdos",
        "moltres",
        "raikou",
        "entei",
        "suicune",
        "latias",
        "latios",
        "regirock",
        "regice",
        "registeel",
        "uxie",
        "mesprit",
        "azelf",
        "heatran",
        "regigigas",
        "cresselia",
        "cobalion",
        "terrakion",
        "virizion",
        "tornadus",
        "thundurus",
        "landorus",
        "type-null",
        "silvally",
        "tapu-koko",
        "tapu-lele",
        "tapu-bulu",
        "tapu-fini",
        "kubfu",
        "urshifu",
        "regieleki",
        "regidrago",
        "glastrier",
        "spectrier",
        "enamorus",
    }
)

# Curated box & mythical legendaries (verified against pokemon.json)
LEGENDARY_NAMES: frozenset[str] = frozenset(
    {
        "mewtwo",
        "mew",
        "lugia",
        "ho-oh",
        "celebi",
        "kyogre",
        "groudon",
        "rayquaza",
        "jirachi",
        "deoxys",
        "dialga",
        "palkia",
        "giratina",
        "phione",
        "manaphy",
        "darkrai",
        "shaymin",
        "arceus",
        "victini",
        "reshiram",
        "zekrom",
        "kyurem",
        "keldeo",
        "meloetta",
        "genesect",
        "xerneas",
        "yveltal",
        "zygarde",
        "diancie",
        "hoopa",
        "volcanion",
        "cosmog",
        "cosmoem",
        "solgaleo",
        "lunala",
        "necrozma",
        "magearna",
        "marshadow",
        "zeraora",
        "meltan",
        "melmetal",
        "zacian",
        "zamazenta",
        "eternatus",
        "zarude",
        "calyrex",
    }
)

_SPECIAL_DISPLAY_NAMES: dict[str, str] = {
    "nidoran-f": "Nidoran♀",
    "nidoran-m": "Nidoran♂",
    "farfetchd": "Farfetch'd",
    "mr-mime": "Mr. Mime",
    "mr-rime": "Mr. Rime",
    "mime-jr": "Mime Jr.",
    "ho-oh": "Ho-Oh",
    "porygon-z": "Porygon-Z",
    "porygon2": "Porygon2",
    "type-null": "Type: Null",
    "jangmo-o": "Jangmo-o",
    "hakamo-o": "Hakamo-o",
    "kommo-o": "Kommo-o",
    "sirfetchd": "Sirfetch'd",
    "flabebe": "Flabébé",
}

_FALLBACK_SPECIES: tuple[tuple[int, str], ...] = (
    (1, "bulbasaur"),
    (4, "charmander"),
    (7, "squirtle"),
    (25, "pikachu"),
    (133, "eevee"),
    (143, "snorlax"),
    (149, "dragonite"),
    (150, "mewtwo"),
    (248, "tyranitar"),
    (249, "lugia"),
    (384, "rayquaza"),
    (445, "garchomp"),
)

_ANSI_ESC_RE = re.compile(r"\x1b\[([0-9;]*)m")


def format_pokemon_display_name(slug: str) -> str:
    """Format a pokemon.json slug into a clean display name."""
    lower = slug.strip().lower()
    if lower in _SPECIAL_DISPLAY_NAMES:
        return _SPECIAL_DISPLAY_NAMES[lower]
    return " ".join(part.capitalize() for part in lower.split("-") if part)


def classify_tier(name: str) -> str:
    """Return 'legendary', 'semi_legendary', or 'normal' for a Pokémon slug."""
    lower = name.strip().lower()
    if lower in LEGENDARY_NAMES:
        return TIER_LEGENDARY
    if lower in SEMI_LEGENDARY_NAMES:
        return TIER_SEMI_LEGENDARY
    return TIER_NORMAL


@dataclass(frozen=True)
class PokemonSpecies:
    dex_number: int
    name: str
    display_name: str
    tier: str


@dataclass(frozen=True)
class SpriteImage:
    """Decoded RGBA pixel grid from an ANSI half-block colorscript."""

    width: int
    height: int
    rgba: bytes  # length == width * height * 4 (R, G, B, A)

    def to_cairo_argb32(self) -> bytearray:
        """Convert RGBA bytes to premultiplied native-endian ARGB32 for Cairo."""
        out = bytearray(self.width * self.height * 4)
        little = sys.byteorder == "little"
        src = self.rgba
        for i in range(0, len(src), 4):
            r = src[i]
            g = src[i + 1]
            b = src[i + 2]
            a = src[i + 3]
            if a == 0:
                continue
            if a != 255:
                r = (r * a + 127) // 255
                g = (g * a + 127) // 255
                b = (b * a + 127) // 255
            if little:
                out[i] = b
                out[i + 1] = g
                out[i + 2] = r
                out[i + 3] = a
            else:
                out[i] = a
                out[i + 1] = r
                out[i + 2] = g
                out[i + 3] = b
        return out

    def to_silhouette(
        self,
        rgb: tuple[int, int, int] = (78, 90, 118),
        alpha: int = 215,
    ) -> SpriteImage:
        """Return a flat-color silhouette preserving the sprite's alpha mask."""
        sr, sg, sb = rgb
        out = bytearray(len(self.rgba))
        src = self.rgba
        for i in range(0, len(src), 4):
            a = src[i + 3]
            if a > 0:
                out[i] = sr
                out[i + 1] = sg
                out[i + 2] = sb
                out[i + 3] = (a * alpha + 127) // 255
        return SpriteImage(width=self.width, height=self.height, rgba=bytes(out))


def parse_ansi_halfblocks(text: str, crop: bool = True) -> SpriteImage:
    """Decode a 24-bit ANSI half-block sprite ('▀', '▄', ' ') into an RGBA grid."""
    lines = text.splitlines()
    # Each text row produces 2 pixel rows: top (y*2) and bottom (y*2 + 1).
    pixel_rows: list[list[tuple[int, int, int, int]]] = []
    max_width = 0

    for line in lines:
        top_row: list[tuple[int, int, int, int]] = []
        bot_row: list[tuple[int, int, int, int]] = []
        fg: tuple[int, int, int] | None = None
        bg: tuple[int, int, int] | None = None

        pos = 0
        n = len(line)
        while pos < n:
            if line[pos] == "\x1b":
                m = _ANSI_ESC_RE.match(line, pos)
                if m is not None:
                    codes_str = m.group(1)
                    if not codes_str:
                        fg = None
                        bg = None
                    else:
                        parts = [int(p) if p else 0 for p in codes_str.split(";")]
                        idx = 0
                        while idx < len(parts):
                            code = parts[idx]
                            if code == 0:
                                fg = None
                                bg = None
                                idx += 1
                            elif code == 39:
                                fg = None
                                idx += 1
                            elif code == 49:
                                bg = None
                                idx += 1
                            elif (
                                code == 38
                                and idx + 4 < len(parts)
                                and parts[idx + 1] == 2
                            ):
                                fg = (parts[idx + 2], parts[idx + 3], parts[idx + 4])
                                idx += 5
                            elif (
                                code == 48
                                and idx + 4 < len(parts)
                                and parts[idx + 1] == 2
                            ):
                                bg = (parts[idx + 2], parts[idx + 3], parts[idx + 4])
                                idx += 5
                            else:
                                idx += 1
                    pos = m.end()
                    continue

            ch = line[pos]
            pos += 1
            if ch == "\r":
                continue

            if ch == "▀":
                top_c = (*fg, 255) if fg is not None else (0, 0, 0, 0)
                bot_c = (*bg, 255) if bg is not None else (0, 0, 0, 0)
            elif ch == "▄":
                top_c = (*bg, 255) if bg is not None else (0, 0, 0, 0)
                bot_c = (*fg, 255) if fg is not None else (0, 0, 0, 0)
            elif ch == "█":
                top_c = (*fg, 255) if fg is not None else (0, 0, 0, 0)
                bot_c = top_c
            else:
                # Space (or any other filler): background color only
                c = (*bg, 255) if bg is not None else (0, 0, 0, 0)
                top_c = c
                bot_c = c

            top_row.append(top_c)
            bot_row.append(bot_c)

        if len(top_row) > max_width:
            max_width = len(top_row)
        pixel_rows.append(top_row)
        pixel_rows.append(bot_row)

    total_height = len(pixel_rows)
    if total_height == 0 or max_width == 0:
        return SpriteImage(width=1, height=1, rgba=bytes(4))

    # Pad rows to max_width
    transparent = (0, 0, 0, 0)
    for row in pixel_rows:
        if len(row) < max_width:
            row.extend([transparent] * (max_width - len(row)))

    min_x, min_y = max_width, total_height
    max_x, max_y = -1, -1

    if crop:
        for y, row in enumerate(pixel_rows):
            for x, px in enumerate(row):
                if px[3] > 0:
                    if x < min_x:
                        min_x = x
                    if x > max_x:
                        max_x = x
                    if y < min_y:
                        min_y = y
                    if y > max_y:
                        max_y = y
        if max_x < min_x or max_y < min_y:
            return SpriteImage(width=1, height=1, rgba=bytes(4))
    else:
        min_x, min_y = 0, 0
        max_x, max_y = max_width - 1, total_height - 1

    width = max_x - min_x + 1
    height = max_y - min_y + 1
    buf = bytearray(width * height * 4)
    offset = 0
    for y in range(min_y, max_y + 1):
        row = pixel_rows[y]
        for x in range(min_x, max_x + 1):
            r, g, b, a = row[x]
            buf[offset] = r
            buf[offset + 1] = g
            buf[offset + 2] = b
            buf[offset + 3] = a
            offset += 4

    return SpriteImage(width=width, height=height, rgba=bytes(buf))


def discover_colorscripts_dir(explicit: str | Path | None = None) -> Path | None:
    """Locate the local pokemon-colorscripts installation directory."""
    candidates: list[Path] = []
    if explicit is not None:
        candidates.append(Path(explicit).expanduser())

    env_dir = os.environ.get("POKEMON_COLORSCRIPTS_DIR")
    if env_dir:
        candidates.append(Path(env_dir).expanduser())

    exe = shutil.which("pokemon-colorscripts")
    if exe:
        resolved = Path(exe).resolve()
        candidates.append(resolved.parent)

    candidates.append(Path("/usr/local/opt/pokemon-colorscripts"))
    candidates.append(Path("/opt/pokemon-colorscripts"))

    for cand in candidates:
        if (cand / "pokemon.json").is_file() and (cand / "colorscripts").is_dir():
            return cand
    return None


class PokemonCatalog:
    """Loads Pokémon metadata and sprites from local pokemon-colorscripts."""

    def __init__(self, base_dir: str | Path | None = None) -> None:
        self.base_dir: Path | None = discover_colorscripts_dir(base_dir)
        self.using_fallback: bool = self.base_dir is None
        self._species_by_name: dict[str, PokemonSpecies] = {}
        self._species_list: list[PokemonSpecies] = []
        self._pools: dict[str, list[PokemonSpecies]] = {
            TIER_NORMAL: [],
            TIER_SEMI_LEGENDARY: [],
            TIER_LEGENDARY: [],
        }
        self._sprite_cache: dict[tuple[str, bool], SpriteImage | None] = {}
        self._load_catalog()

    def _load_catalog(self) -> None:
        raw_items: list[tuple[int, str]] = []
        if self.base_dir is not None:
            json_path = self.base_dir / "pokemon.json"
            data = json.loads(json_path.read_text(encoding="utf-8"))
            for idx, entry in enumerate(data, start=1):
                name = str(entry["name"]).strip().lower()
                if name:
                    raw_items.append((idx, name))
        else:
            raw_items = list(_FALLBACK_SPECIES)

        for dex_num, name in raw_items:
            tier = classify_tier(name)
            sp = PokemonSpecies(
                dex_number=dex_num,
                name=name,
                display_name=format_pokemon_display_name(name),
                tier=tier,
            )
            self._species_list.append(sp)
            self._species_by_name[name] = sp
            self._pools[tier].append(sp)

    @property
    def total_species(self) -> int:
        return len(self._species_list)

    def get_species(self, name: str) -> PokemonSpecies | None:
        return self._species_by_name.get(name.strip().lower())

    def get_pool(self, tier: str) -> list[PokemonSpecies]:
        return list(self._pools.get(tier, ()))

    def sprite_path(self, name: str, shiny: bool = False) -> Path | None:
        if self.base_dir is None:
            return None
        variant = "shiny" if shiny else "regular"
        path = self.base_dir / "colorscripts" / "small" / variant / name.strip().lower()
        return path if path.is_file() else None

    def read_raw_ansi(self, name: str, shiny: bool = False) -> str | None:
        path = self.sprite_path(name, shiny=shiny)
        if path is None:
            return None
        return path.read_text(encoding="utf-8")

    def load_sprite(self, name: str, shiny: bool = False) -> SpriteImage | None:
        key = (name.strip().lower(), bool(shiny))
        if key in self._sprite_cache:
            return self._sprite_cache[key]
        raw = self.read_raw_ansi(key[0], shiny=key[1])
        if raw is None:
            self._sprite_cache[key] = None
            return None
        img = parse_ansi_halfblocks(raw, crop=True)
        self._sprite_cache[key] = img
        return img
