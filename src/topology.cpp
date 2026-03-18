#include "knot3d/topology.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

struct LabelOccurrence {
  std::size_t crossing_index {};
  int slot {};
  int label {};
  bool is_entry {};
};

struct FixedRoleCounts {
  int fixed_out {};
  int fixed_in {};
};

[[nodiscard]] std::map<int, FixedRoleCounts> collect_fixed_roles(const PDCode& normalized_pd) {
  std::map<int, FixedRoleCounts> roles;
  for (const Crossing& crossing : normalized_pd.crossings()) {
    ++roles[crossing.labels[0]].fixed_out;
    ++roles[crossing.labels[2]].fixed_in;
  }
  return roles;
}

[[nodiscard]] CrossingSign classify_crossing_sign(
    const Crossing& crossing,
    const std::map<int, FixedRoleCounts>& fixed_roles) {
  const FixedRoleCounts b_roles = fixed_roles.at(crossing.labels[1]);
  const FixedRoleCounts d_roles = fixed_roles.at(crossing.labels[3]);

  const bool positive =
      b_roles.fixed_out == 1 && b_roles.fixed_in == 0 &&
      d_roles.fixed_out == 0 && d_roles.fixed_in == 1;
  const bool negative =
      b_roles.fixed_out == 0 && b_roles.fixed_in == 1 &&
      d_roles.fixed_out == 1 && d_roles.fixed_in == 0;

  if (positive == negative) {
    std::ostringstream message;
    message << "Crossing [" << crossing.labels[0] << ", " << crossing.labels[1] << ", "
            << crossing.labels[2] << ", " << crossing.labels[3]
            << "] could not be classified as a positive or negative crossing from the PD strand roles";
    throw TopologyError(message.str());
  }

  return positive ? CrossingSign::positive : CrossingSign::negative;
}

[[nodiscard]] std::array<std::pair<int, int>, 2> directions_for_sign(CrossingSign sign) {
  if (sign == CrossingSign::positive) {
    return {{{3, 1}, {0, 2}}};
  }
  return {{{0, 2}, {1, 3}}};
}

[[nodiscard]] std::map<int, std::vector<LabelOccurrence>> collect_occurrences(
    const std::vector<LinkCrossing>& crossings) {
  std::map<int, std::vector<LabelOccurrence>> occurrences;
  for (const LinkCrossing& crossing : crossings) {
    std::array<bool, 4> is_entry {false, false, false, false};
    for (const auto& [entry_slot, exit_slot] : crossing.directions) {
      is_entry[static_cast<std::size_t>(entry_slot)] = true;
      is_entry[static_cast<std::size_t>(exit_slot)] = false;
    }

    for (int slot = 0; slot < 4; ++slot) {
      occurrences[crossing.strand_labels[static_cast<std::size_t>(slot)]].push_back(LabelOccurrence {
          .crossing_index = crossing.index,
          .slot = slot,
          .label = crossing.strand_labels[static_cast<std::size_t>(slot)],
          .is_entry = is_entry[static_cast<std::size_t>(slot)],
      });
    }
  }
  return occurrences;
}

}  // namespace

int LinkCrossing::exit_slot_for(int entry_slot) const {
  for (const auto& [start_slot, end_slot] : directions) {
    if (start_slot == entry_slot) {
      return end_slot;
    }
  }

  std::ostringstream message;
  message << "Could not resolve an exit slot for crossing " << index
          << " from entry slot " << entry_slot;
  throw TopologyError(message.str());
}

bool LinkCrossing::is_over_slot(int slot) const noexcept {
  return slot == 1 || slot == 3;
}

Link::Link(
    std::vector<LinkCrossing> crossings,
    std::vector<StrandArc> strand_arcs,
    std::vector<std::vector<LinkTraversalEntry>> link_components)
    : crossings_(std::move(crossings)),
      strand_arcs_(std::move(strand_arcs)),
      link_components_(std::move(link_components)) {
  writhe_ = std::accumulate(
      crossings_.begin(),
      crossings_.end(),
      0,
      [](int sum, const LinkCrossing& crossing) {
        return sum + static_cast<int>(crossing.sign);
      });
}

const std::vector<LinkCrossing>& Link::crossings() const noexcept {
  return crossings_;
}

const std::vector<StrandArc>& Link::strand_arcs() const noexcept {
  return strand_arcs_;
}

const std::vector<std::vector<LinkTraversalEntry>>& Link::link_components() const noexcept {
  return link_components_;
}

std::size_t Link::crossing_count() const noexcept {
  return crossings_.size();
}

std::size_t Link::strand_count() const noexcept {
  return strand_arcs_.size();
}

std::size_t Link::component_count() const noexcept {
  return link_components_.size();
}

bool Link::empty() const noexcept {
  return crossings_.empty();
}

bool Link::is_single_component() const noexcept {
  return component_count() == 1;
}

int Link::writhe() const noexcept {
  return writhe_;
}

std::string Link::summary() const {
  std::ostringstream out;
  out << "Link{crossings=" << crossing_count()
      << ", strands=" << strand_count()
      << ", components=" << component_count()
      << ", writhe=" << writhe_
      << "}";
  return out.str();
}

Link rebuild_topology(const std::vector<LinkCrossing>& crossings) {
  const std::map<int, std::vector<LabelOccurrence>> occurrences = collect_occurrences(crossings);

  std::map<int, LabelOccurrence> entry_by_label;
  std::map<int, LabelOccurrence> exit_by_label;

  for (const auto& [label, label_occurrences] : occurrences) {
    if (label_occurrences.size() != 2) {
      std::ostringstream message;
      message << "Strand label " << label << " should appear exactly twice";
      throw TopologyError(message.str());
    }

    const auto entry_it = std::find_if(
        label_occurrences.begin(),
        label_occurrences.end(),
        [](const LabelOccurrence& occurrence) { return occurrence.is_entry; });
    const auto exit_it = std::find_if(
        label_occurrences.begin(),
        label_occurrences.end(),
        [](const LabelOccurrence& occurrence) { return !occurrence.is_entry; });

    if (entry_it == label_occurrences.end() || exit_it == label_occurrences.end()) {
      std::ostringstream message;
      message << "Strand label " << label << " did not resolve to one entry and one exit";
      throw TopologyError(message.str());
    }

    entry_by_label[label] = *entry_it;
    exit_by_label[label] = *exit_it;
  }

  std::vector<StrandArc> strand_arcs;
  strand_arcs.reserve(entry_by_label.size());
  for (const auto& [label, entry_occurrence] : entry_by_label) {
    const LabelOccurrence& exit_occurrence = exit_by_label.at(label);
    strand_arcs.push_back(StrandArc {
        .label = label,
        .from = StrandEndpoint {
            .crossing_index = exit_occurrence.crossing_index,
            .slot = exit_occurrence.slot,
            .label = label,
        },
        .to = StrandEndpoint {
            .crossing_index = entry_occurrence.crossing_index,
            .slot = entry_occurrence.slot,
            .label = label,
        },
    });
  }

  std::vector<std::vector<LinkTraversalEntry>> link_components;
  std::set<int> visited_labels;

  for (const auto& [start_label, _] : entry_by_label) {
    if (visited_labels.contains(start_label)) {
      continue;
    }

    std::vector<LinkTraversalEntry> component;
    int current_label = start_label;

    while (!visited_labels.contains(current_label)) {
      visited_labels.insert(current_label);

      const LabelOccurrence& entry_occurrence = entry_by_label.at(current_label);
      const LinkCrossing& crossing = crossings.at(entry_occurrence.crossing_index);
      const int exit_slot = crossing.exit_slot_for(entry_occurrence.slot);
      const int exit_label = crossing.strand_labels[static_cast<std::size_t>(exit_slot)];

      component.push_back(LinkTraversalEntry {
          .crossing_index = entry_occurrence.crossing_index,
          .strand_index = entry_occurrence.slot,
          .strand_label = current_label,
          .exit_slot = exit_slot,
          .exit_label = exit_label,
          .crossing_sign = crossing.sign,
      });

      current_label = exit_label;
    }

    link_components.push_back(std::move(component));
  }

  return Link(crossings, std::move(strand_arcs), std::move(link_components));
}

Link build_topology(const PDCode& normalized_pd) {
  if (normalized_pd.empty()) {
    return Link({}, {}, {});
  }

  const std::map<int, FixedRoleCounts> fixed_roles = collect_fixed_roles(normalized_pd);
  std::vector<LinkCrossing> crossings;
  crossings.reserve(normalized_pd.crossing_count());

  for (std::size_t index = 0; index < normalized_pd.crossings().size(); ++index) {
    const Crossing& pd_crossing = normalized_pd.crossings()[index];
    const CrossingSign sign = classify_crossing_sign(pd_crossing, fixed_roles);

    crossings.push_back(LinkCrossing {
        .index = index,
        .strand_labels = pd_crossing.labels,
        .sign = sign,
        .directions = directions_for_sign(sign),
    });
  }

  return rebuild_topology(crossings);
}

Link Link::with_toggled_crossings(const std::vector<std::size_t>& crossing_indices) const {
  std::vector<LinkCrossing> modified = crossings_;
  for (const std::size_t index : crossing_indices) {
    if (index >= modified.size()) {
      std::ostringstream message;
      message << "Crossing index " << index << " is out of range";
      throw TopologyError(message.str());
    }

    modified[index].sign = modified[index].sign == CrossingSign::positive
        ? CrossingSign::negative
        : CrossingSign::positive;
    modified[index].directions = directions_for_sign(modified[index].sign);
  }
  return rebuild_topology(modified);
}

PDCode canonical_pd_code(const Link& link, const PDConfig& config) {
  std::vector<Crossing> crossings(link.crossing_count());
  for (std::size_t index = 0; index < link.crossings().size(); ++index) {
    crossings[index].labels.fill(0);
  }

  int next_label = config.index_base;
  for (const auto& component : link.link_components()) {
    std::vector<int> labels(component.size());
    for (std::size_t index = 0; index < component.size(); ++index) {
      labels[index] = next_label++;
    }

    for (std::size_t index = 0; index < component.size(); ++index) {
      const LinkTraversalEntry& entry = component[index];
      const int entry_label = labels[index];
      const int exit_label = labels[(index + 1) % labels.size()];
      crossings[entry.crossing_index].labels[static_cast<std::size_t>(entry.strand_index)] = entry_label;
      crossings[entry.crossing_index].labels[static_cast<std::size_t>(entry.exit_slot)] = exit_label;
    }
  }

  return PDCode(std::move(crossings), config);
}

std::vector<std::vector<int>> dt_code(const Link& link, bool absolute_values) {
  std::vector<std::vector<int>> result;
  result.reserve(link.component_count());

  for (const auto& component : link.link_components()) {
    std::map<std::size_t, std::vector<int>> encounters_by_crossing;
    for (std::size_t index = 0; index < component.size(); ++index) {
      encounters_by_crossing[component[index].crossing_index].push_back(static_cast<int>(index) + 1);
    }

    std::vector<int> component_dt;
    for (std::size_t index = 0; index < component.size(); ++index) {
      const int encounter = static_cast<int>(index) + 1;
      if ((encounter % 2) == 0) {
        continue;
      }

      const LinkTraversalEntry& entry = component[index];
      const auto& encounters = encounters_by_crossing.at(entry.crossing_index);
      if (encounters.size() != 2) {
        continue;
      }

      const int paired = encounters[0] == encounter ? encounters[1] : encounters[0];
      const int signed_value = entry.over() ? paired : -paired;
      component_dt.push_back(absolute_values ? std::abs(signed_value) : signed_value);
    }
    result.push_back(std::move(component_dt));
  }

  return result;
}

void to_json(nlohmann::json& json, const StrandEndpoint& endpoint) {
  json = nlohmann::json {
      {"crossing_index", endpoint.crossing_index},
      {"slot", endpoint.slot},
      {"label", endpoint.label},
  };
}

void to_json(nlohmann::json& json, const StrandArc& strand_arc) {
  json = nlohmann::json {
      {"label", strand_arc.label},
      {"from", strand_arc.from},
      {"to", strand_arc.to},
  };
}

void to_json(nlohmann::json& json, const LinkTraversalEntry& entry) {
  json = nlohmann::json {
      {"crossing_index", entry.crossing_index},
      {"strand_index", entry.strand_index},
      {"strand_label", entry.strand_label},
      {"exit_slot", entry.exit_slot},
      {"exit_label", entry.exit_label},
      {"crossing_sign", to_string(entry.crossing_sign)},
      {"over", entry.over()},
  };
}

void to_json(nlohmann::json& json, const LinkCrossing& crossing) {
  json = nlohmann::json {
      {"index", crossing.index},
      {"strand_labels", crossing.strand_labels},
      {"sign", to_string(crossing.sign)},
      {"directions", crossing.directions},
  };
}

void to_json(nlohmann::json& json, const Link& link) {
  json = nlohmann::json {
      {"crossing_count", link.crossing_count()},
      {"strand_count", link.strand_count()},
      {"component_count", link.component_count()},
      {"writhe", link.writhe()},
      {"crossings", link.crossings()},
      {"strand_arcs", link.strand_arcs()},
      {"link_components", link.link_components()},
  };
}

}  // namespace knot3d
