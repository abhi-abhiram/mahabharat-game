#include "app.h"

#include <filesystem>

#include <SDL3/SDL.h>

#include "scene.h"
#include "sky.h"

std::expected<App, std::string> open(const char* title, int width, int height) {
  Window window{SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY)};
  if (!window) return std::unexpected(std::string("create window: ") + SDL_GetError());

  auto gpu = rhi::gpu(window.get());
  if (!gpu) return std::unexpected(gpu.error());

  auto ui = ui::init(**gpu, window.get());
  if (!ui) return std::unexpected(ui.error());

  const auto assets = std::filesystem::path(SDL_GetBasePath()) / "assets";
  const std::string hint = " (run tools/fetch_assets.py)";
  auto hdri = load_hdr(assets / "hdri" / "goegap_2k.hdr");
  if (!hdri) return std::unexpected(hdri.error() + hint);
  auto level = world(assets);
  if (!level) return std::unexpected(level.error() + hint);

  auto r = renderer(**gpu, *level, bake(*hdri));
  if (!r) return std::unexpected(r.error());

  return App{std::move(window), std::move(*gpu), std::move(*ui), std::move(*r)};
}
