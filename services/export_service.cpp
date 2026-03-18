#include "export_service.hpp"

#include "engine_facade.hpp"
#include "knot3d/utils.hpp"

namespace knot3d {

ExportService::ExportService(SessionStore session_store) : session_store_(std::move(session_store)) {}

std::map<std::string, std::filesystem::path> ExportService::base_name_outputs(const std::filesystem::path& base_path) const {
  return build_output_paths(base_path);
}

std::filesystem::path ExportService::export_json(const nlohmann::json& payload, const std::filesystem::path& path) const {
  write_json(path, payload);
  return path;
}

std::map<std::string, std::string> ExportService::export_mesh_bundle(
    const PDCode& pd_code,
    const std::filesystem::path& base_path,
    const VizConfig& config) const {
  return export_meshes(pd_code, base_path, config);
}

std::filesystem::path ExportService::export_session(const SessionState& state, const std::filesystem::path& path) const {
  return session_store_.save(state, path);
}

}  // namespace knot3d
