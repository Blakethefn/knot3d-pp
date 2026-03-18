#include "engine_facade.hpp"

#include "knot3d/knot_builder.hpp"
#include "knot3d/pd_code.hpp"
#include "knot3d/pd_conventions.hpp"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

std::string read_text_file(const std::filesystem::path& path) {
  std::ifstream input(path);
  if (!input) {
    throw std::runtime_error("Unable to open input file: " + path.string());
  }
  return std::string(
      std::istreambuf_iterator<char>(input),
      std::istreambuf_iterator<char>());
}

std::filesystem::path default_output_prefix(
    const std::string& explicit_output,
    const std::string& pd_file) {
  if (!explicit_output.empty()) {
    return explicit_output;
  }

  const std::filesystem::path out_dir = std::filesystem::current_path() / "out";
  if (!pd_file.empty()) {
    return out_dir / std::filesystem::path(pd_file).stem();
  }
  return out_dir / "knot";
}

void print_progress_to_stderr(const std::string& message, int percent) {
  std::cerr << "[" << percent << "%] " << message << '\n';
}

void print_analysis_summary(const nlohmann::json& result) {
  const auto& analysis = result.at("analysis");
  const auto& invariants = analysis.at("invariants");

  std::cout << "Analysis complete\n";
  if (analysis.contains("knot_name") && !analysis.at("knot_name").is_null()) {
    std::cout << "knot: " << analysis.at("knot_name").get<std::string>() << '\n';
  }
  std::cout << "crossings: " << invariants.at("crossing_number").get<int>()
            << ", writhe: " << invariants.at("writhe").get<int>() << '\n';

  if (invariants.contains("determinant") && !invariants.at("determinant").is_null()) {
    std::cout << "determinant: " << invariants.at("determinant").get<int>() << '\n';
  }
  if (invariants.contains("signature") && !invariants.at("signature").is_null()) {
    std::cout << "signature: " << invariants.at("signature").get<int>() << '\n';
  }
}

void print_unknotting_summary(const nlohmann::json& result) {
  if (!result.contains("unknotting") || result.at("unknotting").is_null()) {
    return;
  }
  const auto& unknotting = result.at("unknotting");
  std::cout << "unknotting: " << unknotting.at("conclusion").get<std::string>() << '\n';
}

void print_mesh_summary(const nlohmann::json& result) {
  if (!result.contains("mesh_outputs") || result.at("mesh_outputs").is_null()) {
    return;
  }
  std::cout << "mesh bundle:\n";
  for (const auto& [name, path] : result.at("mesh_outputs").items()) {
    std::cout << "  " << name << ": " << path.get<std::string>() << '\n';
  }
}

}  // namespace

int main(int argc, char** argv) {
  CLI::App app{"knot3d++ CLI"};

  bool show_version {false};
  bool dump_json {false};
  bool permissive {false};
  bool normalize {false};
  bool topology {false};
  bool analyze {false};
  bool unknotting_search {false};
  bool export_mesh {false};
  std::string pd_text;
  std::string pd_file;
  std::string output_prefix_text;
  std::string input_convention {"auto"};
  int index_base {1};
  int swap_search_limit {8};
  int verbosity {0};

  app.add_flag("--version", show_version, "Print the current version");
  app.add_flag("--dump-json", dump_json, "Print JSON output for the selected mode");
  app.add_flag("--permissive", permissive, "Skip strict contiguous-label checks");
  app.add_flag("--normalize", normalize, "Normalize the PD into the direct spherogram-style convention");
  app.add_flag("--topology", topology, "Normalize and build the native topology model");
  app.add_flag("--analyze", analyze, "Run the shared analysis pipeline");
  app.add_flag("--unknotting-search", unknotting_search, "Run the single-crossing unknotting search");
  app.add_flag("--export-mesh", export_mesh, "Export OBJ, STL, GLB, and centerline outputs");
  app.add_flag("-v,--verbose", verbosity, "Increase CLI verbosity");
  app.add_option("--pd", pd_text, "Inline PD code text or JSON payload");
  auto* pd_file_option = app.add_option("--pd-file", pd_file, "Path to a PD code text or JSON file");
  pd_file_option->check(CLI::ExistingFile);
  app.add_option("--out", output_prefix_text, "Output prefix for analysis and export artifacts");
  app.add_option("--index-base", index_base, "Expected strand label base (typically 1 or 0)");
  app.add_option(
         "--input-convention",
         input_convention,
         "PD convention hint: auto, knotinfo, or spherogram")
      ->check(CLI::IsMember({"auto", "knotinfo", "spherogram"}));
  app.add_option(
      "--swap-search-limit",
      swap_search_limit,
      "Maximum crossing count for swap13 normalization search");

  CLI11_PARSE(app, argc, argv);

  if (show_version) {
    std::cout << "knot3d++ 0.1.0\n";
    return 0;
  }

  if (!pd_text.empty() && !pd_file.empty()) {
    std::cerr << "Provide either --pd or --pd-file, not both.\n";
    return 1;
  }

  if (pd_text.empty() && pd_file.empty()) {
    std::cout << "knot3d++ ready\n";
    std::cout << "Provide --pd or --pd-file to analyze a PD code.\n";
    return 0;
  }

  knot3d::PDConfig pd_config;
  pd_config.index_base = index_base;
  pd_config.validate_strict = !permissive;
  if (input_convention == "auto") {
    pd_config.input_convention = knot3d::PDInputConvention::auto_detect;
  } else if (input_convention == "knotinfo") {
    pd_config.input_convention = knot3d::PDInputConvention::knotinfo;
  } else {
    pd_config.input_convention = knot3d::PDInputConvention::spherogram;
  }

  knot3d::SearchConfig search_config;
  search_config.max_swap_search_crossings = swap_search_limit;

  knot3d::PipelineConfig pipeline_config;
  pipeline_config.pd = pd_config;
  pipeline_config.search = search_config;

  try {
    const std::string raw_input = pd_file.empty() ? pd_text : read_text_file(pd_file);
    const knot3d::PDCode pd_code = pd_file.empty()
        ? knot3d::parse_pd_input(raw_input, pd_config)
        : knot3d::parse_pd_file(pd_file, pd_config);

    if (analyze || unknotting_search || export_mesh) {
      knot3d::EngineFacade facade(pipeline_config);
      const std::filesystem::path output_prefix = default_output_prefix(output_prefix_text, pd_file);
      const auto progress_callback = verbosity >= 0 ? knot3d::ProgressCallback(print_progress_to_stderr) : nullptr;
      const nlohmann::json result = facade.run_pipeline(
          pd_code,
          output_prefix,
          unknotting_search,
          export_mesh,
          progress_callback);

      print_analysis_summary(result);
      if (unknotting_search) {
        print_unknotting_summary(result);
      }
      if (export_mesh) {
        print_mesh_summary(result);
      }

      if (verbosity > 0) {
        std::cout << "output prefix: " << output_prefix << '\n';
      }

      if (dump_json || verbosity > 1) {
        std::cout << result.dump(2) << '\n';
      }
      return 0;
    }

    if (topology) {
      const knot3d::BuildArtifacts artifacts = knot3d::build_all(pd_code, pipeline_config);
      std::cout << artifacts.summary() << '\n';
      std::cout << artifacts.link.summary() << '\n';
      if (dump_json) {
        std::cout << nlohmann::json(artifacts).dump(2) << '\n';
      }
      return 0;
    }

    if (normalize) {
      const knot3d::PDNormalizationResult normalization =
          knot3d::normalize_pd_code(pd_code, pd_config, search_config);
      std::cout << normalization.summary() << '\n';
      std::cout << normalization.normalized_pd.summary() << '\n';
      if (dump_json) {
        std::cout << nlohmann::json(normalization).dump(2) << '\n';
      }
      return 0;
    }

    knot3d::EngineFacade facade(pipeline_config);
    const knot3d::ValidationResult validation = facade.validate_pd(raw_input);
    std::cout << validation.message << '\n';
    std::cout << validation.normalized_pd.summary() << '\n';
    if (dump_json) {
      std::cout << nlohmann::json(validation).dump(2) << '\n';
    }
    return 0;
  } catch (const knot3d::PDParseError& error) {
    std::cerr << "PD parse error: " << error.what() << '\n';
  } catch (const knot3d::KnotBuildError& error) {
    std::cerr << "Knot build error: " << error.what() << '\n';
  } catch (const knot3d::TopologyError& error) {
    std::cerr << "Topology error: " << error.what() << '\n';
  } catch (const std::exception& error) {
    std::cerr << "Unhandled error: " << error.what() << '\n';
  }

  return 1;
}
