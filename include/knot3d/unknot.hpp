#pragma once

#include "knot3d/config.hpp"
#include "knot3d/crossing_change.hpp"
#include "knot3d/hfk.hpp"
#include "knot3d/invariants.hpp"
#include "knot3d/obstruction.hpp"
#include "knot3d/pd_code.hpp"

#include <nlohmann/json_fwd.hpp>

#include <optional>
#include <string>
#include <vector>

namespace knot3d {

struct RecognitionResult {
  bool is_unknot {false};
  std::string confidence {"undetermined"};
  std::string method;
  std::vector<std::string> reasons;
};

struct CandidateSummary {
  int candidate_index {};
  std::vector<int> crossing_indices;
  std::optional<int> determinant;
  std::string alexander_polynomial {"unavailable"};
  std::optional<int> tau;
  std::optional<int> seifert_genus;
  std::string full_check_status;
  std::optional<bool> is_unknot;
  double elapsed_time {};
  std::optional<std::string> knot_name;
  std::optional<std::string> recognition_method;
  std::vector<std::string> notes;
  PDCode modified_pd;
};

struct FilterStats {
  int rejected_by_invariants {};
  int proven_unknot {};
  int rejected_after_full_check {};
};

struct UnknottingReport {
  std::optional<std::string> knot_name {};
  int original_crossing_number {};
  int obstruction_lower_bound {};
  std::vector<std::string> obstruction_details {};
  int search_depth {};
  int total_candidates {};
  FilterStats filter_stats;
  std::vector<CandidateSummary> candidate_summaries {};
  std::vector<CrossingChangeCandidate> unknotting_changes {};
  std::optional<int> native_upper_bound {};
  std::optional<int> lookup_upper_bound_hint {};
  std::optional<int> upper_bound {};
  std::string upper_bound_source {"none"};
  bool is_unknot {false};
  std::string recognition_method {};
  std::string conclusion {};
  std::vector<std::string> notes {};
  double total_time {};
};

[[nodiscard]] RecognitionResult quick_filter(const InvariantReport& classical, const HFKResult& hfk);
[[nodiscard]] RecognitionResult recognize_unknot(
    const PDCode& pd_code,
    const InvariantReport& classical,
    const HFKResult& hfk,
    const SearchConfig& search_config = {});
[[nodiscard]] UnknottingReport search_unknotting_number_one(
    const PDCode& normalized_pd,
    const SearchConfig& search_config = {});

void to_json(nlohmann::json& json, const RecognitionResult& result);
void to_json(nlohmann::json& json, const CandidateSummary& summary);
void to_json(nlohmann::json& json, const FilterStats& stats);
void to_json(nlohmann::json& json, const UnknottingReport& report);

}  // namespace knot3d
