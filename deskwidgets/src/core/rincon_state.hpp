#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace dw {

inline constexpr std::array<const char*, 5> RINCON_PLANT_STAGES = {
    "Semilla", "Brote", "Hoja nueva", "Pimpollo", "En flor"
};

inline constexpr std::array<const char*, 5> RINCON_MATE_NOTES = {
    "Un matecito y seguimos. Paso a paso.",
    "Agua a 75° y código limpio.",
    "Tranca, lo difícil se aprende haciéndolo.",
    "Constancia gana a intensidad. Un bloque más.",
    "Buen ritmo. Hidratate un poco también.",
};

inline constexpr std::array<const char*, 4> RINCON_CAT_NOTES = {
    "Mishi ronronea bajito y te hace compañía.",
    "Mishi se estiró y aprobó tu progreso.",
    "Pausa de 5 segundos para acariciar al michi.",
    "Mishi confía en que hoy sumás racha.",
};

inline constexpr std::array<const char*, 5> RINCON_BREAK_CARDS = {
    "Regla 20-20-20: mirá algo a 6 metros durante 20 segundos.",
    "Soltá el mouse, girá los hombros hacia atrás 5 veces.",
    "Parate, estirá la espalda y tomá un vaso de agua.",
    "Cerrá los ojos 30 segundos y escuchá el ambiente.",
    "Anotá en 1 línea qué te trabó antes de volver.",
};

struct RinconState {
    std::string sky = "auto"; // "auto" | "lluvia" | "tarde" | "noche"
    bool lamp = true;
    int focus_minutes = 0;

    int plant_stage_index() const;
    const char* plant_stage_label() const;
    std::string effective_sky(int local_hour) const;
};

// Formats the 4-7-8 breathing cue for elapsed seconds in a 19s cycle.
std::string format_breathing_cue(double elapsed_sec);

std::string resolve_rincon_state_path(const std::optional<std::string>& explicit_path = std::nullopt);
RinconState load_rincon_state(const std::string& path);
bool save_rincon_state(const std::string& path, const RinconState& state);

} // namespace dw
