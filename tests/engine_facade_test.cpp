#include "engine_facade.hpp"

#include "knot3d/pd_code.hpp"
#include "test_support.hpp"

#include <filesystem>
#include <string>

int main() {
  using knot3d::EngineFacade;
  using knot3d::kAnalysisSchemaVersion;
  using knot3d::kMeshManifestSchemaVersion;
  using knot3d::parse_pd_text;

  const std::filesystem::path base = std::filesystem::temp_directory_path() / "knot3dpp_engine_test";
  std::filesystem::create_directories(base);

  EngineFacade facade;
  const auto validation = facade.validate_pd("[[1,5,2,4],[3,1,4,6],[5,3,6,2]]");
  require(validation.valid, "Trefoil validation should succeed");
  require(validation.crossing_count == 3, "Trefoil should have 3 crossings");

  const auto trefoil = parse_pd_text("[[1,5,2,4],[3,1,4,6],[5,3,6,2]]");
  const auto analysis = facade.analyze(trefoil, base / "trefoil");
  require(analysis.at("analysis").at("invariants").at("knot_id") == "3_1", "Trefoil analyze should identify 3_1");
  require(
      analysis.at("analysis").at("schema_version") == kAnalysisSchemaVersion,
      "Analysis payload should expose a schema version");
  require(
      analysis.at("analysis").at("invariants").at("alexander_polynomial") == "t**2 - t + 1",
      "Trefoil should compute the native Alexander polynomial");
  require(!analysis.at("cache").at("hit").get<bool>(), "The first analysis call should miss the cache");

  const auto cached_analysis = facade.analyze(trefoil, base / "trefoil_cached");
  require(cached_analysis.at("cache").at("hit").get<bool>(), "The second analysis call should hit the in-memory cache");
  require(std::filesystem::exists(base / "trefoil_cached_analysis.json"), "Cache materialization should still write analysis JSON");
  require(std::filesystem::exists(base / "trefoil_cached_diagram.svg"), "Cache materialization should still write the diagram SVG");

  const auto mesh = facade.export_mesh(trefoil, base / "trefoil_mesh");
  require(mesh.at("mesh_outputs").is_object(), "Mesh export should produce output paths");
  require(
      mesh.at("mesh_manifest").at("schema_version") == kMeshManifestSchemaVersion,
      "Mesh export should expose a versioned manifest");
  require(std::filesystem::exists(base / "trefoil_mesh.obj"), "OBJ export should exist");
  require(std::filesystem::exists(base / "trefoil_mesh.stl"), "STL export should exist");
  require(std::filesystem::exists(base / "trefoil_mesh.glb"), "GLB export should exist");

  knot3d::VizConfig thicker_view = facade.get_viz_config();
  thicker_view.tube_radius = 0.16;
  facade.set_viz_config(thicker_view);
  const auto resized_analysis = facade.analyze(trefoil, base / "trefoil_thick");
  require(!resized_analysis.at("cache").at("hit").get<bool>(), "Changing the viz config should invalidate cached payloads");
  const auto thicker_mesh = facade.export_mesh(trefoil, base / "trefoil_mesh_thick");
  require(
      read_text(base / "trefoil_mesh.obj") != read_text(base / "trefoil_mesh_thick.obj"),
      "Changed tube radius should alter exported mesh geometry");

  const auto unknotting = facade.run_unknotting_search(trefoil, base / "trefoil_u");
  require(unknotting.at("unknotting").at("upper_bound") == 1, "Trefoil should have unknotting-number upper bound 1 in the bundled search");
  require(
      unknotting.at("unknotting").at("upper_bound_source") == "bundled_lookup_hint",
      "Trefoil should label the current upper bound as a bundled hint");
  require(
      unknotting.at("unknotting").at("lookup_upper_bound_hint") == 1,
      "Trefoil should expose the lookup upper-bound hint separately");

  require(thicker_mesh.at("mesh_outputs").is_object(), "Updated viz config should still produce a mesh bundle");

  return 0;
}
