#include "input.h"

#include <SDL3/SDL.h>

#include "ui.h"

namespace {

float axis(const bool* keys, SDL_Scancode neg, SDL_Scancode pos) {
  return static_cast<float>(keys[pos]) - static_cast<float>(keys[neg]);
}

}  // namespace

Input poll() {
  Input in;
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    ui::feed(e);
    if (e.type == SDL_EVENT_QUIT) in.quit = true;
    if (e.type == SDL_EVENT_MOUSE_MOTION) in.mouse += glm::vec2{e.motion.xrel, e.motion.yrel};
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
      if (e.key.key == SDLK_ESCAPE) in.quit = true;
      if (e.key.key == SDLK_F1) in.toggle_ui = true;
      if (e.key.key == SDLK_F12) in.shot = true;
    }
  }

  const bool mouse_free = !ui::wants_mouse();
  in.look = mouse_free && (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_RMASK);
  if (!in.look) in.mouse = {};

  if (!ui::wants_keys()) {
    const bool* keys = SDL_GetKeyboardState(nullptr);
    in.move = {axis(keys, SDL_SCANCODE_A, SDL_SCANCODE_D),
               axis(keys, SDL_SCANCODE_Q, SDL_SCANCODE_E),
               axis(keys, SDL_SCANCODE_S, SDL_SCANCODE_W)};
    in.fast = keys[SDL_SCANCODE_LSHIFT];
  }
  return in;
}
