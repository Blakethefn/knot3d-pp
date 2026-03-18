#include "knot3d/hfk.hpp"
#include "knot3d/invariants.hpp"
#include "knot3d/knot_builder.hpp"
#include "knot3d/pd_code.hpp"
#include "knot3d/unknot.hpp"

#include "test_support.hpp"

#include <algorithm>
#include <string>

namespace {

bool contains_reason(const std::vector<std::string>& reasons, const std::string& expected) {
  return std::any_of(
      reasons.begin(),
      reasons.end(),
      [&](const std::string& reason) { return reason.find(expected) != std::string::npos; });
}

}  // namespace

int main() {
  const knot3d::PDCode empty_pd = knot3d::parse_pd_input("[]");
  const knot3d::UnknottingReport empty_report = knot3d::search_unknotting_number_one(empty_pd);
  require(empty_report.is_unknot, "The empty PD should be recognized as the unknot");
  require(empty_report.upper_bound_source == "native_recognition", "The empty PD should use native recognition");
  require(empty_report.upper_bound == 0, "The empty PD should certify u(K)=0");
  require(empty_report.native_upper_bound == 0, "The empty PD should expose its native upper bound");
  require(empty_report.lookup_upper_bound_hint == std::nullopt, "The empty PD should not need lookup hints");

  const knot3d::PDCode trefoil_pd = knot3d::parse_pd_file(fixture_path("trefoil_input.json"));
  const knot3d::Link trefoil_link = knot3d::build_link(trefoil_pd);
  const knot3d::InvariantReport trefoil_invariants =
      knot3d::compute_classical_invariants(trefoil_link, trefoil_pd);
  const knot3d::HFKResult trefoil_hfk = knot3d::compute_hfk(trefoil_link, trefoil_pd);

  const knot3d::RecognitionResult filtered = knot3d::recognize_unknot(trefoil_pd, trefoil_invariants, trefoil_hfk);
  require(!filtered.is_unknot, "The trefoil should be rejected by the fast filter");
  require(filtered.method == "fast_filter", "The trefoil should hit the fast-filter rejection path");
  require(
      contains_reason(filtered.reasons, "determinant = 3 != 1"),
      "Fast-filter rejections should explain the nontrivial determinant");

  const knot3d::UnknottingReport trefoil_report = knot3d::search_unknotting_number_one(trefoil_pd);
  require(
      trefoil_report.upper_bound_source == "bundled_lookup_hint",
      "Trefoil search results should distinguish bundled hints from native proofs");
  require(
      !trefoil_report.native_upper_bound.has_value(),
      "Bundled lookup hints should not populate the native upper bound");
  require(
      trefoil_report.lookup_upper_bound_hint == 1,
      "Trefoil search results should expose the bundled upper-bound hint");
  const nlohmann::json trefoil_json = trefoil_report;
  require(
      trefoil_json.at("upper_bound_source") == "bundled_lookup_hint",
      "Serialized bundled hints should preserve their upper bound source");
  require(
      trefoil_json.at("lookup_upper_bound_hint") == 1,
      "Serialized bundled hints should preserve the lookup hint field");
  require(
      trefoil_json.at("native_upper_bound").is_null(),
      "Serialized bundled hints should keep native upper bounds empty");

  knot3d::UnknottingReport native_report;
  native_report.native_upper_bound = 1;
  native_report.upper_bound = 1;
  native_report.upper_bound_source = "native_search";
  native_report.conclusion = "Found a single-crossing change candidate.";
  const nlohmann::json native_json = native_report;
  require(
      native_json.at("upper_bound_source") == "native_search",
      "Serialized native-search results should preserve their source");
  require(
      native_json.at("native_upper_bound") == 1,
      "Serialized native-search results should preserve the native upper bound");
  require(
      native_json.at("lookup_upper_bound_hint").is_null(),
      "Serialized native-search results should not backfill lookup hints");

  return 0;
}
