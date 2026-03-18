#include "engine_facade.hpp"

#include "knot3d/hfk.hpp"
#include "knot3d/obstruction.hpp"
#include "knot3d/pd_conventions.hpp"
#include "knot3d/pd_code.hpp"
#include "knot3d/utils.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

struct MaterializedOutputs {
  std::filesystem::path diagram_path;
  TopologyEmbedding embedding;
  std::optional<std::map<std::string, std::string>> mesh_outputs;
};

void report_progress(const ProgressCallback& callback, const std::string& message, int percent) {
  if (callback) {
    callback(message, percent);
  }
}

std::string viz_cache_key_fragment(const VizConfig& config) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(5)
      << "diagram_dpi=" << config.diagram_dpi
      << "|samples_per_crossing=" << config.centerline_samples_per_crossing
      << "|base_samples=" << config.centerline_base_samples
      << "|tube_radius=" << config.tube_radius
      << "|tube_sides=" << config.tube_sides
      << "|pyvista_off_screen=" << (config.pyvista_off_screen ? 1 : 0);
  return out.str();
}

std::string cache_key_for(const PDCode& pd_code, const std::set<std::string>& modes, const VizConfig& config) {
  std::string key = "engine:" + std::to_string(kEnginePayloadSchemaVersion) +
      "|analysis:" + std::to_string(kAnalysisSchemaVersion) +
      "|mesh:" + std::to_string(kMeshManifestSchemaVersion) +
      "|crossing_changes:" + std::to_string(kCrossingChangesSchemaVersion) +
      "|pd:" + canonical_pd_key(pd_code) +
      "|viz:" + viz_cache_key_fragment(config) +
      "|modes:";
  for (const auto& mode : modes) {
    key += mode + ",";
  }
  return key;
}

[[nodiscard]] nlohmann::json build_crossing_changes_payload(
    const PDCode& normalized_pd,
    const nlohmann::json& candidates) {
  return nlohmann::json {
      {"schema_version", kCrossingChangesSchemaVersion},
      {"normalized_pd_identity", canonical_pd_key(normalized_pd)},
      {"crossing_changes", candidates},
  };
}

[[nodiscard]] nlohmann::json build_mesh_manifest(
    const std::filesystem::path& output_prefix,
    const std::map<std::string, std::string>& files) {
  return nlohmann::json {
      {"schema_version", kMeshManifestSchemaVersion},
      {"output_prefix", output_prefix.string()},
      {"files", files},
  };
}

[[nodiscard]] MaterializedOutputs materialize_outputs(
    const PDCode& normalized_pd,
    const std::filesystem::path& output_prefix,
    const PipelineConfig& config,
    const std::set<std::string>& modes,
    const nlohmann::json& unknotting_payload) {
  const auto output_files = build_output_paths(output_prefix);
  const Link link = build_link(normalized_pd);
  const DiagramLayout diagram = build_diagram_layout(link);
  const std::filesystem::path diagram_path = write_diagram_svg(diagram, output_files.at("diagram_svg"));
  const TopologyEmbedding embedding = build_embedding(normalized_pd, config.viz);
  export_centerline_csv(embedding.centerline, output_files.at("centerline_csv"));

  if (!unknotting_payload.is_null() && modes.contains("unknotting_search")) {
    write_json(output_files.at("unknotting_json"), unknotting_payload);
    write_json(
        output_files.at("crossing_changes_json"),
        build_crossing_changes_payload(normalized_pd, unknotting_payload.at("unknotting_changes")));
  }

  std::optional<std::map<std::string, std::string>> mesh_outputs;
  if (modes.contains("export_mesh")) {
    mesh_outputs = export_meshes(normalized_pd, output_prefix, config.viz);
  }

  return MaterializedOutputs {
      .diagram_path = diagram_path,
      .embedding = std::move(embedding),
      .mesh_outputs = std::move(mesh_outputs),
  };
}

}  // namespace

std::map<std::string, std::filesystem::path> build_output_paths(const std::filesystem::path& output_prefix) {
  return {
      {"analysis_json", output_prefix.parent_path() / (output_prefix.stem().string() + "_analysis.json")},
      {"unknotting_json", output_prefix.parent_path() / (output_prefix.stem().string() + "_unknotting.json")},
      {"crossing_changes_json", output_prefix.parent_path() / (output_prefix.stem().string() + "_crossing_changes.json")},
      {"diagram_svg", output_prefix.parent_path() / (output_prefix.stem().string() + "_diagram.svg")},
      {"centerline_csv", output_prefix.parent_path() / (output_prefix.stem().string() + "_centerline.csv")},
      {"obj", output_prefix.parent_path() / (output_prefix.stem().string() + ".obj")},
      {"stl", output_prefix.parent_path() / (output_prefix.stem().string() + ".stl")},
      {"glb", output_prefix.parent_path() / (output_prefix.stem().string() + ".glb")},
  };
}

nlohmann::json dump_json_payload(const nlohmann::json& payload) {
  return payload;
}

EngineFacade::EngineFacade(PipelineConfig config, ComputePreferences compute_preferences)
    : config_(std::move(config)),
      compute_preferences_(std::move(compute_preferences)),
      last_compute_runtime_(resolve_compute_runtime(compute_preferences_)) {}

ValidationResult EngineFacade::validate_pd(const std::string& raw_text) const {
  const PDCode parsed = parse_pd_input(raw_text, config_.pd);
  const PDNormalizationResult normalization = normalize_pd_code(parsed, config_.pd, config_.search);
  static_cast<void>(build_all(parsed, config_));
  return ValidationResult {
      .valid = true,
      .message = normalization.normalized_pd.empty()
          ? "Valid unknot PD."
          : "Valid PD with " + std::to_string(normalization.normalized_pd.crossing_count()) + " crossings.",
      .pd_code = parsed,
      .normalized_pd = normalization.normalized_pd,
      .detected_convention = normalization.detected_convention,
      .notes = normalization.notes,
      .crossing_count = static_cast<int>(normalization.normalized_pd.crossing_count()),
  };
}

nlohmann::json EngineFacade::analyze(
    const PDCode& pd_code,
    const std::filesystem::path& output_prefix,
    ProgressCallback progress_callback) {
  return run_pipeline(pd_code, output_prefix, false, false, std::move(progress_callback));
}

nlohmann::json EngineFacade::run_unknotting_search(
    const PDCode& pd_code,
    const std::filesystem::path& output_prefix,
    ProgressCallback progress_callback) {
  return run_pipeline(pd_code, output_prefix, true, false, std::move(progress_callback));
}

nlohmann::json EngineFacade::export_mesh(
    const PDCode& pd_code,
    const std::filesystem::path& output_prefix,
    ProgressCallback progress_callback) {
  return run_pipeline(pd_code, output_prefix, false, true, std::move(progress_callback));
}

nlohmann::json EngineFacade::run_pipeline(
    const PDCode& pd_code,
    const std::filesystem::path& output_prefix,
    bool include_unknotting_search,
    bool include_mesh_export,
    ProgressCallback progress_callback) {
  std::set<std::string> modes {"analyze"};
  if (include_unknotting_search) {
    modes.insert("unknotting_search");
  }
  if (include_mesh_export) {
    modes.insert("export_mesh");
  }
  return execute_cached(pd_code, output_prefix, modes, std::move(progress_callback));
}

nlohmann::json EngineFacade::build_crossing_candidate_preview(const PDCode& pd_code, int crossing_index) const {
  const PDCode modified = apply_crossing_changes(pd_code, {crossing_index});
  const Link link = build_link(modified);
  const InvariantReport invariants = compute_classical_invariants(link, modified);
  const HFKResult hfk = compute_hfk(link, modified, config_.invariants.hfk_timeout_seconds);
  const RecognitionResult recognition = recognize_unknot(modified, invariants, hfk, config_.search);
  const TopologyEmbedding embedding = build_embedding(modified, config_.viz);
  return nlohmann::json {
      {"crossing_index", crossing_index},
      {"modified_pd", modified},
      {"analysis", invariants},
      {"hfk", hfk},
      {"recognition", recognition},
      {"centerline", embedding.centerline},
      {"crossing_positions", embedding.crossing_positions},
      {"strand_segments", embedding.strand_segments},
      {"strand_count", embedding.strand_segments.size()},
      {"tangents", embedding.tangents},
      {"normals", embedding.normals},
  };
}

nlohmann::json EngineFacade::get_engine_versions() const {
  return nlohmann::json {
      {"engine", "knot3d++ 0.1.0"},
      {"cpp_standard", "C++20"},
      {"geometry_backend", "native"},
      {"classical_invariant_backend", "native_alexander_matrix + alternating_signature + low_crossing_oracle_hints"},
      {"hfk_backend", "bundled lookup"},
  };
}

ComputeRuntime EngineFacade::update_compute_preferences(const ComputePreferences& preferences) {
  compute_preferences_ = preferences;
  last_compute_runtime_ = resolve_compute_runtime(preferences);
  return last_compute_runtime_;
}

ComputeRuntime EngineFacade::get_compute_runtime() const {
  return last_compute_runtime_;
}

void EngineFacade::set_viz_config(VizConfig config) {
  config_.viz = std::move(config);
}

const VizConfig& EngineFacade::get_viz_config() const noexcept {
  return config_.viz;
}

void EngineFacade::clear_cache() {
  cache_.clear();
}

nlohmann::json EngineFacade::execute_cached(
    const PDCode& pd_code,
    const std::filesystem::path& output_prefix,
    const std::set<std::string>& modes,
    ProgressCallback progress_callback) {
  ScopedTimer normalization_timer;
  const PDNormalizationResult normalization = normalize_pd_code(pd_code, config_.pd, config_.search);
  const double normalization_seconds = normalization_timer.seconds();
  const std::string cache_key = cache_key_for(normalization.normalized_pd, modes, config_.viz);
  if (const auto it = cache_.find(cache_key); it != cache_.end()) {
    ScopedTimer cache_timer;
    nlohmann::json cached = it->second;
    const PDCode normalized_cached_pd = parse_pd_json(cached.at("normalized_pd"), config_.pd);
    const auto output_files = build_output_paths(output_prefix);
    const MaterializedOutputs materialized = materialize_outputs(
        normalized_cached_pd,
        output_prefix,
        config_,
        modes,
        cached.at("unknotting"));

    write_json(output_files.at("analysis_json"), cached.at("analysis"));
    cached["diagram_path"] = materialized.diagram_path;
    cached["centerline"] = materialized.embedding.centerline;
    cached["crossing_positions"] = materialized.embedding.crossing_positions;
    cached["strand_segments"] = materialized.embedding.strand_segments;
    cached["strand_count"] = materialized.embedding.strand_segments.size();
    cached["tangents"] = materialized.embedding.tangents;
    cached["normals"] = materialized.embedding.normals;
    cached["mesh_outputs"] = materialized.mesh_outputs ? nlohmann::json(*materialized.mesh_outputs) : nlohmann::json(nullptr);
    cached["mesh_manifest"] = materialized.mesh_outputs
        ? build_mesh_manifest(output_prefix, *materialized.mesh_outputs)
        : nlohmann::json(nullptr);
    cached["output_files"] = output_files;
    cached["cache"] = nlohmann::json {
        {"hit", true},
        {"key", cache_key},
    };
    cached["timings"]["cache_materialization_seconds"] = cache_timer.seconds();
    cached["compute_runtime"] = get_compute_runtime();
    return cached;
  }

  last_compute_runtime_ = resolve_compute_runtime(compute_preferences_);
  ComputeRuntimeGuard guard(last_compute_runtime_);

  ScopedTimer total_timer;
  nlohmann::json timings = nlohmann::json::object();
  report_progress(progress_callback, "Building topology objects", 15);
  const Link link = build_link(normalization.normalized_pd);
  if (!link.empty() && !link.is_single_component()) {
    throw KnotBuildError("Only single-component knots are supported");
  }
  const BuildArtifacts artifacts {
      .normalization = normalization,
      .link = link,
      .manifold = ExteriorManifold {},
  };
  timings["normalization_seconds"] = normalization_seconds;

  ScopedTimer invariant_timer;
  report_progress(progress_callback, "Computing invariants", 35);
  const InvariantReport invariants = compute_classical_invariants(artifacts.link, artifacts.normalization.normalized_pd);
  timings["invariants_seconds"] = invariant_timer.seconds();

  ScopedTimer hfk_timer;
  const HFKResult hfk = compute_hfk(artifacts.link, artifacts.normalization.normalized_pd, config_.invariants.hfk_timeout_seconds);
  timings["hfk_seconds"] = hfk_timer.seconds();

  ScopedTimer obstruction_timer;
  const ObstructionReport obstruction = compute_unknotting_obstruction(invariants, hfk);
  timings["obstruction_seconds"] = obstruction_timer.seconds();

  std::optional<UnknottingReport> unknotting;
  if (modes.contains("unknotting_search")) {
    ScopedTimer unknotting_timer;
    report_progress(progress_callback, "Running unknotting search", 84);
    unknotting = search_unknotting_number_one(artifacts.normalization.normalized_pd, config_.search);
    timings["unknotting_seconds"] = unknotting_timer.seconds();
  }

  report_progress(progress_callback, "Materializing outputs", 92);
  const auto output_files = build_output_paths(output_prefix);
  ScopedTimer materialization_timer;
  const MaterializedOutputs materialized = materialize_outputs(
      artifacts.normalization.normalized_pd,
      output_prefix,
      config_,
      modes,
      unknotting ? nlohmann::json(*unknotting) : nlohmann::json(nullptr));
  timings["materialization_seconds"] = materialization_timer.seconds();

  report_progress(progress_callback, "Completed", 100);
  timings["total_seconds"] = total_timer.seconds();
  const nlohmann::json analysis_payload {
      {"schema_version", kAnalysisSchemaVersion},
      {"normalized_pd_identity", canonical_pd_key(artifacts.normalization.normalized_pd)},
      {"knot_name", invariants.knot_id},
      {"pd_code", artifacts.normalization.normalized_pd},
      {"detected_convention", artifacts.normalization.detected_convention},
      {"convention_notes", artifacts.normalization.notes},
      {"invariants", invariants},
      {"hfk", hfk},
      {"obstruction", obstruction},
      {"timings", nlohmann::json {
          {"normalization_seconds", timings["normalization_seconds"]},
          {"invariants_seconds", timings["invariants_seconds"]},
          {"hfk_seconds", timings["hfk_seconds"]},
          {"obstruction_seconds", timings["obstruction_seconds"]},
      }},
  };

  nlohmann::json result {
      {"schema_version", kEnginePayloadSchemaVersion},
      {"analysis", analysis_payload},
      {"unknotting", unknotting ? nlohmann::json(*unknotting) : nlohmann::json(nullptr)},
      {"diagram_path", materialized.diagram_path},
      {"normalized_pd", artifacts.normalization.normalized_pd},
      {"normalized_pd_identity", canonical_pd_key(artifacts.normalization.normalized_pd)},
      {"detected_convention", artifacts.normalization.detected_convention},
      {"convention_notes", artifacts.normalization.notes},
      {"centerline", materialized.embedding.centerline},
      {"crossing_positions", materialized.embedding.crossing_positions},
      {"strand_segments", materialized.embedding.strand_segments},
      {"strand_count", materialized.embedding.strand_segments.size()},
      {"tangents", materialized.embedding.tangents},
      {"normals", materialized.embedding.normals},
      {"mesh_outputs", materialized.mesh_outputs ? nlohmann::json(*materialized.mesh_outputs) : nlohmann::json(nullptr)},
      {"mesh_manifest", materialized.mesh_outputs
          ? build_mesh_manifest(output_prefix, *materialized.mesh_outputs)
          : nlohmann::json(nullptr)},
      {"output_files", output_files},
      {"cache", nlohmann::json {
          {"hit", false},
          {"key", cache_key},
      }},
      {"timings", timings},
      {"compute_runtime", last_compute_runtime_},
  };

  write_json(output_files.at("analysis_json"), analysis_payload);
  cache_[cache_key] = result;
  return result;
}

void to_json(nlohmann::json& json, const ValidationResult& result) {
  json = nlohmann::json {
      {"schema_version", kValidationSchemaVersion},
      {"valid", result.valid},
      {"message", result.message},
      {"pd_code", result.pd_code},
      {"normalized_pd", result.normalized_pd},
      {"detected_convention", result.detected_convention},
      {"notes", result.notes},
      {"crossing_count", result.crossing_count},
  };
}

}  // namespace knot3d
