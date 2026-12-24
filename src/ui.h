#pragma once

#include <expected>
#include <string>
#include <utility>

#include "kit/gpu/gpu.h"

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

std::expected<Ui, std::string> init(gpu::Card& card, SDL_Window* window);
void feed(const SDL_Event& e);
bool wants_mouse();
bool wants_keys();
bool busy();  // a widget is being dragged or typed in
void begin();
void draw(gpu::Frame& frame, gpu::Texture& target);

}  // namespace ui
