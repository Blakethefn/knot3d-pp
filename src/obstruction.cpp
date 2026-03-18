#include "knot3d/obstruction.hpp"

#include <cmath>

#include <nlohmann/json.hpp>

namespace knot3d {

ObstructionReport compute_unknotting_obstruction(const InvariantReport& invariants, const HFKResult& hfk) {
  int lower_bound = 0;
  std::vector<std::string> details;

  if (invariants.signature.has_value()) {
    const int bound = std::abs(*invariants.signature) / 2;
    lower_bound = std::max(lower_bound, bound);
    details.push_back("|signature|/2 = " + std::to_string(bound));
  }

  if (hfk.available && hfk.tau.has_value()) {
    const int bound = std::abs(*hfk.tau);
    lower_bound = std::max(lower_bound, bound);
    details.push_back("|tau| = " + std::to_string(bound));
  }

  return ObstructionReport {
      .lower_bound = lower_bound,
      .details = std::move(details),
  };
}

void to_json(nlohmann::json& json, const ObstructionReport& report) {
  json = nlohmann::json {
      {"lower_bound", report.lower_bound},
      {"details", report.details},
  };
}

}  // namespace knot3d
