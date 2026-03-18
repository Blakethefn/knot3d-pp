#include "knot3d/embedding_3d.hpp"

#include "knot3d/knot_builder.hpp"
#include "knot3d/pd_conventions.hpp"
#include "knot3d/utils.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

constexpr double kPi = 3.14159265358979323846;

[[nodiscard]] std::array<double, 3> add3(const std::array<double, 3>& lhs, const std::array<double, 3>& rhs) {
  return {lhs[0] + rhs[0], lhs[1] + rhs[1], lhs[2] + rhs[2]};
}

[[nodiscard]] std::array<double, 3> sub3(const std::array<double, 3>& lhs, const std::array<double, 3>& rhs) {
  return {lhs[0] - rhs[0], lhs[1] - rhs[1], lhs[2] - rhs[2]};
}

[[nodiscard]] std::array<double, 3> scale3(const std::array<double, 3>& value, double factor) {
  return {value[0] * factor, value[1] * factor, value[2] * factor};
}

[[nodiscard]] double norm3(const std::array<double, 3>& value) {
  return std::sqrt(value[0] * value[0] + value[1] * value[1] + value[2] * value[2]);
}

[[nodiscard]] std::array<double, 3> normalize3(const std::array<double, 3>& value) {
  const double length = norm3(value);
  if (length < 1e-9) {
    return {1.0, 0.0, 0.0};
  }
  return scale3(value, 1.0 / length);
}

[[nodiscard]] std::array<double, 3> cross3(const std::array<double, 3>& lhs, const std::array<double, 3>& rhs) {
  return {
      lhs[1] * rhs[2] - lhs[2] * rhs[1],
      lhs[2] * rhs[0] - lhs[0] * rhs[2],
      lhs[0] * rhs[1] - lhs[1] * rhs[0],
  };
}

[[nodiscard]] std::array<double, 3> pretty_example_curve(const std::string& name, double t) {
  if (name == "trefoil") {
    return {
        (2.25 + 0.78 * std::cos(3.0 * t)) * std::cos(2.0 * t),
        (2.25 + 0.78 * std::cos(3.0 * t)) * std::sin(2.0 * t),
        0.92 * std::sin(3.0 * t),
    };
  }
  if (name == "cinquefoil") {
    return {
        (2.45 + 0.58 * std::cos(5.0 * t)) * std::cos(2.0 * t),
        (2.45 + 0.58 * std::cos(5.0 * t)) * std::sin(2.0 * t),
        0.96 * std::sin(5.0 * t),
    };
  }
  if (name == "figure_eight") {
    return {
        (2.15 + 0.42 * std::cos(2.0 * t)) * std::cos(3.0 * t),
        (2.15 + 0.42 * std::cos(2.0 * t)) * std::sin(3.0 * t),
        0.82 * std::sin(4.0 * t),
    };
  }
  return {
      std::cos(t),
      std::sin(t),
      0.0,
  };
}

[[nodiscard]] std::optional<std::string> pretty_example_name(const PDCode& pd_code) {
  static const std::map<std::string, std::string> examples {
      {canonical_pd_key(parse_pd_text("[]")), "unknot"},
      {canonical_pd_key(parse_pd_text("[[1,5,2,4],[3,1,4,6],[5,3,6,2]]")), "trefoil"},
      {canonical_pd_key(parse_pd_text("[[2,8,3,7],[4,1,5,2],[6,4,7,3],[8,5,1,6]]")), "figure_eight"},
      {canonical_pd_key(parse_pd_text("[[10,5,1,6],[6,1,7,2],[2,7,3,8],[8,3,9,4],[4,9,5,10]]")), "cinquefoil"},
  };
  const auto it = examples.find(canonical_pd_key(pd_code));
  if (it == examples.end()) {
    return std::nullopt;
  }
  return it->second;
}

[[nodiscard]] std::vector<std::array<double, 3>> resample_closed_curve(
    const std::vector<std::array<double, 3>>& points,
    int target_samples) {
  if (points.empty()) {
    return {};
  }

  std::vector<std::array<double, 3>> closed = points;
  if (closed.front() != closed.back()) {
    closed.push_back(closed.front());
  }

  std::vector<double> cumulative {0.0};
  for (std::size_t index = 1; index < closed.size(); ++index) {
    cumulative.push_back(cumulative.back() + norm3(sub3(closed[index], closed[index - 1])));
  }

  const double total_length = cumulative.back();
  if (total_length < 1e-9) {
    return std::vector<std::array<double, 3>>(static_cast<std::size_t>(target_samples), closed.front());
  }

  std::vector<std::array<double, 3>> result;
  result.reserve(static_cast<std::size_t>(target_samples));
  for (int sample = 0; sample < target_samples - 1; ++sample) {
    const double position = total_length * static_cast<double>(sample) / static_cast<double>(target_samples - 1);
    std::size_t segment_index = 0;
    while (segment_index + 1 < cumulative.size() && cumulative[segment_index + 1] < position) {
      ++segment_index;
    }
    const double start = cumulative[segment_index];
    const double end = cumulative[segment_index + 1];
    const double local_t = (end - start) < 1e-9 ? 0.0 : (position - start) / (end - start);
    result.push_back(add3(
        scale3(closed[segment_index], 1.0 - local_t),
        scale3(closed[segment_index + 1], local_t)));
  }
  result.push_back(result.front());
  return result;
}

[[nodiscard]] std::vector<std::array<double, 3>> compute_tangents(const std::vector<std::array<double, 3>>& centerline) {
  std::vector<std::array<double, 3>> tangents;
  tangents.reserve(centerline.size());
  if (centerline.size() < 3) {
    tangents.resize(centerline.size(), {1.0, 0.0, 0.0});
    return tangents;
  }

  for (std::size_t index = 0; index + 1 < centerline.size(); ++index) {
    const std::size_t prev = index == 0 ? centerline.size() - 2 : index - 1;
    const std::size_t next = (index + 1) % (centerline.size() - 1);
    tangents.push_back(normalize3(sub3(centerline[next], centerline[prev])));
  }
  tangents.push_back(tangents.front());
  return tangents;
}

[[nodiscard]] std::vector<std::array<double, 3>> compute_normals(const std::vector<std::array<double, 3>>& tangents) {
  std::vector<std::array<double, 3>> normals;
  normals.reserve(tangents.size());
  const std::array<double, 3> up {0.0, 0.0, 1.0};
  for (const auto& tangent : tangents) {
    std::array<double, 3> normal = cross3(up, tangent);
    if (norm3(normal) < 1e-9) {
      normal = {0.0, 1.0, 0.0};
    }
    normals.push_back(normalize3(normal));
  }
  return normals;
}

[[nodiscard]] TubeMesh centerline_to_tube_mesh(
    const std::vector<std::array<double, 3>>& centerline,
    const std::vector<std::array<double, 3>>& tangents,
    const std::vector<std::array<double, 3>>& normals,
    const VizConfig& config) {
  TubeMesh mesh;
  if (centerline.size() < 3) {
    return mesh;
  }

  const std::size_t ring_count = centerline.size() - 1;
  for (std::size_t ring = 0; ring < ring_count; ++ring) {
    const auto binormal = normalize3(cross3(tangents[ring], normals[ring]));
    const auto normal = normalize3(cross3(binormal, tangents[ring]));
    for (int side = 0; side < config.tube_sides; ++side) {
      const double angle = 2.0 * kPi * static_cast<double>(side) / static_cast<double>(config.tube_sides);
      const auto offset = add3(
          scale3(normal, config.tube_radius * std::cos(angle)),
          scale3(binormal, config.tube_radius * std::sin(angle)));
      mesh.vertices.push_back(add3(centerline[ring], offset));
    }
  }

  for (std::size_t ring = 0; ring < ring_count; ++ring) {
    const std::size_t next_ring = (ring + 1) % ring_count;
    for (int side = 0; side < config.tube_sides; ++side) {
      const int next_side = (side + 1) % config.tube_sides;
      const int a = static_cast<int>(ring * static_cast<std::size_t>(config.tube_sides) + static_cast<std::size_t>(side));
      const int b = static_cast<int>(ring * static_cast<std::size_t>(config.tube_sides) + static_cast<std::size_t>(next_side));
      const int c = static_cast<int>(next_ring * static_cast<std::size_t>(config.tube_sides) + static_cast<std::size_t>(next_side));
      const int d = static_cast<int>(next_ring * static_cast<std::size_t>(config.tube_sides) + static_cast<std::size_t>(side));
      mesh.faces.push_back(MeshFace {.indices = {a, b, c}});
      mesh.faces.push_back(MeshFace {.indices = {a, c, d}});
    }
  }
  return mesh;
}

}  // namespace

TopologyEmbedding build_embedding(const PDCode& pd_code, const VizConfig& config) {
  const auto normalized = normalize_pd_code(pd_code).normalized_pd;
  std::vector<std::array<double, 3>> centerline;
  std::vector<EmbeddedStrandSegment> strand_segments;
  std::vector<std::array<double, 3>> crossing_positions;

  if (const auto example_name = pretty_example_name(normalized); example_name.has_value()) {
    const int samples = std::max(config.centerline_base_samples, std::max<int>(1, normalized.crossing_count()) * config.centerline_samples_per_crossing);
    centerline.reserve(static_cast<std::size_t>(samples));
    for (int index = 0; index < samples; ++index) {
      const double t = 2.0 * kPi * static_cast<double>(index) / static_cast<double>(samples - 1);
      centerline.push_back(pretty_example_curve(*example_name, t));
    }
    if (!centerline.empty()) {
      centerline.back() = centerline.front();
    }

    if (!normalized.empty()) {
      for (std::size_t index = 0; index < normalized.crossing_count(); ++index) {
        const std::size_t point_index = static_cast<std::size_t>(
            static_cast<double>(index) / static_cast<double>(normalized.crossing_count()) * static_cast<double>(samples - 1));
        crossing_positions.push_back(centerline[point_index]);
      }
    }
  } else if (normalized.empty()) {
    centerline = resample_closed_curve({
        {1.0, 0.0, 0.0},
        {0.0, 1.0, 0.0},
        {-1.0, 0.0, 0.0},
        {0.0, -1.0, 0.0},
        {1.0, 0.0, 0.0},
    }, config.centerline_base_samples);
  } else {
    const Link link = build_link(normalized);
    const DiagramLayout layout = build_diagram_layout(link);
    const double crossing_height = std::max(0.26, 4.0 * config.tube_radius);
    const double shoulder_scale = 0.45;
    std::map<std::size_t, StrandSegment> segment_lookup;
    for (const StrandSegment& segment : layout.strand_segments) {
      segment_lookup[segment.start_pass_index] = segment;
    }

    for (const auto& pass_indices : layout.component_pass_indices) {
      for (const std::size_t pass_index : pass_indices) {
        const TraversalPass& traversal = layout.passes[pass_index];
        const StrandSegment& segment = segment_lookup.at(pass_index);
        std::vector<std::array<double, 3>> lifted;
        lifted.reserve(segment.points.size());
        const double start_height = (traversal.over ? crossing_height : -crossing_height) * shoulder_scale;
        const double next_height = (layout.passes[segment.end_pass_index].over ? crossing_height : -crossing_height) * shoulder_scale;
        for (std::size_t point_index = 0; point_index < segment.points.size(); ++point_index) {
          const double t = segment.points.size() <= 1 ? 0.0 : static_cast<double>(point_index) / static_cast<double>(segment.points.size() - 1);
          const double z = start_height * std::pow(1.0 - t, 2.0) + next_height * std::pow(t, 2.0);
          lifted.push_back({segment.points[point_index][0], segment.points[point_index][1], z});
          if (centerline.empty() || centerline.back() != lifted.back()) {
            centerline.push_back(lifted.back());
          }
        }
        strand_segments.push_back(EmbeddedStrandSegment {
            .index = strand_segments.size(),
            .component_index = segment.component_index,
            .start_crossing = segment.start_crossing,
            .start_slot = segment.start_slot,
            .end_crossing = segment.end_crossing,
            .end_slot = segment.end_slot,
            .points = lifted,
        });
      }
    }

    if (!centerline.empty() && centerline.front() != centerline.back()) {
      centerline.push_back(centerline.front());
    }
    centerline = resample_closed_curve(
        centerline,
        std::max(config.centerline_base_samples, std::max<int>(1, normalized.crossing_count()) * config.centerline_samples_per_crossing));

    for (const CrossingLayout& crossing : layout.crossings) {
      crossing_positions.push_back({crossing.center[0], crossing.center[1], 0.0});
    }
  }

  const auto tangents = compute_tangents(centerline);
  const auto normals = compute_normals(tangents);
  const TubeMesh mesh = centerline_to_tube_mesh(centerline, tangents, normals, config);

  return TopologyEmbedding {
      .centerline = centerline,
      .crossing_positions = crossing_positions,
      .strand_segments = strand_segments,
      .tangents = tangents,
      .normals = normals,
      .tube_mesh = mesh,
  };
}

void to_json(nlohmann::json& json, const MeshFace& face) {
  json = face.indices;
}

void to_json(nlohmann::json& json, const TubeMesh& mesh) {
  json = nlohmann::json {
      {"vertices", mesh.vertices},
      {"faces", mesh.faces},
  };
}

void to_json(nlohmann::json& json, const EmbeddedStrandSegment& segment) {
  json = nlohmann::json {
      {"index", segment.index},
      {"component_index", segment.component_index},
      {"start_crossing", segment.start_crossing},
      {"start_slot", segment.start_slot},
      {"end_crossing", segment.end_crossing},
      {"end_slot", segment.end_slot},
      {"points", segment.points},
  };
}

void to_json(nlohmann::json& json, const TopologyEmbedding& embedding) {
  json = nlohmann::json {
      {"centerline", embedding.centerline},
      {"crossing_positions", embedding.crossing_positions},
      {"strand_segments", embedding.strand_segments},
      {"tangents", embedding.tangents},
      {"normals", embedding.normals},
      {"tube_mesh", embedding.tube_mesh},
  };
}

}  // namespace knot3d
