#pragma once

#include <array>
#include <expected>
#include <string>
#include <vector>

#include "kit/assets/assets.h"
#include "kit/gpu/gpu.h"
#include "state.h"

struct GpuMesh {
  gpu::Own<gpu::Buffer> verts;
  gpu::Own<gpu::Buffer> idx;
  uint32_t count;
};

struct GpuMaterial {
  assets::Material m;
  Surface surface;
  std::array<const gpu::Texture*, 4> maps;  // base, normal, mr, ao
};

struct Item {
  uint32_t version;  // which of the models it belongs to
  uint32_t mesh;
  uint32_t material;
  glm::mat4 at;
};

struct Renderer {
  gpu::Own<gpu::Pipeline> mesh, shadow, sky, bloom, tonemap;
  gpu::Own<gpu::Sampler> repeat, clamp, compare;
  std::vector<gpu::Own<gpu::Texture>> textures;
  std::vector<GpuMesh> meshes;
  std::vector<GpuMaterial> materials;
  std::vector<Item> items;
  gpu::Own<gpu::Texture> shadow_map;
  // Sized to the screen. `color` and `depth` are multisampled; `color` resolves into `hdr`.
  gpu::Own<gpu::Texture> color, depth, hdr, ldr;
  std::vector<gpu::Own<gpu::Texture>> down, up;  // bloom, each half the size of the one before
};

std::expected<Renderer, std::string> renderer(gpu::Card& card, const std::vector<assets::Model>& world);
void render(Renderer& r, gpu::Card& card, const State& s);
