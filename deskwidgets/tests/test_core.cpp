#include "core/constancia_db.hpp"
#include "core/constancia_service.hpp"
#include "core/date_util.hpp"
#include "core/pokemon.hpp"
#include "core/pomodoro_state.hpp"
#include "core/rincon_state.hpp"

#include <cairo/cairo.h>

#include <cassert>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>

using namespace dw;

namespace {

int tests_passed = 0;

void check(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        std::exit(1);
    }
    ++tests_passed;
}

void test_dates() {
    Date d{2026, 12, 9};
    check(d.to_iso() == "2026-12-09", "Date::to_iso");
    check(d.weekday() == 2, "2026-12-09 is Wednesday (2)");
    check(format_spanish_date(d) == "Miércoles 9 dic", "format_spanish_date");
    check(format_spanish_month(2026, 12) == "Diciembre 2026", "format_spanish_month");

    auto parsed = parse_iso_date("2026-12-09");
    check(parsed.has_value() && *parsed == d, "parse_iso_date");
    check(d.add_days(1) == (Date{2026, 12, 10}), "add_days +1");
    check(d.add_days(-9) == (Date{2026, 11, 30}), "add_days cross month");
    check(days_in_month(2024, 2) == 29, "leap year Feb");
    check(days_in_month(2026, 2) == 28, "non-leap year Feb");
    auto [first_wd, num_days] = month_range(2026, 12);
    check(first_wd == 1 && num_days == 31, "Dec 2026 starts Tuesday, 31 days");
}

void test_constancia_db_and_service() {
    ConstanciaDb db(":memory:");
    PokemonCatalog cat;
    ConstanciaService svc(db, cat, 42u);

    Date today{2026, 12, 9};
    Date yesterday = today.add_days(-1);

    check(!svc.has_any_active_routines(), "initially no routines");
    auto ids = svc.seed_starter_routines();
    check(ids.size() == 3, "seeded 3 starter routines");
    check(svc.has_any_active_routines(), "has active routines");

    auto routines = svc.list_routines_for_date(today);
    check(routines.size() == 3, "all 3 starter routines scheduled on Wednesday");
    check(routines[0].time_hint == "09:00", "sorted by time_hint");

    // Toggle routine on yesterday -> streak should stay alive today (grace period)
    check(svc.toggle_routine(routines[0].id, yesterday) == true, "toggle routine yesterday on");
    check(svc.get_streak(today) == 1, "streak alive via yesterday grace");

    // Toggle routine today -> streak becomes 2
    check(svc.toggle_routine(routines[0].id, today) == true, "toggle routine today on");
    check(svc.get_streak(today) == 2, "streak becomes 2");

    // Goals & carry-over
    int g1 = svc.add_goal("Repasar punteros", yesterday);
    check(g1 > 0, "add goal yesterday");
    check(svc.count_yesterday_pending_goals(today) == 1, "1 pending goal yesterday");
    check(svc.carry_over_yesterday_goals(today) == 1, "carried over 1 goal");
    check(svc.count_yesterday_pending_goals(today) == 0, "0 pending goals yesterday after carry-over");

    auto goals_today = svc.list_goals_for_date(today);
    check(goals_today.size() == 1 && !goals_today[0].done, "goal moved to today");
    check(svc.toggle_goal(goals_today[0].id) == true, "toggle goal done");

    auto [done, total] = svc.get_day_progress(today);
    check(done == 2 && total == 4, "day progress 2/4 (1 routine + 1 goal done of 3+1)");

    // Month summary
    auto summary = svc.get_month_summary(2026, 12);
    check(summary.size() == 31, "31 days in Dec summary");
    check(summary.at(today).status == "partial", "today is partial");

    // Archive routine
    svc.archive_routine(routines[2].id);
    check(svc.list_routines_for_date(today).size() == 2, "archived routine excluded");
}

void test_pokedex_tiers_and_unlocks() {
    check(tier_for_streak_day(1) == TIER_NORMAL, "day 1 normal");
    check(tier_for_streak_day(6) == TIER_NORMAL, "day 6 normal");
    check(tier_for_streak_day(7) == TIER_SEMI_LEGENDARY, "day 7 semi_legendary");
    check(tier_for_streak_day(14) == TIER_LEGENDARY, "day 14 legendary");
    check(tier_for_streak_day(21) == TIER_SEMI_LEGENDARY, "day 21 semi_legendary");
    check(tier_for_streak_day(28) == TIER_LEGENDARY, "day 28 legendary");

    ConstanciaDb db(":memory:");
    PokemonCatalog cat;
    ConstanciaService svc(db, cat, 1337u);

    int rid = svc.add_routine("Estudio", "09:00");
    Date end{2026, 12, 14};
    // Build a 14-day streak
    for (int i = 0; i < 14; ++i) {
        svc.toggle_routine(rid, end.add_days(-i));
    }
    check(svc.get_streak(end) == 14, "14-day streak");

    auto unlocked = svc.evaluate_streak_unlocks(end);
    check(unlocked.size() == 14, "unlocked 14 pokemon");
    check(unlocked[6].streak_day == 7 && unlocked[6].tier == TIER_SEMI_LEGENDARY, "day 7 is semi_legendary");
    check(unlocked[13].streak_day == 14 && unlocked[13].tier == TIER_LEGENDARY, "day 14 is legendary");

    // Ensure no duplicates in the 14 draws
    std::set<std::string> names;
    for (const auto& e : unlocked) names.insert(e.pokemon_name);
    check(names.size() == 14 || cat.using_fallback(), "unique pokemon drawn");

    // Re-evaluating should not create new unlocks
    auto again = svc.evaluate_streak_unlocks(end);
    check(again.empty(), "evaluate_streak_unlocks is idempotent");

    auto stats = svc.get_pokedex_stats();
    check(stats.total_unlocked == 14, "total unlocked 14");
    check(stats.semi_legendary_count == 1, "1 semi_legendary");
    check(stats.legendary_count == 1, "1 legendary");

    auto ms = svc.get_weekly_milestone_status(end);
    check(ms.next_milestone_day == 21 && ms.next_tier == TIER_SEMI_LEGENDARY, "next milestone after 14 is 21 semi");
}

void test_ansi_sprite_parser() {
    // 2 columns: col 0 has top=red, bot=green ('▀'); col 1 has top=transparent, bot=blue ('▄')
    std::string ansi =
        "  \n"
        " \x1b[38;2;255;0;0;48;2;0;255;0m▀\x1b[0;38;2;0;0;255m▄\x1b[0m \n";
    SpriteImage img = parse_ansi_halfblocks(ansi, true);
    check(img.width == 2 && img.height == 2, "cropped sprite is 2x2");
    // (0,0) red
    check(img.rgba[0] == 255 && img.rgba[1] == 0 && img.rgba[2] == 0 && img.rgba[3] == 255, "px(0,0) red");
    // (1,0) transparent
    check(img.rgba[4 + 3] == 0, "px(1,0) transparent");
    // (0,1) green
    check(img.rgba[8 + 0] == 0 && img.rgba[8 + 1] == 255 && img.rgba[8 + 2] == 0 && img.rgba[8 + 3] == 255, "px(0,1) green");
    // (1,1) blue
    check(img.rgba[12 + 0] == 0 && img.rgba[12 + 1] == 0 && img.rgba[12 + 2] == 255 && img.rgba[12 + 3] == 255, "px(1,1) blue");

    auto sil = img.to_silhouette({80, 90, 100}, 200);
    check(sil.rgba[0] == 80 && sil.rgba[1] == 90 && sil.rgba[2] == 100 && sil.rgba[3] == 200, "silhouette rgb+alpha");
    check(sil.rgba[4 + 3] == 0, "silhouette preserves transparency");

    // Real Pikachu sprite test if pokemon-colorscripts is installed
    PokemonCatalog cat;
    if (!cat.using_fallback()) {
        const SpriteImage* pika = cat.load_sprite("pikachu", false);
        check(pika != nullptr && pika->width > 8 && pika->height > 8, "real pikachu sprite decoded");
        auto argb = pika->to_cairo_argb32();
        int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, pika->width);
        cairo_surface_t* surf = cairo_image_surface_create_for_data(
            argb.data(), CAIRO_FORMAT_ARGB32, pika->width, pika->height, stride
        );
        check(cairo_surface_status(surf) == CAIRO_STATUS_SUCCESS, "cairo surface created for pikachu");
        cairo_surface_destroy(surf);
    }
}

void test_pomodoro_state() {
    std::string tmp = "/tmp/deskwidgets-test-pomo.json";
    std::filesystem::remove(tmp);

    PomodoroState st = load_pomodoro_state(tmp, "2026-12-09");
    check(st.dur_focus == 25 && st.dur_short == 5 && st.dur_long == 15, "default durations");
    st.adjust_minutes(PomodoroPhase::Focus, -30);
    check(st.dur_focus == 1, "clamped min 1");
    st.adjust_minutes(PomodoroPhase::Focus, 200);
    check(st.dur_focus == 90, "clamped max 90");
    st.dur_focus = 25;

    // 4 completed focus cycles -> LongBreak on 4th
    check(st.advance_phase(PomodoroPhase::Focus, true, "2026-12-09") == PomodoroPhase::ShortBreak, "cycle 1 -> short");
    check(st.advance_phase(PomodoroPhase::Focus, true, "2026-12-09") == PomodoroPhase::ShortBreak, "cycle 2 -> short");
    check(st.advance_phase(PomodoroPhase::Focus, true, "2026-12-09") == PomodoroPhase::ShortBreak, "cycle 3 -> short");
    check(st.advance_phase(PomodoroPhase::Focus, true, "2026-12-09") == PomodoroPhase::LongBreak, "cycle 4 -> long");
    check(st.completed_today == 4 && st.cycle_count == 4, "4 completed today");

    st.task = "Escribir tests en C++";
    check(save_pomodoro_state(tmp, st), "save pomodoro state");

    // Reload same day -> preserves completed_today
    PomodoroState same_day = load_pomodoro_state(tmp, "2026-12-09");
    check(same_day.completed_today == 4 && same_day.task == "Escribir tests en C++", "reload same day");

    // Reload next day -> resets completed_today, keeps cycle_count & task
    PomodoroState next_day = load_pomodoro_state(tmp, "2026-12-10");
    check(next_day.completed_today == 0 && next_day.cycle_count == 4, "daily rollover resets completed_today");

    // WAV chime synthesis
    std::string wav = "/tmp/deskwidgets-test-chime.wav";
    std::filesystem::remove(wav);
    auto out_wav = ensure_pomodoro_chime_wav(wav);
    check(out_wav.has_value() && std::filesystem::file_size(wav) > 10000, "chime WAV synthesized");

    std::filesystem::remove(tmp);
    std::filesystem::remove(wav);
}

void test_rincon_state() {
    std::string tmp = "/tmp/deskwidgets-test-rincon.json";
    std::filesystem::remove(tmp);

    RinconState st;
    st.sky = "auto";
    check(st.effective_sky(18) == "tarde", "18h auto -> tarde");
    check(st.effective_sky(10) == "lluvia", "10h auto -> lluvia");
    check(st.effective_sky(23) == "noche", "23h auto -> noche");
    st.sky = "noche";
    check(st.effective_sky(10) == "noche", "manual sky overrides auto");

    st.focus_minutes = 0;   check(st.plant_stage_index() == 0, "stage 0 Semilla");
    st.focus_minutes = 10;  check(st.plant_stage_index() == 1, "stage 1 Brote");
    st.focus_minutes = 35;  check(st.plant_stage_index() == 2, "stage 2 Hoja nueva");
    st.focus_minutes = 75;  check(st.plant_stage_index() == 3, "stage 3 Pimpollo");
    st.focus_minutes = 212; check(st.plant_stage_index() == 4, "stage 4 En flor");

    check(format_breathing_cue(1.0).find("Inhalá") != std::string::npos, "breathing inhale");
    check(format_breathing_cue(6.0).find("Sostené") != std::string::npos, "breathing hold");
    check(format_breathing_cue(14.0).find("Exhalá") != std::string::npos, "breathing exhale");

    st.lamp = false;
    check(save_rincon_state(tmp, st), "save rincon state");
    RinconState loaded = load_rincon_state(tmp);
    check(loaded.sky == "noche" && loaded.lamp == false && loaded.focus_minutes == 212, "reload rincon state");

    std::filesystem::remove(tmp);
}

} // namespace

int main() {
    test_dates();
    test_constancia_db_and_service();
    test_pokedex_tiers_and_unlocks();
    test_ansi_sprite_parser();
    test_pomodoro_state();
    test_rincon_state();
    std::cout << "[OK] All " << tests_passed << " core assertions passed!\n";
    return 0;
}
