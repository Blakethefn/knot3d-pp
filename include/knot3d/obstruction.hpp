#pragma once

#include "knot3d/hfk.hpp"
#include "knot3d/invariants.hpp"

#include <nlohmann/json_fwd.hpp>

#include <vector>

namespace knot3d {

struct ObstructionReport {
  int lower_bound {};
  std::vector<std::string> details;
};

[[nodiscard]] ObstructionReport compute_unknotting_obstruction(
    const InvariantReport& invariants,
    const HFKResult& hfk);

void to_json(nlohmann::json& json, const ObstructionReport& report);

}  // namespace knot3d
