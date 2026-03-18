#pragma once

#include "knot3d/pd_code.hpp"
#include "knot3d/topology.hpp"

#include <nlohmann/json_fwd.hpp>

#include <map>
#include <optional>
#include <string>

namespace knot3d {

struct HFKResult {
  bool available {false};
  std::optional<int> tau {};
  std::optional<int> epsilon {};
  std::optional<int> seifert_genus {};
  std::optional<int> total_rank {};
  std::map<std::string, int> ranks {};
  bool timed_out {false};
  std::optional<std::string> error {};
};

[[nodiscard]] HFKResult compute_hfk(const Link& link, const PDCode& normalized_pd, std::optional<double> timeout_seconds = {});

void to_json(nlohmann::json& json, const HFKResult& result);

}  // namespace knot3d
