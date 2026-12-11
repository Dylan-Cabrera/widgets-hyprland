#pragma once

#include <sqlite3.h>

#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace dw {

struct RoutineRow {
    int id = 0;
    std::string title;
    std::string time_hint;
    std::string weekdays;
    int sort_order = 0;
    bool archived = false;
    std::string created_at;
};

struct GoalRow {
    int id = 0;
    std::string title;
    std::string target_date;
    bool done = false;
    std::optional<std::string> completed_at;
    std::string created_at;
};

struct PokedexUnlockRow {
    int streak_day = 0;
    std::string pokemon_name;
    int dex_number = 0;
    std::string tier;
    bool is_shiny = false;
    std::string unlocked_date;
    std::string unlocked_at;
};

std::string resolve_constancia_db_path(const std::optional<std::string>& explicit_path = std::nullopt);

class ConstanciaDb {
public:
    explicit ConstanciaDb(const std::optional<std::string>& path = std::nullopt);
    ~ConstanciaDb();

    ConstanciaDb(const ConstanciaDb&) = delete;
    ConstanciaDb& operator=(const ConstanciaDb&) = delete;

    const std::string& path() const { return path_; }

    // Routines
    int insert_routine(
        const std::string& title,
        const std::string& time_hint = "",
        const std::string& weekdays = "0,1,2,3,4,5,6",
        std::optional<int> sort_order = std::nullopt
    );
    std::vector<RoutineRow> fetch_active_routines() const;
    void archive_routine(int routine_id);

    std::set<int> fetch_routine_logs_for_date(const std::string& date_iso) const;
    std::unordered_map<std::string, std::set<int>> fetch_routine_logs_in_range(
        const std::string& start_iso,
        const std::string& end_iso
    ) const;
    void set_routine_log(int routine_id, const std::string& date_iso, bool done);
    bool is_routine_done(int routine_id, const std::string& date_iso) const;

    // Goals
    int insert_goal(const std::string& title, const std::string& target_date_iso);
    std::vector<GoalRow> fetch_goals_for_date(const std::string& date_iso) const;
    std::unordered_map<std::string, std::pair<int, int>> fetch_goals_in_range(
        const std::string& start_iso,
        const std::string& end_iso
    ) const;
    bool toggle_goal(int goal_id);
    void delete_goal(int goal_id);
    int count_pending_goals_for_date(const std::string& date_iso) const;
    int move_pending_goals(const std::string& from_date_iso, const std::string& to_date_iso);

    // Activity / Streak
    std::set<std::string> fetch_active_dates_up_to(const std::string& end_iso) const;

    // Pokédex unlocks
    bool insert_pokedex_unlock(
        int streak_day,
        const std::string& pokemon_name,
        int dex_number,
        const std::string& tier,
        bool is_shiny,
        const std::string& unlocked_date_iso
    );
    std::vector<PokedexUnlockRow> fetch_pokedex_unlocks() const;
    std::optional<PokedexUnlockRow> fetch_pokedex_unlock_by_day(int streak_day) const;

private:
    void exec_simple(const char* sql) const;

    std::string path_;
    sqlite3* db_ = nullptr;
};

} // namespace dw
