#pragma once

#include <array>
#include <expected>
#include <string>
#include <vector>

#include "model.h"
#include "rhi/rhi.h"
#include "sky.h"
#include "state.h"

struct GpuMesh {
  rhi::Own<rhi::Buffer> verts;
  rhi::Own<rhi::Buffer> idx;
  uint32_t count;
};

struct GpuMaterial {
  Material m;
  std::array<const rhi::Texture*, 4> maps;  // base, normal, mr, ao
};

struct Item {
  uint32_t mesh;
  uint32_t material;
  glm::mat4 at;
};

struct Renderer {
  rhi::Own<rhi::Pipeline> mesh, shadow, sky, tonemap;
  rhi::Own<rhi::Sampler> repeat, clamp, compare;
  std::vector<rhi::Own<rhi::Texture>> textures;
  std::vector<GpuMesh> meshes;
  std::vector<GpuMaterial> materials;
  std::vector<Item> items;
  Sky light;
  rhi::Own<rhi::Texture> env, shadow_map;
  rhi::Own<rhi::Texture> hdr, depth, ldr;  // sized to the screen
};

std::expected<Renderer, std::string> renderer(rhi::Gpu& gpu, const std::vector<Model>& world, Sky sky);
void render(Renderer& r, rhi::Gpu& gpu, const State& s);
