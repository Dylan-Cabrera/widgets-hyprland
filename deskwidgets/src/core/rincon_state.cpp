#include "rincon_state.hpp"
#include "date_util.hpp"

#include <json-glib/json-glib.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>

namespace dw {

int RinconState::plant_stage_index() const {
    if (focus_minutes >= 120) return 4;
    if (focus_minutes >= 75) return 3;
    if (focus_minutes >= 35) return 2;
    if (focus_minutes >= 10) return 1;
    return 0;
}

const char* RinconState::plant_stage_label() const {
    return RINCON_PLANT_STAGES[static_cast<size_t>(plant_stage_index())];
}

std::string RinconState::effective_sky(int local_hour) const {
    if (sky != "auto") return sky;
    if (local_hour >= 17 && local_hour <= 20) return "tarde";
    if (local_hour >= 6 && local_hour < 17) return "lluvia";
    return "noche";
}

std::string format_breathing_cue(double elapsed_sec) {
    double cycle = std::fmod(elapsed_sec, 19.0);
    if (cycle < 0.0) cycle += 19.0;
    if (cycle < 4.0) {
        int rem = static_cast<int>(4.0 - cycle) + 1;
        return "● Inhalá suave… (" + std::to_string(rem) + "s)";
    }
    if (cycle < 11.0) {
        int rem = static_cast<int>(11.0 - cycle) + 1;
        return "◉ Sostené… (" + std::to_string(rem) + "s)";
    }
    int rem = static_cast<int>(19.0 - cycle) + 1;
    return "○ Exhalá lento… (" + std::to_string(rem) + "s)";
}

std::string resolve_rincon_state_path(const std::optional<std::string>& explicit_path) {
    if (explicit_path && !explicit_path->empty()) {
        return expand_user_path(*explicit_path);
    }
    if (const char* env_p = std::getenv("RINCON_STATE"); env_p && *env_p) {
        return expand_user_path(env_p);
    }
    return expand_user_path("~/.local/share/rincon-widget/state.json");
}

RinconState load_rincon_state(const std::string& path) {
    RinconState st;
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
            if (json_object_has_member(obj, "sky")) {
                if (const char* s = json_object_get_string_member(obj, "sky"); s && *s) {
                    std::string v(s);
                    if (v == "auto" || v == "lluvia" || v == "tarde" || v == "noche") {
                        st.sky = v;
                    }
                }
            }
            if (json_object_has_member(obj, "lamp")) {
                st.lamp = json_object_get_boolean_member(obj, "lamp") != FALSE;
            }
            if (json_object_has_member(obj, "focus_minutes")) {
                int fm = static_cast<int>(json_object_get_int_member(obj, "focus_minutes"));
                st.focus_minutes = fm > 0 ? fm : 0;
            }
        }
    }
    if (err) g_error_free(err);
    g_object_unref(parser);
    return st;
}

bool save_rincon_state(const std::string& path, const RinconState& state) {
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
    json_builder_set_member_name(b, "sky");
    json_builder_add_string_value(b, state.sky.c_str());
    json_builder_set_member_name(b, "lamp");
    json_builder_add_boolean_value(b, state.lamp ? TRUE : FALSE);
    json_builder_set_member_name(b, "focus_minutes");
    json_builder_add_int_value(b, state.focus_minutes);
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

} // namespace dw
