#pragma once

#include "knot3d/pd_code.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace knot3d {

class ScopedTimer {
public:
  ScopedTimer() : started_(std::chrono::steady_clock::now()) {}

  [[nodiscard]] double seconds() const {
    const auto elapsed = std::chrono::steady_clock::now() - started_;
    return std::chrono::duration<double>(elapsed).count();
  }

private:
  std::chrono::steady_clock::time_point started_;
};

[[nodiscard]] inline std::string canonical_pd_key(const std::vector<Crossing>& crossings) {
  std::ostringstream out;
  for (const Crossing& crossing : crossings) {
    out << '[' << crossing.labels[0] << ',' << crossing.labels[1] << ','
        << crossing.labels[2] << ',' << crossing.labels[3] << ']';
  }
  return out.str();
}

[[nodiscard]] inline std::string canonical_pd_key(const PDCode& pd_code) {
  return canonical_pd_key(pd_code.crossings());
}

[[nodiscard]] inline std::string abs_dt_key(const std::vector<std::vector<int>>& dt_code) {
  std::ostringstream out;
  for (const auto& component : dt_code) {
    out << '[';
    for (std::size_t index = 0; index < component.size(); ++index) {
      if (index != 0) {
        out << ',';
      }
      out << std::abs(component[index]);
    }
    out << ']';
  }
  return out.str();
}

[[nodiscard]] inline int gcd_pair(int lhs, int rhs) {
  return std::gcd(lhs, rhs);
}

inline void write_json(const std::filesystem::path& path, const nlohmann::json& payload) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path);
  output << payload.dump(2) << '\n';
}

template <typename T>
[[nodiscard]] inline nlohmann::json as_jsonable(const T& value) {
  return nlohmann::json(value);
}

}  // namespace knot3d
