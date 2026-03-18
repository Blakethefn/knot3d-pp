#pragma once

#include "knot3d/config.hpp"
#include "knot3d/pd_code.hpp"

#include <nlohmann/json_fwd.hpp>

#include <string>
#include <vector>

namespace knot3d {

struct PDSurfaceStats {
  int crossing_components {0};
  int face_count {0};
  int genus {0};

  [[nodiscard]] bool is_planar_single_component_proxy() const noexcept {
    return crossing_components == 1 && genus == 0;
  }
};

struct PDNormalizationResult {
  PDCode raw_pd;
  PDCode normalized_pd;
  std::string detected_convention {};
  std::vector<std::string> notes {};
  std::vector<bool> swap13_mask {};
  PDSurfaceStats raw_surface {};
  PDSurfaceStats normalized_surface {};

  [[nodiscard]] bool was_swapped() const noexcept;
  [[nodiscard]] std::string summary() const;
};

[[nodiscard]] PDSurfaceStats analyze_pd_surface(const PDCode& pd_code);
[[nodiscard]] PDNormalizationResult normalize_pd_code(
    const PDCode& pd_code,
    const PDConfig& pd_config = {},
    const SearchConfig& search_config = {});

void to_json(nlohmann::json& json, const PDSurfaceStats& stats);
void to_json(nlohmann::json& json, const PDNormalizationResult& result);

}  // namespace knot3d
