#pragma once

#include <SDL3/SDL_gpu.h>

#include "rhi/rhi.h"

namespace rhi {

struct Gpu {
  SDL_GPUDevice* dev;
  SDL_Window* window;
  SDL_GPUTextureFormat screen;
  SDL_GPUTextureFormat depth;
};

struct Buffer {
  SDL_GPUDevice* dev;
  SDL_GPUBuffer* buf;
};

struct Texture {
  SDL_GPUDevice* dev;
  SDL_GPUTexture* tex;
  SDL_GPUTextureFormat format;
  glm::uvec2 size;
  uint32_t mips;
};

struct Sampler {
  SDL_GPUDevice* dev;
  SDL_GPUSampler* smp;
};

struct Pipeline {
  SDL_GPUDevice* dev;
  SDL_GPUGraphicsPipeline* pipe;
};

struct Frame {
  SDL_GPUCommandBuffer* cmd;
  SDL_GPUTexture* screen;
  glm::uvec2 size;
};

struct Pass {
  SDL_GPURenderPass* pass;
};

}  // namespace rhi
