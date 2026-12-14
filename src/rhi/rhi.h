#pragma once

// Render hardware interface: the only API the renderer uses to talk to the GPU.
// The backend lives in rhi/<backend>/ and can be swapped without touching callers.

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

struct SDL_Window;

namespace rhi {

struct Gpu;
struct Buffer;
struct Texture;
struct Pipeline;
struct Frame;
struct Pass;

struct Free {
  void operator()(Gpu*) const;
  void operator()(Buffer*) const;
  void operator()(Texture*) const;
  void operator()(Pipeline*) const;
  void operator()(Frame*) const;
  void operator()(Pass*) const;
};

template <class T>
using Own = std::unique_ptr<T, Free>;

enum class Use { vertex, index };
enum class Format { screen, depth };
enum class Attr { vec2, vec3, vec4 };
enum class Stage { vertex, fragment };

struct PipelineDesc {
  std::string shader;
  std::vector<Attr> layout;
  int vs_uniforms = 0;
  int fs_uniforms = 0;
  bool depth = true;
};

std::expected<Own<Gpu>, std::string> gpu(SDL_Window* window);
void wait(Gpu& gpu);

Own<Buffer> buffer(Gpu& gpu, Use use, std::span<const std::byte> data);

template <class T>
Own<Buffer> buffer(Gpu& gpu, Use use, std::span<const T> data) {
  return buffer(gpu, use, std::as_bytes(data));
}

Own<Texture> texture(Gpu& gpu, Format format, glm::uvec2 size);
glm::uvec2 size(const Texture& tex);

std::expected<Own<Pipeline>, std::string> pipeline(Gpu& gpu, const PipelineDesc& desc);

// Null when there is nothing to draw to (e.g. the window is minimized).
Own<Frame> begin(Gpu& gpu);
glm::uvec2 size(const Frame& frame);
void submit(Own<Frame> frame);

// The pass ends when the returned handle is destroyed.
Own<Pass> pass(Frame& frame, Texture& color, Texture* depth, std::optional<glm::vec4> clear);
void bind(Pass& pass, const Pipeline& pipe);
void draw(Pass& pass, const Buffer& verts, const Buffer& idx, uint32_t count);

void push(Frame& frame, Stage stage, uint32_t slot, std::span<const std::byte> data);

template <class T>
void push(Frame& frame, Stage stage, uint32_t slot, const T& data) {
  push(frame, stage, slot, std::as_bytes(std::span{&data, 1}));
}

void blit(Frame& frame, const Texture& src);

bool save(Gpu& gpu, const Texture& tex, const std::string& path);

}  // namespace rhi
