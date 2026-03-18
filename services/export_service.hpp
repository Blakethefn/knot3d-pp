#pragma once

#include "session_store.hpp"

#include "knot3d/mesh_export.hpp"

#include <nlohmann/json_fwd.hpp>

#include <filesystem>
#include <map>

namespace knot3d {

class ExportService {
public:
  explicit ExportService(SessionStore session_store = {});

  [[nodiscard]] std::map<std::string, std::filesystem::path> base_name_outputs(const std::filesystem::path& base_path) const;
  std::filesystem::path export_json(const nlohmann::json& payload, const std::filesystem::path& path) const;
  std::map<std::string, std::string> export_mesh_bundle(
      const PDCode& pd_code,
      const std::filesystem::path& base_path,
      const VizConfig& config = {}) const;
  std::filesystem::path export_session(const SessionState& state, const std::filesystem::path& path) const;

private:
  SessionStore session_store_;
};

}  // namespace knot3d
