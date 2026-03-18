#include "session_store.hpp"

#include "knot3d/utils.hpp"

#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

std::optional<int> optional_int(const nlohmann::json& payload, const char* key) {
  if (!payload.contains(key) || payload.at(key).is_null()) {
    return std::nullopt;
  }
  return payload.at(key).get<int>();
}

std::optional<std::string> optional_string(const nlohmann::json& payload, const char* key) {
  if (!payload.contains(key) || payload.at(key).is_null()) {
    return std::nullopt;
  }
  return payload.at(key).get<std::string>();
}

std::optional<std::filesystem::path> optional_path(const nlohmann::json& payload, const char* key) {
  if (!payload.contains(key) || payload.at(key).is_null()) {
    return std::nullopt;
  }
  return std::filesystem::path(payload.at(key).get<std::string>());
}

ViewportDisplayPreferences load_display_preferences(const nlohmann::json& payload) {
  ViewportDisplayPreferences preferences;
  if (!payload.contains("display_preferences") || !payload.at("display_preferences").is_object()) {
    return preferences;
  }

  const nlohmann::json& display = payload.at("display_preferences");
  preferences.tube_radius = display.value("tube_radius", preferences.tube_radius);
  preferences.show_axes = display.value("show_axes", preferences.show_axes);
  preferences.lighting_preset = display.value("lighting_preset", preferences.lighting_preset);
  return preferences;
}

}  // namespace

std::filesystem::path SessionStore::save(const SessionState& state, const std::filesystem::path& path) const {
  write_json(path, nlohmann::json(state));
  return path;
}

SessionState SessionStore::load(const std::filesystem::path& path) const {
  const nlohmann::json payload = nlohmann::json::parse(std::ifstream(path));
  if (!payload.contains("version")) {
    throw std::runtime_error("Session payload is missing its required version field");
  }

  const int version = payload.at("version").get<int>();
  if (version != SessionStore::version) {
    throw std::runtime_error(
        "Unsupported session payload version " + std::to_string(version) +
        "; expected version " + std::to_string(SessionStore::version));
  }

  return SessionState {
      .pd_text = payload.value("pd_text", ""),
      .pd_code = payload.value("pd_code", nlohmann::json::array()),
      .normalized_pd = payload.value("normalized_pd", nlohmann::json::array()),
      .validation_result = payload.value("validation_result", nlohmann::json::object()),
      .analysis_result = payload.value("analysis_result", nlohmann::json::object()),
      .unknotting_result = payload.value("unknotting_result", nlohmann::json::object()),
      .crossing_changes_result = payload.value("crossing_changes_result", nlohmann::json::object()),
      .selected_crossing_index = optional_int(payload, "selected_crossing_index"),
      .output_dir = optional_path(payload, "output_dir"),
      .session_path = path,
      .selected_example = optional_string(payload, "selected_example"),
      .display_preferences = load_display_preferences(payload),
      .camera_state = payload.value("camera_state", nlohmann::json::object()),
      .ui_state = payload.value("ui_state", nlohmann::json::object()),
      .export_history = payload.value("export_history", nlohmann::json::array()),
  };
}

void to_json(nlohmann::json& json, const SessionState& state) {
  json = nlohmann::json {
      {"version", SessionStore::version},
      {"pd_text", state.pd_text},
      {"pd_code", state.pd_code},
      {"normalized_pd", state.normalized_pd},
      {"validation_result", state.validation_result},
      {"analysis_result", state.analysis_result},
      {"unknotting_result", state.unknotting_result},
      {"crossing_changes_result", state.crossing_changes_result},
      {"selected_crossing_index", state.selected_crossing_index},
      {"output_dir", state.output_dir ? nlohmann::json(state.output_dir->string()) : nlohmann::json(nullptr)},
      {"selected_example", state.selected_example},
      {"display_preferences", nlohmann::json {
          {"tube_radius", state.display_preferences.tube_radius},
          {"show_axes", state.display_preferences.show_axes},
          {"lighting_preset", state.display_preferences.lighting_preset},
      }},
      {"camera_state", state.camera_state},
      {"ui_state", state.ui_state},
      {"export_history", state.export_history},
  };
}

}  // namespace knot3d
