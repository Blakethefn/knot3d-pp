#include "knot3d/pd_code.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

namespace {

void require(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void expect_parse_error(const std::string& payload) {
  bool threw = false;
  try {
    static_cast<void>(knot3d::parse_pd_text(payload));
  } catch (const knot3d::PDParseError&) {
    threw = true;
  }
  require(threw, "Expected PDParseError for payload: " + payload);
}

}  // namespace

int main() {
  using knot3d::PDCode;
  using knot3d::PDConfig;
  using knot3d::parse_pd_file;
  using knot3d::parse_pd_input;
  using knot3d::parse_pd_json;
  using knot3d::parse_pd_text;

  const PDCode trefoil = parse_pd_text("[[1,5,2,4],[3,1,4,6],[5,3,6,2]]");
  require(trefoil.crossing_count() == 3, "Trefoil should have 3 crossings");
  require(trefoil.edge_count() == 6, "Trefoil should have 6 edges");
  require(trefoil.min_label() == 1, "Trefoil min label should be 1");
  require(trefoil.max_label() == 6, "Trefoil max label should be 6");

  const auto json_payload = nlohmann::json::parse(R"({
    "name": "trefoil",
    "pd_code": [[1, 5, 2, 4], [3, 1, 4, 6], [5, 3, 6, 2]]
  })");
  const PDCode from_json = parse_pd_json(json_payload);
  require(from_json.crossings() == trefoil.crossings(), "JSON parsing should match text parsing");

  const PDCode from_prefixed_text = parse_pd_input("PD[[1,5,2,4],[3,1,4,6],[5,3,6,2]]");
  require(from_prefixed_text.crossings() == trefoil.crossings(), "PD prefix parsing should work");

  PDConfig zero_based;
  zero_based.index_base = 0;
  const PDCode zero_based_trefoil = parse_pd_text("[[0,4,1,3],[2,0,3,5],[4,2,5,1]]", zero_based);
  require(zero_based_trefoil.edge_count() == 6, "Zero-based trefoil should still have 6 edges");
  require(zero_based_trefoil.min_label() == 0, "Zero-based trefoil min label should be 0");
  require(zero_based_trefoil.max_label() == 5, "Zero-based trefoil max label should be 5");

  const auto example_path = std::filesystem::path(KNOT3DPP_SOURCE_DIR) / "examples" / "trefoil.json";
  const PDCode from_file = parse_pd_file(example_path);
  require(from_file.crossings() == trefoil.crossings(), "File parsing should match text parsing");

  expect_parse_error("[[1,1,2,3]]");
  expect_parse_error("[[1,2,3,4]]");
  expect_parse_error("[[1,2,3]]");

  return 0;
}
