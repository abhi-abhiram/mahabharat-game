#include "scene.h"

#include <numbers>
#include <ranges>

#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

namespace {

constexpr glm::vec3 sand{0.62f, 0.48f, 0.30f};
constexpr glm::vec3 stone{0.58f, 0.52f, 0.44f};
constexpr glm::vec3 wall{0.46f, 0.38f, 0.30f};
constexpr glm::vec3 gold{0.85f, 0.60f, 0.20f};
constexpr glm::vec3 red{0.55f, 0.12f, 0.08f};

// `pos` is the center of the shape's base.
Item place(Shape shape, glm::vec3 pos, glm::vec3 size, float yaw, glm::vec3 color) {
  const glm::vec3 center = shape == Shape::plane ? pos : pos + glm::vec3{0, size.y * 0.5f, 0};
  const glm::mat4 model = glm::scale(glm::rotate(glm::translate(glm::mat4{1}, center), yaw, {0, 1, 0}), size);
  return {shape, model, color};
}

glm::vec3 on_circle(float radius, float a) { return {std::sin(a) * radius, 0, std::cos(a) * radius}; }

template <class F>
std::vector<Item> ring(int count, F make) {
  const float step = 2.0f * std::numbers::pi_v<float> / count;
  return std::views::iota(0, count) | std::views::transform([&](int i) { return make(i * step, step); }) |
         std::ranges::to<std::vector>();
}

constexpr float pillar_radius = 38.0f;
constexpr float pillar_height = 14.0f;
constexpr float wall_radius = 46.0f;

}  // namespace

std::vector<Item> scene() {
  Item ground = place(Shape::plane, {0, 0, 0}, {600, 1, 600}, 0, sand);
  ground.checker = true;

  const auto pillars = ring(24, [](float a, float) {
    return place(Shape::cylinder, on_circle(pillar_radius, a), {2.2f, pillar_height, 2.2f}, a, stone);
  });

  const auto lintels = ring(24, [](float a, float step) {
    const float mid = a + step * 0.5f;
    const float chord = 2.0f * pillar_radius * std::sin(step * 0.5f);
    const glm::vec3 pos = on_circle(pillar_radius * std::cos(step * 0.5f), mid) + glm::vec3{0, pillar_height, 0};
    return place(Shape::cube, pos, {chord + 1.0f, 1.4f, 2.6f}, mid, stone);
  });

  const auto walls = ring(48, [](float a, float step) {
    const float chord = 2.0f * wall_radius * std::sin(step * 0.5f);
    return place(Shape::cube, on_circle(wall_radius, a), {chord + 0.2f, 10.0f, 3.0f}, a, wall);
  });

  const std::vector<Item> center{
      place(Shape::cylinder, {0, 0, 0}, {8, 0.6f, 8}, 0, red),
      place(Shape::cube, {0, 0.6f, 0}, {1.5f, 1.5f, 1.5f}, 0.6f, gold),
      place(Shape::cylinder, {6, 0, -4}, {1, 3, 1}, 0, stone),
  };

  std::vector<Item> all{ground};
  for (const auto& part : {pillars, lintels, walls, center}) all.append_range(part);
  return all;
}
