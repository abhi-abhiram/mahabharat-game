#include "shadow.h"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace {

constexpr float near = 0.1f;
constexpr float far = 160.0f;
constexpr float blend = 0.8f;      // 0: even splits, 1: logarithmic splits
constexpr float backstop = 80.0f;  // catches casters behind the slice, like tall walls

float split(int i) {
  const float t = static_cast<float>(i) / cascade_count;
  return glm::mix(near + (far - near) * t, near * std::pow(far / near, t), blend);
}

struct Slice {
  glm::mat4 view_proj;
  float radius;
};

Slice fit(const Camera& cam, float aspect, glm::vec3 sun, float from, float to) {
  const glm::vec3 f = forward(cam);
  const glm::vec3 r = glm::normalize(glm::cross(f, glm::vec3{0, 1, 0}));
  const glm::vec3 u = glm::cross(r, f);
  const float tan_half = std::tan(glm::radians(cam.fov) * 0.5f);

  std::array<glm::vec3, 8> corners;
  for (int i = 0; i < 8; ++i) {
    const float d = i < 4 ? from : to;
    const float h = d * tan_half, w = h * aspect;
    corners[i] = cam.pos + f * d + r * (i & 1 ? w : -w) + u * (i & 2 ? h : -h);
  }

  glm::vec3 center{0};
  for (const auto& c : corners) center += c / 8.0f;
  float radius = 0;
  for (const auto& c : corners) radius = std::max(radius, glm::distance(c, center));
  radius = std::ceil(radius);

  const glm::vec3 up = std::abs(sun.y) > 0.99f ? glm::vec3{0, 0, 1} : glm::vec3{0, 1, 0};
  const glm::mat4 view = glm::lookAt(center + sun * (radius + backstop), center, up);
  glm::mat4 proj = glm::ortho(-radius, radius, -radius, radius, 0.1f, 2.0f * radius + backstop);

  // Snap to whole texels so shadows don't shimmer as the camera moves.
  const glm::vec4 origin = proj * view * glm::vec4{0, 0, 0, 1} * (shadow_size * 0.5f);
  const glm::vec2 offset = (glm::round(glm::vec2{origin}) - glm::vec2{origin}) * (2.0f / shadow_size);
  proj[3][0] += offset.x;
  proj[3][1] += offset.y;
  return {proj * view, radius};
}

}  // namespace

Cascades cascades(const Camera& cam, float aspect, glm::vec3 sun) {
  Cascades c{};
  for (int i = 0; i < cascade_count; ++i) {
    const Slice s = fit(cam, aspect, sun, split(i), split(i + 1));
    c.view_proj[i] = s.view_proj;
    c.ends[i] = split(i + 1);
    c.texel[i] = 2.0f * s.radius / shadow_size;
  }
  return c;
}
