#include "pokemon.hpp"
#include "date_util.hpp"

#include <json-glib/json-glib.h>

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace dw {

namespace {

std::string to_lower_trimmed(std::string_view s) {
    std::string out = trim_string(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

const std::unordered_set<std::string_view>& semi_legendary_set() {
    static const std::unordered_set<std::string_view> kSet = {
        "dragonite", "tyranitar", "salamence", "metagross", "garchomp",
        "hydreigon", "goodra", "kommo-o", "dragapult", "articuno",
        "zapdos", "moltres", "raikou", "entei", "suicune",
        "latias", "latios", "regirock", "regice", "registeel",
        "uxie", "mesprit", "azelf", "heatran", "regigigas",
        "cresselia", "cobalion", "terrakion", "virizion", "tornadus",
        "thundurus", "landorus", "type-null", "silvally", "tapu-koko",
        "tapu-lele", "tapu-bulu", "tapu-fini", "kubfu", "urshifu",
        "regieleki", "regidrago", "glastrier", "spectrier", "enamorus",
    };
    return kSet;
}

const std::unordered_set<std::string_view>& legendary_set() {
    static const std::unordered_set<std::string_view> kSet = {
        "mewtwo", "mew", "lugia", "ho-oh", "celebi",
        "kyogre", "groudon", "rayquaza", "jirachi", "deoxys",
        "dialga", "palkia", "giratina", "phione", "manaphy",
        "darkrai", "shaymin", "arceus", "victini", "reshiram",
        "zekrom", "kyurem", "keldeo", "meloetta", "genesect",
        "xerneas", "yveltal", "zygarde", "diancie", "hoopa",
        "volcanion", "cosmog", "cosmoem", "solgaleo", "lunala",
        "necrozma", "magearna", "marshadow", "zeraora", "meltan",
        "melmetal", "zacian", "zamazenta", "eternatus", "zarude",
        "calyrex",
    };
    return kSet;
}

const std::unordered_map<std::string_view, const char*>& special_display_names() {
    static const std::unordered_map<std::string_view, const char*> kMap = {
        {"nidoran-f", "Nidoran♀"},
        {"nidoran-m", "Nidoran♂"},
        {"farfetchd", "Farfetch'd"},
        {"mr-mime", "Mr. Mime"},
        {"mr-rime", "Mr. Rime"},
        {"mime-jr", "Mime Jr."},
        {"ho-oh", "Ho-Oh"},
        {"porygon-z", "Porygon-Z"},
        {"porygon2", "Porygon2"},
        {"type-null", "Type: Null"},
        {"jangmo-o", "Jangmo-o"},
        {"hakamo-o", "Hakamo-o"},
        {"kommo-o", "Kommo-o"},
        {"sirfetchd", "Sirfetch'd"},
        {"flabebe", "Flabébé"},
    };
    return kMap;
}

struct FallbackEntry {
    int dex;
    const char* name;
};

constexpr std::array<FallbackEntry, 12> kFallbackSpecies = {{
    {1, "bulbasaur"},
    {4, "charmander"},
    {7, "squirtle"},
    {25, "pikachu"},
    {133, "eevee"},
    {143, "snorlax"},
    {149, "dragonite"},
    {150, "mewtwo"},
    {248, "tyranitar"},
    {249, "lugia"},
    {384, "rayquaza"},
    {445, "garchomp"},
}};

struct Rgba {
    uint8_t r = 0, g = 0, b = 0, a = 0;
};

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
};

} // namespace

const char* tier_label_es(std::string_view tier) {
    if (tier == TIER_SEMI_LEGENDARY) return "Semi-Legendario";
    if (tier == TIER_LEGENDARY) return "Legendario";
    return "Normal";
}

std::string format_pokemon_display_name(std::string_view slug) {
    std::string lower = to_lower_trimmed(slug);
    const auto& specials = special_display_names();
    if (auto it = specials.find(lower); it != specials.end()) {
        return it->second;
    }
    std::string out;
    bool new_word = true;
    for (char c : lower) {
        if (c == '-') {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
            new_word = true;
        } else {
            if (new_word) {
                out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
                new_word = false;
            } else {
                out.push_back(c);
            }
        }
    }
    return out;
}

std::string classify_tier(std::string_view slug) {
    std::string lower = to_lower_trimmed(slug);
    if (legendary_set().contains(lower)) return TIER_LEGENDARY;
    if (semi_legendary_set().contains(lower)) return TIER_SEMI_LEGENDARY;
    return TIER_NORMAL;
}

std::vector<uint8_t> SpriteImage::to_cairo_argb32() const {
    std::vector<uint8_t> out(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);
    constexpr bool little = (std::endian::native == std::endian::little);
    const size_t n = std::min(rgba.size(), out.size());
    for (size_t i = 0; i + 3 < n; i += 4) {
        uint8_t r = rgba[i];
        uint8_t g = rgba[i + 1];
        uint8_t b = rgba[i + 2];
        uint8_t a = rgba[i + 3];
        if (a == 0) continue;
        if (a != 255) {
            r = static_cast<uint8_t>((static_cast<unsigned>(r) * a + 127) / 255);
            g = static_cast<uint8_t>((static_cast<unsigned>(g) * a + 127) / 255);
            b = static_cast<uint8_t>((static_cast<unsigned>(b) * a + 127) / 255);
        }
        if constexpr (little) {
            out[i] = b;
            out[i + 1] = g;
            out[i + 2] = r;
            out[i + 3] = a;
        } else {
            out[i] = a;
            out[i + 1] = r;
            out[i + 2] = g;
            out[i + 3] = b;
        }
    }
    return out;
}

SpriteImage SpriteImage::to_silhouette(std::array<uint8_t, 3> rgb, uint8_t alpha) const {
    SpriteImage sil;
    sil.width = width;
    sil.height = height;
    sil.rgba.assign(rgba.size(), 0);
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
        uint8_t a = rgba[i + 3];
        if (a > 0) {
            sil.rgba[i] = rgb[0];
            sil.rgba[i + 1] = rgb[1];
            sil.rgba[i + 2] = rgb[2];
            sil.rgba[i + 3] = static_cast<uint8_t>((static_cast<unsigned>(a) * alpha + 127) / 255);
        }
    }
    return sil;
}

SpriteImage parse_ansi_halfblocks(std::string_view text, bool crop) {
    std::vector<std::vector<Rgba>> pixel_rows;
    size_t max_width = 0;

    size_t line_start = 0;
    while (line_start <= text.size()) {
        size_t line_end = text.find('\n', line_start);
        bool at_end = (line_end == std::string_view::npos);
        if (at_end) line_end = text.size();

        std::string_view line = text.substr(line_start, line_end - line_start);
        // Stop if trailing empty slice after final '\n'
        if (at_end && line.empty() && line_start == text.size()) {
            break;
        }

        std::vector<Rgba> top_row;
        std::vector<Rgba> bot_row;
        std::optional<Rgb> fg;
        std::optional<Rgb> bg;

        size_t pos = 0;
        const size_t n = line.size();
        while (pos < n) {
            if (line[pos] == '\x1b' && pos + 1 < n && line[pos + 1] == '[') {
                size_t p = pos + 2;
                while (p < n && ((line[p] >= '0' && line[p] <= '9') || line[p] == ';')) {
                    ++p;
                }
                if (p < n && line[p] == 'm') {
                    std::string_view codes = line.substr(pos + 2, p - (pos + 2));
                    if (codes.empty()) {
                        fg.reset();
                        bg.reset();
                    } else {
                        std::vector<int> parts;
                        int val = 0;
                        for (size_t i = 0; i <= codes.size(); ++i) {
                            if (i == codes.size() || codes[i] == ';') {
                                parts.push_back(val);
                                val = 0;
                            } else {
                                val = val * 10 + (codes[i] - '0');
                            }
                        }
                        size_t idx = 0;
                        while (idx < parts.size()) {
                            int code = parts[idx];
                            if (code == 0) {
                                fg.reset();
                                bg.reset();
                                ++idx;
                            } else if (code == 39) {
                                fg.reset();
                                ++idx;
                            } else if (code == 49) {
                                bg.reset();
                                ++idx;
                            } else if (code == 38 && idx + 4 < parts.size() && parts[idx + 1] == 2) {
                                fg = Rgb{
                                    static_cast<uint8_t>(std::clamp(parts[idx + 2], 0, 255)),
                                    static_cast<uint8_t>(std::clamp(parts[idx + 3], 0, 255)),
                                    static_cast<uint8_t>(std::clamp(parts[idx + 4], 0, 255))
                                };
                                idx += 5;
                            } else if (code == 48 && idx + 4 < parts.size() && parts[idx + 1] == 2) {
                                bg = Rgb{
                                    static_cast<uint8_t>(std::clamp(parts[idx + 2], 0, 255)),
                                    static_cast<uint8_t>(std::clamp(parts[idx + 3], 0, 255)),
                                    static_cast<uint8_t>(std::clamp(parts[idx + 4], 0, 255))
                                };
                                idx += 5;
                            } else {
                                ++idx;
                            }
                        }
                    }
                    pos = p + 1;
                    continue;
                }
            }

            unsigned char b0 = static_cast<unsigned char>(line[pos]);
            if (b0 == '\r') {
                ++pos;
                continue;
            }

            auto make_px = [](const std::optional<Rgb>& c) -> Rgba {
                return c ? Rgba{c->r, c->g, c->b, 255} : Rgba{0, 0, 0, 0};
            };

            Rgba top_c{0, 0, 0, 0};
            Rgba bot_c{0, 0, 0, 0};

            // Check 3-byte UTF-8 half/full block glyphs: ▀ (E2 96 80), ▄ (E2 96 84), █ (E2 96 88)
            if (b0 == 0xE2 && pos + 2 < n && static_cast<unsigned char>(line[pos + 1]) == 0x96) {
                unsigned char b2 = static_cast<unsigned char>(line[pos + 2]);
                if (b2 == 0x80) { // ▀
                    top_c = make_px(fg);
                    bot_c = make_px(bg);
                    pos += 3;
                } else if (b2 == 0x84) { // ▄
                    top_c = make_px(bg);
                    bot_c = make_px(fg);
                    pos += 3;
                } else if (b2 == 0x88) { // █
                    top_c = make_px(fg);
                    bot_c = top_c;
                    pos += 3;
                } else {
                    Rgba c = make_px(bg);
                    top_c = c;
                    bot_c = c;
                    pos += 3;
                }
            } else {
                // Advance full UTF-8 codepoint
                size_t step = 1;
                if ((b0 & 0xE0) == 0xC0) step = 2;
                else if ((b0 & 0xF0) == 0xE0) step = 3;
                else if ((b0 & 0xF8) == 0xF0) step = 4;
                pos = std::min(n, pos + step);

                Rgba c = make_px(bg);
                top_c = c;
                bot_c = c;
            }

            top_row.push_back(top_c);
            bot_row.push_back(bot_c);
        }

        max_width = std::max(max_width, top_row.size());
        pixel_rows.push_back(std::move(top_row));
        pixel_rows.push_back(std::move(bot_row));

        if (at_end) break;
        line_start = line_end + 1;
    }

    const size_t total_height = pixel_rows.size();
    if (total_height == 0 || max_width == 0) {
        return SpriteImage{1, 1, {0, 0, 0, 0}};
    }

    for (auto& row : pixel_rows) {
        if (row.size() < max_width) {
            row.resize(max_width, Rgba{0, 0, 0, 0});
        }
    }

    size_t min_x = max_width, min_y = total_height;
    int max_x = -1, max_y = -1;

    if (crop) {
        for (size_t y = 0; y < total_height; ++y) {
            for (size_t x = 0; x < max_width; ++x) {
                if (pixel_rows[y][x].a > 0) {
                    if (x < min_x) min_x = x;
                    if (static_cast<int>(x) > max_x) max_x = static_cast<int>(x);
                    if (y < min_y) min_y = y;
                    if (static_cast<int>(y) > max_y) max_y = static_cast<int>(y);
                }
            }
        }
        if (max_x < static_cast<int>(min_x) || max_y < static_cast<int>(min_y)) {
            return SpriteImage{1, 1, {0, 0, 0, 0}};
        }
    } else {
        min_x = 0;
        min_y = 0;
        max_x = static_cast<int>(max_width) - 1;
        max_y = static_cast<int>(total_height) - 1;
    }

    int width = max_x - static_cast<int>(min_x) + 1;
    int height = max_y - static_cast<int>(min_y) + 1;
    SpriteImage img;
    img.width = width;
    img.height = height;
    img.rgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

    size_t offset = 0;
    for (int y = static_cast<int>(min_y); y <= max_y; ++y) {
        const auto& row = pixel_rows[static_cast<size_t>(y)];
        for (int x = static_cast<int>(min_x); x <= max_x; ++x) {
            const Rgba& px = row[static_cast<size_t>(x)];
            img.rgba[offset++] = px.r;
            img.rgba[offset++] = px.g;
            img.rgba[offset++] = px.b;
            img.rgba[offset++] = px.a;
        }
    }
    return img;
}

std::optional<std::filesystem::path> discover_colorscripts_dir(
    const std::optional<std::string>& explicit_dir
) {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;
    if (explicit_dir && !explicit_dir->empty()) {
        candidates.emplace_back(expand_user_path(*explicit_dir));
    }
    if (const char* env_dir = std::getenv("POKEMON_COLORSCRIPTS_DIR"); env_dir && *env_dir) {
        candidates.emplace_back(expand_user_path(env_dir));
    }
    if (gchar* exe = g_find_program_in_path("pokemon-colorscripts"); exe != nullptr) {
        std::error_code ec;
        fs::path resolved = fs::canonical(exe, ec);
        g_free(exe);
        if (!ec && resolved.has_parent_path()) {
            candidates.push_back(resolved.parent_path());
        }
    }
    candidates.emplace_back("/usr/local/opt/pokemon-colorscripts");
    candidates.emplace_back("/opt/pokemon-colorscripts");

    std::error_code ec;
    for (const auto& cand : candidates) {
        if (fs::is_regular_file(cand / "pokemon.json", ec) &&
            fs::is_directory(cand / "colorscripts", ec)) {
            return cand;
        }
    }
    return std::nullopt;
}

PokemonCatalog::PokemonCatalog(const std::optional<std::string>& base_dir)
    : base_dir_(discover_colorscripts_dir(base_dir)),
      using_fallback_(!base_dir_.has_value()) {
    load_catalog();
}

void PokemonCatalog::load_catalog() {
    std::vector<std::pair<int, std::string>> raw_items;

    if (base_dir_.has_value()) {
        std::filesystem::path json_path = *base_dir_ / "pokemon.json";
        JsonParser* parser = json_parser_new();
        GError* err = nullptr;
        if (json_parser_load_from_file(parser, json_path.c_str(), &err)) {
            JsonNode* root = json_parser_get_root(parser);
            if (root && JSON_NODE_HOLDS_ARRAY(root)) {
                JsonArray* arr = json_node_get_array(root);
                guint len = json_array_get_length(arr);
                raw_items.reserve(len);
                for (guint i = 0; i < len; ++i) {
                    JsonObject* obj = json_array_get_object_element(arr, i);
                    if (obj && json_object_has_member(obj, "name")) {
                        const char* n = json_object_get_string_member(obj, "name");
                        if (n && *n) {
                            std::string lower = to_lower_trimmed(n);
                            if (!lower.empty()) {
                                raw_items.emplace_back(static_cast<int>(i + 1), std::move(lower));
                            }
                        }
                    }
                }
            }
        }
        if (err) g_error_free(err);
        g_object_unref(parser);
    }

    if (raw_items.empty()) {
        using_fallback_ = true;
        for (const auto& f : kFallbackSpecies) {
            raw_items.emplace_back(f.dex, f.name);
        }
    }

    species_list_.reserve(raw_items.size());
    for (const auto& [dex, name] : raw_items) {
        std::string tier = classify_tier(name);
        PokemonSpecies sp{dex, name, format_pokemon_display_name(name), tier};
        size_t idx = species_list_.size();
        species_list_.push_back(sp);
        species_by_name_[name] = idx;
        if (tier == TIER_LEGENDARY) {
            pool_legendary_.push_back(sp);
        } else if (tier == TIER_SEMI_LEGENDARY) {
            pool_semi_.push_back(sp);
        } else {
            pool_normal_.push_back(sp);
        }
    }
}

std::optional<PokemonSpecies> PokemonCatalog::get_species(std::string_view name) const {
    std::string lower = to_lower_trimmed(name);
    if (auto it = species_by_name_.find(lower); it != species_by_name_.end()) {
        return species_list_[it->second];
    }
    return std::nullopt;
}

const std::vector<PokemonSpecies>& PokemonCatalog::get_pool(std::string_view tier) const {
    if (tier == TIER_NORMAL) return pool_normal_;
    if (tier == TIER_SEMI_LEGENDARY) return pool_semi_;
    if (tier == TIER_LEGENDARY) return pool_legendary_;
    return empty_pool_;
}

std::optional<std::filesystem::path> PokemonCatalog::sprite_path(std::string_view name, bool shiny) const {
    if (!base_dir_.has_value()) return std::nullopt;
    std::string lower = to_lower_trimmed(name);
    std::filesystem::path p = *base_dir_ / "colorscripts" / "small" / (shiny ? "shiny" : "regular") / lower;
    std::error_code ec;
    if (std::filesystem::is_regular_file(p, ec)) {
        return p;
    }
    return std::nullopt;
}

std::optional<std::string> PokemonCatalog::read_raw_ansi(std::string_view name, bool shiny) const {
    auto p = sprite_path(name, shiny);
    if (!p.has_value()) return std::nullopt;
    std::ifstream ifs(*p, std::ios::binary);
    if (!ifs) return std::nullopt;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

const SpriteImage* PokemonCatalog::load_sprite(std::string_view name, bool shiny) {
    std::string lower = to_lower_trimmed(name);
    std::string key = lower + (shiny ? ":1" : ":0");
    if (auto it = sprite_cache_.find(key); it != sprite_cache_.end()) {
        return it->second ? &(*it->second) : nullptr;
    }
    auto raw = read_raw_ansi(lower, shiny);
    if (!raw.has_value()) {
        sprite_cache_.emplace(std::move(key), std::nullopt);
        return nullptr;
    }
    auto [it, _] = sprite_cache_.emplace(std::move(key), parse_ansi_halfblocks(*raw, true));
    return &(*it->second);
}

} // namespace dw
