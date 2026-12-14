#pragma once

#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

enum class Shape { plane, cube, cylinder };

struct Item {
  Shape shape;
  glm::mat4 model;
  glm::vec3 color;
  bool checker = false;
};

// A blockout of the arena: floor, pillar ring, lintels and outer wall.
std::vector<Item> scene();
