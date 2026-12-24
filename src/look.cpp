#include "look.h"

#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace {

glm::vec3 srgb(float r, float g, float b, float power = 1) {
  return glm::pow(glm::vec3{r, g, b}, glm::vec3{2.2f}) * power;
}

}  // namespace

std::span<const Look> looks() {
  static const std::array<Look, 4> all{{
      {.name = "Golden dusk",
       .sun_yaw = 58,
       .sun_pitch = 40,
       .sun = srgb(1, .85f, .62f, 12),
       .rim = srgb(.30f, .85f, .95f, 7),
       .sky = srgb(.44f, .45f, .66f),
       .ground = srgb(.46f, .27f, .30f),
       .back_high = srgb(.17f, .15f, .24f),
       .back_glow = srgb(.50f, .35f, .27f),
       .back_low = srgb(.15f, .11f, .14f)},
      {.name = "Storm teal",
       .sun_yaw = 48,
       .sun_pitch = 48,
       .sun = srgb(.90f, .96f, 1, 9),
       .rim = srgb(1, .62f, .25f, 8),
       .sky = srgb(.32f, .50f, .58f),
       .ground = srgb(.26f, .28f, .40f),
       .back_high = srgb(.08f, .14f, .18f),
       .back_glow = srgb(.23f, .35f, .38f),
       .back_low = srgb(.06f, .10f, .13f)},
      {.name = "Crimson night",
       .sun_yaw = 60,
       .sun_pitch = 32,
       .sun = srgb(1, .74f, .50f, 11),
       .rim = srgb(1, .22f, .24f, 10),
       .sky = srgb(.34f, .32f, .58f),
       .ground = srgb(.42f, .18f, .22f),
       .back_high = srgb(.10f, .07f, .13f),
       .back_glow = srgb(.34f, .13f, .14f),
       .back_low = srgb(.10f, .05f, .08f)},
      // The lights of the Blender previews (tools/arcane/show.py), for comparing the two.
      {.name = "Studio",
       .sun_yaw = 45,
       .sun_pitch = 39,
       .sun = {4.2f, 3.5f, 2.5f},
       .rim = {.8f, 1.95f, 2.2f},
       .sky = {.18f, .216f, .30f},
       .ground = {.18f, .216f, .30f},
       .back_high = {.18f, .216f, .30f},
       .back_glow = {.18f, .216f, .30f},
       .back_low = {.18f, .216f, .30f}},
  }};
  return all;
}

glm::vec3 sun(const Look& l) {
  const float yaw = glm::radians(l.sun_yaw), pitch = glm::radians(l.sun_pitch);
  return {std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)};
}

glm::vec3 rim(const Look& l, glm::vec3 forward) {
  const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3{0, 1, 0}));
  const float side = -glm::clamp(glm::dot(sun(l), right) * 2.0f, -1.0f, 1.0f);
  return glm::normalize(right * side * 0.8f + glm::vec3{0, 0.45f, 0} + forward * 0.75f);
}
