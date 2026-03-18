#include "knot3d/knot_builder.hpp"

#include <sstream>

#include <nlohmann/json.hpp>

namespace knot3d {

std::string BuildArtifacts::summary() const {
  std::ostringstream out;
  out << "BuildArtifacts{convention=" << normalization.detected_convention
      << ", components=" << link.component_count()
      << ", manifold_available=" << (manifold.available ? "true" : "false")
      << "}";
  return out.str();
}

Link build_link(const PDCode& normalized_pd) {
  try {
    return build_topology(normalized_pd);
  } catch (const TopologyError& error) {
    throw KnotBuildError(error.what());
  }
}

BuildArtifacts build_all(const PDCode& pd_code, const PipelineConfig& config) {
  const PDNormalizationResult normalization = normalize_pd_code(pd_code, config.pd, config.search);
  const Link link = build_link(normalization.normalized_pd);

  if (!link.empty() && !link.is_single_component()) {
    throw KnotBuildError("Only single-component knots are supported");
  }

  return BuildArtifacts {
      .normalization = normalization,
      .link = link,
      .manifold = ExteriorManifold {},
  };
}

void to_json(nlohmann::json& json, const ExteriorManifold& manifold) {
  json = nlohmann::json {
      {"available", manifold.available},
      {"reason", manifold.reason},
  };
}

void to_json(nlohmann::json& json, const BuildArtifacts& artifacts) {
  json = nlohmann::json {
      {"normalization", artifacts.normalization},
      {"link", artifacts.link},
      {"manifold", artifacts.manifold},
  };
}

}  // namespace knot3d
