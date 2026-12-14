#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "app.h"
#include "input.h"
#include "state.h"
#include "ui.h"

namespace {

struct Args {
  std::optional<std::string> shot;  // --shot <path>: save a screenshot after a few frames and quit
  std::optional<Camera> cam;        // --cam x,y,z,yaw,pitch: start the camera here
};

std::optional<Camera> parse_cam(const char* text) {
  Camera c;
  if (SDL_sscanf(text, "%f,%f,%f,%f,%f", &c.pos.x, &c.pos.y, &c.pos.z, &c.yaw, &c.pitch) != 5) return std::nullopt;
  return c;
}

Args parse(int argc, char** argv) {
  Args args;
  for (int i = 1; i + 1 < argc; ++i)
    if (std::string_view(argv[i]) == "--shot") args.shot = argv[i + 1];
    else if (std::string_view(argv[i]) == "--cam") args.cam = parse_cam(argv[i + 1]);
  return args;
}

void screenshot(App& app, const std::string& path) {
  if (!app.renderer.ldr) return;
  if (rhi::save(*app.gpu, *app.renderer.ldr, path))
    SDL_Log("saved %s", path.c_str());
  else
    SDL_Log("screenshot failed: %s", SDL_GetError());
}

int run(const Args& args) {
  auto app = open("Mahabharat", 1600, 900);
  if (!app) {
    SDL_Log("%s", app.error().c_str());
    return 1;
  }

  State s = start(app->renderer.light.sun);
  if (args.cam) s.cam = *args.cam;
  Uint64 last = SDL_GetTicksNS();

  for (int frame = 0;; ++frame) {
    const Input in = poll();
    if (in.quit) break;

    const Uint64 now = SDL_GetTicksNS();
    const float dt = std::min(static_cast<float>(now - last) / 1e9f, 0.1f);
    last = now;

    SDL_SetWindowRelativeMouseMode(app->window.get(), in.look);
    ui::begin();
    s = step(s, in, dt);
    if (s.set.ui) s.set = panel(s.set, s.cam);
    render(app->renderer, *app->gpu, s);

    if (in.shot) screenshot(*app, "shot-" + std::to_string(SDL_GetTicks()) + ".png");
    if (args.shot && frame == 30) {
      screenshot(*app, *args.shot);
      break;
    }
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    SDL_Log("SDL_Init: %s", SDL_GetError());
    return 1;
  }
  const int code = run(parse(argc, argv));
  SDL_Quit();
  return code;
}
