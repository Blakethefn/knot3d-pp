#pragma once

#include "compute_policy.hpp"

#include "knot3d/config.hpp"
#include "knot3d/crossing_change.hpp"
#include "knot3d/embedding_3d.hpp"
#include "knot3d/invariants.hpp"
#include "knot3d/knot_builder.hpp"
#include "knot3d/layout_2d.hpp"
#include "knot3d/mesh_export.hpp"
#include "knot3d/unknot.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace knot3d {

using ProgressCallback = std::function<void(const std::string&, int)>;

inline constexpr int kValidationSchemaVersion = 1;
inline constexpr int kAnalysisSchemaVersion = 1;
inline constexpr int kEnginePayloadSchemaVersion = 1;
inline constexpr int kMeshManifestSchemaVersion = 1;
inline constexpr int kCrossingChangesSchemaVersion = 1;

struct ValidationResult {
  bool valid {false};
  std::string message;
  PDCode pd_code;
  PDCode normalized_pd;
  std::optional<std::string> detected_convention;
  std::vector<std::string> notes;
  int crossing_count {};
};

std::map<std::string, std::filesystem::path> build_output_paths(const std::filesystem::path& output_prefix);
nlohmann::json dump_json_payload(const nlohmann::json& payload);

class EngineFacade {
public:
  explicit EngineFacade(
      PipelineConfig config = {},
      ComputePreferences compute_preferences = {});

  [[nodiscard]] ValidationResult validate_pd(const std::string& raw_text) const;
  [[nodiscard]] nlohmann::json run_pipeline(
      const PDCode& pd_code,
      const std::filesystem::path& output_prefix,
      bool include_unknotting_search = false,
      bool include_mesh_export = false,
      ProgressCallback progress_callback = nullptr);
  [[nodiscard]] nlohmann::json analyze(
      const PDCode& pd_code,
      const std::filesystem::path& output_prefix,
      ProgressCallback progress_callback = nullptr);
  [[nodiscard]] nlohmann::json run_unknotting_search(
      const PDCode& pd_code,
      const std::filesystem::path& output_prefix,
      ProgressCallback progress_callback = nullptr);
  [[nodiscard]] nlohmann::json export_mesh(
      const PDCode& pd_code,
      const std::filesystem::path& output_prefix,
      ProgressCallback progress_callback = nullptr);
  [[nodiscard]] nlohmann::json build_crossing_candidate_preview(const PDCode& pd_code, int crossing_index) const;
  [[nodiscard]] nlohmann::json get_engine_versions() const;

  [[nodiscard]] ComputeRuntime update_compute_preferences(const ComputePreferences& preferences);
  [[nodiscard]] ComputeRuntime get_compute_runtime() const;
  void set_viz_config(VizConfig config);
  [[nodiscard]] const VizConfig& get_viz_config() const noexcept;
  void clear_cache();

private:
  [[nodiscard]] nlohmann::json execute_cached(
      const PDCode& pd_code,
      const std::filesystem::path& output_prefix,
      const std::set<std::string>& modes,
      ProgressCallback progress_callback);

  PipelineConfig config_;
  ComputePreferences compute_preferences_;
  ComputeRuntime last_compute_runtime_;
  std::map<std::string, nlohmann::json> cache_;
};

void to_json(nlohmann::json& json, const ValidationResult& result);

}  // namespace knot3d
