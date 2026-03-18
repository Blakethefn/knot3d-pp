#pragma once

#include "knot3d/config.hpp"
#include "knot3d/layout_2d.hpp"
#include "knot3d/pd_code.hpp"

#include <nlohmann/json_fwd.hpp>

#include <array>
#include <vector>

namespace knot3d {

struct MeshFace {
  std::array<int, 3> indices {};
};

struct TubeMesh {
  std::vector<std::array<double, 3>> vertices;
  std::vector<MeshFace> faces;
};

struct EmbeddedStrandSegment {
  std::size_t index {};
  std::size_t component_index {};
  std::size_t start_crossing {};
  int start_slot {};
  std::size_t end_crossing {};
  int end_slot {};
  std::vector<std::array<double, 3>> points;
};

struct TopologyEmbedding {
  std::vector<std::array<double, 3>> centerline;
  std::vector<std::array<double, 3>> crossing_positions;
  std::vector<EmbeddedStrandSegment> strand_segments;
  std::vector<std::array<double, 3>> tangents;
  std::vector<std::array<double, 3>> normals;
  TubeMesh tube_mesh;
};

[[nodiscard]] TopologyEmbedding build_embedding(const PDCode& pd_code, const VizConfig& config = {});

void to_json(nlohmann::json& json, const MeshFace& face);
void to_json(nlohmann::json& json, const TubeMesh& mesh);
void to_json(nlohmann::json& json, const EmbeddedStrandSegment& segment);
void to_json(nlohmann::json& json, const TopologyEmbedding& embedding);

}  // namespace knot3d
