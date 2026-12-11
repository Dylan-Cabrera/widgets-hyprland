#include "constancia_service.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <unordered_set>

namespace dw {

namespace {

std::string compute_status(int done, int total) {
    if (done <= 0) return "none";
    if (total > 0 && done >= total) return "complete";
    return "partial";
}

} // namespace

std::vector<int> parse_weekdays(std::string_view raw) {
    std::set<int> days;
    size_t pos = 0;
    while (pos <= raw.size()) {
        size_t comma = raw.find(',', pos);
        if (comma == std::string_view::npos) comma = raw.size();
        std::string part = trim_string(raw.substr(pos, comma - pos));
        if (!part.empty()) {
            try {
                int d = std::stoi(part);
                if (d >= 0 && d <= 6) days.insert(d);
            } catch (...) {
            }
        }
        if (comma == raw.size()) break;
        pos = comma + 1;
    }
    return std::vector<int>(days.begin(), days.end());
}

std::string format_weekdays(const std::vector<int>& weekdays) {
    std::set<int> cleaned;
    for (int d : weekdays) {
        if (d >= 0 && d <= 6) cleaned.insert(d);
    }
    if (cleaned.empty()) {
        throw std::invalid_argument("Debe seleccionar al menos un día de la semana.");
    }
    std::string out;
    for (int d : cleaned) {
        if (!out.empty()) out.push_back(',');
        out += std::to_string(d);
    }
    return out;
}

std::string tier_for_streak_day(int streak_day) {
    if (streak_day > 0 && (streak_day % 7 == 0)) {
        int week_num = streak_day / 7;
        return (week_num % 2 == 1) ? TIER_SEMI_LEGENDARY : TIER_LEGENDARY;
    }
    return TIER_NORMAL;
}

ConstanciaService::ConstanciaService(
    ConstanciaDb& db,
    PokemonCatalog& catalog,
    std::optional<uint32_t> seed
) : db_(db), catalog_(catalog) {
    if (seed.has_value()) {
        rng_.seed(*seed);
    } else {
        std::random_device rd;
        rng_.seed(rd());
    }
}

bool ConstanciaService::has_any_active_routines() const {
    return !db_.fetch_active_routines().empty();
}

std::vector<RoutineItem> ConstanciaService::list_routines_for_date(const Date& day) const {
    int wd = day.weekday();
    auto completed_ids = db_.fetch_routine_logs_for_date(day.to_iso());
    std::vector<RoutineItem> items;
    for (const auto& row : db_.fetch_active_routines()) {
        auto wds = parse_weekdays(row.weekdays);
        if (std::find(wds.begin(), wds.end(), wd) == wds.end()) {
            continue;
        }
        RoutineItem item;
        item.id = row.id;
        item.title = row.title;
        item.time_hint = row.time_hint;
        item.weekdays = std::move(wds);
        item.sort_order = row.sort_order;
        item.archived = row.archived;
        item.done = completed_ids.contains(row.id);
        items.push_back(std::move(item));
    }
    std::sort(items.begin(), items.end(), [](const RoutineItem& a, const RoutineItem& b) {
        bool a_empty = a.time_hint.empty();
        bool b_empty = b.time_hint.empty();
        if (a_empty != b_empty) return !a_empty;
        if (a.time_hint != b.time_hint) return a.time_hint < b.time_hint;
        if (a.sort_order != b.sort_order) return a.sort_order < b.sort_order;
        return a.id < b.id;
    });
    return items;
}

int ConstanciaService::add_routine(
    const std::string& title,
    const std::string& time_hint,
    const std::vector<int>& weekdays
) {
    std::string cleaned = trim_string(title);
    if (cleaned.empty()) {
        throw std::invalid_argument("El título de la rutina no puede estar vacío.");
    }
    std::string cleaned_time = trim_string(time_hint);
    std::string wd_str = format_weekdays(weekdays.empty() ? std::vector<int>{0,1,2,3,4,5,6} : weekdays);
    return db_.insert_routine(cleaned, cleaned_time, wd_str);
}

bool ConstanciaService::toggle_routine(int routine_id, const Date& day) {
    std::string iso = day.to_iso();
    bool currently_done = db_.is_routine_done(routine_id, iso);
    bool new_state = !currently_done;
    db_.set_routine_log(routine_id, iso, new_state);
    return new_state;
}

void ConstanciaService::archive_routine(int routine_id) {
    db_.archive_routine(routine_id);
}

std::vector<int> ConstanciaService::seed_starter_routines() {
    std::vector<int> ids;
    ids.push_back(add_routine("Bloque de estudio enfocado (45 min)", "09:00", {0, 1, 2, 3, 4, 5}));
    ids.push_back(add_routine("Práctica y ejercicios", "15:00", {0, 1, 2, 3, 4}));
    ids.push_back(add_routine("Repaso y notas del día (15 min)", "20:00", {0, 1, 2, 3, 4, 5, 6}));
    return ids;
}

std::vector<GoalItem> ConstanciaService::list_goals_for_date(const Date& day) const {
    auto rows = db_.fetch_goals_for_date(day.to_iso());
    std::vector<GoalItem> out;
    out.reserve(rows.size());
    for (const auto& r : rows) {
        GoalItem g;
        g.id = r.id;
        g.title = r.title;
        g.target_date = parse_iso_date(r.target_date).value_or(day);
        g.done = r.done;
        out.push_back(std::move(g));
    }
    return out;
}

int ConstanciaService::add_goal(const std::string& title, const Date& target_date) {
    std::string cleaned = trim_string(title);
    if (cleaned.empty()) {
        throw std::invalid_argument("La meta no puede estar vacía.");
    }
    return db_.insert_goal(cleaned, target_date.to_iso());
}

bool ConstanciaService::toggle_goal(int goal_id) {
    return db_.toggle_goal(goal_id);
}

void ConstanciaService::delete_goal(int goal_id) {
    db_.delete_goal(goal_id);
}

int ConstanciaService::count_yesterday_pending_goals(std::optional<Date> today) const {
    Date ref = today.value_or(today_local());
    return db_.count_pending_goals_for_date(ref.add_days(-1).to_iso());
}

int ConstanciaService::carry_over_yesterday_goals(std::optional<Date> today) {
    Date ref = today.value_or(today_local());
    return db_.move_pending_goals(ref.add_days(-1).to_iso(), ref.to_iso());
}

std::pair<int, int> ConstanciaService::get_day_progress(const Date& day) const {
    std::string iso = day.to_iso();
    auto active_routines = list_routines_for_date(day);
    std::set<int> union_ids;
    for (const auto& r : active_routines) union_ids.insert(r.id);

    auto logged_ids = db_.fetch_routine_logs_for_date(iso);
    for (int id : logged_ids) union_ids.insert(id);

    int routines_done = static_cast<int>(logged_ids.size());
    int routines_total = static_cast<int>(union_ids.size());

    auto goals = list_goals_for_date(day);
    int goals_done = 0;
    for (const auto& g : goals) {
        if (g.done) ++goals_done;
    }
    int goals_total = static_cast<int>(goals.size());

    return {routines_done + goals_done, routines_total + goals_total};
}

std::map<Date, DaySummary> ConstanciaService::get_month_summary(int year, int month) const {
    auto [_, num_days] = month_range(year, month);
    Date start{year, month, 1};
    Date end{year, month, num_days};

    std::array<std::set<int>, 7> active_by_wd;
    for (const auto& row : db_.fetch_active_routines()) {
        for (int wd : parse_weekdays(row.weekdays)) {
            if (wd >= 0 && wd <= 6) active_by_wd[static_cast<size_t>(wd)].insert(row.id);
        }
    }

    auto logs_by_date = db_.fetch_routine_logs_in_range(start.to_iso(), end.to_iso());
    auto goals_by_date = db_.fetch_goals_in_range(start.to_iso(), end.to_iso());

    std::map<Date, DaySummary> summaries;
    for (int day_num = 1; day_num <= num_days; ++day_num) {
        Date d{year, month, day_num};
        std::string iso = d.to_iso();
        const auto& scheduled_ids = active_by_wd[static_cast<size_t>(d.weekday())];
        std::set<int> union_ids = scheduled_ids;
        int routines_done = 0;
        if (auto it = logs_by_date.find(iso); it != logs_by_date.end()) {
            routines_done = static_cast<int>(it->second.size());
            union_ids.insert(it->second.begin(), it->second.end());
        }
        int routines_total = static_cast<int>(union_ids.size());

        int goals_done = 0, goals_total = 0;
        if (auto it = goals_by_date.find(iso); it != goals_by_date.end()) {
            goals_done = it->second.first;
            goals_total = it->second.second;
        }

        DaySummary s;
        s.day = d;
        s.routines_done = routines_done;
        s.routines_total = routines_total;
        s.goals_done = goals_done;
        s.goals_total = goals_total;
        s.status = compute_status(s.done_total(), s.items_total());
        summaries.emplace(d, std::move(s));
    }
    return summaries;
}

int ConstanciaService::get_streak(std::optional<Date> today) const {
    Date ref = today.value_or(today_local());
    auto active_dates = db_.fetch_active_dates_up_to(ref.to_iso());

    Date cursor = ref;
    if (active_dates.contains(ref.to_iso())) {
        cursor = ref;
    } else if (active_dates.contains(ref.add_days(-1).to_iso())) {
        cursor = ref.add_days(-1);
    } else {
        return 0;
    }

    int streak = 0;
    while (active_dates.contains(cursor.to_iso())) {
        ++streak;
        cursor = cursor.add_days(-1);
    }
    return streak;
}

PokedexEntry ConstanciaService::row_to_pokedex_entry(const PokedexUnlockRow& row) const {
    auto sp = catalog_.get_species(row.pokemon_name);
    PokedexEntry e;
    e.streak_day = row.streak_day;
    e.pokemon_name = row.pokemon_name;
    e.display_name = sp ? sp->display_name : format_pokemon_display_name(row.pokemon_name);
    e.dex_number = row.dex_number;
    e.tier = row.tier;
    e.is_shiny = row.is_shiny;
    e.unlocked_date = parse_iso_date(row.unlocked_date).value_or(today_local());
    return e;
}

std::vector<PokedexEntry> ConstanciaService::list_pokedex_entries() const {
    auto rows = db_.fetch_pokedex_unlocks();
    std::vector<PokedexEntry> out;
    out.reserve(rows.size());
    for (const auto& r : rows) {
        out.push_back(row_to_pokedex_entry(r));
    }
    return out;
}

std::optional<PokedexEntry> ConstanciaService::get_pokedex_entry(int streak_day) const {
    auto row = db_.fetch_pokedex_unlock_by_day(streak_day);
    if (!row) return std::nullopt;
    return row_to_pokedex_entry(*row);
}

std::optional<PokedexEntry> ConstanciaService::get_latest_pokedex_entry() const {
    auto entries = list_pokedex_entries();
    if (entries.empty()) return std::nullopt;
    return entries.back();
}

PokedexStats ConstanciaService::get_pokedex_stats() const {
    auto entries = list_pokedex_entries();
    PokedexStats st;
    st.total_unlocked = static_cast<int>(entries.size());
    st.max_streak_day = entries.empty() ? 0 : entries.back().streak_day;
    for (const auto& e : entries) {
        if (e.tier == TIER_SEMI_LEGENDARY) ++st.semi_legendary_count;
        else if (e.tier == TIER_LEGENDARY) ++st.legendary_count;
        if (e.is_shiny) ++st.shiny_count;
    }
    return st;
}

WeeklyMilestoneStatus ConstanciaService::get_weekly_milestone_status(std::optional<Date> today) const {
    int streak = get_streak(today);
    if (streak == 0) {
        return WeeklyMilestoneStatus{0, 1, 0, 7, 7, tier_for_streak_day(7)};
    }
    int rem = streak % 7;
    if (rem == 0) {
        int next_ms = streak + 7;
        return WeeklyMilestoneStatus{streak, next_ms / 7, 7, 7, next_ms, tier_for_streak_day(next_ms)};
    }
    int next_ms = ((streak / 7) + 1) * 7;
    return WeeklyMilestoneStatus{streak, next_ms / 7, rem, 7 - rem, next_ms, tier_for_streak_day(next_ms)};
}

std::vector<PokedexEntry> ConstanciaService::evaluate_streak_unlocks(std::optional<Date> today) {
    Date ref = today.value_or(today_local());
    int current_streak = get_streak(ref);
    if (current_streak <= 0) return {};

    auto existing_rows = db_.fetch_pokedex_unlocks();
    std::unordered_set<int> existing_days;
    std::unordered_set<std::string> used_names;
    for (const auto& r : existing_rows) {
        existing_days.insert(r.streak_day);
        used_names.insert(r.pokemon_name);
    }

    std::vector<PokedexEntry> newly_unlocked;
    for (int streak_day = 1; streak_day <= current_streak; ++streak_day) {
        if (existing_days.contains(streak_day)) continue;

        std::string tier = tier_for_streak_day(streak_day);
        const auto* pool = &catalog_.get_pool(tier);
        if (pool->empty()) pool = &catalog_.get_pool(TIER_NORMAL);
        if (pool->empty()) continue;

        std::vector<const PokemonSpecies*> available;
        for (const auto& sp : *pool) {
            if (!used_names.contains(sp.name)) {
                available.push_back(&sp);
            }
        }
        bool pool_exhausted = available.empty();
        const PokemonSpecies* chosen = nullptr;
        if (pool_exhausted) {
            std::uniform_int_distribution<size_t> dist(0, pool->size() - 1);
            chosen = &(*pool)[dist(rng_)];
        } else {
            std::uniform_int_distribution<size_t> dist(0, available.size() - 1);
            chosen = available[dist(rng_)];
        }

        bool is_weekly = (streak_day % 7 == 0);
        int shiny_denom = is_weekly ? SHINY_ODDS_WEEKLY : SHINY_ODDS_NORMAL;
        if (pool_exhausted) {
            shiny_denom = std::max(4, shiny_denom / 2);
        }
        std::uniform_int_distribution<int> shiny_dist(0, shiny_denom - 1);
        bool is_shiny = (shiny_dist(rng_) == 0);

        if (db_.insert_pokedex_unlock(streak_day, chosen->name, chosen->dex_number, tier, is_shiny, ref.to_iso())) {
            used_names.insert(chosen->name);
            existing_days.insert(streak_day);
            newly_unlocked.push_back(PokedexEntry{
                streak_day,
                chosen->name,
                chosen->display_name,
                chosen->dex_number,
                tier,
                is_shiny,
                ref,
            });
        }
    }
    return newly_unlocked;
}

} // namespace dw
