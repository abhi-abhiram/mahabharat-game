#pragma once

// Loads 3D models from glTF files (.glb, .gltf), with their pictures, into plain structs.
// Needs fastgltf, stb_image and GLM. example.cpp shows all of it in use.

#include <cstdint>
#include <expected>
#include <filesystem>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <map>
#include <string>
#include <vector>

namespace assets {

struct Image {
  glm::uvec2 size{0};
  std::vector<uint8_t> rgba;
  bool srgb = false;  // holds colors to look at, not data such as normals
};

struct Vertex {
  glm::vec3 pos{0};
  glm::vec3 normal{0};
  glm::vec2 uv{0};     // v points down the image
  glm::vec3 color{1};  // linear
};

struct Mesh {
  std::vector<Vertex> verts;
  std::vector<uint32_t> idx;                            // three per triangle
  std::map<std::string, std::vector<glm::vec4>> extra;  // the file's own values per vertex; names start with _
};

// The picture fields are places in Model::images; -1 means none.
struct Material {
  std::string name;
  glm::vec4 color{1};  // linear
  float metal = 0, rough = 1;
  int base = -1, normal = -1;
  int mr = -1;  // g: roughness, b: metal
  int ao = -1;  // r: how much light reaches the surface
};

// Draw `mesh` with `material` at `at`.
struct Part {
  uint32_t mesh, material;
  glm::mat4 at{1};
};

struct Model {
  std::vector<Mesh> meshes;
  std::vector<Material> materials;
  std::vector<Image> images;
  std::vector<Part> parts;
};

// The error says which file and why.
std::expected<Model, std::string> load(const std::filesystem::path& path);

// Scales a model to `height`, centers it and stands it on the ground (y = 0).
Model stand(Model m, float height);

}  // namespace assets
