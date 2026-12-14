#include "camera.h"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

namespace {

constexpr glm::vec3 up{0.0f, 1.0f, 0.0f};
constexpr float sensitivity = 0.1f;

}  // namespace

glm::vec3 forward(const Camera& c) {
  const float yaw = glm::radians(c.yaw), pitch = glm::radians(c.pitch);
  return {std::cos(pitch) * std::sin(yaw), std::sin(pitch), -std::cos(pitch) * std::cos(yaw)};
}

Camera fly(Camera c, const Input& in, float speed, float dt) {
  c.yaw += in.mouse.x * sensitivity;
  c.pitch = glm::clamp(c.pitch - in.mouse.y * sensitivity, -89.0f, 89.0f);

  const glm::vec3 f = forward(c);
  const glm::vec3 r = glm::normalize(glm::cross(f, up));
  const glm::vec3 dir = r * in.move.x + up * in.move.y + f * in.move.z;
  const float boost = in.fast ? 4.0f : 1.0f;
  c.pos += dir * speed * boost * dt;
  return c;
}

glm::mat4 view(const Camera& c) { return glm::lookAt(c.pos, c.pos + forward(c), up); }

glm::mat4 proj(const Camera& c, float aspect) {
  return glm::perspective(glm::radians(c.fov), aspect, 0.1f, 2000.0f);
}
