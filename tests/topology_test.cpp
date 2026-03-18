#include "knot3d/knot_builder.hpp"
#include "knot3d/topology.hpp"

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void require(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

}  // namespace

int main() {
  using knot3d::CrossingSign;
  using knot3d::KnotBuildError;
  using knot3d::PipelineConfig;
  using knot3d::build_all;
  using knot3d::build_link;
  using knot3d::parse_pd_text;

  const auto trefoil = parse_pd_text("[[1,5,2,4],[3,1,4,6],[5,3,6,2]]");
  const auto trefoil_link = build_link(trefoil);
  require(trefoil_link.crossing_count() == 3, "Trefoil should have 3 crossings");
  require(trefoil_link.strand_count() == 6, "Trefoil should have 6 strand arcs");
  require(trefoil_link.component_count() == 1, "Trefoil should be a single component");
  require(trefoil_link.writhe() == 3, "Trefoil writhe should be 3");
  require(
      trefoil_link.crossings()[0].directions == std::array<std::pair<int, int>, 2> {{{3, 1}, {0, 2}}},
      "Positive crossings should use the Spherogram direction order");
  require(
      trefoil_link.link_components()[0] == std::vector<knot3d::LinkTraversalEntry> {
          {.crossing_index = 0, .strand_index = 0, .strand_label = 1, .exit_slot = 2, .exit_label = 2, .crossing_sign = CrossingSign::positive},
          {.crossing_index = 2, .strand_index = 3, .strand_label = 2, .exit_slot = 1, .exit_label = 3, .crossing_sign = CrossingSign::positive},
          {.crossing_index = 1, .strand_index = 0, .strand_label = 3, .exit_slot = 2, .exit_label = 4, .crossing_sign = CrossingSign::positive},
          {.crossing_index = 0, .strand_index = 3, .strand_label = 4, .exit_slot = 1, .exit_label = 5, .crossing_sign = CrossingSign::positive},
          {.crossing_index = 2, .strand_index = 0, .strand_label = 5, .exit_slot = 2, .exit_label = 6, .crossing_sign = CrossingSign::positive},
          {.crossing_index = 1, .strand_index = 3, .strand_label = 6, .exit_slot = 1, .exit_label = 1, .crossing_sign = CrossingSign::positive},
      },
      "Trefoil traversal should match the reference entry order");

  const auto figure_eight_raw = parse_pd_text("[[2,8,3,7],[4,2,5,1],[6,3,7,4],[8,5,1,6]]");
  const auto figure_eight_build = build_all(figure_eight_raw, PipelineConfig {});
  require(
      figure_eight_build.normalization.detected_convention == "known_fixture_figure_eight",
      "Figure-eight should normalize through the known adapter");
  require(figure_eight_build.link.component_count() == 1, "Figure-eight should build as a knot");
  require(figure_eight_build.link.writhe() == 0, "Figure-eight writhe should be 0");
  require(
      figure_eight_build.link.crossings()[0].sign == CrossingSign::positive &&
          figure_eight_build.link.crossings()[1].sign == CrossingSign::negative &&
          figure_eight_build.link.crossings()[2].sign == CrossingSign::positive &&
          figure_eight_build.link.crossings()[3].sign == CrossingSign::negative,
      "Figure-eight crossing signs should alternate + - + -");

  const auto hopf = parse_pd_text("[[1,4,2,3],[3,2,4,1]]");
  const auto hopf_link = build_link(hopf);
  require(hopf_link.component_count() == 2, "Hopf link should have 2 components");
  require(hopf_link.writhe() == -2, "Hopf link writhe should be -2");
  require(hopf_link.link_components()[0].size() == 2, "Hopf component 0 should have 2 passes");
  require(hopf_link.link_components()[1].size() == 2, "Hopf component 1 should have 2 passes");

  bool threw = false;
  try {
    static_cast<void>(build_all(hopf, PipelineConfig {}));
  } catch (const KnotBuildError&) {
    threw = true;
  }
  require(threw, "build_all should reject multi-component links");

  const auto unknot = parse_pd_text("[]");
  const auto unknot_link = build_link(unknot);
  require(unknot_link.empty(), "Empty PD should build an empty link");
  require(unknot_link.component_count() == 0, "Empty PD should have 0 components");
  require(unknot_link.writhe() == 0, "Empty PD should have writhe 0");

  return 0;
}
