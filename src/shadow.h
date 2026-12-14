#pragma once

#include <array>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "camera.h"

constexpr int cascade_count = 3;
constexpr unsigned shadow_size = 2048;

struct Cascades {
  std::array<glm::mat4, cascade_count> view_proj;
  glm::vec3 ends;   // view depth where each cascade ends
  glm::vec3 texel;  // world size of one shadow texel per cascade
};

// Splits the view into slices and fits a stable, texel-snapped sun frustum around each.
Cascades cascades(const Camera& cam, float aspect, glm::vec3 sun);
