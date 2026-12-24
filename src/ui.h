#pragma once

#include <expected>
#include <string>
#include <utility>

#include "rhi/rhi.h"

union SDL_Event;

namespace ui {

// Shuts Dear ImGui down when destroyed.
struct Ui {
  bool live = false;
  Ui() = default;
  explicit Ui(bool l) : live(l) {}
  Ui(Ui&& o) noexcept : live(std::exchange(o.live, false)) {}
  Ui& operator=(Ui&&) = delete;
  ~Ui();
};

std::expected<Ui, std::string> init(rhi::Gpu& gpu, SDL_Window* window);
void feed(const SDL_Event& e);
bool wants_mouse();
bool wants_keys();
bool busy();  // a widget is being dragged or typed in
void begin();
void draw(rhi::Frame& frame, rhi::Texture& target);

}  // namespace ui
