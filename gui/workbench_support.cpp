#include "workbench_support.hpp"

#include <fstream>
#include <iterator>

namespace knot3d::gui {

QString read_file_or_empty(const std::filesystem::path& path) {
  std::ifstream input(path);
  if (!input) {
    return {};
  }
  return QString::fromStdString(std::string(
      std::istreambuf_iterator<char>(input),
      std::istreambuf_iterator<char>()));
}

std::filesystem::path source_root() {
#ifdef KNOT3DPP_SOURCE_DIR
  return std::filesystem::path(KNOT3DPP_SOURCE_DIR);
#else
  return std::filesystem::current_path();
#endif
}

std::filesystem::path examples_dir() {
  return source_root() / "examples";
}

std::filesystem::path gui_output_dir() {
  return source_root() / "out" / "gui";
}

std::filesystem::path default_output_prefix() {
  return gui_output_dir() / "knot";
}

std::filesystem::path output_prefix_for_example(const std::string& key) {
  return gui_output_dir() / key;
}

}  // namespace knot3d::gui
