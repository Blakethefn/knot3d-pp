#pragma once

#include <optional>
#include <string_view>

namespace knot3d {

enum class PDInputConvention {
  auto_detect,
  knotinfo,
  spherogram,
};

[[nodiscard]] constexpr std::string_view to_string(PDInputConvention convention) noexcept {
  switch (convention) {
    case PDInputConvention::auto_detect:
      return "auto";
    case PDInputConvention::knotinfo:
      return "knotinfo";
    case PDInputConvention::spherogram:
      return "spherogram";
  }
  return "auto";
}

struct PDConfig {
  int index_base {1};
  bool validate_strict {true};
  PDInputConvention input_convention {PDInputConvention::auto_detect};
};

struct InvariantConfig {
  bool compute_alexander {true};
  bool compute_signature {true};
  bool compute_determinant {true};
  bool compute_crossing_number {true};
  bool compute_writhe {true};
  bool compute_hyperbolic_volume {true};
  bool compute_fundamental_group {true};
  bool compute_hfk {true};
  bool compute_tau {true};
  bool compute_epsilon {true};
  bool compute_seifert_genus {true};
  std::optional<double> hfk_timeout_seconds {};
};

struct SearchConfig {
  int max_depth {1};
  int max_swap_search_crossings {8};
  int simplify_rounds {8};
};

struct VizConfig {
  int diagram_dpi {180};
  int centerline_samples_per_crossing {36};
  int centerline_base_samples {160};
  double tube_radius {0.08};
  int tube_sides {16};
  bool pyvista_off_screen {true};
};

struct OutputConfig {
  bool write_json {true};
  bool write_diagram {true};
  bool write_preview_3d {true};
  bool write_centerline {true};
};

struct PipelineConfig {
  PDConfig pd {};
  InvariantConfig invariants {};
  SearchConfig search {};
  VizConfig viz {};
  OutputConfig output {};
};

}  // namespace knot3d
