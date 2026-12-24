#include <SDL3/SDL.h>

#include <algorithm>
#include <bit>
#include <cstring>
#include <functional>

#include "rhi/sdlgpu/types.h"

namespace rhi {

void Free::operator()(Gpu* g) const {
  SDL_WaitForGPUIdle(g->dev);
  SDL_ReleaseWindowFromGPUDevice(g->dev, g->window);
  SDL_DestroyGPUDevice(g->dev);
  delete g;
}

void Free::operator()(Buffer* b) const {
  SDL_ReleaseGPUBuffer(b->dev, b->buf);
  delete b;
}

void Free::operator()(Texture* t) const {
  SDL_ReleaseGPUTexture(t->dev, t->tex);
  delete t;
}

void Free::operator()(Sampler* s) const {
  SDL_ReleaseGPUSampler(s->dev, s->smp);
  delete s;
}

void Free::operator()(Pipeline* p) const {
  SDL_ReleaseGPUGraphicsPipeline(p->dev, p->pipe);
  delete p;
}

// A frame dropped without submit() still has to reach the GPU, or the swapchain stalls.
void Free::operator()(Frame* f) const {
  SDL_SubmitGPUCommandBuffer(f->cmd);
  delete f;
}

void Free::operator()(Pass* p) const {
  SDL_EndGPURenderPass(p->pass);
  delete p;
}

namespace {

std::string error(const std::string& what) { return what + ": " + SDL_GetError(); }

SDL_GPUTextureFormat depth_format(SDL_GPUDevice* dev) {
  constexpr auto use = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
  return SDL_GPUTextureSupportsFormat(dev, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTURETYPE_2D, use)
             ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT
             : SDL_GPU_TEXTUREFORMAT_D24_UNORM;
}

SDL_GPUTextureFormat format(const Gpu& g, Format f) {
  switch (f) {
    case Format::screen:
      return g.screen;
    case Format::rgba8:
      return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    case Format::srgb8:
      return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
    case Format::rgba16f:
      return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case Format::depth:
      return g.depth;
  }
  return SDL_GPU_TEXTUREFORMAT_INVALID;
}

uint32_t pixel_bytes(SDL_GPUTextureFormat f) { return f == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT ? 8 : 4; }

SDL_GPUVertexElementFormat element(Attr a) {
  switch (a) {
    case Attr::vec2:
      return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    case Attr::vec3:
      return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    case Attr::vec4:
      return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
  }
  return SDL_GPU_VERTEXELEMENTFORMAT_INVALID;
}

uint32_t bytes(Attr a) {
  switch (a) {
    case Attr::vec2:
      return 8;
    case Attr::vec3:
      return 12;
    case Attr::vec4:
      return 16;
  }
  return 0;
}

SDL_GPUSampleCount samples(int n) { return n == 4 ? SDL_GPU_SAMPLECOUNT_4 : SDL_GPU_SAMPLECOUNT_1; }

using Shader = std::unique_ptr<SDL_GPUShader, std::function<void(SDL_GPUShader*)>>;

std::expected<Shader, std::string> shader(SDL_GPUDevice* dev, const std::string& name, Stage stage, int uniforms,
                                          int samplers) {
  const char* entry = stage == Stage::vertex ? "vs" : "fs";
  const std::string path = std::string(SDL_GetBasePath()) + "shaders/" + name + "." + entry + ".spv";

  size_t size = 0;
  void* code = SDL_LoadFile(path.c_str(), &size);
  if (!code) return std::unexpected(error("load " + path));

  SDL_GPUShaderCreateInfo info{};
  info.code = static_cast<const Uint8*>(code);
  info.code_size = size;
  info.entrypoint = entry;
  info.format = SDL_GPU_SHADERFORMAT_SPIRV;
  info.stage = stage == Stage::vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
  info.num_uniform_buffers = uniforms;
  info.num_samplers = samplers;

  SDL_GPUShader* s = SDL_CreateGPUShader(dev, &info);
  SDL_free(code);
  if (!s) return std::unexpected(error("shader " + path));
  return Shader(s, [dev](SDL_GPUShader* p) { SDL_ReleaseGPUShader(dev, p); });
}

}  // namespace

std::expected<Own<Gpu>, std::string> gpu(SDL_Window* window) {
#ifdef NDEBUG
  constexpr bool debug = false;
#else
  constexpr bool debug = true;
#endif
  SDL_GPUDevice* dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, debug, nullptr);
  if (!dev) return std::unexpected(error("create gpu"));

  if (!SDL_ClaimWindowForGPUDevice(dev, window)) {
    SDL_DestroyGPUDevice(dev);
    return std::unexpected(error("claim window"));
  }
  return Own<Gpu>(new Gpu{dev, window, SDL_GetGPUSwapchainTextureFormat(dev, window), depth_format(dev)});
}

void wait(Gpu& g) { SDL_WaitForGPUIdle(g.dev); }

Own<Buffer> buffer(Gpu& g, Use use, std::span<const std::byte> data) {
  const auto size = static_cast<Uint32>(data.size());

  SDL_GPUBufferCreateInfo info{};
  info.usage = use == Use::vertex ? SDL_GPU_BUFFERUSAGE_VERTEX : SDL_GPU_BUFFERUSAGE_INDEX;
  info.size = size;
  SDL_GPUBuffer* buf = SDL_CreateGPUBuffer(g.dev, &info);

  SDL_GPUTransferBufferCreateInfo tinfo{};
  tinfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
  tinfo.size = size;
  SDL_GPUTransferBuffer* staging = SDL_CreateGPUTransferBuffer(g.dev, &tinfo);
  std::memcpy(SDL_MapGPUTransferBuffer(g.dev, staging, false), data.data(), size);
  SDL_UnmapGPUTransferBuffer(g.dev, staging);

  SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g.dev);
  SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
  SDL_GPUTransferBufferLocation src{staging, 0};
  SDL_GPUBufferRegion dst{buf, 0, size};
  SDL_UploadToGPUBuffer(copy, &src, &dst, false);
  SDL_EndGPUCopyPass(copy);
  SDL_SubmitGPUCommandBuffer(cmd);
  SDL_ReleaseGPUTransferBuffer(g.dev, staging);

  return Own<Buffer>(new Buffer{g.dev, buf});
}

Own<Texture> texture(Gpu& g, const TextureDesc& d) {
  const bool depth = d.format == Format::depth;
  // SDL halves each side per mip without clamping to 1, so stop when the short side reaches 1.
  const uint32_t mips = d.mips ? std::bit_width(std::min(d.size.x, d.size.y)) : 1;

  SDL_GPUTextureCreateInfo info{};
  info.type = d.layers > 1 ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_2D;
  info.format = format(g, d.format);
  info.usage = (d.samples > 1 ? 0 : SDL_GPU_TEXTUREUSAGE_SAMPLER) |
               (depth ? SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET : SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
  info.width = d.size.x;
  info.height = d.size.y;
  info.layer_count_or_depth = d.layers;
  info.num_levels = mips;
  info.sample_count = samples(d.samples);

  SDL_GPUTexture* tex = SDL_CreateGPUTexture(g.dev, &info);
  if (!tex) SDL_Log("create texture: %s", SDL_GetError());
  return Own<Texture>(new Texture{g.dev, tex, info.format, d.size, mips});
}

void upload(Gpu& g, Texture& t, std::span<const std::byte> pixels) {
  const auto size =
      static_cast<Uint32>(std::min<size_t>(pixels.size(), size_t{t.size.x} * t.size.y * pixel_bytes(t.format)));

  SDL_GPUTransferBufferCreateInfo tinfo{};
  tinfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
  tinfo.size = size;
  SDL_GPUTransferBuffer* staging = SDL_CreateGPUTransferBuffer(g.dev, &tinfo);
  std::memcpy(SDL_MapGPUTransferBuffer(g.dev, staging, false), pixels.data(), size);
  SDL_UnmapGPUTransferBuffer(g.dev, staging);

  SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g.dev);
  SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
  SDL_GPUTextureTransferInfo src{};
  src.transfer_buffer = staging;
  SDL_GPUTextureRegion dst{};
  dst.texture = t.tex;
  dst.w = t.size.x;
  dst.h = t.size.y;
  dst.d = 1;
  SDL_UploadToGPUTexture(copy, &src, &dst, false);
  SDL_EndGPUCopyPass(copy);
  if (t.mips > 1) SDL_GenerateMipmapsForGPUTexture(cmd, t.tex);
  SDL_SubmitGPUCommandBuffer(cmd);
  SDL_ReleaseGPUTransferBuffer(g.dev, staging);
}

glm::uvec2 size(const Texture& t) { return t.size; }
uint32_t mips(const Texture& t) { return t.mips; }

Own<Sampler> sampler(Gpu& g, const SamplerDesc& d) {
  const auto filter = d.filter == Filter::linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
  const auto wrap =
      d.wrap == Wrap::repeat ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;

  SDL_GPUSamplerCreateInfo info{};
  info.min_filter = filter;
  info.mag_filter = filter;
  info.mipmap_mode = d.filter == Filter::linear ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
  info.address_mode_u = wrap;
  info.address_mode_v = wrap;
  info.address_mode_w = wrap;
  info.max_lod = 1000.0f;
  info.enable_anisotropy = d.aniso > 1.0f;
  info.max_anisotropy = d.aniso;
  info.enable_compare = d.compare;
  info.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;

  return Own<Sampler>(new Sampler{g.dev, SDL_CreateGPUSampler(g.dev, &info)});
}

std::expected<Own<Pipeline>, std::string> pipeline(Gpu& g, const PipelineDesc& d) {
  auto vs = shader(g.dev, d.shader, Stage::vertex, d.vs_uniforms, 0);
  if (!vs) return std::unexpected(vs.error());
  auto fs = shader(g.dev, d.shader, Stage::fragment, d.fs_uniforms, d.fs_samplers);
  if (!fs) return std::unexpected(fs.error());

  std::vector<SDL_GPUVertexAttribute> attrs;
  attrs.reserve(d.layout.size());
  uint32_t offset = 0;
  for (uint32_t i = 0; i < d.layout.size(); ++i) {
    attrs.push_back({i, 0, element(d.layout[i]), offset});
    offset += bytes(d.layout[i]);
  }

  SDL_GPUVertexBufferDescription vb{};
  vb.slot = 0;
  vb.pitch = offset;
  vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

  std::vector<SDL_GPUColorTargetDescription> colors;
  colors.reserve(d.colors.size());
  for (Format f : d.colors) colors.push_back({.format = format(g, f), .blend_state = {}});

  SDL_GPUGraphicsPipelineCreateInfo info{};
  info.vertex_shader = vs->get();
  info.fragment_shader = fs->get();
  if (!attrs.empty()) {
    info.vertex_input_state.vertex_buffer_descriptions = &vb;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = attrs.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(attrs.size());
  }
  info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
  info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
  info.rasterizer_state.cull_mode = d.cull == Cull::back ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
  info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
  info.rasterizer_state.enable_depth_bias = d.bias;
  info.rasterizer_state.depth_bias_constant_factor = d.bias ? 1.0f : 0.0f;
  info.rasterizer_state.depth_bias_slope_factor = d.bias ? 2.0f : 0.0f;
  info.multisample_state.sample_count = samples(d.samples);
  info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
  info.depth_stencil_state.enable_depth_test = d.depth;
  info.depth_stencil_state.enable_depth_write = d.depth && d.depth_write;
  info.target_info.color_target_descriptions = colors.data();
  info.target_info.num_color_targets = static_cast<Uint32>(colors.size());
  info.target_info.depth_stencil_format = g.depth;
  info.target_info.has_depth_stencil_target = d.depth;

  SDL_GPUGraphicsPipeline* pipe = SDL_CreateGPUGraphicsPipeline(g.dev, &info);
  if (!pipe) return std::unexpected(error("pipeline " + d.shader));
  return Own<Pipeline>(new Pipeline{g.dev, pipe});
}

Own<Frame> begin(Gpu& g) {
  SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g.dev);
  SDL_GPUTexture* screen = nullptr;
  Uint32 w = 0, h = 0;
  if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, g.window, &screen, &w, &h) || !screen) {
    SDL_SubmitGPUCommandBuffer(cmd);
    return nullptr;
  }
  return Own<Frame>(new Frame{cmd, screen, {w, h}});
}

glm::uvec2 size(const Frame& f) { return f.size; }

void submit(Own<Frame> f) { f.reset(); }

Own<Pass> pass(Frame& f, const PassDesc& d) {
  SDL_GPUColorTargetInfo c{};
  if (d.color) {
    c.texture = d.color->tex;
    c.load_op = d.clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    c.store_op = d.resolve ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
    if (d.resolve) {
      c.resolve_texture = d.resolve->tex;
      c.cycle_resolve_texture = true;
    }
    c.cycle = d.clear.has_value();
    if (d.clear) c.clear_color = {d.clear->r, d.clear->g, d.clear->b, d.clear->a};
  }

  SDL_GPUDepthStencilTargetInfo z{};
  if (d.depth) {
    z.texture = d.depth->tex;
    z.clear_depth = 1.0f;
    z.load_op = SDL_GPU_LOADOP_CLEAR;
    z.store_op = SDL_GPU_STOREOP_STORE;
    z.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    z.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    z.layer = static_cast<Uint8>(d.layer);
  }
  return Own<Pass>(
      new Pass{SDL_BeginGPURenderPass(f.cmd, d.color ? &c : nullptr, d.color ? 1 : 0, d.depth ? &z : nullptr)});
}

void bind(Pass& p, const Pipeline& pipe) { SDL_BindGPUGraphicsPipeline(p.pass, pipe.pipe); }

void textures(Pass& p, Stage stage, std::initializer_list<Bind> binds) {
  std::vector<SDL_GPUTextureSamplerBinding> b;
  for (const Bind& x : binds) b.push_back({x.tex->tex, x.smp->smp});
  const auto n = static_cast<Uint32>(b.size());
  if (stage == Stage::vertex)
    SDL_BindGPUVertexSamplers(p.pass, 0, b.data(), n);
  else
    SDL_BindGPUFragmentSamplers(p.pass, 0, b.data(), n);
}

void draw(Pass& p, const Buffer& verts, const Buffer& idx, uint32_t count) {
  SDL_GPUBufferBinding vb{verts.buf, 0};
  SDL_GPUBufferBinding ib{idx.buf, 0};
  SDL_BindGPUVertexBuffers(p.pass, 0, &vb, 1);
  SDL_BindGPUIndexBuffer(p.pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
  SDL_DrawGPUIndexedPrimitives(p.pass, count, 1, 0, 0, 0);
}

void draw(Pass& p, uint32_t vertices) { SDL_DrawGPUPrimitives(p.pass, vertices, 1, 0, 0); }

void push(Frame& f, Stage stage, uint32_t slot, std::span<const std::byte> data) {
  const auto size = static_cast<Uint32>(data.size());
  if (stage == Stage::vertex)
    SDL_PushGPUVertexUniformData(f.cmd, slot, data.data(), size);
  else
    SDL_PushGPUFragmentUniformData(f.cmd, slot, data.data(), size);
}

void blit(Frame& f, const Texture& src) {
  SDL_GPUBlitInfo info{};
  info.source.texture = src.tex;
  info.source.w = src.size.x;
  info.source.h = src.size.y;
  info.destination.texture = f.screen;
  info.destination.w = f.size.x;
  info.destination.h = f.size.y;
  info.load_op = SDL_GPU_LOADOP_DONT_CARE;
  info.filter = SDL_GPU_FILTER_LINEAR;
  SDL_BlitGPUTexture(f.cmd, &info);
}

bool save(Gpu& g, const Texture& t, const std::string& path) {
  const Uint32 w = t.size.x, h = t.size.y;

  SDL_GPUTransferBufferCreateInfo tinfo{};
  tinfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
  tinfo.size = w * h * 4;
  SDL_GPUTransferBuffer* out = SDL_CreateGPUTransferBuffer(g.dev, &tinfo);

  SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g.dev);
  SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
  SDL_GPUTextureRegion src{};
  src.texture = t.tex;
  src.w = w;
  src.h = h;
  src.d = 1;
  SDL_GPUTextureTransferInfo dst{};
  dst.transfer_buffer = out;
  SDL_DownloadFromGPUTexture(copy, &src, &dst);
  SDL_EndGPUCopyPass(copy);

  SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
  SDL_WaitForGPUFences(g.dev, true, &fence, 1);
  SDL_ReleaseGPUFence(g.dev, fence);

  const auto pixels =
      t.format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ? SDL_PIXELFORMAT_BGRX32 : SDL_PIXELFORMAT_RGBX32;
  void* data = SDL_MapGPUTransferBuffer(g.dev, out, false);
  SDL_Surface* surface =
      SDL_CreateSurfaceFrom(static_cast<int>(w), static_cast<int>(h), pixels, data, static_cast<int>(w * 4));
  const bool ok = surface && SDL_SavePNG(surface, path.c_str());
  SDL_DestroySurface(surface);
  SDL_UnmapGPUTransferBuffer(g.dev, out);
  SDL_ReleaseGPUTransferBuffer(g.dev, out);
  return ok;
}

}  // namespace rhi
