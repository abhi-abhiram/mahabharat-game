#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

// A snapshot of what the player did this frame.
struct Input {
  bool quit = false;
  bool look = false;
  bool fast = false;
  bool toggle_ui = false;
  bool shot = false;
  glm::vec2 mouse{0.0f};
  glm::vec3 move{0.0f};  // x right, y up, z forward; each in [-1, 1]
};

Input poll();
