#pragma once

#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

struct Vertex {
  glm::vec3 pos;
  glm::vec3 normal;
  glm::vec2 uv;  // glTF convention: v points down the image
};

struct Mesh {
  std::vector<Vertex> verts;
  std::vector<uint32_t> idx;
};

// Unit-sized shapes centered at the origin. Front faces wind counter-clockwise.
Mesh plane();
Mesh cube();
Mesh cylinder(int sides);
