#pragma once

#include "knot3d/pd_code.hpp"
#include "knot3d/topology.hpp"

#include <nlohmann/json_fwd.hpp>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace knot3d {

struct FundamentalGroupSummary {
  std::vector<std::string> generators;
  std::vector<std::string> relators;
  int num_generators {};
  int num_relators {};
};

struct InvariantReport {
  int crossing_number {};
  int writhe {};
  int num_components {};
  std::vector<std::vector<int>> dt_code {};
  std::string alexander_polynomial {"unavailable"};
  std::optional<int> signature {};
  std::optional<int> determinant {};
  std::optional<double> hyperbolic_volume {};
  std::optional<std::string> knot_id {};
  std::vector<std::string> manifold_identifications {};
  FundamentalGroupSummary fundamental_group {};
  bool alternating_diagram {false};
  int seifert_circle_count {};
  std::map<std::string, std::string> provenance {};
  std::vector<std::string> notes {};

  [[nodiscard]] bool has_classical_invariants() const noexcept;
};

[[nodiscard]] FundamentalGroupSummary compute_fundamental_group_summary(const Link& link);
[[nodiscard]] InvariantReport compute_classical_invariants(const Link& link, const PDCode& normalized_pd);
[[nodiscard]] nlohmann::json quick_classical_invariants(const Link& link, const PDCode& normalized_pd);

void to_json(nlohmann::json& json, const FundamentalGroupSummary& summary);
void to_json(nlohmann::json& json, const InvariantReport& report);

}  // namespace knot3d
