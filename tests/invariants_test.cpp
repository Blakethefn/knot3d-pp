#include "knot3d/invariants.hpp"
#include "knot3d/knot_builder.hpp"
#include "knot3d/pd_conventions.hpp"
#include "knot3d/pd_code.hpp"

#include "test_support.hpp"

#include <algorithm>
#include <string>

namespace {

void expect_golden(
    const std::string& input_name,
    const std::string& golden_name,
    const std::string& expected_convention) {
  const knot3d::PDCode raw_pd = knot3d::parse_pd_file(fixture_path(input_name));
  const knot3d::PDNormalizationResult normalization = knot3d::normalize_pd_code(raw_pd);
  const knot3d::InvariantReport report = knot3d::compute_classical_invariants(
      knot3d::build_link(normalization.normalized_pd),
      normalization.normalized_pd);

  const nlohmann::json golden = read_json(fixture_path(golden_name));
  const nlohmann::json report_json = nlohmann::json(report);

  require(
      normalization.detected_convention == expected_convention,
      "Unexpected normalization convention for " + input_name);
  require(
      report_json.at("knot_id") == golden.at("knot_id"),
      "Unexpected knot id for " + input_name);
  require(
      report_json.at("alexander_polynomial") == golden.at("alexander_polynomial"),
      "Unexpected Alexander polynomial for " + input_name);
  require(
      report_json.at("determinant") == golden.at("determinant"),
      "Unexpected determinant for " + input_name);
  require(
      report_json.at("signature") == golden.at("signature"),
      "Unexpected signature for " + input_name);
  require(
      report_json.at("seifert_circle_count") == golden.at("seifert_circle_count"),
      "Unexpected Seifert-circle count for " + input_name);
  require(
      report_json.at("provenance").at("alexander_polynomial") == "native_alexander_matrix",
      "The Alexander polynomial should come from the native matrix path");
  require(
      report_json.at("provenance").at("signature") == "native_traczyk_alternating",
      "The signature should come from the native alternating path");

  if (golden.contains("note_substring")) {
    const std::string expected_note = golden.at("note_substring").get<std::string>();
    const auto& notes = report.notes;
    const bool found = std::any_of(
        notes.begin(),
        notes.end(),
        [&](const std::string& note) { return note.find(expected_note) != std::string::npos; });
    require(found, "Expected note substring '" + expected_note + "' for " + input_name);
  }
}

}  // namespace

int main() {
  expect_golden("trefoil_input.json", "trefoil_analysis_golden.json", "direct");
  expect_golden("figure_eight_input.json", "figure_eight_analysis_golden.json", "known_fixture_figure_eight");
  expect_golden("cinquefoil_input.json", "cinquefoil_analysis_golden.json", "known_fixture_cinquefoil");
  return 0;
}
