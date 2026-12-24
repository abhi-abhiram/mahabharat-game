#include "app.h"

#include <SDL3/SDL.h>

#include <filesystem>

#include "scene.h"

std::expected<App, std::string> open(const char* title, int width, int height) {
  Window window{SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY)};
  if (!window) return std::unexpected(std::string("create window: ") + SDL_GetError());

  auto card = gpu::open(window.get());
  if (!card) return std::unexpected(card.error());

  auto ui = ui::init(**card, window.get());
  if (!ui) return std::unexpected(ui.error());

  const auto assets = std::filesystem::path(SDL_GetBasePath()) / "assets";
  const std::string hint = " (run tools/fetch_assets.py)";
  auto level = world(assets);
  if (!level) return std::unexpected(level.error() + hint);

  auto r = renderer(**card, *level);
  if (!r) return std::unexpected(r.error());

  return App{std::move(window), std::move(*card), std::move(*ui), std::move(*r)};
}
