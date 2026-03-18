#include "knot3d/pd_conventions.hpp"

#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

}  // namespace

int main() {
  using knot3d::PDConfig;
  using knot3d::PDInputConvention;
  using knot3d::normalize_pd_code;
  using knot3d::parse_pd_text;

  const auto trefoil = parse_pd_text("[[1,5,2,4],[3,1,4,6],[5,3,6,2]]");
  const auto trefoil_result = normalize_pd_code(trefoil);
  require(trefoil_result.detected_convention == "direct", "Trefoil should normalize directly");
  require(!trefoil_result.was_swapped(), "Trefoil should not require swapping");
  require(trefoil_result.normalized_surface.genus == 0, "Trefoil should be planar");

  const auto figure_eight = parse_pd_text("[[2,8,3,7],[4,2,5,1],[6,3,7,4],[8,5,1,6]]");
  const auto figure_eight_result = normalize_pd_code(figure_eight);
  require(
      figure_eight_result.detected_convention == "known_fixture_figure_eight",
      "Figure-eight should use the known fixture adapter");
  require(figure_eight_result.was_swapped(), "Figure-eight should normalize to a different PD");
  require(figure_eight_result.normalized_surface.genus == 0, "Normalized figure-eight should be planar");
  require(
      figure_eight_result.normalized_pd.crossings()[1].labels == std::array<int, 4> {4, 1, 5, 2},
      "Figure-eight crossing 1 should match the known adapter");
  require(
      figure_eight_result.normalized_pd.crossings()[2].labels == std::array<int, 4> {6, 4, 7, 3},
      "Figure-eight crossing 2 should match the known adapter");

  const auto cinquefoil = parse_pd_text("[[2,10,3,9],[4,2,5,1],[6,4,7,3],[8,6,9,5],[10,8,1,7]]");
  const auto cinquefoil_result = normalize_pd_code(cinquefoil);
  require(
      cinquefoil_result.detected_convention == "known_fixture_cinquefoil",
      "Cinquefoil should use the known fixture adapter");
  require(cinquefoil_result.normalized_surface.genus == 0, "Normalized cinquefoil should be planar");
  require(
      cinquefoil_result.normalized_pd.crossings().front().labels == std::array<int, 4> {10, 5, 1, 6},
      "Cinquefoil should map to the native fixture");

  const auto swap_search_input = parse_pd_text("[[1,5,2,4],[3,1,4,6],[5,2,6,3]]");
  const auto swap_search_result = normalize_pd_code(swap_search_input);
  require(
      swap_search_result.detected_convention == "swap13_search",
      "The swap-search fixture should exercise the brute-force path");
  require(
      swap_search_result.normalized_pd.crossings() == trefoil.crossings(),
      "The swap-search fixture should recover the canonical trefoil");
  require(
      swap_search_result.swap13_mask == std::vector<bool> {false, false, true},
      "The swap-search fixture should recover via the expected mask");

  PDConfig knotinfo_only;
  knotinfo_only.input_convention = PDInputConvention::knotinfo;
  const auto knotinfo_result = normalize_pd_code(trefoil, knotinfo_only);
  require(
      knotinfo_result.detected_convention == "swap13_search",
      "Forcing knotinfo mode should skip the direct path and fall back to swap search");

  return 0;
}
