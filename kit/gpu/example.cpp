// Draws two overlapping squares off screen and saves the picture. Also the test: ends with 0 if the picture is right.
#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <glm/vec3.hpp>
#include <string>

#include "kit/gpu/gpu.h"

namespace {

int failures = 0;

void expect(bool ok, const std::string& what) {
  if (ok) return;
  std::printf("FAIL %s\n", what.c_str());
  ++failures;
}

// A square as wide as half the picture. x, y, z, u, v for each corner.
constexpr std::array<float, 20> corners{-.5f, -.5f, .5f, 0, 1, .5f,  -.5f, .5f, 1, 1,
                                        .5f,  .5f,  .5f, 1, 0, -.5f, .5f,  .5f, 0, 0};
constexpr std::array<uint32_t, 6> triangles{0, 1, 2, 0, 2, 3};
constexpr std::array<uint32_t, 4> pixels{0xffffffff, 0xffffffff, 0xff000000, 0xff000000};  // white above black
constexpr glm::uvec2 size{64, 64};

std::expected<void, std::string> draw(gpu::Card& card, const std::string& path) {
  using gpu::Format;

  // Once, at the start: put the data on the card.
  const auto verts = gpu::buffer(card, gpu::Use::vertex, gpu::bytes(corners));
  const auto idx = gpu::buffer(card, gpu::Use::index, gpu::bytes(triangles));
  const auto stripes = gpu::texture(card, {.format = Format::rgba8, .size = {2, 2}, .mips = true});
  gpu::upload(card, *stripes, gpu::bytes(pixels));
  const auto smooth = gpu::sampler(card, {.wrap = gpu::Wrap::clamp});
  const auto pipe = gpu::pipeline(card, {.shader = "example",
                                         .layout = {gpu::Attr::vec3, gpu::Attr::vec2},
                                         .colors = {Format::rgba8},
                                         .samples = 4,
                                         .vs_uniforms = 1,
                                         .fs_uniforms = 1,
                                         .fs_samplers = 1});
  if (!pipe) return std::unexpected(pipe.error());
  const auto color = gpu::texture(card, {.format = Format::rgba8, .size = size, .samples = 4});
  const auto depth = gpu::texture(card, {.format = Format::depth, .size = size, .samples = 4});
  const auto picture = gpu::texture(card, {.format = Format::rgba8, .size = size});

  // Every frame.
  auto frame = gpu::begin(card);
  if (!frame) return std::unexpected("nothing to draw to");
  {
    const auto pass = gpu::pass(
        *frame, {.color = color.get(), .depth = depth.get(), .resolve = picture.get(), .clear = glm::vec4{0, 0, 1, 1}});
    gpu::bind(*pass, **pipe);
    gpu::textures(*pass, {{stripes.get(), smooth.get()}});
    const auto square = [&](glm::vec4 move, glm::vec4 tint) {
      gpu::push(*frame, gpu::Stage::vertex, 0, move);
      gpu::push(*frame, gpu::Stage::fragment, 0, tint);
      gpu::draw(*pass, *verts, *idx, triangles.size());
    };
    square({-.25f, 0, 0, 0}, {1, 0, 0, 1});    // red, left
    square({.25f, 0, .25f, 0}, {0, 1, 0, 1});  // green, right and further away, so red covers it
  }
  gpu::blit(*frame, *picture);
  gpu::submit(std::move(frame));
  return gpu::save(card, *picture, path);
}

void test(gpu::Card& card, const std::string& path) {
  const auto drawn = draw(card, path);
  expect(drawn.has_value(), drawn ? "" : drawn.error());
  SDL_Surface* picture = SDL_LoadPNG(path.c_str());
  expect(picture != nullptr, "the picture was saved");
  const auto is = [&](int x, int y, glm::ivec3 want, const char* what) {
    Uint8 r = 0, g = 0, b = 0;
    expect(SDL_ReadSurfacePixel(picture, x, y, &r, &g, &b, nullptr) && glm::ivec3{r, g, b} == want, what);
  };
  is(2, 2, {0, 0, 255}, "the background is blue");
  is(14, 20, {255, 0, 0}, "the left square is red");
  is(32, 20, {255, 0, 0}, "the nearer square covers the other");
  is(50, 20, {0, 255, 0}, "the right square is green");
  is(14, 44, {0, 0, 0}, "the black half of the texture is at the bottom");
  SDL_DestroySurface(picture);

  const auto missing = gpu::pipeline(card, {.shader = "nothing"});
  expect(!missing && missing.error().contains("nothing.vs.spv"), "a missing shader gives an error that names it");
  const auto wide = gpu::texture(card, {.format = gpu::Format::rgba16f, .size = size});
  expect(!gpu::save(card, *wide, path), "a texture that doesn't fit in a PNG gives an error");
}

}  // namespace

int main() {
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");  // no window appears
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  SDL_Window* window = SDL_CreateWindow("example", 64, 64, 0);
  const auto path = std::filesystem::temp_directory_path() / "kit_gpu_example.png";
  if (const auto card = gpu::open(window))
    test(**card, path.string());
  else
    expect(false, card.error());
  std::filesystem::remove(path);
  SDL_DestroyWindow(window);
  SDL_Quit();
  std::printf("%d failed\n", failures);
  return failures > 0;
}
