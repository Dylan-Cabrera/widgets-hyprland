#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace dw {

enum class PomodoroPhase {
    Focus,
    ShortBreak,
    LongBreak,
};

struct PhaseMeta {
    const char* key;
    const char* label;
    const char* label_upper;
    int default_min;
    std::array<double, 3> rgb;
};

const PhaseMeta& phase_meta(PomodoroPhase phase);

struct PomodoroState {
    std::string date_iso;
    int completed_today = 0;
    int cycle_count = 0;
    std::string task;
    int dur_focus = 25;
    int dur_short = 5;
    int dur_long = 15;

    int duration_minutes(PomodoroPhase p) const;
    int duration_seconds(PomodoroPhase p) const;
    void adjust_minutes(PomodoroPhase p, int delta);
    PomodoroPhase advance_phase(PomodoroPhase current, bool completed, const std::string& today_iso);
};

std::string resolve_pomodoro_state_path(const std::optional<std::string>& explicit_path = std::nullopt);
PomodoroState load_pomodoro_state(const std::string& path, const std::string& today_iso);
bool save_pomodoro_state(const std::string& path, const PomodoroState& state);

// Synthesizes /tmp/pomodoro-chime.wav if absent; returns path on success.
std::optional<std::string> ensure_pomodoro_chime_wav(const std::string& wav_path = "/tmp/pomodoro-chime.wav");
// Non-blocking playback via pw-play / paplay / aplay using g_spawn_async.
void play_pomodoro_chime_async();

} // namespace dw
