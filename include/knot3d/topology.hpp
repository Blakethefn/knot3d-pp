#pragma once

#include "knot3d/pd_code.hpp"

#include <nlohmann/json_fwd.hpp>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace knot3d {

class TopologyError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

enum class CrossingSign : int {
  negative = -1,
  positive = 1,
};

[[nodiscard]] constexpr std::string_view to_string(CrossingSign sign) noexcept {
  switch (sign) {
    case CrossingSign::negative:
      return "negative";
    case CrossingSign::positive:
      return "positive";
  }
  return "positive";
}

struct StrandEndpoint {
  std::size_t crossing_index {};
  int slot {};
  int label {};

  bool operator==(const StrandEndpoint&) const = default;
};

struct StrandArc {
  int label {};
  StrandEndpoint from {};
  StrandEndpoint to {};

  bool operator==(const StrandArc&) const = default;
};

struct LinkTraversalEntry {
  std::size_t crossing_index {};
  int strand_index {};
  int strand_label {};
  int exit_slot {};
  int exit_label {};
  CrossingSign crossing_sign {CrossingSign::positive};

  [[nodiscard]] bool over() const noexcept {
    return strand_index == 1 || strand_index == 3;
  }

  bool operator==(const LinkTraversalEntry&) const = default;
};

struct LinkCrossing {
  std::size_t index {};
  std::array<int, 4> strand_labels {};
  CrossingSign sign {CrossingSign::positive};
  std::array<std::pair<int, int>, 2> directions {};

  [[nodiscard]] int exit_slot_for(int entry_slot) const;
  [[nodiscard]] bool is_over_slot(int slot) const noexcept;

  bool operator==(const LinkCrossing&) const = default;
};

class Link {
public:
  Link() = default;
  Link(
      std::vector<LinkCrossing> crossings,
      std::vector<StrandArc> strand_arcs,
      std::vector<std::vector<LinkTraversalEntry>> link_components);

  [[nodiscard]] const std::vector<LinkCrossing>& crossings() const noexcept;
  [[nodiscard]] const std::vector<StrandArc>& strand_arcs() const noexcept;
  [[nodiscard]] const std::vector<std::vector<LinkTraversalEntry>>& link_components() const noexcept;
  [[nodiscard]] std::size_t crossing_count() const noexcept;
  [[nodiscard]] std::size_t strand_count() const noexcept;
  [[nodiscard]] std::size_t component_count() const noexcept;
  [[nodiscard]] bool empty() const noexcept;
  [[nodiscard]] bool is_single_component() const noexcept;
  [[nodiscard]] int writhe() const noexcept;
  [[nodiscard]] std::string summary() const;
  [[nodiscard]] Link with_toggled_crossings(const std::vector<std::size_t>& crossing_indices) const;

private:
  std::vector<LinkCrossing> crossings_;
  std::vector<StrandArc> strand_arcs_;
  std::vector<std::vector<LinkTraversalEntry>> link_components_;
  int writhe_ {};
};

[[nodiscard]] Link build_topology(const PDCode& normalized_pd);
[[nodiscard]] Link rebuild_topology(const std::vector<LinkCrossing>& crossings);
[[nodiscard]] PDCode canonical_pd_code(const Link& link, const PDConfig& config = {});
[[nodiscard]] std::vector<std::vector<int>> dt_code(const Link& link, bool absolute_values = false);

void to_json(nlohmann::json& json, const StrandEndpoint& endpoint);
void to_json(nlohmann::json& json, const StrandArc& strand_arc);
void to_json(nlohmann::json& json, const LinkTraversalEntry& entry);
void to_json(nlohmann::json& json, const LinkCrossing& crossing);
void to_json(nlohmann::json& json, const Link& link);

}  // namespace knot3d
