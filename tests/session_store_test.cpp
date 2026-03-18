#include "session_store.hpp"

#include "test_support.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>

namespace {

void expect_load_failure(const knot3d::SessionStore& store, const std::filesystem::path& path) {
  bool threw = false;
  try {
    static_cast<void>(store.load(path));
  } catch (const std::runtime_error&) {
    threw = true;
  }
  require(threw, "Expected SessionStore::load to reject " + path.string());
}

}  // namespace

int main() {
  const std::filesystem::path base = std::filesystem::temp_directory_path() / "knot3dpp_session_test";
  std::filesystem::create_directories(base);

  knot3d::SessionStore store;
  knot3d::SessionState state;
  state.pd_text = "[[1,5,2,4],[3,1,4,6],[5,3,6,2]]";
  state.pd_code = nlohmann::json::parse("[[1,5,2,4],[3,1,4,6],[5,3,6,2]]");
  state.normalized_pd = state.pd_code;
  state.validation_result = nlohmann::json {
      {"schema_version", 1},
      {"valid", true},
  };
  state.analysis_result = nlohmann::json {
      {"schema_version", 1},
      {"knot_name", "3_1"},
  };
  state.unknotting_result = nlohmann::json {
      {"schema_version", 1},
      {"upper_bound", 1},
  };
  state.crossing_changes_result = nlohmann::json {
      {"schema_version", 1},
      {"crossing_changes", nlohmann::json::array()},
  };
  state.selected_crossing_index = 1;
  state.output_dir = base;
  state.selected_example = "trefoil";
  state.display_preferences = knot3d::ViewportDisplayPreferences {
      .tube_radius = 0.13,
      .show_axes = false,
      .lighting_preset = "Blueprint",
  };
  state.camera_state = nlohmann::json {
      {"pitch", 12.0},
      {"yaw", 24.0},
  };
  state.ui_state = nlohmann::json {
      {"sidebar_open", true},
  };
  state.export_history = nlohmann::json::array({"trefoil.obj"});

  const std::filesystem::path session_path = base / "session.json";
  store.save(state, session_path);

  const nlohmann::json payload = read_json(session_path);
  require(payload.at("version") == knot3d::SessionStore::version, "Saved sessions should include the current version");

  const knot3d::SessionState loaded = store.load(session_path);
  require(loaded.pd_text == state.pd_text, "Loaded session text should match");
  require(loaded.selected_crossing_index == state.selected_crossing_index, "Loaded crossing selection should match");
  require(loaded.output_dir == state.output_dir, "Loaded output directory should match");
  require(loaded.selected_example == state.selected_example, "Loaded example should match");
  require(loaded.display_preferences.tube_radius == state.display_preferences.tube_radius, "Loaded tube radius should match");
  require(loaded.display_preferences.show_axes == state.display_preferences.show_axes, "Loaded axes visibility should match");
  require(
      loaded.display_preferences.lighting_preset == state.display_preferences.lighting_preset,
      "Loaded lighting preset should match");
  require(loaded.camera_state == state.camera_state, "Loaded camera state should match");
  require(loaded.ui_state == state.ui_state, "Loaded UI state should match");
  require(loaded.export_history == state.export_history, "Loaded export history should match");

  nlohmann::json legacy_payload = payload;
  legacy_payload.erase("display_preferences");
  legacy_payload["selected_crossing_index"] = nullptr;
  legacy_payload["output_dir"] = nullptr;
  legacy_payload["selected_example"] = nullptr;
  const std::filesystem::path legacy_path = base / "legacy_session.json";
  write_json_file(legacy_path, legacy_payload);
  const knot3d::SessionState legacy_loaded = store.load(legacy_path);
  require(!legacy_loaded.selected_crossing_index.has_value(), "Null crossing selections should load as empty");
  require(!legacy_loaded.output_dir.has_value(), "Null output directories should load as empty");
  require(!legacy_loaded.selected_example.has_value(), "Null example selections should load as empty");
  require(legacy_loaded.display_preferences.tube_radius == knot3d::ViewportDisplayPreferences {}.tube_radius, "Missing display preferences should use defaults");
  require(legacy_loaded.display_preferences.show_axes == knot3d::ViewportDisplayPreferences {}.show_axes, "Missing axes visibility should use defaults");
  require(
      legacy_loaded.display_preferences.lighting_preset == knot3d::ViewportDisplayPreferences {}.lighting_preset,
      "Missing lighting preset should use defaults");

  nlohmann::json unsupported = payload;
  unsupported["version"] = 999;
  const std::filesystem::path unsupported_path = base / "unsupported_session.json";
  write_json_file(unsupported_path, unsupported);
  expect_load_failure(store, unsupported_path);

  nlohmann::json missing_version = payload;
  missing_version.erase("version");
  const std::filesystem::path missing_version_path = base / "missing_version_session.json";
  write_json_file(missing_version_path, missing_version);
  expect_load_failure(store, missing_version_path);

  return 0;
}
