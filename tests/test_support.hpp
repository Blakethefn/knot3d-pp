#pragma once

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

inline void require(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

inline std::filesystem::path source_root() {
  return std::filesystem::path(KNOT3DPP_SOURCE_DIR);
}

inline std::filesystem::path fixture_path(const std::string& name) {
  return source_root() / "tests" / "fixtures" / name;
}

inline nlohmann::json read_json(const std::filesystem::path& path) {
  std::ifstream input(path);
  if (!input) {
    throw std::runtime_error("Could not open JSON file: " + path.string());
  }
  return nlohmann::json::parse(input);
}

inline std::string read_text(const std::filesystem::path& path) {
  std::ifstream input(path);
  if (!input) {
    throw std::runtime_error("Could not open text file: " + path.string());
  }
  return std::string(
      std::istreambuf_iterator<char>(input),
      std::istreambuf_iterator<char>());
}

inline void write_json_file(const std::filesystem::path& path, const nlohmann::json& payload) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path);
  output << payload.dump(2) << '\n';
}
