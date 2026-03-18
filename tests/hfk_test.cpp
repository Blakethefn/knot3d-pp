#include "knot3d/hfk.hpp"
#include "knot3d/knot_builder.hpp"
#include "knot3d/pd_code.hpp"

#include "test_support.hpp"

#include <string>

namespace {

bool has_error_substring(const knot3d::HFKResult& result, const std::string& expected) {
  return result.error.has_value() && result.error->find(expected) != std::string::npos;
}

}  // namespace

int main() {
  const knot3d::PDCode trefoil_pd = knot3d::parse_pd_file(fixture_path("trefoil_input.json"));
  const knot3d::Link trefoil_link = knot3d::build_link(trefoil_pd);

  const knot3d::HFKResult trefoil_hfk = knot3d::compute_hfk(trefoil_link, trefoil_pd);
  require(trefoil_hfk.available, "The bundled trefoil fixture should have HFK data");
  require(trefoil_hfk.tau == -1, "The bundled trefoil tau invariant should be available");
  require(trefoil_hfk.epsilon == -1, "The bundled trefoil epsilon invariant should be available");
  require(trefoil_hfk.seifert_genus == 1, "The bundled trefoil genus should be available");
  require(!trefoil_hfk.timed_out, "A bundled HFK lookup should not time out");

  const knot3d::PDCode unknown_pd = knot3d::parse_pd_input("[[1,4,2,3],[3,2,4,1]]");
  const knot3d::Link unknown_link = knot3d::build_link(unknown_pd);
  const knot3d::HFKResult unknown_hfk = knot3d::compute_hfk(unknown_link, unknown_pd);
  require(!unknown_hfk.available, "Unknown DT codes should report missing bundled HFK data");
  require(!unknown_hfk.timed_out, "Missing bundled data should not be reported as a timeout");
  require(
      has_error_substring(unknown_hfk, "No bundled HFK record"),
      "Missing bundled data should explain why HFK is unavailable");

  const knot3d::HFKResult timed_out_hfk = knot3d::compute_hfk(trefoil_link, trefoil_pd, 0.0);
  require(!timed_out_hfk.available, "Immediate timeouts should mark HFK unavailable");
  require(timed_out_hfk.timed_out, "Zero-timeout HFK lookups should report the timeout path");
  require(
      has_error_substring(timed_out_hfk, "configured timeout"),
      "Timeout errors should preserve the configured-timeout message");

  return 0;
}
