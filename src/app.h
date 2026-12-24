#pragma once

#include <SDL3/SDL_video.h>

#include <expected>
#include <memory>
#include <string>

#include "kit/gpu/gpu.h"
#include "renderer.h"
#include "ui.h"

struct CloseWindow {
  void operator()(SDL_Window* w) const { SDL_DestroyWindow(w); }
};

using Window = std::unique_ptr<SDL_Window, CloseWindow>;

// Members are destroyed bottom-up, so GPU resources go before the device and the window.
struct App {
  Window window;
  gpu::Own<gpu::Card> card;
  ui::Ui ui;
  Renderer renderer;
};

std::expected<App, std::string> open(const char* title, int width, int height);
