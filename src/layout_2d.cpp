#include "knot3d/layout_2d.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

constexpr double kPi = 3.14159265358979323846;

[[nodiscard]] std::array<double, 2> add(const std::array<double, 2>& lhs, const std::array<double, 2>& rhs) {
  return {lhs[0] + rhs[0], lhs[1] + rhs[1]};
}

[[nodiscard]] std::array<double, 2> sub(const std::array<double, 2>& lhs, const std::array<double, 2>& rhs) {
  return {lhs[0] - rhs[0], lhs[1] - rhs[1]};
}

[[nodiscard]] std::array<double, 2> scale(const std::array<double, 2>& value, double factor) {
  return {value[0] * factor, value[1] * factor};
}

[[nodiscard]] double norm(const std::array<double, 2>& value) {
  return std::sqrt(value[0] * value[0] + value[1] * value[1]);
}

[[nodiscard]] std::vector<std::array<double, 2>> sample_cubic(
    const std::array<double, 2>& start,
    const std::array<double, 2>& control1,
    const std::array<double, 2>& control2,
    const std::array<double, 2>& end,
    int samples) {
  std::vector<std::array<double, 2>> points;
  points.reserve(static_cast<std::size_t>(std::max(4, samples)));
  for (int index = 0; index < std::max(4, samples); ++index) {
    const double t = static_cast<double>(index) / static_cast<double>(std::max(4, samples) - 1);
    const double omt = 1.0 - t;
    points.push_back({
        omt * omt * omt * start[0] + 3.0 * omt * omt * t * control1[0] + 3.0 * omt * t * t * control2[0] + t * t * t * end[0],
        omt * omt * omt * start[1] + 3.0 * omt * omt * t * control1[1] + 3.0 * omt * t * t * control2[1] + t * t * t * end[1],
    });
  }
  return points;
}

[[nodiscard]] std::vector<std::size_t> crossing_order(const Link& link) {
  std::map<std::size_t, std::pair<std::size_t, std::size_t>> first_seen;
  for (std::size_t component_index = 0; component_index < link.link_components().size(); ++component_index) {
    for (std::size_t order_index = 0; order_index < link.link_components()[component_index].size(); ++order_index) {
      first_seen.emplace(
          link.link_components()[component_index][order_index].crossing_index,
          std::pair<std::size_t, std::size_t> {component_index, order_index});
    }
  }

  std::vector<std::size_t> order(link.crossing_count());
  for (std::size_t index = 0; index < link.crossing_count(); ++index) {
    order[index] = index;
  }
  std::sort(order.begin(), order.end(), [&](std::size_t lhs, std::size_t rhs) {
    return first_seen[lhs] < first_seen[rhs];
  });
  return order;
}

[[nodiscard]] std::vector<std::array<double, 2>> arrange_crossings(const std::vector<std::size_t>& order) {
  const std::size_t crossing_count = order.size();
  std::vector<std::array<double, 2>> positions(crossing_count, {0.0, 0.0});
  if (crossing_count == 0) {
    return positions;
  }
  if (crossing_count == 1) {
    return positions;
  }

  const double base_radius = std::max(2.8, 0.65 * static_cast<double>(crossing_count));
  for (std::size_t placement_index = 0; placement_index < crossing_count; ++placement_index) {
    const double angle = -0.5 * kPi + (2.0 * kPi * static_cast<double>(placement_index) / static_cast<double>(crossing_count));
    const double radial_jitter = 0.38 * std::sin(3.0 * angle) + 0.24 * std::cos(2.0 * angle);
    const double radius = base_radius + radial_jitter;
    positions[order[placement_index]] = {
        radius * std::cos(angle),
        1.05 * radius * std::sin(angle),
    };
  }
  return positions;
}

[[nodiscard]] std::vector<CrossingLayout> build_crossings(const std::vector<std::array<double, 2>>& centers) {
  std::vector<CrossingLayout> result;
  result.reserve(centers.size());
  const double slot_radius = centers.size() < 8 ? 0.34 : 0.30;
  const std::array<double, 4> angle_offsets {
      -135.0 * kPi / 180.0,
      -45.0 * kPi / 180.0,
      45.0 * kPi / 180.0,
      135.0 * kPi / 180.0,
  };

  for (std::size_t index = 0; index < centers.size(); ++index) {
    const auto& center = centers[index];
    const double base_angle = (std::abs(center[0]) < 1e-9 && std::abs(center[1]) < 1e-9)
        ? -0.5 * kPi
        : std::atan2(center[1], center[0]) + 0.5 * kPi;

    CrossingLayout crossing;
    crossing.index = index;
    crossing.center = center;

    for (int slot = 0; slot < 4; ++slot) {
      const double angle = base_angle + angle_offsets[static_cast<std::size_t>(slot)];
      crossing.slot_vectors[static_cast<std::size_t>(slot)] = {std::cos(angle), std::sin(angle)};
      crossing.slot_points[static_cast<std::size_t>(slot)] = add(center, scale(crossing.slot_vectors[static_cast<std::size_t>(slot)], slot_radius));
    }

    result.push_back(crossing);
  }
  return result;
}

[[nodiscard]] std::vector<std::array<double, 2>> segment_points(
    const CrossingLayout& start_crossing,
    int start_slot,
    const CrossingLayout& end_crossing,
    int end_slot) {
  const auto& start = start_crossing.slot_points[static_cast<std::size_t>(start_slot)];
  const auto& end = end_crossing.slot_points[static_cast<std::size_t>(end_slot)];
  const double distance = norm(sub(end, start));
  const double handle = std::max(0.72, 0.28 * distance);
  const auto control1 = add(start, scale(start_crossing.slot_vectors[static_cast<std::size_t>(start_slot)], handle));
  const auto control2 = add(end, scale(end_crossing.slot_vectors[static_cast<std::size_t>(end_slot)], handle));
  return sample_cubic(start, control1, control2, end, std::max(14, static_cast<int>(distance * 4.0)));
}

[[nodiscard]] std::string polyline_points(const std::vector<std::array<double, 2>>& points, const DiagramLayout& layout) {
  const double width = layout.bounds[1] - layout.bounds[0];
  const double height = layout.bounds[3] - layout.bounds[2];
  std::ostringstream out;
  for (std::size_t index = 0; index < points.size(); ++index) {
    if (index != 0) {
      out << ' ';
    }
    const double x = (points[index][0] - layout.bounds[0]) / std::max(width, 1e-9) * 1000.0;
    const double y = (layout.bounds[3] - points[index][1]) / std::max(height, 1e-9) * 1000.0;
    out << x << ',' << y;
  }
  return out.str();
}

[[nodiscard]] std::vector<std::vector<std::array<double, 2>>> sample_crossing_pass(
    const CrossingLayout& crossing,
    const TraversalPass& traversal,
    int samples = 18,
    double gap_fraction = 0.18) {
  std::vector<std::array<double, 2>> curve;
  curve.reserve(static_cast<std::size_t>(std::max(10, samples)));
  const auto& start = crossing.slot_points[static_cast<std::size_t>(traversal.entry_slot)];
  const auto& control = crossing.center;
  const auto& end = crossing.slot_points[static_cast<std::size_t>(traversal.exit_slot)];

  for (int index = 0; index < std::max(10, samples); ++index) {
    const double t = static_cast<double>(index) / static_cast<double>(std::max(10, samples) - 1);
    curve.push_back({
        (1.0 - t) * (1.0 - t) * start[0] + 2.0 * (1.0 - t) * t * control[0] + t * t * end[0],
        (1.0 - t) * (1.0 - t) * start[1] + 2.0 * (1.0 - t) * t * control[1] + t * t * end[1],
    });
  }

  if (traversal.over) {
    return {curve};
  }

  const int split = static_cast<int>(curve.size()) / 2;
  const int gap = std::max(2, static_cast<int>(std::round(static_cast<double>(curve.size()) * gap_fraction * 0.5)));
  const int first_end = std::max(2, split - gap);
  const int second_start = std::min(static_cast<int>(curve.size()) - 2, split + gap);
  return {
      std::vector<std::array<double, 2>>(curve.begin(), curve.begin() + first_end),
      std::vector<std::array<double, 2>>(curve.begin() + second_start, curve.end()),
  };
}

}  // namespace

DiagramLayout build_diagram_layout(const Link& link) {
  if (link.empty()) {
    return DiagramLayout {};
  }

  const std::vector<std::size_t> order = crossing_order(link);
  const auto centers = arrange_crossings(order);
  const auto crossings = build_crossings(centers);

  DiagramLayout layout;
  layout.crossings = crossings;

  for (std::size_t component_index = 0; component_index < link.link_components().size(); ++component_index) {
    std::vector<std::size_t> pass_indices;
    for (const LinkTraversalEntry& entry : link.link_components()[component_index]) {
      const std::size_t pass_index = layout.passes.size();
      layout.passes.push_back(TraversalPass {
          .index = pass_index,
          .component_index = component_index,
          .crossing_index = entry.crossing_index,
          .entry_slot = entry.strand_index,
          .exit_slot = entry.exit_slot,
          .over = entry.over(),
      });
      pass_indices.push_back(pass_index);
    }
    layout.component_pass_indices.push_back(std::move(pass_indices));
  }

  for (std::size_t component_index = 0; component_index < layout.component_pass_indices.size(); ++component_index) {
    const auto& pass_indices = layout.component_pass_indices[component_index];
    for (std::size_t local_index = 0; local_index < pass_indices.size(); ++local_index) {
      const std::size_t pass_index = pass_indices[local_index];
      const std::size_t next_pass_index = pass_indices[(local_index + 1) % pass_indices.size()];
      const TraversalPass& current = layout.passes[pass_index];
      const TraversalPass& next = layout.passes[next_pass_index];
      const auto points = segment_points(
          layout.crossings[current.crossing_index],
          current.exit_slot,
          layout.crossings[next.crossing_index],
          next.entry_slot);

      layout.strand_segments.push_back(StrandSegment {
          .index = layout.strand_segments.size(),
          .component_index = component_index,
          .start_crossing = current.crossing_index,
          .start_slot = current.exit_slot,
          .end_crossing = next.crossing_index,
          .end_slot = next.entry_slot,
          .start_pass_index = pass_index,
          .end_pass_index = next_pass_index,
          .label = link.link_components()[component_index][local_index].exit_label,
          .points = points,
      });
    }
  }

  double min_x = 1e9;
  double max_x = -1e9;
  double min_y = 1e9;
  double max_y = -1e9;
  for (const CrossingLayout& crossing : layout.crossings) {
    min_x = std::min(min_x, crossing.center[0]);
    max_x = std::max(max_x, crossing.center[0]);
    min_y = std::min(min_y, crossing.center[1]);
    max_y = std::max(max_y, crossing.center[1]);
    for (const auto& point : crossing.slot_points) {
      min_x = std::min(min_x, point[0]);
      max_x = std::max(max_x, point[0]);
      min_y = std::min(min_y, point[1]);
      max_y = std::max(max_y, point[1]);
    }
  }
  for (const StrandSegment& segment : layout.strand_segments) {
    for (const auto& point : segment.points) {
      min_x = std::min(min_x, point[0]);
      max_x = std::max(max_x, point[0]);
      min_y = std::min(min_y, point[1]);
      max_y = std::max(max_y, point[1]);
    }
  }
  layout.bounds = {min_x - 0.9, max_x + 0.9, min_y - 0.9, max_y + 0.9};
  return layout;
}

std::filesystem::path write_diagram_svg(const DiagramLayout& layout, const std::filesystem::path& path) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path);
  output << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 1000 1000\">\n";
  output << "  <rect width=\"1000\" height=\"1000\" fill=\"#f7f2ea\"/>\n";
  output << "  <g fill=\"none\" stroke=\"#17313b\" stroke-width=\"10\" stroke-linecap=\"round\" stroke-linejoin=\"round\">\n";

  for (const StrandSegment& segment : layout.strand_segments) {
    output << "    <polyline points=\"" << polyline_points(segment.points, layout) << "\"/>\n";
  }

  for (const TraversalPass& traversal : layout.passes) {
    const auto local_curves = sample_crossing_pass(layout.crossings[traversal.crossing_index], traversal);
    for (const auto& curve : local_curves) {
      output << "    <polyline points=\"" << polyline_points(curve, layout) << "\"/>\n";
    }
  }

  output << "  </g>\n";
  output << "</svg>\n";
  return path;
}

void to_json(nlohmann::json& json, const CrossingLayout& crossing) {
  json = nlohmann::json {
      {"index", crossing.index},
      {"center", crossing.center},
      {"slot_points", crossing.slot_points},
      {"slot_vectors", crossing.slot_vectors},
      {"under_slots", crossing.under_slots},
      {"over_slots", crossing.over_slots},
  };
}

void to_json(nlohmann::json& json, const TraversalPass& traversal) {
  json = nlohmann::json {
      {"index", traversal.index},
      {"component_index", traversal.component_index},
      {"crossing_index", traversal.crossing_index},
      {"entry_slot", traversal.entry_slot},
      {"exit_slot", traversal.exit_slot},
      {"over", traversal.over},
  };
}

void to_json(nlohmann::json& json, const StrandSegment& segment) {
  json = nlohmann::json {
      {"index", segment.index},
      {"component_index", segment.component_index},
      {"start_crossing", segment.start_crossing},
      {"start_slot", segment.start_slot},
      {"end_crossing", segment.end_crossing},
      {"end_slot", segment.end_slot},
      {"start_pass_index", segment.start_pass_index},
      {"end_pass_index", segment.end_pass_index},
      {"label", segment.label},
      {"points", segment.points},
  };
}

void to_json(nlohmann::json& json, const DiagramLayout& layout) {
  json = nlohmann::json {
      {"crossings", layout.crossings},
      {"passes", layout.passes},
      {"strand_segments", layout.strand_segments},
      {"component_pass_indices", layout.component_pass_indices},
      {"bounds", layout.bounds},
  };
}

}  // namespace knot3d
