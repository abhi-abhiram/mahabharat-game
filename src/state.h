#pragma once

#include <glm/vec3.hpp>

#include "camera.h"
#include "input.h"

struct Settings {
  float speed = 12.0f;
  float sun_yaw = 35.0f;    // degrees
  float sun_pitch = 40.0f;  // degrees above the horizon
  float sun_power = 1.0f;
  float sky_power = 1.0f;
  float exposure = 0.0f;    // stops (EV)
  bool cascades = false;    // tint each shadow cascade
  bool ui = true;
};

struct State {
  Camera cam;
  Settings set;
};

State start(glm::vec3 sun);
State step(State s, const Input& in, float dt);
glm::vec3 sun(const Settings& s);

// Draws the debug panel and returns the settings the user picked.
Settings panel(Settings s, const Camera& cam);
