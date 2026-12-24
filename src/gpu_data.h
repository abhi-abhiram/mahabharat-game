#pragma once

// Everything the C++ code sends to the shaders. Each struct has a twin of the same name in shaders/, with the same
// members in the same order. `./check layout` compares the two.

#include <array>
#include <cstdint>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include "kit/gpu/gpu.h"
#include "shadow.h"
#include "state.h"

struct Vertex {
  glm::vec3 pos;
  glm::vec3 normal;
  glm::vec2 uv;
  glm::vec3 color;
  // For tuning the model live; see tools/arcane/live.py.
  glm::vec3 old;   // the first paint
  glm::vec4 soft;  // xyz: normal without the carving, w: how far the carving stands off the smooth shape
  glm::vec4 form;  // x: relief, y: occlusion, z: gold line work, w: green cloth
};

// The members of Vertex, in order.
constexpr std::array vertex_layout{gpu::Attr::vec3, gpu::Attr::vec3, gpu::Attr::vec2, gpu::Attr::vec3,
                                   gpu::Attr::vec3, gpu::Attr::vec4, gpu::Attr::vec4};

// `slot` is the shader's binding number.
struct MeshVs {
  static constexpr auto stage = gpu::Stage::vertex;
  static constexpr uint32_t slot = 0;
  glm::mat4 view_proj;
  glm::mat4 model;
  glm::mat4 normal;
  glm::vec4 carve;  // x: depth of the carving
};

struct ShadowVs {
  static constexpr auto stage = gpu::Stage::vertex;
  static constexpr uint32_t slot = 0;
  glm::mat4 view_proj;
  glm::mat4 model;
  glm::vec4 carve;
};

struct LightFs {
  static constexpr auto stage = gpu::Stage::fragment;
  static constexpr uint32_t slot = 0;
  std::array<glm::mat4, cascade_count> cascades;
  glm::vec4 splits;
  glm::vec4 texel;
  glm::vec4 sun;
  glm::vec4 sun_color;
  glm::vec4 rim;
  glm::vec4 rim_color;
  glm::vec4 sky;
  glm::vec4 ground;
  glm::vec4 eye;
  glm::vec4 forward;
};

struct MaterialFs {
  static constexpr auto stage = gpu::Stage::fragment;
  static constexpr uint32_t slot = 1;
  glm::vec4 color;
  glm::vec4 pbr;
};

struct KnobsFs {
  static constexpr auto stage = gpu::Stage::fragment;
  static constexpr uint32_t slot = 2;
  glm::vec4 steps;                              // tones, ragged, clay, clean
  glm::vec4 glints;                             // glint, glint size, edge start, edge end
  glm::vec4 relief;                             // creases, ridges, corners, edge strength
  std::array<glm::vec4, surface_count> tints;   // rgb, richness
  std::array<glm::vec4, surface_count> shines;  // x: shine
};

struct SkyFs {
  static constexpr auto stage = gpu::Stage::fragment;
  static constexpr uint32_t slot = 0;
  glm::mat4 inv_view_proj;
  glm::vec4 eye;
  glm::vec4 high;
  glm::vec4 glow;
  glm::vec4 low;
};

struct BloomFs {
  static constexpr auto stage = gpu::Stage::fragment;
  static constexpr uint32_t slot = 0;
  glm::vec4 params;
};

struct ToneFs {
  static constexpr auto stage = gpu::Stage::fragment;
  static constexpr uint32_t slot = 0;
  glm::vec4 params;
  glm::vec4 lens;
};
