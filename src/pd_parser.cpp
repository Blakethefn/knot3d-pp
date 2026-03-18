#include "knot3d/pd_code.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

std::string trim(std::string_view text) {
  const auto start = text.find_first_not_of(" \t\r\n");
  if (start == std::string_view::npos) {
    return {};
  }
  const auto end = text.find_last_not_of(" \t\r\n");
  return std::string(text.substr(start, end - start + 1));
}

std::string strip_utf8_bom(std::string text) {
  constexpr unsigned char bom[] {0xEF, 0xBB, 0xBF};
  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == bom[0] &&
      static_cast<unsigned char>(text[1]) == bom[1] &&
      static_cast<unsigned char>(text[2]) == bom[2]) {
    text.erase(0, 3);
  }
  return text;
}

class TextParser {
public:
  explicit TextParser(std::string_view text) : text_(text) {}

  [[nodiscard]] std::vector<Crossing> parse() {
    skip_whitespace();
    consume_pd_prefix();
    skip_whitespace();

    const char outer_open = require_group_start("PD code must begin with '[' or '('");
    const char outer_close = matching_delimiter(outer_open);

    std::vector<Crossing> crossings;
    skip_whitespace();
    if (consume_if(outer_close)) {
      skip_whitespace();
      ensure_finished();
      return crossings;
    }

    while (true) {
      crossings.push_back(parse_crossing());
      skip_whitespace();
      if (consume_if(',')) {
        skip_whitespace();
        continue;
      }
      if (consume_if(outer_close)) {
        break;
      }
      throw PDParseError("Expected ',' or closing delimiter after crossing");
    }

    skip_whitespace();
    ensure_finished();
    return crossings;
  }

private:
  [[nodiscard]] static char matching_delimiter(char open) {
    return open == '[' ? ']' : ')';
  }

  void skip_whitespace() {
    while (position_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[position_]))) {
      ++position_;
    }
  }

  void consume_pd_prefix() {
    if (position_ + 1 >= text_.size()) {
      return;
    }
    const char first = static_cast<char>(std::tolower(static_cast<unsigned char>(text_[position_])));
    const char second = static_cast<char>(std::tolower(static_cast<unsigned char>(text_[position_ + 1])));
    if (first == 'p' && second == 'd') {
      position_ += 2;
    }
  }

  [[nodiscard]] bool consume_if(char expected) {
    if (position_ < text_.size() && text_[position_] == expected) {
      ++position_;
      return true;
    }
    return false;
  }

  [[nodiscard]] char require_group_start(const std::string& message) {
    if (position_ >= text_.size()) {
      throw PDParseError(message);
    }
    const char current = text_[position_];
    if (current != '[' && current != '(') {
      throw PDParseError(message);
    }
    ++position_;
    return current;
  }

  [[nodiscard]] int parse_integer() {
    skip_whitespace();
    if (position_ >= text_.size()) {
      throw PDParseError("Unexpected end of input while parsing an integer label");
    }

    std::size_t start = position_;
    if (text_[position_] == '+' || text_[position_] == '-') {
      ++position_;
    }
    const std::size_t digits_start = position_;
    while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) {
      ++position_;
    }
    if (digits_start == position_) {
      throw PDParseError("Expected an integer label");
    }

    const std::string token(text_.substr(start, position_ - start));
    try {
      return std::stoi(token);
    } catch (const std::exception&) {
      throw PDParseError("Integer label is out of range");
    }
  }

  [[nodiscard]] Crossing parse_crossing() {
    skip_whitespace();
    const char open = require_group_start("Each crossing must begin with '[' or '('");
    const char close = matching_delimiter(open);

    Crossing crossing;
    for (std::size_t index = 0; index < crossing.labels.size(); ++index) {
      crossing.labels[index] = parse_integer();
      skip_whitespace();
      if (index + 1 < crossing.labels.size()) {
        if (!consume_if(',')) {
          throw PDParseError("Each crossing must contain four comma-separated labels");
        }
      }
    }

    skip_whitespace();
    if (!consume_if(close)) {
      throw PDParseError("Crossing is missing its closing delimiter");
    }
    return crossing;
  }

  void ensure_finished() {
    if (position_ != text_.size()) {
      throw PDParseError("Unexpected trailing content after PD code");
    }
  }

  std::string_view text_;
  std::size_t position_ {0};
};

struct ValidationStats {
  std::size_t edge_count {0};
  int min_label {1};
  int max_label {0};
};

ValidationStats validate_crossings(const std::vector<Crossing>& crossings, const PDConfig& config) {
  if (crossings.empty()) {
    return ValidationStats {
        .edge_count = 0,
        .min_label = config.index_base,
        .max_label = config.index_base - 1,
    };
  }

  std::unordered_map<int, int> counts;
  counts.reserve(crossings.size() * 2);

  int min_label = std::numeric_limits<int>::max();
  int max_label = std::numeric_limits<int>::min();

  for (std::size_t crossing_index = 0; crossing_index < crossings.size(); ++crossing_index) {
    std::unordered_set<int> local_labels;
    for (const int label : crossings[crossing_index].labels) {
      if (label < config.index_base) {
        std::ostringstream message;
        message << "PD labels must be greater than or equal to " << config.index_base;
        throw PDParseError(message.str());
      }
      if (config.validate_strict && !local_labels.insert(label).second) {
        std::ostringstream message;
        message << "Crossing " << crossing_index << " repeats strand label " << label;
        throw PDParseError(message.str());
      }

      min_label = std::min(min_label, label);
      max_label = std::max(max_label, label);
      ++counts[label];
    }
  }

  for (const auto& [label, count] : counts) {
    if (count != 2) {
      std::ostringstream message;
      message << "Every strand label must appear exactly twice: label " << label << " appears " << count << " times";
      throw PDParseError(message.str());
    }
  }

  if (config.validate_strict) {
    for (int label = config.index_base; label <= max_label; ++label) {
      if (!counts.contains(label)) {
        std::ostringstream message;
        message << "Missing strand label " << label;
        throw PDParseError(message.str());
      }
    }
  }

  return ValidationStats {
      .edge_count = counts.size(),
      .min_label = min_label,
      .max_label = max_label,
  };
}

std::vector<Crossing> parse_crossings_json(const nlohmann::json& payload) {
  if (payload.is_null()) {
    throw PDParseError("PD JSON payload may not be null");
  }
  if (!payload.is_array()) {
    throw PDParseError("PD code must be a JSON array of crossings");
  }

  std::vector<Crossing> crossings;
  crossings.reserve(payload.size());

  for (std::size_t crossing_index = 0; crossing_index < payload.size(); ++crossing_index) {
    const auto& value = payload.at(crossing_index);
    if (!value.is_array() || value.size() != 4) {
      std::ostringstream message;
      message << "Crossing " << crossing_index << " must be a JSON array with exactly four labels";
      throw PDParseError(message.str());
    }

    Crossing crossing;
    for (std::size_t label_index = 0; label_index < crossing.labels.size(); ++label_index) {
      if (!value.at(label_index).is_number_integer()) {
        std::ostringstream message;
        message << "Crossing " << crossing_index << " contains a non-integer label";
        throw PDParseError(message.str());
      }
      crossing.labels[label_index] = value.at(label_index).get<int>();
    }
    crossings.push_back(crossing);
  }

  return crossings;
}

std::string read_file(const std::filesystem::path& path) {
  std::ifstream input(path);
  if (!input) {
    std::ostringstream message;
    message << "Could not open PD file: " << path;
    throw PDParseError(message.str());
  }

  std::ostringstream buffer;
  buffer << input.rdbuf();
  return strip_utf8_bom(buffer.str());
}

}  // namespace

PDCode::PDCode(std::vector<Crossing> crossings, PDConfig config)
    : crossings_(std::move(crossings)), config_(config) {
  const ValidationStats stats = validate_crossings(crossings_, config_);
  edge_count_ = stats.edge_count;
  min_label_ = stats.min_label;
  max_label_ = stats.max_label;
}

const std::vector<Crossing>& PDCode::crossings() const noexcept {
  return crossings_;
}

std::size_t PDCode::crossing_count() const noexcept {
  return crossings_.size();
}

std::size_t PDCode::edge_count() const noexcept {
  return edge_count_;
}

bool PDCode::empty() const noexcept {
  return crossings_.empty();
}

int PDCode::min_label() const noexcept {
  return min_label_;
}

int PDCode::max_label() const noexcept {
  return max_label_;
}

const PDConfig& PDCode::config() const noexcept {
  return config_;
}

std::string PDCode::summary() const {
  std::ostringstream out;
  out << "PDCode{crossings=" << crossings_.size() << ", edges=" << edge_count_;
  if (empty()) {
    out << ", labels=empty";
  } else {
    out << ", labels=" << min_label_ << ".." << max_label_;
  }
  out << ", index_base=" << config_.index_base;
  out << ", convention=" << to_string(config_.input_convention);
  out << "}";
  return out.str();
}

PDCode parse_pd_text(std::string_view text, const PDConfig& config) {
  const std::string cleaned = trim(text);
  if (cleaned.empty()) {
    return PDCode({}, config);
  }
  return PDCode(TextParser(cleaned).parse(), config);
}

PDCode parse_pd_json(const nlohmann::json& document, const PDConfig& config) {
  if (document.is_object()) {
    static constexpr std::string_view keys[] {"pd_code", "crossings", "pd", "code"};
    for (const std::string_view key : keys) {
      if (document.contains(std::string(key))) {
        const auto& payload = document.at(std::string(key));
        if (payload.is_string()) {
          return parse_pd_text(payload.get<std::string>(), config);
        }
        return PDCode(parse_crossings_json(payload), config);
      }
    }
    throw PDParseError("JSON object did not contain a PD payload field");
  }

  if (document.is_string()) {
    return parse_pd_text(document.get<std::string>(), config);
  }

  return PDCode(parse_crossings_json(document), config);
}

PDCode parse_pd_file(const std::filesystem::path& path, const PDConfig& config) {
  const std::string text = trim(read_file(path));
  if (text.empty()) {
    return PDCode({}, config);
  }

  const bool should_try_json = path.extension() == ".json" || text.front() == '[' || text.front() == '{';
  if (should_try_json) {
    const auto json_payload = nlohmann::json::parse(text, nullptr, false);
    if (!json_payload.is_discarded()) {
      return parse_pd_json(json_payload, config);
    }
  }

  return parse_pd_text(text, config);
}

PDCode parse_pd_input(std::string_view input, const PDConfig& config) {
  const std::string text = trim(input);
  if (text.empty()) {
    return PDCode({}, config);
  }

  const std::filesystem::path candidate_path(text);
  if (std::filesystem::exists(candidate_path)) {
    return parse_pd_file(candidate_path, config);
  }

  if (text.front() == '{' || text.front() == '[') {
    const auto json_payload = nlohmann::json::parse(text, nullptr, false);
    if (!json_payload.is_discarded()) {
      return parse_pd_json(json_payload, config);
    }
  }

  return parse_pd_text(text, config);
}

void to_json(nlohmann::json& json, const Crossing& crossing) {
  json = crossing.labels;
}

void to_json(nlohmann::json& json, const PDCode& pd_code) {
  json = nlohmann::json {
      {"crossings", pd_code.crossings()},
      {"crossing_count", pd_code.crossing_count()},
      {"edge_count", pd_code.edge_count()},
      {"index_base", pd_code.config().index_base},
      {"input_convention", to_string(pd_code.config().input_convention)},
      {"validate_strict", pd_code.config().validate_strict},
  };
}

}  // namespace knot3d
