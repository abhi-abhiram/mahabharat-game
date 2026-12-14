#pragma once

#include <array>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "image.h"

// Lighting baked from an HDRI. The sun is cut out of the image and returned as a directional
// light, so shadows and the visible sky agree.
struct Sky {
  HdrImage env;                   // the sky with the sun clamped away
  glm::vec3 sun{0, 1, 0};         // direction towards the sun
  glm::vec3 sun_color{0};         // irradiance the sun adds
  std::array<glm::vec3, 9> sh{};  // diffuse irradiance as spherical harmonics, divided by pi
};

Sky bake(const HdrImage& hdri);

glm::vec3 direction(glm::vec2 uv);
glm::vec2 equirect(glm::vec3 dir);
