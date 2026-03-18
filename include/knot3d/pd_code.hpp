#pragma once

#include "knot3d/config.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <nlohmann/json_fwd.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace knot3d {

struct Crossing {
  std::array<int, 4> labels {};

  bool operator==(const Crossing&) const = default;

  [[nodiscard]] int operator[](std::size_t index) const noexcept {
    return labels[index];
  }
};

class PDParseError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

class PDCode {
public:
  PDCode() = default;
  explicit PDCode(std::vector<Crossing> crossings, PDConfig config = {});

  [[nodiscard]] const std::vector<Crossing>& crossings() const noexcept;
  [[nodiscard]] std::size_t crossing_count() const noexcept;
  [[nodiscard]] std::size_t edge_count() const noexcept;
  [[nodiscard]] bool empty() const noexcept;
  [[nodiscard]] int min_label() const noexcept;
  [[nodiscard]] int max_label() const noexcept;
  [[nodiscard]] const PDConfig& config() const noexcept;
  [[nodiscard]] std::string summary() const;

private:
  std::vector<Crossing> crossings_;
  std::size_t edge_count_ {};
  int min_label_ {1};
  int max_label_ {0};
  PDConfig config_ {};
};

[[nodiscard]] PDCode parse_pd_text(std::string_view text, const PDConfig& config = {});
[[nodiscard]] PDCode parse_pd_json(const nlohmann::json& document, const PDConfig& config = {});
[[nodiscard]] PDCode parse_pd_file(const std::filesystem::path& path, const PDConfig& config = {});
[[nodiscard]] PDCode parse_pd_input(std::string_view input, const PDConfig& config = {});

void to_json(nlohmann::json& json, const Crossing& crossing);
void to_json(nlohmann::json& json, const PDCode& pd_code);

}  // namespace knot3d
