#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

#include "app.h"
#include "input.h"
#include "knobs.h"
#include "state.h"
#include "ui.h"

namespace {

struct Args {
  std::optional<std::string> shot;   // --shot <path>: save a screenshot after a few frames and quit
  std::optional<Camera> cam;         // --cam x,y,z,yaw,pitch: start the camera here
  std::optional<std::string> knobs;  // --knobs <path>: start with these saved settings
  bool panel = false;                // --panel: show the panel in the screenshot
  bool before = false;               // --before: show the earlier version of the elephant
  std::optional<size_t> look;        // --look <number>: start in this lighting mood, counted from 1
};

std::optional<Camera> parse_cam(const char* text) {
  Camera c;
  if (SDL_sscanf(text, "%f,%f,%f,%f,%f", &c.pos.x, &c.pos.y, &c.pos.z, &c.yaw, &c.pitch) != 5) return std::nullopt;
  return c;
}

Args parse(int argc, char** argv) {
  Args args;
  for (int i = 1; i < argc; ++i)
    if (std::string_view(argv[i]) == "--panel")
      args.panel = true;
    else if (std::string_view(argv[i]) == "--before")
      args.before = true;
  for (int i = 1; i + 1 < argc; ++i)
    if (std::string_view(argv[i]) == "--shot")
      args.shot = argv[i + 1];
    else if (std::string_view(argv[i]) == "--knobs")
      args.knobs = argv[i + 1];
    else if (std::string_view(argv[i]) == "--cam")
      args.cam = parse_cam(argv[i + 1]);
    else if (std::string_view(argv[i]) == "--look")
      args.look = SDL_atoi(argv[i + 1]);
  return args;
}

Settings load(const std::filesystem::path& path) {
  std::ifstream file(path);
  return parse(start().set, std::string(std::istreambuf_iterator(file), {}));
}

void save(const std::filesystem::path& path, const std::string& text) {
  std::filesystem::create_directories(path.parent_path());
  if (!(std::ofstream(path) << text)) SDL_Log("cannot save %s", path.c_str());
}

// Next to the elephant, so a clean build doesn't lose them.
std::filesystem::path slot_path(int slot) {
  return std::filesystem::path(SDL_GetBasePath()) / "assets/models/arcane_elephant/tuning" /
         ("version-" + std::to_string(slot) + ".txt");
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

  const bool live = !args.shot;  // screenshots neither read nor write the saved versions
  State s = start();
  if (args.knobs)
    s.set = load(*args.knobs);
  else if (live)
    s.set = load(slot_path(s.slot));
  s.ui = live || args.panel;
  s.before = args.before;
  if (args.cam) s.cam = *args.cam;
  if (args.look) s.set.look = looks()[std::clamp<size_t>(*args.look, 1, looks().size()) - 1];
  std::string saved = text(s.set);
  int slot = s.slot;  // the one `saved` belongs to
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
    if (s.ui) {
      s = panel(s);
      if (live && !ui::busy()) {
        if (const std::string now = text(s.set); now != saved) save(slot_path(slot), saved = now);
        if (s.slot != slot) saved = text(s.set = load(slot_path(slot = s.slot)));
      }
    }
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
