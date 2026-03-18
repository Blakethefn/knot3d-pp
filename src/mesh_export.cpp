#include "knot3d/mesh_export.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>

namespace knot3d {
namespace {

void write_obj(const TubeMesh& mesh, const std::filesystem::path& path) {
  std::ofstream output(path);
  for (const auto& vertex : mesh.vertices) {
    output << "v " << vertex[0] << ' ' << vertex[1] << ' ' << vertex[2] << '\n';
  }
  for (const auto& face : mesh.faces) {
    output << "f " << (face.indices[0] + 1) << ' ' << (face.indices[1] + 1) << ' ' << (face.indices[2] + 1) << '\n';
  }
}

void write_stl(const TubeMesh& mesh, const std::filesystem::path& path) {
  std::ofstream output(path, std::ios::binary);
  const char header[80] = "knot3d++ STL";
  output.write(header, 80);
  const std::uint32_t face_count = static_cast<std::uint32_t>(mesh.faces.size());
  output.write(reinterpret_cast<const char*>(&face_count), sizeof(face_count));
  for (const auto& face : mesh.faces) {
    const float normal[3] {0.0f, 0.0f, 0.0f};
    output.write(reinterpret_cast<const char*>(normal), sizeof(normal));
    for (const int index : face.indices) {
      const float vertex[3] {
          static_cast<float>(mesh.vertices[static_cast<std::size_t>(index)][0]),
          static_cast<float>(mesh.vertices[static_cast<std::size_t>(index)][1]),
          static_cast<float>(mesh.vertices[static_cast<std::size_t>(index)][2]),
      };
      output.write(reinterpret_cast<const char*>(vertex), sizeof(vertex));
    }
    const std::uint16_t attribute_count = 0;
    output.write(reinterpret_cast<const char*>(&attribute_count), sizeof(attribute_count));
  }
}

void append_bytes(std::vector<std::uint8_t>& buffer, const void* data, std::size_t size) {
  const auto* bytes = static_cast<const std::uint8_t*>(data);
  buffer.insert(buffer.end(), bytes, bytes + size);
}

void pad_to_four(std::vector<std::uint8_t>& buffer, std::uint8_t fill = 0) {
  while ((buffer.size() % 4U) != 0U) {
    buffer.push_back(fill);
  }
}

void write_glb(const TubeMesh& mesh, const std::filesystem::path& path) {
  std::vector<float> positions;
  positions.reserve(mesh.vertices.size() * 3U);
  std::array<float, 3> minv {
      std::numeric_limits<float>::max(),
      std::numeric_limits<float>::max(),
      std::numeric_limits<float>::max(),
  };
  std::array<float, 3> maxv {
      std::numeric_limits<float>::lowest(),
      std::numeric_limits<float>::lowest(),
      std::numeric_limits<float>::lowest(),
  };
  for (const auto& vertex : mesh.vertices) {
    for (int axis = 0; axis < 3; ++axis) {
      const float value = static_cast<float>(vertex[static_cast<std::size_t>(axis)]);
      positions.push_back(value);
      minv[static_cast<std::size_t>(axis)] = std::min(minv[static_cast<std::size_t>(axis)], value);
      maxv[static_cast<std::size_t>(axis)] = std::max(maxv[static_cast<std::size_t>(axis)], value);
    }
  }

  std::vector<std::uint32_t> indices;
  indices.reserve(mesh.faces.size() * 3U);
  for (const auto& face : mesh.faces) {
    indices.push_back(static_cast<std::uint32_t>(face.indices[0]));
    indices.push_back(static_cast<std::uint32_t>(face.indices[1]));
    indices.push_back(static_cast<std::uint32_t>(face.indices[2]));
  }

  std::vector<std::uint8_t> binary;
  append_bytes(binary, positions.data(), positions.size() * sizeof(float));
  pad_to_four(binary, 0);
  const std::uint32_t indices_offset = static_cast<std::uint32_t>(binary.size());
  append_bytes(binary, indices.data(), indices.size() * sizeof(std::uint32_t));
  pad_to_four(binary, 0);

  nlohmann::json json = {
      {"asset", {{"version", "2.0"}, {"generator", "knot3d++"}}},
      {"buffers", {{{"byteLength", binary.size()}}}},
      {"bufferViews", {
          {{"buffer", 0}, {"byteOffset", 0}, {"byteLength", positions.size() * sizeof(float)}, {"target", 34962}},
          {{"buffer", 0}, {"byteOffset", indices_offset}, {"byteLength", indices.size() * sizeof(std::uint32_t)}, {"target", 34963}},
      }},
      {"accessors", {
          {{"bufferView", 0}, {"componentType", 5126}, {"count", mesh.vertices.size()}, {"type", "VEC3"}, {"min", minv}, {"max", maxv}},
          {{"bufferView", 1}, {"componentType", 5125}, {"count", indices.size()}, {"type", "SCALAR"}},
      }},
      {"meshes", {{{"primitives", {{{"attributes", {{"POSITION", 0}}}, {"indices", 1}, {"mode", 4}}}}}}},
      {"nodes", {{{"mesh", 0}}}},
      {"scenes", {{{"nodes", {0}}}}},
      {"scene", 0},
  };

  std::string json_text = json.dump();
  std::vector<std::uint8_t> json_bytes(json_text.begin(), json_text.end());
  pad_to_four(json_bytes, static_cast<std::uint8_t>(' '));

  const std::uint32_t magic = 0x46546C67;
  const std::uint32_t version = 2;
  const std::uint32_t total_length = 12U + 8U + static_cast<std::uint32_t>(json_bytes.size()) + 8U + static_cast<std::uint32_t>(binary.size());
  const std::uint32_t json_chunk_type = 0x4E4F534A;
  const std::uint32_t bin_chunk_type = 0x004E4942;
  const std::uint32_t json_chunk_length = static_cast<std::uint32_t>(json_bytes.size());
  const std::uint32_t bin_chunk_length = static_cast<std::uint32_t>(binary.size());

  std::ofstream output(path, std::ios::binary);
  output.write(reinterpret_cast<const char*>(&magic), sizeof(magic));
  output.write(reinterpret_cast<const char*>(&version), sizeof(version));
  output.write(reinterpret_cast<const char*>(&total_length), sizeof(total_length));
  output.write(reinterpret_cast<const char*>(&json_chunk_length), sizeof(json_chunk_length));
  output.write(reinterpret_cast<const char*>(&json_chunk_type), sizeof(json_chunk_type));
  output.write(reinterpret_cast<const char*>(json_bytes.data()), static_cast<std::streamsize>(json_bytes.size()));
  output.write(reinterpret_cast<const char*>(&bin_chunk_length), sizeof(bin_chunk_length));
  output.write(reinterpret_cast<const char*>(&bin_chunk_type), sizeof(bin_chunk_type));
  output.write(reinterpret_cast<const char*>(binary.data()), static_cast<std::streamsize>(binary.size()));
}

}  // namespace

std::filesystem::path export_centerline_csv(
    const std::vector<std::array<double, 3>>& centerline,
    const std::filesystem::path& path) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path);
  output << "x,y,z\n";
  for (const auto& point : centerline) {
    output << point[0] << ',' << point[1] << ',' << point[2] << '\n';
  }
  return path;
}

std::map<std::string, std::string> export_meshes(
    const PDCode& pd_code,
    const std::filesystem::path& output_prefix,
    const VizConfig& config) {
  const TopologyEmbedding embedding = build_embedding(pd_code, config);
  std::filesystem::create_directories(output_prefix.parent_path());

  std::filesystem::path obj_path = output_prefix;
  obj_path.replace_extension(".obj");
  write_obj(embedding.tube_mesh, obj_path);
  std::filesystem::path stl_path = output_prefix;
  stl_path.replace_extension(".stl");
  write_stl(embedding.tube_mesh, stl_path);
  std::filesystem::path glb_path = output_prefix;
  glb_path.replace_extension(".glb");
  write_glb(embedding.tube_mesh, glb_path);
  std::filesystem::path csv_path = output_prefix.parent_path() / (output_prefix.stem().string() + "_centerline.csv");
  export_centerline_csv(embedding.centerline, csv_path);

  return {
      {"obj", obj_path.string()},
      {"stl", stl_path.string()},
      {"glb", glb_path.string()},
      {"csv", csv_path.string()},
  };
}

}  // namespace knot3d
