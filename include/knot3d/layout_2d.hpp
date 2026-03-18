#pragma once

#include "knot3d/topology.hpp"

#include <nlohmann/json_fwd.hpp>

#include <array>
#include <filesystem>
#include <vector>

namespace knot3d {

struct CrossingLayout {
  std::size_t index {};
  std::array<double, 2> center {};
  std::array<std::array<double, 2>, 4> slot_points {};
  std::array<std::array<double, 2>, 4> slot_vectors {};
  std::array<int, 2> under_slots {0, 2};
  std::array<int, 2> over_slots {1, 3};
};

struct TraversalPass {
  std::size_t index {};
  std::size_t component_index {};
  std::size_t crossing_index {};
  int entry_slot {};
  int exit_slot {};
  bool over {};
};

struct StrandSegment {
  std::size_t index {};
  std::size_t component_index {};
  std::size_t start_crossing {};
  int start_slot {};
  std::size_t end_crossing {};
  int end_slot {};
  std::size_t start_pass_index {};
  std::size_t end_pass_index {};
  int label {};
  std::vector<std::array<double, 2>> points;
};

struct DiagramLayout {
  std::vector<CrossingLayout> crossings;
  std::vector<TraversalPass> passes;
  std::vector<StrandSegment> strand_segments;
  std::vector<std::vector<std::size_t>> component_pass_indices;
  std::array<double, 4> bounds {-1.0, 1.0, -1.0, 1.0};
};

[[nodiscard]] DiagramLayout build_diagram_layout(const Link& link);
std::filesystem::path write_diagram_svg(const DiagramLayout& layout, const std::filesystem::path& path);

void to_json(nlohmann::json& json, const CrossingLayout& crossing);
void to_json(nlohmann::json& json, const TraversalPass& traversal);
void to_json(nlohmann::json& json, const StrandSegment& segment);
void to_json(nlohmann::json& json, const DiagramLayout& layout);

}  // namespace knot3d
