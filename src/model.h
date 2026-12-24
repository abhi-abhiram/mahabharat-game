#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "image.h"
#include "mesh.h"

// Metallic-roughness PBR, as in glTF. Texture fields index Model::images; -1 means none.
struct Material {
  std::string name;
  glm::vec4 color{1};  // linear
  float metal = 0;
  float rough = 1;
  float tile = 1;      // UV repeat
  int base = -1;
  int normal = -1;
  int mr = -1;         // g: roughness, b: metal
  int ao = -1;         // r: occlusion
};

struct Part {
  uint32_t mesh;
  uint32_t material;
  glm::mat4 at{1};
};

struct Model {
  std::vector<Mesh> meshes;
  std::vector<Material> materials;
  std::vector<Image> images;
  std::vector<Part> parts;
};

struct Bounds {
  glm::vec3 min;
  glm::vec3 max;
};

std::expected<Model, std::string> load_model(const std::filesystem::path& path);

Model place(Model m, const glm::mat4& at);
Bounds bounds(const Model& m);
// Scales a model to `height`, centers it on x/z and stands it on y = 0.
glm::mat4 fit(const Model& m, float height);
