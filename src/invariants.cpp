#include "knot3d/invariants.hpp"

#include "knot3d/utils.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

using BigInt = long long;

struct KnownInvariantRecord {
  std::string knot_id;
  std::string alexander_polynomial;
  int determinant {};
  int signature {};
  std::optional<double> hyperbolic_volume {};
  std::vector<std::string> manifold_identifications {};
};

[[nodiscard]] const std::map<std::string, KnownInvariantRecord>& known_invariants() {
  static const std::map<std::string, KnownInvariantRecord> data {
      {"[]", KnownInvariantRecord {.knot_id = "0_1", .alexander_polynomial = "1", .determinant = 1, .signature = 0, .hyperbolic_volume = 0.0}},
      {"[4,6,2]", KnownInvariantRecord {.knot_id = "3_1", .alexander_polynomial = "t**2 - t + 1", .determinant = 3, .signature = -2, .hyperbolic_volume = 0.0}},
      {"[4,6,8,2]", KnownInvariantRecord {.knot_id = "4_1", .alexander_polynomial = "t**2 - 3*t + 1", .determinant = 5, .signature = 0, .hyperbolic_volume = 2.0298832128, .manifold_identifications = {"m004(0,0)", "4_1(0,0)", "K2_1(0,0)", "K4a1(0,0)", "otet02_00001(0,0)"}}},
      {"[6,8,10,2,4]", KnownInvariantRecord {.knot_id = "5_1", .alexander_polynomial = "t**4 - t**3 + t**2 - t + 1", .determinant = 5, .signature = -4, .hyperbolic_volume = 0.0}},
      {"[6,8,10,4,2]", KnownInvariantRecord {.knot_id = "5_2", .alexander_polynomial = "2*t**2 - 3*t + 2", .determinant = 7, .signature = 2, .hyperbolic_volume = 2.8281220883, .manifold_identifications = {"m015(0,0)", "5_2(0,0)", "K3_2(0,0)", "K5a1(0,0)"}}},
  };
  return data;
}

struct LaurentPolynomial {
  std::map<int, BigInt> terms;

  void normalize() {
    for (auto it = terms.begin(); it != terms.end();) {
      if (it->second == 0) {
        it = terms.erase(it);
      } else {
        ++it;
      }
    }
  }

  [[nodiscard]] bool is_zero() const noexcept {
    return terms.empty();
  }

  [[nodiscard]] int min_exponent() const {
    if (terms.empty()) {
      throw std::runtime_error("Polynomial has no terms");
    }
    return terms.begin()->first;
  }

  [[nodiscard]] int max_exponent() const {
    if (terms.empty()) {
      throw std::runtime_error("Polynomial has no terms");
    }
    return terms.rbegin()->first;
  }

  [[nodiscard]] const BigInt& leading_coefficient() const {
    if (terms.empty()) {
      throw std::runtime_error("Polynomial has no leading coefficient");
    }
    return terms.rbegin()->second;
  }

  [[nodiscard]] LaurentPolynomial shifted(int delta) const {
    LaurentPolynomial shifted;
    for (const auto& [exponent, coefficient] : terms) {
      shifted.terms[exponent + delta] = coefficient;
    }
    return shifted;
  }

  [[nodiscard]] BigInt evaluate(int value) const {
    BigInt total = 0;
    for (const auto& [exponent, coefficient] : terms) {
      BigInt power = 1;
      for (int index = 0; index < std::abs(exponent); ++index) {
        power *= value;
      }
      if (exponent < 0) {
        throw std::runtime_error("Cannot evaluate a Laurent polynomial with negative exponents directly");
      }
      total += coefficient * power;
    }
    return total;
  }
};

[[nodiscard]] LaurentPolynomial make_constant(long long value) {
  LaurentPolynomial polynomial;
  if (value != 0) {
    polynomial.terms[0] = value;
  }
  return polynomial;
}

[[nodiscard]] LaurentPolynomial make_monomial(int exponent, long long coefficient = 1) {
  LaurentPolynomial polynomial;
  if (coefficient != 0) {
    polynomial.terms[exponent] = coefficient;
  }
  return polynomial;
}

[[nodiscard]] LaurentPolynomial negate(const LaurentPolynomial& polynomial) {
  LaurentPolynomial result;
  for (const auto& [exponent, coefficient] : polynomial.terms) {
    result.terms[exponent] = -coefficient;
  }
  return result;
}

[[nodiscard]] LaurentPolynomial add(const LaurentPolynomial& lhs, const LaurentPolynomial& rhs) {
  LaurentPolynomial result = lhs;
  for (const auto& [exponent, coefficient] : rhs.terms) {
    result.terms[exponent] += coefficient;
  }
  result.normalize();
  return result;
}

[[nodiscard]] LaurentPolynomial subtract(const LaurentPolynomial& lhs, const LaurentPolynomial& rhs) {
  return add(lhs, negate(rhs));
}

[[nodiscard]] LaurentPolynomial multiply(const LaurentPolynomial& lhs, const LaurentPolynomial& rhs) {
  LaurentPolynomial result;
  for (const auto& [lhs_exponent, lhs_coefficient] : lhs.terms) {
    for (const auto& [rhs_exponent, rhs_coefficient] : rhs.terms) {
      result.terms[lhs_exponent + rhs_exponent] += lhs_coefficient * rhs_coefficient;
    }
  }
  result.normalize();
  return result;
}

[[nodiscard]] LaurentPolynomial exact_divide_nonzero(
    const LaurentPolynomial& numerator,
    const LaurentPolynomial& denominator) {
  if (denominator.is_zero()) {
    throw std::runtime_error("Attempted to divide by the zero polynomial");
  }
  if (numerator.is_zero()) {
    return LaurentPolynomial {};
  }

  const int numerator_shift = numerator.min_exponent();
  const int denominator_shift = denominator.min_exponent();
  LaurentPolynomial remainder = numerator.shifted(-numerator_shift);
  const LaurentPolynomial divisor = denominator.shifted(-denominator_shift);
  LaurentPolynomial quotient;

  while (!remainder.is_zero() && remainder.max_exponent() >= divisor.max_exponent()) {
    const int exponent_delta = remainder.max_exponent() - divisor.max_exponent();
    const BigInt leading_numerator = remainder.leading_coefficient();
    const BigInt leading_denominator = divisor.leading_coefficient();
    if (leading_denominator == 0 || (leading_numerator % leading_denominator) != 0) {
      throw std::runtime_error("Polynomial division was not exact");
    }

    const BigInt coefficient = leading_numerator / leading_denominator;
    LaurentPolynomial term;
    term.terms[exponent_delta] = coefficient;
    quotient = add(quotient, term);
    remainder = subtract(remainder, multiply(term, divisor));
  }

  if (!remainder.is_zero()) {
    throw std::runtime_error("Polynomial division left a non-zero remainder");
  }

  return quotient.shifted(numerator_shift - denominator_shift);
}

[[nodiscard]] LaurentPolynomial determinant_bareiss(
    std::vector<std::vector<LaurentPolynomial>> matrix) {
  const std::size_t size = matrix.size();
  if (size == 0) {
    return make_constant(1);
  }
  if (size == 1) {
    return matrix.front().front();
  }

  int sign = 1;
  LaurentPolynomial previous_pivot = make_constant(1);

  for (std::size_t pivot_index = 0; pivot_index + 1 < size; ++pivot_index) {
    std::size_t pivot_row = pivot_index;
    while (pivot_row < size && matrix[pivot_row][pivot_index].is_zero()) {
      ++pivot_row;
    }
    if (pivot_row == size) {
      return LaurentPolynomial {};
    }
    if (pivot_row != pivot_index) {
      std::swap(matrix[pivot_row], matrix[pivot_index]);
      sign *= -1;
    }

    const LaurentPolynomial pivot = matrix[pivot_index][pivot_index];
    for (std::size_t row = pivot_index + 1; row < size; ++row) {
      for (std::size_t column = pivot_index + 1; column < size; ++column) {
        const LaurentPolynomial numerator = subtract(
            multiply(pivot, matrix[row][column]),
            multiply(matrix[row][pivot_index], matrix[pivot_index][column]));
        matrix[row][column] = exact_divide_nonzero(numerator, previous_pivot);
      }
    }

    previous_pivot = pivot;
  }

  LaurentPolynomial determinant = matrix.back().back();
  if (sign < 0) {
    determinant = negate(determinant);
  }
  return determinant;
}

[[nodiscard]] LaurentPolynomial canonicalize_alexander_polynomial(LaurentPolynomial polynomial) {
  polynomial.normalize();
  if (polynomial.is_zero()) {
    return polynomial;
  }

  polynomial = polynomial.shifted(-polynomial.min_exponent());
  if (polynomial.leading_coefficient() < 0) {
    polynomial = negate(polynomial);
  }
  polynomial.normalize();
  return polynomial;
}

[[nodiscard]] std::string polynomial_to_string(const LaurentPolynomial& polynomial) {
  if (polynomial.is_zero()) {
    return "0";
  }

  std::ostringstream out;
  bool first = true;
  for (auto it = polynomial.terms.rbegin(); it != polynomial.terms.rend(); ++it) {
    const BigInt coefficient = it->second;
    if (coefficient == 0) {
      continue;
    }

    const bool negative = coefficient < 0;
    const BigInt magnitude = negative ? -coefficient : coefficient;
    const int exponent = it->first;

    if (!first) {
      out << (negative ? " - " : " + ");
    } else if (negative) {
      out << "-";
    }

    const bool show_coefficient = magnitude != 1 || exponent == 0;
    if (show_coefficient) {
      out << magnitude;
    }
    if (exponent != 0) {
      if (show_coefficient) {
        out << '*';
      }
      out << 't';
      if (exponent != 1) {
        out << "**" << exponent;
      }
    }

    first = false;
  }
  return out.str();
}

[[nodiscard]] std::optional<int> optional_int_from(const BigInt& value) {
  static const BigInt int_min = std::numeric_limits<int>::min();
  static const BigInt int_max = std::numeric_limits<int>::max();
  if (value < int_min || value > int_max) {
    return std::nullopt;
  }
  return static_cast<int>(value);
}

struct WirtingerArcAssignment {
  std::size_t generator_count {};
  std::map<std::size_t, std::size_t> incoming_under_by_crossing {};
  std::map<std::size_t, std::size_t> outgoing_under_by_crossing {};
  std::map<std::size_t, std::size_t> over_by_crossing {};
};

[[nodiscard]] bool is_under_pass(const LinkTraversalEntry& entry) noexcept {
  return entry.strand_index == 0;
}

[[nodiscard]] WirtingerArcAssignment build_wirtinger_arc_assignment(const Link& link) {
  if (link.empty()) {
    return WirtingerArcAssignment {.generator_count = 1};
  }

  WirtingerArcAssignment assignment;

  for (const auto& component : link.link_components()) {
    if (component.empty()) {
      continue;
    }

    std::vector<std::size_t> under_positions;
    for (std::size_t position = 0; position < component.size(); ++position) {
      if (is_under_pass(component[position])) {
        under_positions.push_back(position);
      }
    }

    if (under_positions.empty()) {
      throw std::runtime_error("Could not locate the under-passes required for a Wirtinger arc assignment");
    }

    std::vector<std::size_t> generator_by_position(component.size(), 0);
    const std::size_t base_generator = assignment.generator_count;
    assignment.generator_count += under_positions.size();

    for (std::size_t local_index = 0; local_index < under_positions.size(); ++local_index) {
      const std::size_t generator_index = base_generator + local_index;
      const std::size_t start = (under_positions[local_index] + 1) % component.size();
      const std::size_t end = under_positions[(local_index + 1) % under_positions.size()];

      std::size_t position = start;
      while (true) {
        generator_by_position[position] = generator_index;
        if (position == end) {
          break;
        }
        position = (position + 1) % component.size();
      }
    }

    for (std::size_t local_index = 0; local_index < under_positions.size(); ++local_index) {
      const std::size_t generator_index = base_generator + local_index;
      const LinkTraversalEntry& under_entry = component[under_positions[local_index]];
      assignment.incoming_under_by_crossing[under_entry.crossing_index] =
          generator_by_position[under_positions[local_index]];
      assignment.outgoing_under_by_crossing[under_entry.crossing_index] = generator_index;
    }

    for (std::size_t position = 0; position < component.size(); ++position) {
      const LinkTraversalEntry& entry = component[position];
      if (entry.over()) {
        assignment.over_by_crossing[entry.crossing_index] = generator_by_position[position];
      }
    }
  }

  return assignment;
}

[[nodiscard]] FundamentalGroupSummary compute_wirtinger_group_summary(const Link& link) {
  if (link.empty()) {
    return FundamentalGroupSummary {
        .generators = {"x1"},
        .relators = {},
        .num_generators = 1,
        .num_relators = 0,
    };
  }

  const WirtingerArcAssignment assignment = build_wirtinger_arc_assignment(link);
  std::vector<std::string> generators;
  generators.reserve(assignment.generator_count);
  for (std::size_t index = 0; index < assignment.generator_count; ++index) {
    generators.push_back("x" + std::to_string(index + 1));
  }

  std::vector<std::string> relators;
  relators.reserve(link.crossing_count());
  for (const LinkCrossing& crossing : link.crossings()) {
    const std::size_t crossing_index = crossing.index;
    const std::size_t over = assignment.over_by_crossing.at(crossing_index);
    const std::size_t incoming = assignment.incoming_under_by_crossing.at(crossing_index);
    const std::size_t outgoing = assignment.outgoing_under_by_crossing.at(crossing_index);

    const std::string over_name = "x" + std::to_string(over + 1);
    const std::string incoming_name = "x" + std::to_string(incoming + 1);
    const std::string outgoing_name = "x" + std::to_string(outgoing + 1);
    if (crossing.sign == CrossingSign::positive) {
      relators.push_back(over_name + " " + incoming_name + " " + over_name + "^-1 " + outgoing_name + "^-1");
    } else {
      relators.push_back(over_name + "^-1 " + incoming_name + " " + over_name + " " + outgoing_name + "^-1");
    }
  }

  return FundamentalGroupSummary {
      .generators = std::move(generators),
      .relators = std::move(relators),
      .num_generators = static_cast<int>(assignment.generator_count),
      .num_relators = static_cast<int>(link.crossing_count()),
  };
}

[[nodiscard]] bool is_alternating_diagram(const Link& link) {
  for (const auto& component : link.link_components()) {
    if (component.size() < 2) {
      continue;
    }
    for (std::size_t index = 0; index < component.size(); ++index) {
      if (component[index].over() == component[(index + 1) % component.size()].over()) {
        return false;
      }
    }
  }
  return !link.empty();
}

[[nodiscard]] int seifert_exit_for(CrossingSign sign, int entry_slot) {
  if (sign == CrossingSign::positive) {
    if (entry_slot == 3) {
      return 2;
    }
    if (entry_slot == 0) {
      return 1;
    }
  } else {
    if (entry_slot == 0) {
      return 3;
    }
    if (entry_slot == 1) {
      return 2;
    }
  }

  std::ostringstream message;
  message << "Unsupported Seifert smoothing entry slot " << entry_slot;
  throw std::runtime_error(message.str());
}

[[nodiscard]] int count_oriented_seifert_circles(const Link& link) {
  if (link.empty()) {
    return 1;
  }

  using HalfPass = std::pair<std::size_t, int>;

  std::map<HalfPass, HalfPass> next_entry_by_exit;
  for (const StrandArc& arc : link.strand_arcs()) {
    next_entry_by_exit[{arc.from.crossing_index, arc.from.slot}] = {arc.to.crossing_index, arc.to.slot};
  }

  std::set<HalfPass> visited;
  int count = 0;
  for (const LinkCrossing& crossing : link.crossings()) {
    for (const auto& [entry_slot, _] : crossing.directions) {
      HalfPass current {crossing.index, entry_slot};
      if (visited.contains(current)) {
        continue;
      }
      ++count;

      while (!visited.contains(current)) {
        visited.insert(current);
        const CrossingSign current_sign = link.crossings()[current.first].sign;
        const int exit_slot = seifert_exit_for(current_sign, current.second);
        current = next_entry_by_exit.at({current.first, exit_slot});
      }
    }
  }

  return count;
}

[[nodiscard]] int count_state_circles(const PDCode& normalized_pd, bool a_state) {
  if (normalized_pd.empty()) {
    return 1;
  }

  using HalfEdge = std::pair<int, int>;

  std::map<int, std::vector<HalfEdge>> occurrences_by_label;
  for (std::size_t crossing_index = 0; crossing_index < normalized_pd.crossings().size(); ++crossing_index) {
    const Crossing& crossing = normalized_pd.crossings()[crossing_index];
    for (int slot = 0; slot < 4; ++slot) {
      occurrences_by_label[crossing.labels[static_cast<std::size_t>(slot)]].push_back(
          {static_cast<int>(crossing_index), slot});
    }
  }

  std::map<HalfEdge, HalfEdge> alpha;
  for (const auto& [label, occurrences] : occurrences_by_label) {
    (void)label;
    if (occurrences.size() != 2) {
      throw std::runtime_error("State-circle counting requires each PD label to appear exactly twice");
    }
    alpha[occurrences[0]] = occurrences[1];
    alpha[occurrences[1]] = occurrences[0];
  }

  std::map<HalfEdge, HalfEdge> smoothing;
  for (std::size_t crossing_index = 0; crossing_index < normalized_pd.crossing_count(); ++crossing_index) {
    if (a_state) {
      smoothing[{static_cast<int>(crossing_index), 0}] = {static_cast<int>(crossing_index), 1};
      smoothing[{static_cast<int>(crossing_index), 1}] = {static_cast<int>(crossing_index), 0};
      smoothing[{static_cast<int>(crossing_index), 3}] = {static_cast<int>(crossing_index), 2};
      smoothing[{static_cast<int>(crossing_index), 2}] = {static_cast<int>(crossing_index), 3};
    } else {
      smoothing[{static_cast<int>(crossing_index), 0}] = {static_cast<int>(crossing_index), 3};
      smoothing[{static_cast<int>(crossing_index), 3}] = {static_cast<int>(crossing_index), 0};
      smoothing[{static_cast<int>(crossing_index), 1}] = {static_cast<int>(crossing_index), 2};
      smoothing[{static_cast<int>(crossing_index), 2}] = {static_cast<int>(crossing_index), 1};
    }
  }

  std::map<HalfEdge, HalfEdge> transition;
  for (const auto& [half_edge, partner] : smoothing) {
    transition[half_edge] = alpha.at(partner);
  }

  std::set<HalfEdge> visited;
  int directed_cycle_count = 0;
  for (const auto& [half_edge, _] : transition) {
    if (visited.contains(half_edge)) {
      continue;
    }
    ++directed_cycle_count;
    HalfEdge current = half_edge;
    while (!visited.contains(current)) {
      visited.insert(current);
      current = transition.at(current);
    }
  }

  if ((directed_cycle_count % 2) != 0) {
    throw std::runtime_error("State-circle counting produced an odd number of directed cycles");
  }
  return directed_cycle_count / 2;
}

[[nodiscard]] std::vector<std::vector<LaurentPolynomial>> build_alexander_matrix(const Link& link) {
  const WirtingerArcAssignment assignment = build_wirtinger_arc_assignment(link);
  std::vector<std::vector<LaurentPolynomial>> matrix(
      link.crossing_count(),
      std::vector<LaurentPolynomial>(assignment.generator_count));
  const LaurentPolynomial one = make_constant(1);
  const LaurentPolynomial t = make_monomial(1);
  const LaurentPolynomial one_minus_t = subtract(one, t);

  for (const LinkCrossing& crossing : link.crossings()) {
    const std::size_t row = crossing.index;
    const std::size_t over = assignment.over_by_crossing.at(crossing.index);
    const std::size_t incoming = assignment.incoming_under_by_crossing.at(crossing.index);
    const std::size_t outgoing = assignment.outgoing_under_by_crossing.at(crossing.index);

    matrix[row][over] = add(matrix[row][over], one_minus_t);
    if (crossing.sign == CrossingSign::positive) {
      matrix[row][incoming] = add(matrix[row][incoming], t);
      matrix[row][outgoing] = subtract(matrix[row][outgoing], one);
    } else {
      matrix[row][incoming] = subtract(matrix[row][incoming], one);
      matrix[row][outgoing] = add(matrix[row][outgoing], t);
    }
  }

  return matrix;
}

void apply_low_crossing_oracle(
    InvariantReport& report,
    const KnownInvariantRecord& oracle,
    bool matched_dt) {
  if (!matched_dt) {
    return;
  }

  report.knot_id = oracle.knot_id;
  report.hyperbolic_volume = oracle.hyperbolic_volume;
  report.manifold_identifications = oracle.manifold_identifications;
  report.provenance["knot_id"] = "low_crossing_dt_oracle";
  report.provenance["hyperbolic_volume"] = "low_crossing_dt_oracle";
  report.provenance["manifold_identifications"] = "low_crossing_dt_oracle";

  if (report.alexander_polynomial != "unavailable" && report.alexander_polynomial != oracle.alexander_polynomial) {
    report.notes.push_back(
        "Native Alexander polynomial disagrees with the bundled low-crossing oracle for " + oracle.knot_id + ".");
  } else if (report.determinant.has_value() && *report.determinant != oracle.determinant) {
    report.notes.push_back(
        "Native determinant disagrees with the bundled low-crossing oracle for " + oracle.knot_id + ".");
  } else if (report.signature.has_value() && *report.signature != oracle.signature) {
    report.notes.push_back(
        "The bundled low-crossing oracle matches the |DT| family " + oracle.knot_id +
        ", but the native signature has the opposite sign, which indicates the mirrored chirality.");
  } else if (report.has_classical_invariants()) {
    report.notes.push_back("Bundled low-crossing oracle agrees with the native classical invariants.");
  }
}

}  // namespace

bool InvariantReport::has_classical_invariants() const noexcept {
  return signature.has_value() && determinant.has_value() && alexander_polynomial != "unavailable";
}

FundamentalGroupSummary compute_fundamental_group_summary(const Link& link) {
  return compute_wirtinger_group_summary(link);
}

InvariantReport compute_classical_invariants(const Link& link, const PDCode& normalized_pd) {
  const std::vector<std::vector<int>> dt = dt_code(link);
  const std::string dt_key = abs_dt_key(dt);

  InvariantReport report {
      .crossing_number = static_cast<int>(link.crossing_count()),
      .writhe = link.writhe(),
      .num_components = static_cast<int>(link.component_count()),
      .dt_code = dt,
  };

  try {
    report.fundamental_group = compute_fundamental_group_summary(link);
    report.provenance["fundamental_group"] = "native_wirtinger_presentation";
  } catch (const std::exception& error) {
    report.notes.push_back("Could not build a Wirtinger group presentation: " + std::string(error.what()));
  }

  if (link.crossing_count() == 0) {
    report.alexander_polynomial = "1";
    report.signature = 0;
    report.determinant = 1;
    report.hyperbolic_volume = 0.0;
    report.knot_id = "0_1";
    report.seifert_circle_count = 1;
    report.provenance["alexander_polynomial"] = "native_unknot";
    report.provenance["determinant"] = "native_unknot";
    report.provenance["signature"] = "native_unknot";
    report.provenance["knot_id"] = "native_unknot";
    report.provenance["hyperbolic_volume"] = "native_unknot";
    return report;
  }

  if (link.component_count() != 1) {
    report.notes.push_back(
        "Native Alexander and signature computations currently require a single-component knot diagram.");
    return report;
  }

  report.alternating_diagram = is_alternating_diagram(link);
  report.seifert_circle_count = count_oriented_seifert_circles(link);
  report.notes.push_back(
      "Classical invariants are computed natively from a Wirtinger Alexander matrix and state-count signatures when the diagram is alternating.");

  try {
    const auto alexander_matrix = build_alexander_matrix(link);
    if (!alexander_matrix.empty() && alexander_matrix.size() == alexander_matrix.front().size()) {
      std::vector<std::vector<LaurentPolynomial>> reduced;
      if (alexander_matrix.size() > 1) {
        reduced.reserve(alexander_matrix.size() - 1);
        for (std::size_t row = 0; row + 1 < alexander_matrix.size(); ++row) {
          std::vector<LaurentPolynomial> reduced_row;
          reduced_row.reserve(alexander_matrix[row].size() - 1);
          for (std::size_t column = 0; column + 1 < alexander_matrix[row].size(); ++column) {
            reduced_row.push_back(alexander_matrix[row][column]);
          }
          reduced.push_back(std::move(reduced_row));
        }
      }

      LaurentPolynomial alexander = determinant_bareiss(std::move(reduced));
      alexander = canonicalize_alexander_polynomial(std::move(alexander));
      if (!alexander.is_zero()) {
        report.alexander_polynomial = polynomial_to_string(alexander);
        report.provenance["alexander_polynomial"] = "native_alexander_matrix";
        const BigInt determinant_value = alexander.evaluate(-1);
        const BigInt determinant_abs = determinant_value < 0 ? -determinant_value : determinant_value;
        report.determinant = optional_int_from(determinant_abs);
        if (!report.determinant.has_value()) {
          report.notes.push_back("The native determinant exceeded the current integer storage range.");
        } else {
          report.provenance["determinant"] = "native_alexander_matrix";
        }
      }
    }
  } catch (const std::exception& error) {
    report.notes.push_back("Native Alexander-matrix computation failed: " + std::string(error.what()));
  }

  const int positive_crossings = static_cast<int>(std::count_if(
      link.crossings().begin(),
      link.crossings().end(),
      [](const LinkCrossing& crossing) { return crossing.sign == CrossingSign::positive; }));
  const int negative_crossings = static_cast<int>(link.crossing_count()) - positive_crossings;
  if (report.alternating_diagram) {
    try {
      const int a_state_circles = count_state_circles(normalized_pd, true);
      const int b_state_circles = count_state_circles(normalized_pd, false);
      const int signature_via_a = a_state_circles - positive_crossings - 1;
      const int signature_via_b = 1 + negative_crossings - b_state_circles;
      if (signature_via_a == signature_via_b) {
        report.signature = signature_via_a;
        report.provenance["signature"] = "native_traczyk_alternating";
      } else {
        report.notes.push_back(
            "Alternating signature formulas disagreed between the A- and B-state counts; leaving the signature unavailable.");
      }
    } catch (const std::exception& error) {
      report.notes.push_back("Native alternating-signature computation failed: " + std::string(error.what()));
    }
  } else {
    report.notes.push_back(
        "Native signature computation is currently limited to alternating single-component diagrams.");
  }

  if (const auto it = known_invariants().find(dt_key); it != known_invariants().end()) {
    apply_low_crossing_oracle(report, it->second, true);
  } else {
    report.notes.push_back("No bundled low-crossing family hint was found for " + canonical_pd_key(normalized_pd));
  }

  return report;
}

nlohmann::json quick_classical_invariants(const Link& link, const PDCode& normalized_pd) {
  return nlohmann::json(compute_classical_invariants(link, normalized_pd));
}

void to_json(nlohmann::json& json, const FundamentalGroupSummary& summary) {
  json = nlohmann::json {
      {"generators", summary.generators},
      {"relators", summary.relators},
      {"num_generators", summary.num_generators},
      {"num_relators", summary.num_relators},
  };
}

void to_json(nlohmann::json& json, const InvariantReport& report) {
  json = nlohmann::json {
      {"crossing_number", report.crossing_number},
      {"writhe", report.writhe},
      {"num_components", report.num_components},
      {"dt_code", report.dt_code},
      {"alexander_polynomial", report.alexander_polynomial},
      {"signature", report.signature},
      {"determinant", report.determinant},
      {"hyperbolic_volume", report.hyperbolic_volume},
      {"knot_id", report.knot_id},
      {"manifold_identifications", report.manifold_identifications},
      {"fundamental_group", report.fundamental_group},
      {"alternating_diagram", report.alternating_diagram},
      {"seifert_circle_count", report.seifert_circle_count},
      {"provenance", report.provenance},
      {"notes", report.notes},
  };
}

}  // namespace knot3d
