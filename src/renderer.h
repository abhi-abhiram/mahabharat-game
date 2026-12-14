#pragma once

#include <expected>
#include <span>
#include <string>
#include <vector>

#include "rhi/rhi.h"
#include "scene.h"
#include "state.h"

struct GpuMesh {
  rhi::Own<rhi::Buffer> verts;
  rhi::Own<rhi::Buffer> idx;
  uint32_t count;
};

struct Renderer {
  rhi::Own<rhi::Pipeline> pipe;
  std::vector<GpuMesh> meshes;  // indexed by Shape
  rhi::Own<rhi::Texture> color;
  rhi::Own<rhi::Texture> depth;
};

std::expected<Renderer, std::string> renderer(rhi::Gpu& gpu);
void render(Renderer& r, rhi::Gpu& gpu, const State& s, std::span<const Item> items);
