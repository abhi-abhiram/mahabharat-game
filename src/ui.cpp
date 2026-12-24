#include "ui.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>

#include "kit/gpu/sdl.h"

namespace ui {

Ui::~Ui() {
  if (!live) return;
  ImGui_ImplSDLGPU3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
}

std::expected<Ui, std::string> init(gpu::Card& card, SDL_Window* window) {
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;  // a near miss on a slider must not drag the panel
  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();
  style.FontSizeBase = 17;
  style.FrameRounding = style.GrabRounding = style.WindowRounding = 5;
  style.ItemSpacing = {8, 6};
  style.Colors[ImGuiCol_WindowBg].w = 0.88f;

  if (!ImGui_ImplSDL3_InitForSDLGPU(window)) return std::unexpected("imgui sdl3 init failed");

  ImGui_ImplSDLGPU3_InitInfo info{};
  info.Device = card.dev;
  info.ColorTargetFormat = card.screen;
  if (!ImGui_ImplSDLGPU3_Init(&info)) return std::unexpected("imgui sdlgpu init failed");

  return Ui(true);
}

void feed(const SDL_Event& e) { ImGui_ImplSDL3_ProcessEvent(&e); }
bool wants_mouse() { return ImGui::GetIO().WantCaptureMouse; }
bool wants_keys() { return ImGui::GetIO().WantCaptureKeyboard; }
bool busy() { return ImGui::IsAnyItemActive(); }

void begin() {
  ImGui_ImplSDLGPU3_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();
}

void draw(gpu::Frame& f, gpu::Texture& target) {
  ImGui::Render();
  ImDrawData* data = ImGui::GetDrawData();
  ImGui_ImplSDLGPU3_PrepareDrawData(data, f.cmd);
  auto p = gpu::pass(f, {.color = &target});
  ImGui_ImplSDLGPU3_RenderDrawData(data, f.cmd, p->pass);
}

}  // namespace ui
