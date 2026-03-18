#pragma once

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string>

namespace knot3d {

struct ViewportDisplayPreferences {
  double tube_radius {0.08};
  bool show_axes {true};
  std::string lighting_preset {"Darkroom"};
};

struct SessionState {
  std::string pd_text;
  nlohmann::json pd_code;
  nlohmann::json normalized_pd;
  nlohmann::json validation_result;
  nlohmann::json analysis_result;
  nlohmann::json unknotting_result;
  nlohmann::json crossing_changes_result;
  std::optional<int> selected_crossing_index;
  std::optional<std::filesystem::path> output_dir;
  std::optional<std::filesystem::path> session_path;
  std::optional<std::string> selected_example;
  ViewportDisplayPreferences display_preferences {};
  nlohmann::json camera_state;
  nlohmann::json ui_state;
  nlohmann::json export_history;
};

class SessionStore {
public:
  static constexpr int version = 1;

  std::filesystem::path save(const SessionState& state, const std::filesystem::path& path) const;
  [[nodiscard]] SessionState load(const std::filesystem::path& path) const;
};

void to_json(nlohmann::json& json, const SessionState& state);

}  // namespace knot3d
