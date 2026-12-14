#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "input.h"

struct Camera {
  glm::vec3 pos{0.0f, 2.0f, 0.0f};
  float yaw = 0.0f;    // degrees, 0 looks down -z
  float pitch = 0.0f;  // degrees
  float fov = 60.0f;
};

Camera fly(Camera c, const Input& in, float speed, float dt);
glm::vec3 forward(const Camera& c);
glm::mat4 view(const Camera& c);
glm::mat4 proj(const Camera& c, float aspect);
