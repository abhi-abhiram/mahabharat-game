#include "app.h"

#include <SDL3/SDL.h>

std::expected<App, std::string> open(const char* title, int width, int height) {
  Window window{SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY)};
  if (!window) return std::unexpected(std::string("create window: ") + SDL_GetError());

  auto gpu = rhi::gpu(window.get());
  if (!gpu) return std::unexpected(gpu.error());

  auto ui = ui::init(**gpu, window.get());
  if (!ui) return std::unexpected(ui.error());

  auto r = renderer(**gpu);
  if (!r) return std::unexpected(r.error());

  return App{std::move(window), std::move(*gpu), std::move(*ui), std::move(*r)};
}
