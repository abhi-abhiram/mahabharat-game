#pragma once

#include <glm/vec3.hpp>
#include <span>

// A lighting mood. Colors are linear; lights are irradiance, fills and backdrop are radiance.
struct Look {
  const char* name;
  float sun_yaw;    // degrees
  float sun_pitch;  // degrees above the horizon
  glm::vec3 sun;
  glm::vec3 rim;                             // edge light from behind the subject, follows the camera
  glm::vec3 sky;                             // fill from above
  glm::vec3 ground;                          // fill from below
  glm::vec3 back_high, back_glow, back_low;  // backdrop, top to bottom
};

std::span<const Look> looks();
glm::vec3 sun(const Look& l);
// `forward` is the camera's. Points towards the rim light, on the side the sun leaves dark.
glm::vec3 rim(const Look& l, glm::vec3 forward);
