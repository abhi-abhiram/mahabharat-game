#pragma once

// Talks to the graphics card: puts data on it and draws with it. Needs SDL3 and GLM.
// example.cpp draws a picture and shows the usual order of calls.
//
// Shaders are SPIR-V 1.0 files next to the program, shaders/<name>.vs.spv and shaders/<name>.fs.spv, with entry points
// `vs` and `fs`. SDL fixes where they find their data:
//   vertex shader:    uniforms in set 1
//   fragment shader:  textures in set 2, uniforms in set 3
//
// An Own frees what it holds when it goes away. The Card must go after everything made with it, and before the window.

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

namespace gpu {

struct Card;
struct Buffer;    // vertices or indices
struct Texture;   // a picture, to read from or draw to
struct Sampler;   // how a shader reads a texture
struct Pipeline;  // a shader and the settings to draw with it
struct Frame;     // everything drawn between two updates of the window
struct Pass;      // drawing to one set of textures

struct Free {
  void operator()(Card*) const;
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
enum class Format { screen, rgba8, srgb8, rgba16f, depth };  // screen: whatever the window uses
enum class Attr { vec2, vec3, vec4 };
enum class Stage { vertex, fragment };
enum class Cull { none, back };  // front faces wind counter-clockwise
enum class Wrap { repeat, clamp };

struct TextureDesc {
  Format format;
  glm::uvec2 size;
  uint32_t layers = 1;
  bool mips = false;  // smaller copies, for a smooth look from far away
  int samples = 1;    // 4: smooth edges; can only be drawn to and resolved
};

struct SamplerDesc {
  Wrap wrap = Wrap::repeat;
  float aniso = 0;       // up to 16: sharper at flat angles
  bool compare = false;  // compares depths, for shadow maps
};

struct PipelineDesc {
  std::string shader;
  std::vector<Attr> layout;  // the members of a vertex, in order and without gaps
  std::vector<Format> colors{Format::screen};
  bool depth = true;
  bool depth_write = true;
  Cull cull = Cull::back;
  bool bias = false;  // pushes depths back a little, for shadow maps
  int samples = 1;
  int vs_uniforms = 0, fs_uniforms = 0, fs_samplers = 0;  // how many the shader has
};

struct PassDesc {
  Texture* color = nullptr;
  Texture* depth = nullptr;    // always cleared
  Texture* resolve = nullptr;  // receives the smoothed result of a color with 4 samples
  uint32_t layer = 0;          // the layer of `depth` to draw to
  std::optional<glm::vec4> clear;
};

struct Bind {
  const Texture* tex;
  const Sampler* smp;
};

// Debug builds turn on the card's own error checking.
std::expected<Own<Card>, std::string> open(SDL_Window* window);

// Any list of plain values, such as a vector or array, as bytes.
template <class List>
std::span<const std::byte> bytes(const List& list) {
  return std::as_bytes(std::span{list});
}

Own<Buffer> buffer(Card& card, Use use, std::span<const std::byte> data);
Own<Texture> texture(Card& card, const TextureDesc& desc);
// Fills the first layer, then makes its mips.
void upload(Card& card, Texture& tex, std::span<const std::byte> pixels);
glm::uvec2 size(const Texture& tex);

Own<Sampler> sampler(Card& card, const SamplerDesc& desc);
std::expected<Own<Pipeline>, std::string> pipeline(Card& card, const PipelineDesc& desc);

// Null when there is nothing to draw to, such as a minimized window.
Own<Frame> begin(Card& card);
glm::uvec2 size(const Frame& frame);
void blit(Frame& frame, const Texture& src);  // copies a texture to the window
void submit(Own<Frame> frame);

// Ends when the returned handle goes away. Only one can be open at a time.
Own<Pass> pass(Frame& frame, const PassDesc& desc);
void bind(Pass& pass, const Pipeline& pipe);
void textures(Pass& pass, std::initializer_list<Bind> binds);  // for the fragment shader
void draw(Pass& pass, const Buffer& verts, const Buffer& idx, uint32_t count);
void draw(Pass& pass, uint32_t vertices);  // without buffers: the shader makes up the vertices

// Sets a uniform for the draws that follow.
void push(Frame& frame, Stage stage, uint32_t slot, std::span<const std::byte> data);

template <class T>
void push(Frame& frame, Stage stage, uint32_t slot, const T& data) {
  push(frame, stage, slot, std::as_bytes(std::span{&data, 1}));
}

// Writes a screen, rgba8 or srgb8 texture to a PNG file.
std::expected<void, std::string> save(Card& card, const Texture& tex, const std::string& path);

}  // namespace gpu
