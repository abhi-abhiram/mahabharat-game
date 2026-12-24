#pragma once

#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <vector>

struct Vertex {
  glm::vec3 pos;
  glm::vec3 normal;
  glm::vec2 uv;  // glTF convention: v points down the image
  glm::vec3 color{1};
  // For tuning the model live; see tools/arcane/live.py.
  glm::vec3 old{1};            // the first paint
  glm::vec4 soft{0};           // xyz: normal without the carving, w: how far the carving stands off the smooth shape
  glm::vec4 form{0, 1, 0, 0};  // x: relief, y: occlusion, z: gold line work, w: green cloth
};

struct Mesh {
  std::vector<Vertex> verts;
  std::vector<uint32_t> idx;
};

// Unit-sized shapes centered at the origin. Front faces wind counter-clockwise.
Mesh plane();
Mesh cube();
Mesh cylinder(int sides);
