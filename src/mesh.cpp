#include "mesh.h"

#include <algorithm>
#include <array>
#include <glm/geometric.hpp>
#include <numbers>
#include <ranges>

namespace {

Mesh merge(Mesh a, const Mesh& b) {
  const auto base = static_cast<uint32_t>(a.verts.size());
  a.verts.append_range(b.verts);
  a.idx.append_range(b.idx | std::views::transform([base](uint32_t i) { return i + base; }));
  return a;
}

// A unit square facing `n`; `u` is any direction along the square.
Mesh quad(glm::vec3 n, glm::vec3 u) {
  const glm::vec3 v = glm::cross(n, u);
  const glm::vec3 c = n * 0.5f;
  return {
      {{c - u * 0.5f - v * 0.5f, n, {0, 1}},
       {c + u * 0.5f - v * 0.5f, n, {1, 1}},
       {c + u * 0.5f + v * 0.5f, n, {1, 0}},
       {c - u * 0.5f + v * 0.5f, n, {0, 0}}},
      {0, 1, 2, 0, 2, 3},
  };
}

glm::vec3 around(float a) { return {std::sin(a), 0.0f, std::cos(a)}; }

}  // namespace

Mesh plane() {
  Mesh m = quad({0, 1, 0}, {1, 0, 0});
  for (auto& v : m.verts) v.pos.y = 0.0f;
  return m;
}

Mesh cube() {
  const std::array<std::array<glm::vec3, 2>, 6> faces{{
      {{{1, 0, 0}, {0, 0, -1}}},
      {{{-1, 0, 0}, {0, 0, 1}}},
      {{{0, 1, 0}, {1, 0, 0}}},
      {{{0, -1, 0}, {1, 0, 0}}},
      {{{0, 0, 1}, {1, 0, 0}}},
      {{{0, 0, -1}, {-1, 0, 0}}},
  }};
  return std::ranges::fold_left(faces, Mesh{},
                                [](Mesh m, const auto& f) { return merge(std::move(m), quad(f[0], f[1])); });
}

Mesh cylinder(int sides) {
  const auto n = static_cast<uint32_t>(sides);
  const auto angle = [n](uint32_t i) {
    return 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(n);
  };

  Mesh side;
  for (uint32_t i = 0; i <= n; ++i) {
    const float a = angle(i), u = static_cast<float>(i) / static_cast<float>(n);
    side.verts.push_back({around(a) * 0.5f + glm::vec3{0, -0.5f, 0}, around(a), {u, 1}});
    side.verts.push_back({around(a) * 0.5f + glm::vec3{0, 0.5f, 0}, around(a), {u, 0}});
  }
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t b0 = i * 2, t0 = b0 + 1, b1 = b0 + 2, t1 = b0 + 3;
    side.idx.insert(side.idx.end(), {b0, b1, t1, b0, t1, t0});
  }

  const auto cap = [&](float y) {
    const glm::vec3 normal{0, y > 0 ? 1.0f : -1.0f, 0};
    Mesh m{{{{0, y, 0}, normal, {0.5f, 0.5f}}}, {}};
    for (uint32_t i = 0; i <= n; ++i) {
      const glm::vec3 p = around(angle(i)) * 0.5f;
      m.verts.push_back({p + glm::vec3{0, y, 0}, normal, {p.x + 0.5f, p.z + 0.5f}});
    }
    for (uint32_t i = 1; i <= n; ++i) {
      if (y > 0)
        m.idx.insert(m.idx.end(), {0, i, i + 1});
      else
        m.idx.insert(m.idx.end(), {0, i + 1, i});
    }
    return m;
  };

  return merge(merge(std::move(side), cap(0.5f)), cap(-0.5f));
}
