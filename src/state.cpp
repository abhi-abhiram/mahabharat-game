#include "state.h"

#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

Settings worn(const Settings& s) {
  Settings out = s;
  if (!s.carving.on) out.carving = {.on = false, .skin = 0, .gold = 0, .cloth = 0};
  if (!s.paint.on) out.paint = {.on = false, .clay = s.paint.clay, .clean = 0};
  if (!s.shade.on)
    out.shade = {.on = false,
                 .sun = 1,
                 .shadow = 0,
                 .ragged = 1,
                 .glint = 0,
                 .edge = 0.5f,
                 .edge_width = 0.38f,
                 .edge_soft = 0.38f};
  if (!s.finish.on) out.finish = {.on = false, .contrast = 1.2f, .fringe = 0};
  return out;
}

State start() {
  return {.cam = {.pos = {6.0f, 1.7f, 8.0f}, .yaw = -37, .pitch = 7, .fov = 38}, .set = {.look = looks().front()}};
}

State step(State s, const Input& in, float dt) {
  s.cam = fly(s.cam, in, s.speed, dt);
  if (s.turn) {
    const float degrees = 15.0f * dt;
    s.cam.pos = glm::rotate(glm::mat4{1}, glm::radians(-degrees), glm::vec3{0, 1, 0}) * glm::vec4{s.cam.pos, 1};
    s.cam.yaw += degrees;
  }
  if (in.toggle_ui) s.ui = !s.ui;
  return s;
}
