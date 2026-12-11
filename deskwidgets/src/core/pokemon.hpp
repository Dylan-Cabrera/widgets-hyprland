#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dw {

inline constexpr const char* TIER_NORMAL = "normal";
inline constexpr const char* TIER_SEMI_LEGENDARY = "semi_legendary";
inline constexpr const char* TIER_LEGENDARY = "legendary";

const char* tier_label_es(std::string_view tier);
std::string format_pokemon_display_name(std::string_view slug);
std::string classify_tier(std::string_view slug);

struct PokemonSpecies {
    int dex_number = 0;
    std::string name;
    std::string display_name;
    std::string tier;
};

struct SpriteImage {
    int width = 1;
    int height = 1;
    std::vector<uint8_t> rgba; // width * height * 4 (R, G, B, A)

    std::vector<uint8_t> to_cairo_argb32() const;
    SpriteImage to_silhouette(std::array<uint8_t, 3> rgb = {78, 90, 118}, uint8_t alpha = 215) const;
};

SpriteImage parse_ansi_halfblocks(std::string_view text, bool crop = true);

std::optional<std::filesystem::path> discover_colorscripts_dir(
    const std::optional<std::string>& explicit_dir = std::nullopt
);

class PokemonCatalog {
public:
    explicit PokemonCatalog(const std::optional<std::string>& base_dir = std::nullopt);

    bool using_fallback() const { return using_fallback_; }
    const std::optional<std::filesystem::path>& base_dir() const { return base_dir_; }
    size_t total_species() const { return species_list_.size(); }

    std::optional<PokemonSpecies> get_species(std::string_view name) const;
    const std::vector<PokemonSpecies>& get_pool(std::string_view tier) const;

    std::optional<std::filesystem::path> sprite_path(std::string_view name, bool shiny = false) const;
    std::optional<std::string> read_raw_ansi(std::string_view name, bool shiny = false) const;
    const SpriteImage* load_sprite(std::string_view name, bool shiny = false);

private:
    void load_catalog();

    std::optional<std::filesystem::path> base_dir_;
    bool using_fallback_ = false;
    std::vector<PokemonSpecies> species_list_;
    std::unordered_map<std::string, size_t> species_by_name_;
    std::vector<PokemonSpecies> pool_normal_;
    std::vector<PokemonSpecies> pool_semi_;
    std::vector<PokemonSpecies> pool_legendary_;
    std::vector<PokemonSpecies> empty_pool_;
    std::unordered_map<std::string, std::optional<SpriteImage>> sprite_cache_;
};

} // namespace dw
