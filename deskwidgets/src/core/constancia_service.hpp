#pragma once

#include "constancia_db.hpp"
#include "date_util.hpp"
#include "pokemon.hpp"

#include <map>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace dw {

inline constexpr int SHINY_ODDS_NORMAL = 64;
inline constexpr int SHINY_ODDS_WEEKLY = 16;

std::vector<int> parse_weekdays(std::string_view raw);
std::string format_weekdays(const std::vector<int>& weekdays);
std::string tier_for_streak_day(int streak_day);

struct RoutineItem {
    int id = 0;
    std::string title;
    std::string time_hint;
    std::vector<int> weekdays;
    int sort_order = 0;
    bool archived = false;
    bool done = false;
};

struct GoalItem {
    int id = 0;
    std::string title;
    Date target_date;
    bool done = false;
};

struct DaySummary {
    Date day;
    int routines_done = 0;
    int routines_total = 0;
    int goals_done = 0;
    int goals_total = 0;
    std::string status; // "none" | "partial" | "complete"

    int done_total() const { return routines_done + goals_done; }
    int items_total() const { return routines_total + goals_total; }
};

struct PokedexEntry {
    int streak_day = 0;
    std::string pokemon_name;
    std::string display_name;
    int dex_number = 0;
    std::string tier;
    bool is_shiny = false;
    Date unlocked_date;

    bool is_weekly_milestone() const { return streak_day > 0 && (streak_day % 7 == 0); }
};

struct WeeklyMilestoneStatus {
    int current_streak = 0;
    int week_number = 1;
    int days_into_week = 0;
    int days_remaining = 7;
    int next_milestone_day = 7;
    std::string next_tier;
};

struct PokedexStats {
    int total_unlocked = 0;
    int max_streak_day = 0;
    int semi_legendary_count = 0;
    int legendary_count = 0;
    int shiny_count = 0;
};

class ConstanciaService {
public:
    ConstanciaService(ConstanciaDb& db, PokemonCatalog& catalog, std::optional<uint32_t> seed = std::nullopt);

    PokemonCatalog& catalog() { return catalog_; }
    const PokemonCatalog& catalog() const { return catalog_; }

    // Routines
    bool has_any_active_routines() const;
    std::vector<RoutineItem> list_routines_for_date(const Date& day) const;
    int add_routine(const std::string& title, const std::string& time_hint = "", const std::vector<int>& weekdays = {0,1,2,3,4,5,6});
    bool toggle_routine(int routine_id, const Date& day);
    void archive_routine(int routine_id);
    std::vector<int> seed_starter_routines();

    // Goals
    std::vector<GoalItem> list_goals_for_date(const Date& day) const;
    int add_goal(const std::string& title, const Date& target_date);
    bool toggle_goal(int goal_id);
    void delete_goal(int goal_id);
    int count_yesterday_pending_goals(std::optional<Date> today = std::nullopt) const;
    int carry_over_yesterday_goals(std::optional<Date> today = std::nullopt);

    // Progress, Calendar & Streak
    std::pair<int, int> get_day_progress(const Date& day) const;
    std::map<Date, DaySummary> get_month_summary(int year, int month) const;
    int get_streak(std::optional<Date> today = std::nullopt) const;

    // Pokédex Rewards
    std::vector<PokedexEntry> list_pokedex_entries() const;
    std::optional<PokedexEntry> get_pokedex_entry(int streak_day) const;
    std::optional<PokedexEntry> get_latest_pokedex_entry() const;
    PokedexStats get_pokedex_stats() const;
    WeeklyMilestoneStatus get_weekly_milestone_status(std::optional<Date> today = std::nullopt) const;
    std::vector<PokedexEntry> evaluate_streak_unlocks(std::optional<Date> today = std::nullopt);

private:
    PokedexEntry row_to_pokedex_entry(const PokedexUnlockRow& row) const;

    ConstanciaDb& db_;
    PokemonCatalog& catalog_;
    std::mt19937 rng_;
};

} // namespace dw
