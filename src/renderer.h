#pragma once

#include <array>
#include <expected>
#include <string>
#include <vector>

#include "kit/assets/assets.h"
#include "rhi/rhi.h"
#include "state.h"

struct GpuMesh {
  rhi::Own<rhi::Buffer> verts;
  rhi::Own<rhi::Buffer> idx;
  uint32_t count;
};

struct GpuMaterial {
  assets::Material m;
  Surface surface;
  std::array<const rhi::Texture*, 4> maps;  // base, normal, mr, ao
};

struct Item {
  uint32_t version;  // which of the models it belongs to
  uint32_t mesh;
  uint32_t material;
  glm::mat4 at;
};

struct Renderer {
  rhi::Own<rhi::Pipeline> mesh, shadow, sky, bloom, tonemap;
  rhi::Own<rhi::Sampler> repeat, clamp, compare;
  std::vector<rhi::Own<rhi::Texture>> textures;
  std::vector<GpuMesh> meshes;
  std::vector<GpuMaterial> materials;
  std::vector<Item> items;
  rhi::Own<rhi::Texture> shadow_map;
  // Sized to the screen. `color` and `depth` are multisampled; `color` resolves into `hdr`.
  rhi::Own<rhi::Texture> color, depth, hdr, ldr;
  std::vector<rhi::Own<rhi::Texture>> down, up;  // bloom, each half the size of the one before
};

std::expected<Renderer, std::string> renderer(rhi::Gpu& gpu, const std::vector<assets::Model>& world);
void render(Renderer& r, rhi::Gpu& gpu, const State& s);
