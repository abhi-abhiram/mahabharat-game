#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>

#include "rhi/sdlgpu/types.h"
#include "ui.h"

namespace ui {

Ui::~Ui() {
  if (!live) return;
  ImGui_ImplSDLGPU3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
}

std::expected<Ui, std::string> init(rhi::Gpu& g, SDL_Window* window) {
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::StyleColorsDark();

  if (!ImGui_ImplSDL3_InitForSDLGPU(window)) return std::unexpected("imgui sdl3 init failed");

  ImGui_ImplSDLGPU3_InitInfo info{};
  info.Device = g.dev;
  info.ColorTargetFormat = g.screen;
  if (!ImGui_ImplSDLGPU3_Init(&info)) return std::unexpected("imgui sdlgpu init failed");

  return Ui(true);
}

void feed(const SDL_Event& e) { ImGui_ImplSDL3_ProcessEvent(&e); }
bool wants_mouse() { return ImGui::GetIO().WantCaptureMouse; }
bool wants_keys() { return ImGui::GetIO().WantCaptureKeyboard; }

void begin() {
  ImGui_ImplSDLGPU3_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();
}

void draw(rhi::Frame& f, rhi::Texture& target) {
  ImGui::Render();
  ImDrawData* data = ImGui::GetDrawData();
  ImGui_ImplSDLGPU3_PrepareDrawData(data, f.cmd);
  auto p = rhi::pass(f, target, nullptr, std::nullopt);
  ImGui_ImplSDLGPU3_RenderDrawData(data, f.cmd, p->pass);
}

}  // namespace ui
