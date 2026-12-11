#include "pomodoro_state.hpp"
#include "date_util.hpp"

#include <glib.h>
#include <json-glib/json-glib.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace dw {

namespace {

constexpr PhaseMeta kFocusMeta{"focus", "Foco", "FOCO", 25, {1.0, 0.42, 0.42}};
constexpr PhaseMeta kShortMeta{"short", "Corto", "CORTO", 5, {0.42, 0.90, 0.69}};
constexpr PhaseMeta kLongMeta{"long", "Largo", "LARGO", 15, {0.45, 0.73, 1.0}};

void write_u16_le(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void write_u32_le(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

} // namespace

const PhaseMeta& phase_meta(PomodoroPhase phase) {
    switch (phase) {
        case PomodoroPhase::Focus: return kFocusMeta;
        case PomodoroPhase::ShortBreak: return kShortMeta;
        case PomodoroPhase::LongBreak: return kLongMeta;
    }
    return kFocusMeta;
}

int PomodoroState::duration_minutes(PomodoroPhase p) const {
    int m = 25;
    switch (p) {
        case PomodoroPhase::Focus: m = dur_focus; break;
        case PomodoroPhase::ShortBreak: m = dur_short; break;
        case PomodoroPhase::LongBreak: m = dur_long; break;
    }
    return std::clamp(m, 1, 90);
}

int PomodoroState::duration_seconds(PomodoroPhase p) const {
    return duration_minutes(p) * 60;
}

void PomodoroState::adjust_minutes(PomodoroPhase p, int delta) {
    int cur = duration_minutes(p);
    int next = std::clamp(cur + delta, 1, 90);
    switch (p) {
        case PomodoroPhase::Focus: dur_focus = next; break;
        case PomodoroPhase::ShortBreak: dur_short = next; break;
        case PomodoroPhase::LongBreak: dur_long = next; break;
    }
}

PomodoroPhase PomodoroState::advance_phase(
    PomodoroPhase current,
    bool completed,
    const std::string& today_iso
) {
    if (completed && current == PomodoroPhase::Focus) {
        if (date_iso != today_iso) {
            date_iso = today_iso;
            completed_today = 0;
        }
        ++completed_today;
        ++cycle_count;
        return (cycle_count % 4 == 0) ? PomodoroPhase::LongBreak : PomodoroPhase::ShortBreak;
    }
    if (current == PomodoroPhase::Focus) {
        return PomodoroPhase::ShortBreak;
    }
    return PomodoroPhase::Focus;
}

std::string resolve_pomodoro_state_path(const std::optional<std::string>& explicit_path) {
    if (explicit_path && !explicit_path->empty()) {
        return expand_user_path(*explicit_path);
    }
    if (const char* env_p = std::getenv("POMODORO_STATE"); env_p && *env_p) {
        return expand_user_path(env_p);
    }
    return expand_user_path("~/.local/share/pomodoro-widget/state.json");
}

PomodoroState load_pomodoro_state(const std::string& path, const std::string& today_iso) {
    PomodoroState st;
    st.date_iso = today_iso;

    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return st;
    }

    JsonParser* parser = json_parser_new();
    GError* err = nullptr;
    if (json_parser_load_from_file(parser, path.c_str(), &err)) {
        JsonNode* root = json_parser_get_root(parser);
        if (root && JSON_NODE_HOLDS_OBJECT(root)) {
            JsonObject* obj = json_node_get_object(root);
            if (json_object_has_member(obj, "date")) {
                if (const char* d = json_object_get_string_member(obj, "date"); d && *d) {
                    st.date_iso = d;
                }
            }
            if (json_object_has_member(obj, "completed_today")) {
                st.completed_today = static_cast<int>(json_object_get_int_member(obj, "completed_today"));
            }
            if (json_object_has_member(obj, "cycle_count")) {
                st.cycle_count = static_cast<int>(json_object_get_int_member(obj, "cycle_count"));
            }
            if (json_object_has_member(obj, "task")) {
                if (const char* t = json_object_get_string_member(obj, "task"); t) {
                    st.task = t;
                }
            }
            if (json_object_has_member(obj, "durations")) {
                JsonObject* durs = json_object_get_object_member(obj, "durations");
                if (durs) {
                    if (json_object_has_member(durs, "focus")) {
                        st.dur_focus = std::clamp(static_cast<int>(json_object_get_int_member(durs, "focus")), 1, 90);
                    }
                    if (json_object_has_member(durs, "short")) {
                        st.dur_short = std::clamp(static_cast<int>(json_object_get_int_member(durs, "short")), 1, 90);
                    }
                    if (json_object_has_member(durs, "long")) {
                        st.dur_long = std::clamp(static_cast<int>(json_object_get_int_member(durs, "long")), 1, 90);
                    }
                }
            }
        }
    }
    if (err) g_error_free(err);
    g_object_unref(parser);

    if (st.date_iso != today_iso) {
        st.date_iso = today_iso;
        st.completed_today = 0;
    }
    return st;
}

bool save_pomodoro_state(const std::string& path, const PomodoroState& state) {
    try {
        std::filesystem::path p(path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
    } catch (...) {
        return false;
    }

    JsonBuilder* b = json_builder_new();
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "date");
    json_builder_add_string_value(b, state.date_iso.c_str());
    json_builder_set_member_name(b, "completed_today");
    json_builder_add_int_value(b, state.completed_today);
    json_builder_set_member_name(b, "cycle_count");
    json_builder_add_int_value(b, state.cycle_count);
    json_builder_set_member_name(b, "task");
    json_builder_add_string_value(b, state.task.c_str());
    json_builder_set_member_name(b, "durations");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "focus");
    json_builder_add_int_value(b, state.dur_focus);
    json_builder_set_member_name(b, "short");
    json_builder_add_int_value(b, state.dur_short);
    json_builder_set_member_name(b, "long");
    json_builder_add_int_value(b, state.dur_long);
    json_builder_end_object(b);
    json_builder_end_object(b);

    JsonGenerator* gen = json_generator_new();
    json_generator_set_pretty(gen, TRUE);
    json_generator_set_indent(gen, 2);
    JsonNode* root = json_builder_get_root(b);
    json_generator_set_root(gen, root);

    GError* err = nullptr;
    gboolean ok = json_generator_to_file(gen, path.c_str(), &err);
    if (err) g_error_free(err);
    json_node_free(root);
    g_object_unref(gen);
    g_object_unref(b);
    return ok == TRUE;
}

std::optional<std::string> ensure_pomodoro_chime_wav(const std::string& wav_path) {
    std::error_code ec;
    if (std::filesystem::is_regular_file(wav_path, ec) && std::filesystem::file_size(wav_path, ec) > 44) {
        return wav_path;
    }

    constexpr uint32_t kSampleRate = 22050;
    constexpr double kDur = 0.45;
    constexpr double kPi = 3.14159265358979323846;
    const uint32_t n_per_note = static_cast<uint32_t>(kSampleRate * kDur);
    const uint32_t total_samples = n_per_note * 2;
    const uint32_t data_bytes = total_samples * 2;

    std::vector<uint8_t> wav;
    wav.reserve(44 + data_bytes);
    // RIFF header
    wav.insert(wav.end(), {'R', 'I', 'F', 'F'});
    write_u32_le(wav, 36 + data_bytes);
    wav.insert(wav.end(), {'W', 'A', 'V', 'E'});
    // fmt chunk
    wav.insert(wav.end(), {'f', 'm', 't', ' '});
    write_u32_le(wav, 16);
    write_u16_le(wav, 1); // PCM
    write_u16_le(wav, 1); // mono
    write_u32_le(wav, kSampleRate);
    write_u32_le(wav, kSampleRate * 2);
    write_u16_le(wav, 2);
    write_u16_le(wav, 16);
    // data chunk
    wav.insert(wav.end(), {'d', 'a', 't', 'a'});
    write_u32_le(wav, data_bytes);

    constexpr double kFreqs[2] = {523.25, 659.25};
    for (double freq : kFreqs) {
        for (uint32_t i = 0; i < n_per_note; ++i) {
            double t = static_cast<double>(i) / static_cast<double>(kSampleRate);
            double env = std::exp(-5.0 * t);
            int16_t sample = static_cast<int16_t>(14000.0 * env * std::sin(2.0 * kPi * freq * t));
            write_u16_le(wav, static_cast<uint16_t>(sample));
        }
    }

    std::ofstream ofs(wav_path, std::ios::binary);
    if (!ofs) return std::nullopt;
    ofs.write(reinterpret_cast<const char*>(wav.data()), static_cast<std::streamsize>(wav.size()));
    if (!ofs.good()) return std::nullopt;
    return wav_path;
}

void play_pomodoro_chime_async() {
    const char* players[] = {"pw-play", "paplay", "aplay"};
    gchar* player = nullptr;
    for (const char* p : players) {
        player = g_find_program_in_path(p);
        if (player) break;
    }
    if (!player) return;

    auto wav = ensure_pomodoro_chime_wav();
    if (!wav.has_value()) {
        g_free(player);
        return;
    }

    gchar* argv[] = {player, const_cast<gchar*>(wav->c_str()), nullptr};
    g_spawn_async(
        nullptr,
        argv,
        nullptr,
        static_cast<GSpawnFlags>(G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL),
        nullptr,
        nullptr,
        nullptr,
        nullptr
    );
    g_free(player);
}

} // namespace dw
