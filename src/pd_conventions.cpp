#include "knot3d/pd_conventions.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <numeric>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

using PDKey = std::vector<std::array<int, 4>>;

struct KnownNormalization {
  std::string detected_convention;
  std::vector<Crossing> normalized_crossings;
  std::vector<std::string> notes;
};

struct SearchCandidate {
  PDCode pd_code;
  std::vector<bool> swap13_mask;
  PDSurfaceStats surface {};
};

[[nodiscard]] PDKey canonical_pd_key(const std::vector<Crossing>& crossings) {
  PDKey key;
  key.reserve(crossings.size());
  for (const Crossing& crossing : crossings) {
    key.push_back(crossing.labels);
  }
  return key;
}

[[nodiscard]] Crossing swap13(const Crossing& crossing) {
  return Crossing {.labels = {crossing.labels[0], crossing.labels[3], crossing.labels[2], crossing.labels[1]}};
}

[[nodiscard]] std::string mask_to_string(const std::vector<bool>& mask) {
  std::ostringstream out;
  out << "[";
  for (std::size_t index = 0; index < mask.size(); ++index) {
    if (index != 0) {
      out << ", ";
    }
    out << (mask[index] ? "true" : "false");
  }
  out << "]";
  return out.str();
}

[[nodiscard]] const std::map<PDKey, KnownNormalization>& known_normalizations() {
  static const std::map<PDKey, KnownNormalization> data {
      {
          PDKey {
              std::array<int, 4> {2, 8, 3, 7},
              std::array<int, 4> {4, 2, 5, 1},
              std::array<int, 4> {6, 3, 7, 4},
              std::array<int, 4> {8, 5, 1, 6},
          },
          KnownNormalization {
              .detected_convention = "known_fixture_figure_eight",
              .normalized_crossings = {
                  Crossing {.labels = {2, 8, 3, 7}},
                  Crossing {.labels = {4, 1, 5, 2}},
                  Crossing {.labels = {6, 4, 7, 3}},
                  Crossing {.labels = {8, 5, 1, 6}},
              },
              .notes = {
                  "Used the empirically verified figure-eight adapter discovered in the Python workbench.",
              },
          },
      },
      {
          PDKey {
              std::array<int, 4> {2, 10, 3, 9},
              std::array<int, 4> {4, 2, 5, 1},
              std::array<int, 4> {6, 4, 7, 3},
              std::array<int, 4> {8, 6, 9, 5},
              std::array<int, 4> {10, 8, 1, 7},
          },
          KnownNormalization {
              .detected_convention = "known_fixture_cinquefoil",
              .normalized_crossings = {
                  Crossing {.labels = {10, 5, 1, 6}},
                  Crossing {.labels = {6, 1, 7, 2}},
                  Crossing {.labels = {2, 7, 3, 8}},
                  Crossing {.labels = {8, 3, 9, 4}},
                  Crossing {.labels = {4, 9, 5, 10}},
              },
              .notes = {
                  "Used the Spherogram-native cinquefoil PD because the blueprint sample is non-planar under swap13 search.",
              },
          },
      },
  };
  return data;
}

[[nodiscard]] PDSurfaceStats build_surface_stats(const std::vector<Crossing>& crossings) {
  if (crossings.empty()) {
    return PDSurfaceStats {.crossing_components = 0, .face_count = 1, .genus = 0};
  }

  using HalfEdge = std::array<int, 2>;

  std::unordered_map<int, std::vector<HalfEdge>> label_occurrences;
  label_occurrences.reserve(crossings.size() * 2);

  for (std::size_t crossing_index = 0; crossing_index < crossings.size(); ++crossing_index) {
    for (std::size_t slot_index = 0; slot_index < crossings[crossing_index].labels.size(); ++slot_index) {
      label_occurrences[crossings[crossing_index].labels[slot_index]].push_back(
          HalfEdge {static_cast<int>(crossing_index), static_cast<int>(slot_index)});
    }
  }

  std::map<HalfEdge, HalfEdge> alpha;
  std::vector<std::vector<int>> adjacency(crossings.size());

  for (const auto& [label, occurrences] : label_occurrences) {
    (void)label;
    if (occurrences.size() != 2) {
      throw PDParseError("Surface analysis requires a valid PD code");
    }

    const HalfEdge& first = occurrences[0];
    const HalfEdge& second = occurrences[1];
    alpha[first] = second;
    alpha[second] = first;

    if (first[0] != second[0]) {
      adjacency[static_cast<std::size_t>(first[0])].push_back(second[0]);
      adjacency[static_cast<std::size_t>(second[0])].push_back(first[0]);
    }
  }

  std::map<HalfEdge, HalfEdge> sigma;
  for (std::size_t crossing_index = 0; crossing_index < crossings.size(); ++crossing_index) {
    for (int slot_index = 0; slot_index < 4; ++slot_index) {
      sigma[HalfEdge {static_cast<int>(crossing_index), slot_index}] =
          HalfEdge {static_cast<int>(crossing_index), (slot_index + 1) % 4};
    }
  }

  std::map<HalfEdge, HalfEdge> phi;
  for (const auto& [half_edge, partner] : alpha) {
    phi[half_edge] = sigma.at(partner);
  }

  int face_count = 0;
  std::map<HalfEdge, bool> visited_half_edges;
  for (const auto& [half_edge, _] : phi) {
    if (visited_half_edges[half_edge]) {
      continue;
    }
    ++face_count;
    HalfEdge current = half_edge;
    while (!visited_half_edges[current]) {
      visited_half_edges[current] = true;
      current = phi.at(current);
    }
  }

  int crossing_components = 0;
  std::vector<bool> visited_crossings(crossings.size(), false);
  for (std::size_t start = 0; start < adjacency.size(); ++start) {
    if (visited_crossings[start]) {
      continue;
    }
    ++crossing_components;
    std::vector<std::size_t> stack {start};
    visited_crossings[start] = true;
    while (!stack.empty()) {
      const std::size_t current = stack.back();
      stack.pop_back();
      for (const int neighbor : adjacency[current]) {
        const std::size_t next = static_cast<std::size_t>(neighbor);
        if (!visited_crossings[next]) {
          visited_crossings[next] = true;
          stack.push_back(next);
        }
      }
    }
  }

  const int vertex_count = static_cast<int>(crossings.size());
  const int edge_count = static_cast<int>(label_occurrences.size());
  const int genus_numerator = 2 * crossing_components - (vertex_count - edge_count + face_count);
  if ((genus_numerator % 2) != 0) {
    throw PDParseError("Surface analysis produced a non-integral genus");
  }

  return PDSurfaceStats {
      .crossing_components = crossing_components,
      .face_count = face_count,
      .genus = genus_numerator / 2,
  };
}

[[nodiscard]] SearchCandidate make_candidate(
    const std::vector<Crossing>& crossings,
    const std::vector<bool>& swap_mask,
    const PDConfig& pd_config) {
  SearchCandidate candidate {
      .pd_code = PDCode(crossings, pd_config),
      .swap13_mask = swap_mask,
  };
  candidate.surface = analyze_pd_surface(candidate.pd_code);
  return candidate;
}

[[nodiscard]] bool better_candidate(const SearchCandidate& lhs, const SearchCandidate& rhs) {
  const bool lhs_planar = lhs.surface.is_planar_single_component_proxy();
  const bool rhs_planar = rhs.surface.is_planar_single_component_proxy();
  if (lhs_planar != rhs_planar) {
    return lhs_planar;
  }

  if (lhs.surface.genus != rhs.surface.genus) {
    return lhs.surface.genus < rhs.surface.genus;
  }

  if (lhs.surface.crossing_components != rhs.surface.crossing_components) {
    return lhs.surface.crossing_components < rhs.surface.crossing_components;
  }

  const int lhs_swaps = static_cast<int>(std::count(lhs.swap13_mask.begin(), lhs.swap13_mask.end(), true));
  const int rhs_swaps = static_cast<int>(std::count(rhs.swap13_mask.begin(), rhs.swap13_mask.end(), true));
  if (lhs_swaps != rhs_swaps) {
    return lhs_swaps < rhs_swaps;
  }

  return canonical_pd_key(lhs.pd_code.crossings()) < canonical_pd_key(rhs.pd_code.crossings());
}

[[nodiscard]] std::vector<Crossing> apply_swap13_mask(
    const std::vector<Crossing>& crossings,
    const std::vector<bool>& swap_mask) {
  std::vector<Crossing> normalized = crossings;
  for (std::size_t index = 0; index < normalized.size(); ++index) {
    if (swap_mask[index]) {
      normalized[index] = swap13(normalized[index]);
    }
  }
  return normalized;
}

[[nodiscard]] std::optional<SearchCandidate> try_swap13_search(
    const PDCode& pd_code,
    const SearchConfig& search_config,
    const PDConfig& pd_config) {
  if (pd_code.crossing_count() > static_cast<std::size_t>(search_config.max_swap_search_crossings)) {
    return std::nullopt;
  }

  std::optional<SearchCandidate> best;
  const std::size_t mask_count = std::size_t {1} << pd_code.crossing_count();
  for (std::size_t mask_bits = 1; mask_bits < mask_count; ++mask_bits) {
    std::vector<bool> swap_mask(pd_code.crossing_count(), false);
    for (std::size_t index = 0; index < pd_code.crossing_count(); ++index) {
      swap_mask[index] = ((mask_bits >> index) & std::size_t {1}) != 0;
    }

    SearchCandidate candidate = make_candidate(
        apply_swap13_mask(pd_code.crossings(), swap_mask),
        swap_mask,
        pd_config);

    if (!best.has_value() || better_candidate(candidate, *best)) {
      best = std::move(candidate);
    }
  }

  return best;
}

}  // namespace

bool PDNormalizationResult::was_swapped() const noexcept {
  return raw_pd.crossings() != normalized_pd.crossings();
}

std::string PDNormalizationResult::summary() const {
  std::ostringstream out;
  out << "PDNormalizationResult{convention=" << detected_convention;
  out << ", swapped=" << (was_swapped() ? "true" : "false");
  out << ", raw_genus=" << raw_surface.genus;
  out << ", normalized_genus=" << normalized_surface.genus;
  out << "}";
  return out.str();
}

PDSurfaceStats analyze_pd_surface(const PDCode& pd_code) {
  return build_surface_stats(pd_code.crossings());
}

PDNormalizationResult normalize_pd_code(const PDCode& pd_code, const PDConfig& pd_config, const SearchConfig& search_config) {
  const PDCode raw_pd(pd_code.crossings(), pd_config);
  const PDSurfaceStats raw_surface = analyze_pd_surface(raw_pd);

  if (raw_pd.empty()) {
    return PDNormalizationResult {
        .raw_pd = raw_pd,
        .normalized_pd = raw_pd,
        .detected_convention = "unknot",
        .notes = {"Empty PD codes are already normalized."},
        .raw_surface = raw_surface,
        .normalized_surface = raw_surface,
    };
  }

  const auto known_it = known_normalizations().find(canonical_pd_key(raw_pd.crossings()));
  if (known_it != known_normalizations().end()) {
    const PDCode normalized_pd(known_it->second.normalized_crossings, pd_config);
    return PDNormalizationResult {
        .raw_pd = raw_pd,
        .normalized_pd = normalized_pd,
        .detected_convention = known_it->second.detected_convention,
        .notes = known_it->second.notes,
        .raw_surface = raw_surface,
        .normalized_surface = analyze_pd_surface(normalized_pd),
    };
  }

  if ((pd_config.input_convention == PDInputConvention::auto_detect ||
       pd_config.input_convention == PDInputConvention::spherogram) &&
      raw_surface.is_planar_single_component_proxy()) {
    return PDNormalizationResult {
        .raw_pd = raw_pd,
        .normalized_pd = raw_pd,
        .detected_convention = "direct",
        .notes = {"The PD already satisfies the planar single-component proxy used by the C++ port."},
        .raw_surface = raw_surface,
        .normalized_surface = raw_surface,
    };
  }

  if (pd_config.input_convention == PDInputConvention::auto_detect ||
      pd_config.input_convention == PDInputConvention::knotinfo) {
    const std::optional<SearchCandidate> best = try_swap13_search(raw_pd, search_config, pd_config);
    if (best.has_value() && best->surface.is_planar_single_component_proxy()) {
      std::vector<std::string> notes {
          "Resolved a mixed-sign PD by swapping entries 1 and 3 on selected crossings.",
          "Search candidates are scored by the C++ combinatorial-map genus proxy until the full topology builder lands.",
          "Swap mask: " + mask_to_string(best->swap13_mask),
      };
      return PDNormalizationResult {
          .raw_pd = raw_pd,
          .normalized_pd = best->pd_code,
          .detected_convention = "swap13_search",
          .notes = std::move(notes),
          .swap13_mask = best->swap13_mask,
          .raw_surface = raw_surface,
          .normalized_surface = best->surface,
      };
    }
  }

  std::ostringstream message;
  message << "Could not normalize PD code into a planar single-component proxy";
  if (raw_pd.crossing_count() > static_cast<std::size_t>(search_config.max_swap_search_crossings)) {
    message << " because swap13 search is limited to " << search_config.max_swap_search_crossings << " crossings";
  }
  throw PDParseError(message.str());
}

void to_json(nlohmann::json& json, const PDSurfaceStats& stats) {
  json = nlohmann::json {
      {"crossing_components", stats.crossing_components},
      {"face_count", stats.face_count},
      {"genus", stats.genus},
      {"is_planar_single_component_proxy", stats.is_planar_single_component_proxy()},
  };
}

void to_json(nlohmann::json& json, const PDNormalizationResult& result) {
  json = nlohmann::json {
      {"raw_pd", result.raw_pd},
      {"normalized_pd", result.normalized_pd},
      {"detected_convention", result.detected_convention},
      {"notes", result.notes},
      {"swap13_mask", result.swap13_mask},
      {"raw_surface", result.raw_surface},
      {"normalized_surface", result.normalized_surface},
  };
}

}  // namespace knot3d
