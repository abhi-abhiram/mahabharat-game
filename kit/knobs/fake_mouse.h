#pragma once

// Runs a Dear ImGui panel without a window or graphics card, and moves a pretend mouse over it. For tests.
// `draw` is whatever draws one frame of the panel.

#include <imgui.h>
#include <imgui_internal.h>

#include <functional>
#include <glm/vec2.hpp>
#include <map>
#include <vector>

namespace fake_mouse {

using Draw = std::function<void()>;

inline void open(glm::vec2 screen) {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {screen.x, screen.y};
  io.IniFilename = nullptr;
  io.ConfigWindowsMoveFromTitleBarOnly = true;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
}

inline void frame(const Draw& draw, int times = 1) {
  for (int i = 0; i < times; ++i) {
    ImGui::GetIO().DeltaTime = 1 / 60.0f;
    ImGui::NewFrame();
    draw();
    ImGui::Render();
    for (ImTextureData* t : ImGui::GetPlatformIO().Textures) {
      if (t->Status == ImTextureStatus_OK || t->Status == ImTextureStatus_Destroyed) continue;
      t->SetTexID(1);  // pretend a graphics card took it
      t->SetStatus(ImTextureStatus_OK);
    }
  }
}

// Presses a button (0: left, 1: right), moves sideways by `dx` and lets go.
inline void drag(const Draw& draw, glm::vec2 from, float dx, int button = 0) {
  ImGuiIO& io = ImGui::GetIO();
  io.AddMousePosEvent(from.x, from.y);
  frame(draw, 2);
  io.AddMouseButtonEvent(button, true);
  frame(draw);
  io.AddMousePosEvent(from.x + dx, from.y);
  frame(draw);
  io.AddMouseButtonEvent(button, false);
  frame(draw, 2);
}

inline float height(const char* window) { return ImGui::FindWindowByName(window)->ContentSize.y; }

// One point on every widget, found by moving the mouse down the window at each distance from its left edge in
// `columns`.
inline std::vector<glm::vec2> widgets(const Draw& draw, const char* window, const std::vector<float>& columns) {
  const ImVec2 corner = ImGui::FindWindowByName(window)->Pos;
  std::map<ImGuiID, glm::vec2> found;
  for (const float x : columns)
    for (float y = 30; y < height(window) + 60; y += 4) {
      ImGui::GetIO().AddMousePosEvent(corner.x + x, corner.y + y);
      frame(draw, 2);
      if (const ImGuiID id = ImGui::GetCurrentContext()->HoveredId) found.try_emplace(id, corner.x + x, corner.y + y);
    }
  std::vector<glm::vec2> out;
  out.reserve(found.size());
  for (const auto& [id, at] : found) out.push_back(at);
  return out;
}

inline void close_popups() {
  if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) ImGui::ClosePopupToLevel(0, false);
}

}  // namespace fake_mouse
