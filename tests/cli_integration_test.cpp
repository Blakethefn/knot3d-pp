#include "test_support.hpp"

#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <vector>

namespace {

struct CommandResult {
  int exit_code {};
  std::string stdout_text;
  std::string stderr_text;
};

std::string quote(const std::string& value) {
  return "'" + value + "'";
}

CommandResult run_command(
    const std::filesystem::path& binary,
    const std::vector<std::string>& args,
    const std::filesystem::path& workdir) {
  const std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "knot3dpp_cli_test";
  std::filesystem::create_directories(temp_dir);
  const std::filesystem::path stdout_path = temp_dir / "stdout.txt";
  const std::filesystem::path stderr_path = temp_dir / "stderr.txt";

  std::ostringstream command;
  command << "cd " << quote(workdir.string()) << " && " << quote(binary.string());
  for (const std::string& arg : args) {
    command << ' ' << quote(arg);
  }
  command << " > " << quote(stdout_path.string()) << " 2> " << quote(stderr_path.string());

  const int raw_status = std::system(command.str().c_str());
  const int exit_code = WIFEXITED(raw_status) ? WEXITSTATUS(raw_status) : raw_status;
  return CommandResult {
      .exit_code = exit_code,
      .stdout_text = read_text(stdout_path),
      .stderr_text = read_text(stderr_path),
  };
}

void require_success(const CommandResult& result, const std::string& label) {
  require(
      result.exit_code == 0,
      label + " failed with stderr:\n" + result.stderr_text + "\nstdout:\n" + result.stdout_text);
}

}  // namespace

int main(int argc, char** argv) {
  require(argc >= 2, "Expected the knot3d binary path as argv[1]");
  const std::filesystem::path binary = argv[1];
  const std::filesystem::path base = std::filesystem::temp_directory_path() / "knot3dpp_cli_integration";
  std::filesystem::create_directories(base);

  const std::filesystem::path trefoil_input = fixture_path("trefoil_input.json");
  const std::filesystem::path figure_eight_input = fixture_path("figure_eight_input.json");
  const std::filesystem::path repo_root = source_root();

  const CommandResult version = run_command(binary, {"--version"}, repo_root);
  require_success(version, "CLI version");
  require(version.stdout_text.find("knot3d++ 0.1.0") != std::string::npos, "CLI version should print the binary version");

  const CommandResult invalid_dual_input = run_command(
      binary,
      {"--pd", "[[1,5,2,4],[3,1,4,6],[5,3,6,2]]", "--pd-file", trefoil_input.string()},
      repo_root);
  require(invalid_dual_input.exit_code != 0, "CLI should reject simultaneous --pd and --pd-file input");
  require(
      invalid_dual_input.stderr_text.find("Provide either --pd or --pd-file, not both.") != std::string::npos,
      "CLI should explain why dual input is invalid");

  const CommandResult analyze = run_command(
      binary,
      {"--pd-file", trefoil_input.string(), "--analyze", "--out", (base / "trefoil_cli").string()},
      repo_root);
  require_success(analyze, "CLI analyze");
  require(analyze.stdout_text.find("Analysis complete") != std::string::npos, "CLI analyze should print a summary");

  const nlohmann::json trefoil_analysis = read_json(base / "trefoil_cli_analysis.json");
  const nlohmann::json trefoil_golden = read_json(fixture_path("trefoil_analysis_golden.json"));
  require(
      trefoil_analysis.at("invariants").at("alexander_polynomial") == trefoil_golden.at("alexander_polynomial"),
      "CLI analyze should write the native trefoil Alexander polynomial");
  require(
      trefoil_analysis.at("invariants").at("determinant") == trefoil_golden.at("determinant"),
      "CLI analyze should write the native trefoil determinant");
  require(
      trefoil_analysis.at("invariants").at("signature") == trefoil_golden.at("signature"),
      "CLI analyze should write the native trefoil signature");
  require(
      trefoil_analysis.at("schema_version") == 1,
      "CLI analyze should write a versioned analysis payload");
  const std::string trefoil_svg = read_text(base / "trefoil_cli_diagram.svg");
  require(trefoil_svg.find("<svg") != std::string::npos, "CLI analyze should produce an SVG");
  require(trefoil_svg.find("polyline") != std::string::npos, "CLI analyze should produce strand polylines");

  const CommandResult normalize = run_command(
      binary,
      {"--pd-file", figure_eight_input.string(), "--normalize"},
      repo_root);
  require_success(normalize, "CLI normalize");
  require(
      normalize.stdout_text.find("known_fixture_figure_eight") != std::string::npos,
      "CLI normalize should surface the figure-eight adapter");

  const CommandResult topology = run_command(
      binary,
      {"--pd-file", figure_eight_input.string(), "--topology"},
      repo_root);
  require_success(topology, "CLI topology");
  require(
      topology.stdout_text.find("components=1") != std::string::npos,
      "CLI topology should report a single component");

  const CommandResult multi_component = run_command(
      binary,
      {"--pd", "[[1,4,2,3],[3,2,4,1]]", "--analyze"},
      repo_root);
  require(multi_component.exit_code != 0, "CLI analyze should reject multi-component inputs");
  require(
      multi_component.stderr_text.find("Only single-component knots are supported") != std::string::npos,
      "CLI analyze should explain the current single-component limitation");

  const CommandResult unknotting = run_command(
      binary,
      {"--pd-file", trefoil_input.string(), "--unknotting-search", "--out", (base / "trefoil_u_cli").string()},
      repo_root);
  require_success(unknotting, "CLI unknotting");
  const nlohmann::json unknotting_payload = read_json(base / "trefoil_u_cli_unknotting.json");
  require(
      unknotting_payload.at("schema_version") == 1,
      "CLI unknotting should write a versioned payload");
  require(
      unknotting_payload.at("upper_bound_source") == "bundled_lookup_hint",
      "CLI unknotting should distinguish bundled hints from native proofs");
  const nlohmann::json crossing_changes_payload = read_json(base / "trefoil_u_cli_crossing_changes.json");
  require(
      crossing_changes_payload.at("schema_version") == 1,
      "CLI crossing changes should be written as a versioned payload");
  require(
      crossing_changes_payload.at("crossing_changes").is_array(),
      "CLI crossing changes payload should contain a crossing_changes array");

  const CommandResult mesh = run_command(
      binary,
      {"--pd-file", trefoil_input.string(), "--export-mesh", "--out", (base / "trefoil_mesh_cli").string()},
      repo_root);
  require_success(mesh, "CLI mesh export");
  require(std::filesystem::exists(base / "trefoil_mesh_cli.obj"), "CLI mesh export should write OBJ output");
  require(std::filesystem::exists(base / "trefoil_mesh_cli.stl"), "CLI mesh export should write STL output");
  require(std::filesystem::exists(base / "trefoil_mesh_cli.glb"), "CLI mesh export should write GLB output");
  require(std::filesystem::file_size(base / "trefoil_mesh_cli.obj") > 0, "OBJ output should be non-empty");
  require(std::filesystem::file_size(base / "trefoil_mesh_cli.stl") > 0, "STL output should be non-empty");
  require(std::filesystem::file_size(base / "trefoil_mesh_cli.glb") > 0, "GLB output should be non-empty");
  const std::string centerline_csv = read_text(base / "trefoil_mesh_cli_centerline.csv");
  require(centerline_csv.rfind("x,y,z\n", 0) == 0, "Mesh export should write a centerline CSV header");

  return 0;
}
