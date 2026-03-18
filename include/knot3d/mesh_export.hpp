#pragma once

#include "knot3d/config.hpp"
#include "knot3d/embedding_3d.hpp"
#include "knot3d/pd_code.hpp"

#include <filesystem>
#include <map>

namespace knot3d {

std::filesystem::path export_centerline_csv(
    const std::vector<std::array<double, 3>>& centerline,
    const std::filesystem::path& path);
std::map<std::string, std::string> export_meshes(
    const PDCode& pd_code,
    const std::filesystem::path& output_prefix,
    const VizConfig& config = {});

}  // namespace knot3d
