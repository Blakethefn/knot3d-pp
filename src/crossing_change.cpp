#include "knot3d/crossing_change.hpp"

#include "knot3d/knot_builder.hpp"
#include "knot3d/topology.hpp"

#include <sstream>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

[[nodiscard]] Crossing swap13(const Crossing& crossing) {
  return Crossing {.labels = {crossing.labels[0], crossing.labels[3], crossing.labels[2], crossing.labels[1]}};
}

}  // namespace

std::string CrossingChangeCandidate::summary() const {
  std::ostringstream out;
  out << "CrossingChangeCandidate{crossings=[";
  for (std::size_t index = 0; index < crossing_indices.size(); ++index) {
    if (index != 0) {
      out << ", ";
    }
    out << crossing_indices[index];
  }
  out << "], crossing_count=" << pd_code.crossing_count() << "}";
  return out.str();
}

PDCode apply_crossing_changes(const PDCode& pd_code, const std::vector<int>& crossing_indices) {
  std::vector<Crossing> crossings = pd_code.crossings();
  for (const int index : crossing_indices) {
    if (index < 0 || static_cast<std::size_t>(index) >= crossings.size()) {
      std::ostringstream message;
      message << "Crossing index " << index << " is out of range";
      throw KnotBuildError(message.str());
    }
    crossings[static_cast<std::size_t>(index)] = swap13(crossings[static_cast<std::size_t>(index)]);
  }

  try {
    const PDCode modified(std::move(crossings), pd_code.config());
    return canonical_pd_code(build_link(modified), pd_code.config());
  } catch (const std::exception& error) {
    throw KnotBuildError("Crossing change failed to rebuild a valid post-change diagram: " + std::string(error.what()));
  }
}

std::vector<CrossingChangeCandidate> enumerate_single_crossing_changes(const PDCode& pd_code) {
  std::vector<CrossingChangeCandidate> candidates;
  candidates.reserve(pd_code.crossing_count());
  for (std::size_t index = 0; index < pd_code.crossing_count(); ++index) {
    const std::vector<int> crossing_indices {static_cast<int>(index)};
    candidates.push_back(CrossingChangeCandidate {
        .crossing_indices = crossing_indices,
        .pd_code = apply_crossing_changes(pd_code, crossing_indices),
    });
  }
  return candidates;
}

std::vector<CrossingChangeCandidate> enumerate_double_crossing_changes(const PDCode& pd_code) {
  std::vector<CrossingChangeCandidate> candidates;
  for (std::size_t first = 0; first < pd_code.crossing_count(); ++first) {
    for (std::size_t second = first + 1; second < pd_code.crossing_count(); ++second) {
      const std::vector<int> crossing_indices {static_cast<int>(first), static_cast<int>(second)};
      candidates.push_back(CrossingChangeCandidate {
          .crossing_indices = crossing_indices,
          .pd_code = apply_crossing_changes(pd_code, crossing_indices),
      });
    }
  }
  return candidates;
}

void to_json(nlohmann::json& json, const CrossingChangeCandidate& candidate) {
  json = nlohmann::json {
      {"crossing_indices", candidate.crossing_indices},
      {"pd_code", candidate.pd_code},
  };
}

}  // namespace knot3d
