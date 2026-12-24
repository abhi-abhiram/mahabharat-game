#pragma once

// Render hardware interface: the only API the renderer uses to talk to the GPU.
// The backend lives in rhi/<backend>/ and can be swapped without touching callers.

#include <cstddef>
#include <cstdint>
#include <expected>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

struct SDL_Window;

namespace rhi {

struct Gpu;
struct Buffer;
struct Texture;
struct Sampler;
struct Pipeline;
struct Frame;
struct Pass;

struct Free {
  void operator()(Gpu*) const;
  void operator()(Buffer*) const;
  void operator()(Texture*) const;
  void operator()(Sampler*) const;
  void operator()(Pipeline*) const;
  void operator()(Frame*) const;
  void operator()(Pass*) const;
};

template <class T>
using Own = std::unique_ptr<T, Free>;

enum class Use { vertex, index };
enum class Format { screen, rgba8, srgb8, rgba16f, depth };
enum class Attr { vec2, vec3, vec4 };
enum class Stage { vertex, fragment };
enum class Cull { none, back };
enum class Filter { linear, nearest };
enum class Wrap { repeat, clamp };

struct TextureDesc {
  Format format;
  glm::uvec2 size;
  uint32_t layers = 1;
  bool mips = false;
  int samples = 1;  // 4: multisampled, can only be drawn to and resolved
};

struct SamplerDesc {
  Filter filter = Filter::linear;
  Wrap wrap = Wrap::repeat;
  float aniso = 0;
  bool compare = false;  // depth comparison, for shadow maps
};

struct PipelineDesc {
  std::string shader;
  std::vector<Attr> layout;
  std::vector<Format> colors{Format::screen};
  bool depth = true;
  bool depth_write = true;
  Cull cull = Cull::back;
  bool bias = false;
  int samples = 1;
  int vs_uniforms = 0;
  int fs_uniforms = 0;
  int fs_samplers = 0;
};

struct PassDesc {
  Texture* color = nullptr;
  Texture* depth = nullptr;
  Texture* resolve = nullptr;  // receives the smoothed result of a multisampled color
  uint32_t layer = 0;          // depth layer to render into
  std::optional<glm::vec4> clear;
};

struct Bind {
  const Texture* tex;
  const Sampler* smp;
};

std::expected<Own<Gpu>, std::string> gpu(SDL_Window* window);
void wait(Gpu& gpu);

Own<Buffer> buffer(Gpu& gpu, Use use, std::span<const std::byte> data);

template <class T>
Own<Buffer> buffer(Gpu& gpu, Use use, std::span<const T> data) {
  return buffer(gpu, use, std::as_bytes(data));
}

Own<Texture> texture(Gpu& gpu, const TextureDesc& desc);
// Fills the top mip of layer 0, then builds the rest of the mip chain.
void upload(Gpu& gpu, Texture& tex, std::span<const std::byte> pixels);
glm::uvec2 size(const Texture& tex);
uint32_t mips(const Texture& tex);

Own<Sampler> sampler(Gpu& gpu, const SamplerDesc& desc);

std::expected<Own<Pipeline>, std::string> pipeline(Gpu& gpu, const PipelineDesc& desc);

// Null when there is nothing to draw to (e.g. the window is minimized).
Own<Frame> begin(Gpu& gpu);
glm::uvec2 size(const Frame& frame);
void submit(Own<Frame> frame);

// The pass ends when the returned handle is destroyed.
Own<Pass> pass(Frame& frame, const PassDesc& desc);
void bind(Pass& pass, const Pipeline& pipe);
void textures(Pass& pass, Stage stage, std::initializer_list<Bind> binds);
void draw(Pass& pass, const Buffer& verts, const Buffer& idx, uint32_t count);
void draw(Pass& pass, uint32_t vertices);

void push(Frame& frame, Stage stage, uint32_t slot, std::span<const std::byte> data);

template <class T>
void push(Frame& frame, Stage stage, uint32_t slot, const T& data) {
  push(frame, stage, slot, std::as_bytes(std::span{&data, 1}));
}

void blit(Frame& frame, const Texture& src);

bool save(Gpu& gpu, const Texture& tex, const std::string& path);

}  // namespace rhi
