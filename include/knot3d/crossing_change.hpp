#pragma once

#include "knot3d/pd_code.hpp"

#include <nlohmann/json_fwd.hpp>

#include <vector>

namespace knot3d {

struct CrossingChangeCandidate {
  std::vector<int> crossing_indices;
  PDCode pd_code;

  [[nodiscard]] std::string summary() const;
};

[[nodiscard]] PDCode apply_crossing_changes(const PDCode& pd_code, const std::vector<int>& crossing_indices);
[[nodiscard]] std::vector<CrossingChangeCandidate> enumerate_single_crossing_changes(const PDCode& pd_code);
[[nodiscard]] std::vector<CrossingChangeCandidate> enumerate_double_crossing_changes(const PDCode& pd_code);

void to_json(nlohmann::json& json, const CrossingChangeCandidate& candidate);

}  // namespace knot3d
