#include "sky.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <ranges>

#include <glm/geometric.hpp>

namespace {

constexpr float pi = std::numbers::pi_v<float>;
constexpr float sun_cutoff = 40.0f;  // radiance above this is treated as the sun

float luminance(glm::vec3 c) { return glm::dot(c, glm::vec3{0.2126f, 0.7152f, 0.0722f}); }

std::array<float, 9> basis(glm::vec3 d) {
  return {0.282095f,
          0.488603f * d.y,
          0.488603f * d.z,
          0.488603f * d.x,
          1.092548f * d.x * d.y,
          1.092548f * d.y * d.z,
          0.315392f * (3.0f * d.z * d.z - 1.0f),
          1.092548f * d.x * d.z,
          0.546274f * (d.x * d.x - d.y * d.y)};
}

// Cosine-lobe convolution per SH band, folded with the 1/pi of a Lambert BRDF.
constexpr std::array<float, 9> band{1.0f, 2.0f / 3, 2.0f / 3, 2.0f / 3, 0.25f, 0.25f, 0.25f, 0.25f, 0.25f};

struct Pixel {
  glm::vec3 dir;
  glm::vec3 color;
  float solid_angle;
};

}  // namespace

glm::vec3 direction(glm::vec2 uv) {
  const float phi = (uv.x - 0.5f) * 2.0f * pi;
  const float theta = uv.y * pi;
  return {std::sin(theta) * std::sin(phi), std::cos(theta), -std::sin(theta) * std::cos(phi)};
}

glm::vec2 equirect(glm::vec3 d) {
  return {std::atan2(d.x, -d.z) / (2.0f * pi) + 0.5f, std::acos(std::clamp(d.y, -1.0f, 1.0f)) / pi};
}

Sky bake(const HdrImage& hdri) {
  const glm::uvec2 size = hdri.size;
  const auto pixel = [&](size_t i) {
    const glm::vec2 uv{(static_cast<float>(i % size.x) + 0.5f) / size.x, (static_cast<float>(i / size.x) + 0.5f) / size.y};
    const float theta = uv.y * pi;
    const float solid_angle = (2.0f * pi / size.x) * (pi / size.y) * std::sin(theta);
    return Pixel{direction(uv), hdri.rgb[i], solid_angle};
  };
  const auto pixels = std::views::iota(size_t{0}, hdri.rgb.size()) | std::views::transform(pixel);

  const auto clamp = [](glm::vec3 c) {
    const float l = luminance(c);
    return l > sun_cutoff ? c * (sun_cutoff / l) : c;
  };

  Sky sky;
  sky.env = {size, hdri.rgb | std::views::transform(clamp) | std::ranges::to<std::vector>()};

  glm::vec3 sun_dir{0};
  for (const Pixel& p : pixels) {
    const glm::vec3 excess = p.color - clamp(p.color);
    sky.sun_color += excess * p.solid_angle;
    sun_dir += p.dir * luminance(excess) * p.solid_angle;

    const glm::vec3 kept = clamp(p.color) * p.solid_angle;
    const auto y = basis(p.dir);
    for (size_t k = 0; k < 9; ++k) sky.sh[k] += kept * y[k] * band[k];
  }
  if (glm::length(sun_dir) > 0) sky.sun = glm::normalize(sun_dir);
  return sky;
}
