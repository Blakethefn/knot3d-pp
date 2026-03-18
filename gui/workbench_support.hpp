#pragma once

#include <QString>

#include <filesystem>
#include <string>

namespace knot3d::gui {

inline constexpr const char* kTrefoilPd = "[[1,5,2,4],[3,1,4,6],[5,3,6,2]]";
inline constexpr const char* kUnknotPd = "[]";

[[nodiscard]] QString read_file_or_empty(const std::filesystem::path& path);
[[nodiscard]] std::filesystem::path source_root();
[[nodiscard]] std::filesystem::path examples_dir();
[[nodiscard]] std::filesystem::path gui_output_dir();
[[nodiscard]] std::filesystem::path default_output_prefix();
[[nodiscard]] std::filesystem::path output_prefix_for_example(const std::string& key);

}  // namespace knot3d::gui
