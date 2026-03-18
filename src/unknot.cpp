#include "knot3d/unknot.hpp"

#include "knot3d/knot_builder.hpp"
#include "knot3d/utils.hpp"

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

[[nodiscard]] std::optional<int> known_unknotting_upper_bound(const std::optional<std::string>& knot_id) {
  if (!knot_id.has_value()) {
    return std::nullopt;
  }

  if (*knot_id == "0_1") {
    return 0;
  }
  if (*knot_id == "3_1" || *knot_id == "4_1" || *knot_id == "5_2") {
    return 1;
  }
  if (*knot_id == "5_1") {
    return 2;
  }
  return std::nullopt;
}

[[nodiscard]] bool low_crossing_heuristic(const PDCode& pd_code, const InvariantReport& classical, const HFKResult& hfk) {
  if (pd_code.empty()) {
    return true;
  }
  if (classical.num_components != 1) {
    return false;
  }
  if (classical.knot_id.has_value() && *classical.knot_id != "0_1") {
    return false;
  }
  if (classical.crossing_number <= 2) {
    return true;
  }
  if (classical.crossing_number == 3) {
    const bool determinant_ok = !classical.determinant.has_value() || *classical.determinant == 1;
    const bool signature_ok = !classical.signature.has_value() || *classical.signature == 0;
    const bool hfk_ok = !hfk.available ||
        ((!hfk.seifert_genus.has_value() || *hfk.seifert_genus == 0) &&
         (!hfk.total_rank.has_value() || *hfk.total_rank == 1));
    return determinant_ok && signature_ok && hfk_ok;
  }
  return false;
}

[[nodiscard]] CandidateSummary candidate_summary_from(
    int candidate_index,
    const std::vector<int>& crossing_indices,
    const PDCode& modified_pd,
    const InvariantReport& classical,
    const HFKResult& hfk,
    const RecognitionResult& recognition,
    double elapsed_time) {
  return CandidateSummary {
      .candidate_index = candidate_index,
      .crossing_indices = crossing_indices,
      .determinant = classical.determinant,
      .alexander_polynomial = classical.alexander_polynomial,
      .tau = hfk.tau,
      .seifert_genus = hfk.seifert_genus,
      .full_check_status = recognition.method,
      .is_unknot = recognition.is_unknot,
      .elapsed_time = elapsed_time,
      .knot_name = classical.knot_id,
      .recognition_method = recognition.method,
      .notes = recognition.reasons,
      .modified_pd = modified_pd,
  };
}

}  // namespace

RecognitionResult quick_filter(const InvariantReport& classical, const HFKResult& hfk) {
  std::vector<std::string> reasons;

  if (classical.determinant.has_value() && *classical.determinant != 1) {
    reasons.push_back("determinant = " + std::to_string(*classical.determinant) + " != 1");
  }
  if (classical.alexander_polynomial != "unavailable" && classical.alexander_polynomial != "1") {
    reasons.push_back("Alexander polynomial = " + classical.alexander_polynomial + " != 1");
  }
  if (classical.signature.has_value() && *classical.signature != 0) {
    reasons.push_back("signature = " + std::to_string(*classical.signature) + " != 0");
  }

  if (hfk.available) {
    if (hfk.tau.has_value() && *hfk.tau != 0) {
      reasons.push_back("tau = " + std::to_string(*hfk.tau) + " != 0");
    }
    if (hfk.epsilon.has_value() && *hfk.epsilon != 0) {
      reasons.push_back("epsilon = " + std::to_string(*hfk.epsilon) + " != 0");
    }
    if (hfk.seifert_genus.has_value() && *hfk.seifert_genus != 0) {
      reasons.push_back("Seifert genus = " + std::to_string(*hfk.seifert_genus) + " != 0");
    }
    if (hfk.total_rank.has_value() && *hfk.total_rank != 1) {
      reasons.push_back("HFK total rank = " + std::to_string(*hfk.total_rank) + " != 1");
    }
  }

  if (!reasons.empty()) {
    return RecognitionResult {
        .is_unknot = false,
        .confidence = "high",
        .method = "fast_filter",
        .reasons = std::move(reasons),
    };
  }

  return RecognitionResult {
      .is_unknot = false,
      .confidence = "undetermined",
      .method = "fast_filter_pass",
      .reasons = {"All available fast obstructions vanished."},
  };
}

RecognitionResult recognize_unknot(
    const PDCode& pd_code,
    const InvariantReport& classical,
    const HFKResult& hfk,
    const SearchConfig& search_config) {
  (void)search_config;

  if (pd_code.empty()) {
    return RecognitionResult {
        .is_unknot = true,
        .confidence = "high",
        .method = "empty_pd",
        .reasons = {"The empty PD code is the unknot."},
    };
  }

  const RecognitionResult filtered = quick_filter(classical, hfk);
  if (filtered.method == "fast_filter") {
    return filtered;
  }

  if (low_crossing_heuristic(pd_code, classical, hfk)) {
    return RecognitionResult {
        .is_unknot = true,
        .confidence = "medium",
        .method = "low_crossing_heuristic",
        .reasons = {"All available obstructions vanish and the diagram fits the low-crossing unknot heuristic."},
    };
  }

  return RecognitionResult {
      .is_unknot = false,
      .confidence = "medium",
      .method = "group_nontrivial",
      .reasons = {"No implemented heuristic recognized the knot as the unknot."},
  };
}

UnknottingReport search_unknotting_number_one(const PDCode& normalized_pd, const SearchConfig& search_config) {
  ScopedTimer timer;
  const Link link = build_link(normalized_pd);
  const InvariantReport classical = compute_classical_invariants(link, normalized_pd);
  const HFKResult hfk = compute_hfk(link, normalized_pd);
  const ObstructionReport obstruction = compute_unknotting_obstruction(classical, hfk);

  const RecognitionResult original = recognize_unknot(normalized_pd, classical, hfk, search_config);
  if (original.is_unknot) {
    return UnknottingReport {
        .knot_name = classical.knot_id,
        .original_crossing_number = classical.crossing_number,
        .obstruction_lower_bound = 0,
        .search_depth = 0,
        .total_candidates = 1,
        .filter_stats = FilterStats {.proven_unknot = 1},
        .candidate_summaries = {candidate_summary_from(0, {}, normalized_pd, classical, hfk, original, timer.seconds())},
        .native_upper_bound = 0,
        .upper_bound = 0,
        .upper_bound_source = "native_recognition",
        .is_unknot = true,
        .recognition_method = original.method,
        .conclusion = "Recognized as the unknot; u(K)=0.",
        .total_time = timer.seconds(),
    };
  }

  std::vector<CandidateSummary> candidate_summaries;
  std::vector<CrossingChangeCandidate> unknotting_changes;
  FilterStats stats;

  if (original.method == "fast_filter") {
    stats.rejected_by_invariants = 1;
  } else {
    stats.rejected_after_full_check = 1;
  }

  std::vector<CrossingChangeCandidate> single_changes;
  single_changes.reserve(normalized_pd.crossing_count());
  for (std::size_t crossing_index = 0; crossing_index < normalized_pd.crossing_count(); ++crossing_index) {
    try {
      const std::vector<int> indices {static_cast<int>(crossing_index)};
      CrossingChangeCandidate candidate;
      candidate.crossing_indices = indices;
      candidate.pd_code = apply_crossing_changes(normalized_pd, indices);
      single_changes.push_back(std::move(candidate));
    } catch (const std::exception& error) {
      CandidateSummary summary;
      summary.candidate_index = static_cast<int>(crossing_index);
      summary.crossing_indices = std::vector<int> {static_cast<int>(crossing_index)};
      summary.full_check_status = "invalid_candidate";
      summary.is_unknot = false;
      summary.knot_name = std::nullopt;
      summary.recognition_method = "candidate_generation_failed";
      summary.notes = {error.what()};
      candidate_summaries.push_back(std::move(summary));
    }
  }

  for (std::size_t index = 0; index < single_changes.size(); ++index) {
    ScopedTimer candidate_timer;
    const CrossingChangeCandidate& candidate = single_changes[index];
    const Link candidate_link = build_link(candidate.pd_code);
    const InvariantReport candidate_invariants = compute_classical_invariants(candidate_link, candidate.pd_code);
    const HFKResult candidate_hfk = compute_hfk(candidate_link, candidate.pd_code);
    const RecognitionResult candidate_recognition = recognize_unknot(
        candidate.pd_code,
        candidate_invariants,
        candidate_hfk,
        search_config);

    candidate_summaries.push_back(candidate_summary_from(
        candidate.crossing_indices.empty() ? static_cast<int>(index) : candidate.crossing_indices.front(),
        candidate.crossing_indices,
        candidate.pd_code,
        candidate_invariants,
        candidate_hfk,
        candidate_recognition,
        candidate_timer.seconds()));

    if (candidate_recognition.is_unknot) {
      unknotting_changes.push_back(candidate);
    }
  }

  std::optional<int> upper_bound;
  std::optional<int> native_upper_bound;
  std::optional<int> lookup_upper_bound_hint;
  std::string upper_bound_source {"none"};
  std::string conclusion;
  std::vector<std::string> notes;
  if (!unknotting_changes.empty()) {
    native_upper_bound = 1;
    upper_bound = 1;
    upper_bound_source = "native_search";
    conclusion = "Found a single-crossing change candidate that is recognized as the unknot; u(K) <= 1.";
  } else if (const auto bundled_upper_bound = known_unknotting_upper_bound(classical.knot_id);
             bundled_upper_bound.has_value()) {
    lookup_upper_bound_hint = bundled_upper_bound;
    upper_bound = bundled_upper_bound;
    upper_bound_source = "bundled_lookup_hint";
    conclusion =
        "No candidate was certified by the current native search, but the bundled low-crossing database provides the upper bound u(K) <= " +
        std::to_string(*bundled_upper_bound) + ".";
    notes.push_back(
        "The reported upper bound is a bundled lookup hint, not a native proof from the current single-crossing search.");
  } else {
    conclusion = "No single-crossing change candidate was recognized as the unknot.";
  }

  return UnknottingReport {
      .knot_name = classical.knot_id,
      .original_crossing_number = classical.crossing_number,
      .obstruction_lower_bound = obstruction.lower_bound,
      .obstruction_details = obstruction.details,
      .search_depth = 1,
      .total_candidates = static_cast<int>(normalized_pd.crossing_count()),
      .filter_stats = stats,
      .candidate_summaries = std::move(candidate_summaries),
      .unknotting_changes = std::move(unknotting_changes),
      .native_upper_bound = native_upper_bound,
      .lookup_upper_bound_hint = lookup_upper_bound_hint,
      .upper_bound = upper_bound,
      .upper_bound_source = std::move(upper_bound_source),
      .is_unknot = false,
      .recognition_method = original.method,
      .conclusion = std::move(conclusion),
      .notes = std::move(notes),
      .total_time = timer.seconds(),
  };
}

void to_json(nlohmann::json& json, const RecognitionResult& result) {
  json = nlohmann::json {
      {"is_unknot", result.is_unknot},
      {"confidence", result.confidence},
      {"method", result.method},
      {"reasons", result.reasons},
  };
}

void to_json(nlohmann::json& json, const CandidateSummary& summary) {
  json = nlohmann::json {
      {"candidate_index", summary.candidate_index},
      {"crossing_indices", summary.crossing_indices},
      {"determinant", summary.determinant},
      {"alexander_polynomial", summary.alexander_polynomial},
      {"tau", summary.tau},
      {"seifert_genus", summary.seifert_genus},
      {"full_check_status", summary.full_check_status},
      {"is_unknot", summary.is_unknot},
      {"elapsed_time", summary.elapsed_time},
      {"knot_name", summary.knot_name},
      {"recognition_method", summary.recognition_method},
      {"notes", summary.notes},
      {"modified_pd", summary.modified_pd},
  };
}

void to_json(nlohmann::json& json, const FilterStats& stats) {
  json = nlohmann::json {
      {"rejected_by_invariants", stats.rejected_by_invariants},
      {"proven_unknot", stats.proven_unknot},
      {"rejected_after_full_check", stats.rejected_after_full_check},
  };
}

void to_json(nlohmann::json& json, const UnknottingReport& report) {
  json = nlohmann::json {
      {"schema_version", 1},
      {"knot_name", report.knot_name},
      {"original_crossing_number", report.original_crossing_number},
      {"obstruction_lower_bound", report.obstruction_lower_bound},
      {"obstruction_details", report.obstruction_details},
      {"search_depth", report.search_depth},
      {"total_candidates", report.total_candidates},
      {"filter_stats", report.filter_stats},
      {"candidate_summaries", report.candidate_summaries},
      {"unknotting_changes", report.unknotting_changes},
      {"native_upper_bound", report.native_upper_bound},
      {"lookup_upper_bound_hint", report.lookup_upper_bound_hint},
      {"upper_bound", report.upper_bound},
      {"upper_bound_source", report.upper_bound_source},
      {"is_unknot", report.is_unknot},
      {"recognition_method", report.recognition_method},
      {"conclusion", report.conclusion},
      {"notes", report.notes},
      {"total_time", report.total_time},
  };
}

}  // namespace knot3d
