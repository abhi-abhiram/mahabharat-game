#pragma once

#include <array>

#include "camera.h"
#include "input.h"
#include "look.h"

// What a part of the elephant is made of. Each can be tinted on its own.
enum Surface { skin, gold, red_cloth, green_cloth, tusks, gems, eyes, surface_count };

struct Carving {
  bool on = true;
  float skin = 1, gold = 1, cloth = 1;  // depth; 0: ironed smooth, 1: as sculpted
  float creases = 0;                    // darkens grooves
  float ridges = 0;                     // brightens raised edges
  float corners = 0;                    // soft shade where surfaces meet
};

struct Tint {
  glm::vec3 color{1};
  float bright = 1, rich = 1, shine = 1;
};

struct Paint {
  bool on = true;
  bool clay = false;  // plain grey, to judge the shape alone
  float clean = 1;    // 0: the first, weathered paint
  std::array<Tint, surface_count> tints;
};

struct Shade {
  bool on = true;
  float sun = 1.2f;
  float shadow = 0.55f;  // how dark the shaded side is
  float bands = 0.8f;    // 0: smooth light, 1: hard painted steps
  float tones = 3;       // number of steps
  float ragged = 0;      // how much the borders of the steps wobble
  float glint = 1, glint_size = 1;
  float edge = 1, edge_width = 0.3f, edge_soft = 0.16f;
};

struct Finish {
  bool on = true;
  float exposure = 0.25f;  // stops (EV)
  float contrast = 1.3f;
  float saturation = 1.3f;
  float glow = 0.12f;
  float fringe = 1;
  float corners = 0.2f;   // darkens the corners of the picture
  float backdrop = 1;
};

struct Settings {
  Look look;
  Carving carving;
  Paint paint;
  Shade shade;
  Finish finish;
};

// The settings as drawn: sections that are switched off fall back to how the elephant looked before.
Settings worn(const Settings& s);

struct State {
  Camera cam;
  Settings set;
  int slot = 1;         // which saved version is being edited
  float speed = 5.0f;
  bool turn = false;    // circle around the elephant
  bool before = false;  // show the earlier version
  bool cascades = false;  // tint each shadow cascade
  bool ui = true;
};

State start();
State step(State s, const Input& in, float dt);
