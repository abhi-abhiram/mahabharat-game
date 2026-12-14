#include "scene.h"

#include <numbers>
#include <ranges>

#include <glm/exponential.hpp>
#include <glm/ext/matrix_transform.hpp>

namespace {

enum Shape : uint32_t { plane_mesh, cube_mesh, cylinder_mesh };
enum Mat : uint32_t { sand, stone, wall, red };

// Authored like CSS colors (sRGB), stored linear.
glm::vec4 srgb(float r, float g, float b) { return {glm::pow(glm::vec3{r, g, b}, glm::vec3{2.2f}), 1}; }

// `pos` is the center of the shape's base.
Part put(uint32_t mesh, uint32_t mat, glm::vec3 pos, glm::vec3 size, float yaw) {
  const glm::vec3 center = mesh == plane_mesh ? pos : pos + glm::vec3{0, size.y * 0.5f, 0};
  return {mesh, mat, glm::scale(glm::rotate(glm::translate(glm::mat4{1}, center), yaw, {0, 1, 0}), size)};
}

glm::vec3 on_circle(float radius, float a) { return {std::sin(a) * radius, 0, std::cos(a) * radius}; }

template <class F>
std::vector<Part> ring(int count, F make) {
  const float step = 2.0f * std::numbers::pi_v<float> / count;
  return std::views::iota(0, count) | std::views::transform([&](int i) { return make(i * step, step); }) |
         std::ranges::to<std::vector>();
}

constexpr float pillar_radius = 38.0f;
constexpr float pillar_height = 14.0f;
constexpr float wall_radius = 46.0f;
constexpr float dais_height = 0.6f;

}  // namespace

Model arena(std::vector<Image> floor) {
  Model m;
  m.meshes = {plane(), cube(), cylinder(48)};
  m.images = std::move(floor);
  if (!m.images.empty()) m.images[0].srgb = true;

  const bool textured = m.images.size() == 3;
  m.materials = {
      {.color = textured ? glm::vec4{1} : srgb(0.76f, 0.62f, 0.42f), .rough = 1, .tile = 150,
       .base = textured ? 0 : -1, .normal = textured ? 1 : -1, .mr = textured ? 2 : -1, .ao = textured ? 2 : -1},
      {.color = srgb(0.74f, 0.68f, 0.58f), .rough = 0.8f},
      {.color = srgb(0.62f, 0.52f, 0.42f), .rough = 0.9f},
      {.color = srgb(0.55f, 0.12f, 0.08f), .rough = 0.5f},
  };

  const auto pillars = ring(24, [](float a, float) {
    return put(cylinder_mesh, stone, on_circle(pillar_radius, a), {2.2f, pillar_height, 2.2f}, a);
  });

  const auto lintels = ring(24, [](float a, float step) {
    const float mid = a + step * 0.5f;
    const float chord = 2.0f * pillar_radius * std::sin(step * 0.5f);
    const glm::vec3 pos = on_circle(pillar_radius * std::cos(step * 0.5f), mid) + glm::vec3{0, pillar_height, 0};
    return put(cube_mesh, stone, pos, {chord + 1.0f, 1.4f, 2.6f}, mid);
  });

  const auto walls = ring(48, [](float a, float step) {
    const float chord = 2.0f * wall_radius * std::sin(step * 0.5f);
    return put(cube_mesh, wall, on_circle(wall_radius, a), {chord + 0.2f, 10.0f, 3.0f}, a);
  });

  m.parts = {
      put(plane_mesh, sand, {0, 0, 0}, {600, 1, 600}, 0),
      put(cylinder_mesh, red, {0, 0, 0}, {9, dais_height, 9}, 0),
  };
  for (const auto& part : {pillars, lintels, walls}) m.parts.append_range(part);
  return m;
}

std::expected<std::vector<Model>, std::string> world(const std::filesystem::path& assets) {
  const auto sand_dir = assets / "textures" / "coast_sand_01";
  std::vector<Image> floor;
  for (const char* name : {"diff.jpg", "nor_gl.jpg", "arm.jpg"}) {
    auto img = load_image(sand_dir / name);
    if (!img) return std::unexpected(img.error());
    floor.push_back(std::move(*img));
  }

  auto elephant = load_model(assets / "models" / "carved_wooden_elephant" / "carved_wooden_elephant_2k.gltf");
  if (!elephant) return std::unexpected(elephant.error());
  auto pot = load_model(assets / "models" / "brass_pot_01" / "brass_pot_01_2k.gltf");
  if (!pot) return std::unexpected(pot.error());

  const auto at = [](glm::vec3 pos, float yaw) { return glm::rotate(glm::translate(glm::mat4{1}, pos), yaw, {0, 1, 0}); };

  std::vector<Model> out;
  out.push_back(arena(std::move(floor)));
  out.push_back(place(*elephant, at({0, dais_height, 0}, 0.4f) * fit(*elephant, 4.5f)));
  out.push_back(place(*pot, at({-6.5f, 0, 2}, 0) * fit(*pot, 1.2f)));
  out.push_back(place(*pot, at({6.5f, 0, 2}, 1.3f) * fit(*pot, 1.2f)));
  return out;
}
