#include "kit/gpu/gpu.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <bit>
#include <cstring>
#include <functional>

#include "kit/gpu/sdl.h"

namespace gpu {

void Free::operator()(Card* c) const {
  SDL_WaitForGPUIdle(c->dev);
  SDL_ReleaseWindowFromGPUDevice(c->dev, c->window);
  SDL_DestroyGPUDevice(c->dev);
  delete c;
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

// A frame dropped without submit() still has to reach the card, or the window stops updating.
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

SDL_GPUTextureFormat format(const Card& c, Format f) {
  switch (f) {
    case Format::screen:
      return c.screen;
    case Format::rgba8:
      return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    case Format::srgb8:
      return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
    case Format::rgba16f:
      return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case Format::depth:
      return c.depth;
  }
  return SDL_GPU_TEXTUREFORMAT_INVALID;
}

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

uint32_t width(Attr a) { return a == Attr::vec2 ? 8 : a == Attr::vec3 ? 12 : 16; }

SDL_GPUSampleCount samples(int n) { return n == 4 ? SDL_GPU_SAMPLECOUNT_4 : SDL_GPU_SAMPLECOUNT_1; }

// Puts data in memory the card can copy from, and submits the copy that `record` writes down.
template <class F>
void send(SDL_GPUDevice* dev, std::span<const std::byte> data, F record) {
  const SDL_GPUTransferBufferCreateInfo info{.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
                                             .size = static_cast<Uint32>(data.size())};
  SDL_GPUTransferBuffer* staging = SDL_CreateGPUTransferBuffer(dev, &info);
  std::memcpy(SDL_MapGPUTransferBuffer(dev, staging, false), data.data(), data.size());
  SDL_UnmapGPUTransferBuffer(dev, staging);
  SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
  record(cmd, staging);
  SDL_SubmitGPUCommandBuffer(cmd);
  SDL_ReleaseGPUTransferBuffer(dev, staging);
}

using Shader = std::unique_ptr<SDL_GPUShader, std::function<void(SDL_GPUShader*)>>;

std::expected<Shader, std::string> shader(SDL_GPUDevice* dev, const std::string& name, Stage stage, int uniforms,
                                          int samplers) {
  const char* entry = stage == Stage::vertex ? "vs" : "fs";
  const std::string path = std::string(SDL_GetBasePath()) + "shaders/" + name + "." + entry + ".spv";
  size_t size = 0;
  void* code = SDL_LoadFile(path.c_str(), &size);
  if (!code) return std::unexpected(error("load " + path));

  const SDL_GPUShaderCreateInfo info{
      .code_size = size,
      .code = static_cast<const Uint8*>(code),
      .entrypoint = entry,
      .format = SDL_GPU_SHADERFORMAT_SPIRV,
      .stage = stage == Stage::vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT,
      .num_samplers = static_cast<Uint32>(samplers),
      .num_uniform_buffers = static_cast<Uint32>(uniforms),
  };
  SDL_GPUShader* s = SDL_CreateGPUShader(dev, &info);
  SDL_free(code);
  if (!s) return std::unexpected(error("shader " + path));
  return Shader(s, [dev](SDL_GPUShader* p) { SDL_ReleaseGPUShader(dev, p); });
}

}  // namespace

std::expected<Own<Card>, std::string> open(SDL_Window* window) {
#ifdef NDEBUG
  constexpr bool debug = false;
#else
  constexpr bool debug = true;
#endif
  SDL_GPUDevice* dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, debug, nullptr);
  if (!dev) return std::unexpected(error("open the graphics card"));
  if (!SDL_ClaimWindowForGPUDevice(dev, window)) {
    const std::string why = error("connect the graphics card to the window");
    SDL_DestroyGPUDevice(dev);
    return std::unexpected(why);
  }
  return Own<Card>(new Card{dev, window, SDL_GetGPUSwapchainTextureFormat(dev, window), depth_format(dev)});
}

Own<Buffer> buffer(Card& c, Use use, std::span<const std::byte> data) {
  const auto size = static_cast<Uint32>(data.size());
  const SDL_GPUBufferCreateInfo info{
      .usage = use == Use::vertex ? SDL_GPU_BUFFERUSAGE_VERTEX : SDL_GPU_BUFFERUSAGE_INDEX, .size = size};
  SDL_GPUBuffer* buf = SDL_CreateGPUBuffer(c.dev, &info);
  send(c.dev, data, [&](SDL_GPUCommandBuffer* cmd, SDL_GPUTransferBuffer* staging) {
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    const SDL_GPUTransferBufferLocation src{staging, 0};
    const SDL_GPUBufferRegion dst{buf, 0, size};
    SDL_UploadToGPUBuffer(copy, &src, &dst, false);
    SDL_EndGPUCopyPass(copy);
  });
  return Own<Buffer>(new Buffer{c.dev, buf});
}

Own<Texture> texture(Card& c, const TextureDesc& d) {
  // SDL halves each side per mip without clamping to 1, so stop when the short side reaches 1.
  const uint32_t mips = d.mips ? std::bit_width(std::min(d.size.x, d.size.y)) : 1;
  const SDL_GPUTextureCreateInfo info{
      .type = d.layers > 1 ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_2D,
      .format = format(c, d.format),
      .usage =
          (d.samples > 1 ? 0 : SDL_GPU_TEXTUREUSAGE_SAMPLER) |
          (d.format == Format::depth ? SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET : SDL_GPU_TEXTUREUSAGE_COLOR_TARGET),
      .width = d.size.x,
      .height = d.size.y,
      .layer_count_or_depth = d.layers,
      .num_levels = mips,
      .sample_count = samples(d.samples),
  };
  SDL_GPUTexture* tex = SDL_CreateGPUTexture(c.dev, &info);
  if (!tex) SDL_Log("create texture: %s", SDL_GetError());
  return Own<Texture>(new Texture{c.dev, tex, info.format, d.size, mips});
}

void upload(Card& c, Texture& t, std::span<const std::byte> pixels) {
  const size_t whole = SDL_CalculateGPUTextureFormatSize(t.format, t.size.x, t.size.y, 1);
  send(c.dev, pixels.first(std::min(pixels.size(), whole)),
       [&](SDL_GPUCommandBuffer* cmd, SDL_GPUTransferBuffer* staging) {
         SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
         const SDL_GPUTextureTransferInfo src{.transfer_buffer = staging};
         const SDL_GPUTextureRegion dst{.texture = t.tex, .w = t.size.x, .h = t.size.y, .d = 1};
         SDL_UploadToGPUTexture(copy, &src, &dst, false);
         SDL_EndGPUCopyPass(copy);
         if (t.mips > 1) SDL_GenerateMipmapsForGPUTexture(cmd, t.tex);
       });
}

glm::uvec2 size(const Texture& t) { return t.size; }

Own<Sampler> sampler(Card& c, const SamplerDesc& d) {
  const auto wrap =
      d.wrap == Wrap::repeat ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  const SDL_GPUSamplerCreateInfo info{
      .min_filter = SDL_GPU_FILTER_LINEAR,
      .mag_filter = SDL_GPU_FILTER_LINEAR,
      .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
      .address_mode_u = wrap,
      .address_mode_v = wrap,
      .address_mode_w = wrap,
      .max_anisotropy = d.aniso,
      .compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
      .max_lod = 1000.0f,
      .enable_anisotropy = d.aniso > 1.0f,
      .enable_compare = d.compare,
  };
  return Own<Sampler>(new Sampler{c.dev, SDL_CreateGPUSampler(c.dev, &info)});
}

std::expected<Own<Pipeline>, std::string> pipeline(Card& c, const PipelineDesc& d) {
  const auto vs = shader(c.dev, d.shader, Stage::vertex, d.vs_uniforms, 0);
  if (!vs) return std::unexpected(vs.error());
  const auto fs = shader(c.dev, d.shader, Stage::fragment, d.fs_uniforms, d.fs_samplers);
  if (!fs) return std::unexpected(fs.error());

  std::vector<SDL_GPUVertexAttribute> attrs;
  uint32_t offset = 0;
  for (const Attr a : d.layout) {
    attrs.push_back({static_cast<Uint32>(attrs.size()), 0, element(a), offset});
    offset += width(a);
  }
  const SDL_GPUVertexBufferDescription verts{.slot = 0, .pitch = offset, .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX};

  std::vector<SDL_GPUColorTargetDescription> colors;
  colors.reserve(d.colors.size());
  for (const Format f : d.colors) colors.push_back({.format = format(c, f)});

  const SDL_GPUGraphicsPipelineCreateInfo info{
      .vertex_shader = vs->get(),
      .fragment_shader = fs->get(),
      .vertex_input_state = {.vertex_buffer_descriptions = &verts,
                             .num_vertex_buffers = attrs.empty() ? 0u : 1u,
                             .vertex_attributes = attrs.data(),
                             .num_vertex_attributes = static_cast<Uint32>(attrs.size())},
      .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
      .rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL,
                           .cull_mode = d.cull == Cull::back ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE,
                           .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE,
                           .depth_bias_constant_factor = d.bias ? 1.0f : 0.0f,
                           .depth_bias_slope_factor = d.bias ? 2.0f : 0.0f,
                           .enable_depth_bias = d.bias},
      .multisample_state = {.sample_count = samples(d.samples)},
      .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
                              .enable_depth_test = d.depth,
                              .enable_depth_write = d.depth && d.depth_write},
      .target_info = {.color_target_descriptions = colors.data(),
                      .num_color_targets = static_cast<Uint32>(colors.size()),
                      .depth_stencil_format = c.depth,
                      .has_depth_stencil_target = d.depth},
  };
  SDL_GPUGraphicsPipeline* pipe = SDL_CreateGPUGraphicsPipeline(c.dev, &info);
  if (!pipe) return std::unexpected(error("pipeline " + d.shader));
  return Own<Pipeline>(new Pipeline{c.dev, pipe});
}

Own<Frame> begin(Card& c) {
  SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(c.dev);
  SDL_GPUTexture* screen = nullptr;
  Uint32 w = 0, h = 0;
  if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, c.window, &screen, &w, &h) || !screen) {
    SDL_SubmitGPUCommandBuffer(cmd);
    return nullptr;
  }
  return Own<Frame>(new Frame{cmd, screen, {w, h}});
}

glm::uvec2 size(const Frame& f) { return f.size; }

void blit(Frame& f, const Texture& src) {
  const SDL_GPUBlitInfo info{
      .source = {.texture = src.tex, .w = src.size.x, .h = src.size.y},
      .destination = {.texture = f.screen, .w = f.size.x, .h = f.size.y},
      .load_op = SDL_GPU_LOADOP_DONT_CARE,
      .filter = SDL_GPU_FILTER_LINEAR,
  };
  SDL_BlitGPUTexture(f.cmd, &info);
}

void submit(Own<Frame> f) { f.reset(); }

Own<Pass> pass(Frame& f, const PassDesc& d) {
  SDL_GPUColorTargetInfo color{};
  if (d.color) {
    const glm::vec4 c = d.clear.value_or(glm::vec4{0});
    color = {
        .texture = d.color->tex,
        .clear_color = {c.r, c.g, c.b, c.a},
        .load_op = d.clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
        .store_op = d.resolve ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE,
        .resolve_texture = d.resolve ? d.resolve->tex : nullptr,
        .cycle = d.clear.has_value(),
        .cycle_resolve_texture = d.resolve != nullptr,
    };
  }
  SDL_GPUDepthStencilTargetInfo depth{};
  if (d.depth) {
    depth = {
        .texture = d.depth->tex,
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
        .layer = static_cast<Uint8>(d.layer),
    };
  }
  return Own<Pass>(
      new Pass{SDL_BeginGPURenderPass(f.cmd, d.color ? &color : nullptr, d.color ? 1 : 0, d.depth ? &depth : nullptr)});
}

void bind(Pass& p, const Pipeline& pipe) { SDL_BindGPUGraphicsPipeline(p.pass, pipe.pipe); }

void textures(Pass& p, std::initializer_list<Bind> binds) {
  std::vector<SDL_GPUTextureSamplerBinding> b;
  for (const Bind& x : binds) b.push_back({x.tex->tex, x.smp->smp});
  SDL_BindGPUFragmentSamplers(p.pass, 0, b.data(), static_cast<Uint32>(b.size()));
}

void draw(Pass& p, const Buffer& verts, const Buffer& idx, uint32_t count) {
  const SDL_GPUBufferBinding v{verts.buf, 0}, i{idx.buf, 0};
  SDL_BindGPUVertexBuffers(p.pass, 0, &v, 1);
  SDL_BindGPUIndexBuffer(p.pass, &i, SDL_GPU_INDEXELEMENTSIZE_32BIT);
  SDL_DrawGPUIndexedPrimitives(p.pass, count, 1, 0, 0, 0);
}

void draw(Pass& p, uint32_t vertices) { SDL_DrawGPUPrimitives(p.pass, vertices, 1, 0, 0); }

void push(Frame& f, Stage stage, uint32_t slot, std::span<const std::byte> data) {
  const auto to = stage == Stage::vertex ? SDL_PushGPUVertexUniformData : SDL_PushGPUFragmentUniformData;
  to(f.cmd, slot, data.data(), static_cast<Uint32>(data.size()));
}

std::expected<void, std::string> save(Card& c, const Texture& t, const std::string& path) {
  const bool bgr = t.format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
  if (!bgr && t.format != format(c, Format::rgba8) && t.format != format(c, Format::srgb8))
    return std::unexpected(path + ": only screen, rgba8 and srgb8 textures can be saved");

  const uint32_t w = t.size.x, h = t.size.y;
  const SDL_GPUTransferBufferCreateInfo info{.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = w * h * 4};
  SDL_GPUTransferBuffer* out = SDL_CreateGPUTransferBuffer(c.dev, &info);
  SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(c.dev);
  SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
  const SDL_GPUTextureRegion src{.texture = t.tex, .w = w, .h = h, .d = 1};
  const SDL_GPUTextureTransferInfo dst{.transfer_buffer = out};
  SDL_DownloadFromGPUTexture(copy, &src, &dst);
  SDL_EndGPUCopyPass(copy);
  SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
  SDL_WaitForGPUFences(c.dev, true, &fence, 1);
  SDL_ReleaseGPUFence(c.dev, fence);

  void* pixels = SDL_MapGPUTransferBuffer(c.dev, out, false);
  SDL_Surface* surface =
      SDL_CreateSurfaceFrom(static_cast<int>(w), static_cast<int>(h),
                            bgr ? SDL_PIXELFORMAT_BGRX32 : SDL_PIXELFORMAT_RGBX32, pixels, static_cast<int>(w * 4));
  const bool ok = surface && SDL_SavePNG(surface, path.c_str());
  const std::string why = ok ? "" : error(path);
  SDL_DestroySurface(surface);
  SDL_UnmapGPUTransferBuffer(c.dev, out);
  SDL_ReleaseGPUTransferBuffer(c.dev, out);
  if (!ok) return std::unexpected(why);
  return {};
}

}  // namespace gpu
