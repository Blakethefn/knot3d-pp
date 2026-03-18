#pragma once

#include "knot3d/config.hpp"
#include "knot3d/pd_conventions.hpp"
#include "knot3d/topology.hpp"

#include <nlohmann/json_fwd.hpp>

#include <stdexcept>
#include <string>

namespace knot3d {

class KnotBuildError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

struct ExteriorManifold {
  bool available {false};
  std::string reason {"SnapPea manifold support is not implemented yet."};
};

struct BuildArtifacts {
  PDNormalizationResult normalization;
  Link link;
  ExteriorManifold manifold {};

  [[nodiscard]] std::string summary() const;
};

[[nodiscard]] Link build_link(const PDCode& normalized_pd);
[[nodiscard]] BuildArtifacts build_all(const PDCode& pd_code, const PipelineConfig& config = {});

void to_json(nlohmann::json& json, const ExteriorManifold& manifold);
void to_json(nlohmann::json& json, const BuildArtifacts& artifacts);

}  // namespace knot3d
