// Drives the tuning panel with a simulated mouse. No window or graphics card needed.
#include "knobs.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

using Values = std::map<std::string, std::string>;

int failures = 0;

void expect(bool ok, const std::string& what) {
  if (ok) return;
  std::printf("FAIL %s\n", what.c_str());
  ++failures;
}

Values values(const Settings& s) {
  Values out;
  std::istringstream lines(text(s));
  for (std::string id, value; lines >> id && std::getline(lines, value);) out[id] = value.substr(1);
  return out;
}

std::set<std::string> changed(const Settings& a, const Settings& b) {
  const Values x = values(a), y = values(b);
  std::set<std::string> out;
  for (const auto& [id, value] : x)
    if (y.at(id) != value) out.insert(id);
  return out;
}

State frame(State s) {
  ImGuiContext& g = *ImGui::GetCurrentContext();
  g.IO.DeltaTime = 1 / 60.0f;
  ImGui::NewFrame();
  s = panel(s);
  ImGui::Render();
  for (ImTextureData* t : ImGui::GetPlatformIO().Textures) {
    if (t->Status == ImTextureStatus_OK || t->Status == ImTextureStatus_Destroyed) continue;
    t->SetTexID(1);  // pretend a graphics card took it
    t->SetStatus(ImTextureStatus_OK);
  }
  return s;
}

State frames(State s, int n) {
  for (int i = 0; i < n; ++i) s = frame(s);
  return s;
}

State drag(State s, glm::vec2 from, float dx, int button = 0) {
  ImGuiIO& io = ImGui::GetIO();
  io.AddMousePosEvent(from.x, from.y);
  s = frames(s, 2);
  io.AddMouseButtonEvent(button, true);
  s = frame(s);
  io.AddMousePosEvent(from.x + dx, from.y);
  s = frame(s);
  io.AddMouseButtonEvent(button, false);
  return frames(s, 2);
}

void close_popups() {
  if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) ImGui::ClosePopupToLevel(0, false);
}

float height() { return ImGui::FindWindowByName("Tune the elephant")->ContentSize.y; }

// One point on every widget, found by moving the mouse down the panel.
std::vector<glm::vec2> widgets(State s) {
  std::map<ImGuiID, glm::vec2> found;
  for (const float x : {100.0f, 32.0f})
    for (float y = 42; y < height() + 60; y += 4) {
      ImGui::GetIO().AddMousePosEvent(x, y);
      s = frames(s, 2);
      if (const ImGuiID id = ImGui::GetCurrentContext()->HoveredId) found.try_emplace(id, x, y);
    }
  std::vector<glm::vec2> out;
  for (const auto& [id, at] : found) out.push_back(at);
  return out;
}

// Opens every folded section, from the bottom up so the ones above stay in place.
void unfold(const State& s) {
  std::vector<glm::vec2> at = widgets(s);
  std::ranges::sort(at, std::greater{}, &glm::vec2::y);
  for (const glm::vec2 p : at) {
    const float before = height();
    frames(drag(s, p, 0), 3);
    close_popups();
    frames(s, 3);
    if (height() < before - 20) frames(drag(s, p, 0), 3);  // it was open already
  }
}

void saving() {
  const Settings base = start().set;
  expect(text(parse(base, text(base))) == text(base), "saved settings load back the same");
  for (const auto& [id, value] : values(base)) {
    std::string other = id == "mood" ? "3" : id.ends_with(".on") ? "0" : "";
    if (other.empty()) {
      std::istringstream numbers(value);
      for (float f = 0; numbers >> f;) other += (other.empty() ? "" : " ") + std::to_string(f * 0.5f + 0.13f);
    }
    const Settings s = parse(base, id + " " + other + "\n");
    expect(changed(base, s).contains(id), id + " can be loaded");
    expect(id == "mood" || changed(base, s).size() == 1, id + " changes nothing else");
    expect(text(parse(base, text(s))) == text(s), id + " survives saving and loading");
  }
  expect(values(parse(base, "light.sun 900"))["light.sun"] == "3", "a number out of range is limited");
  expect(text(parse(base, "rubbish\nlight.sun\nlight.sun x\nlight.sun nan\n\n\xff 3\nlight.sun 1 2")) == text(base),
         "lines that make no sense are skipped");
}

void mouse() {
  const State base = start();
  frames(base, 5);
  unfold(base);  // sections
  unfold(base);  // the materials inside them

  std::set<std::string> answered;
  for (const glm::vec2 at : widgets(base)) {
    const float before = height();
    const State s = drag(base, at, at.x > 50 ? 37 : 0);
    const auto moved = changed(base.set, s.set);
    expect(moved.size() <= 1, "one drag moves one knob, not " + std::to_string(moved.size()));
    answered.insert(moved.begin(), moved.end());
    close_popups();
    frames(base, 3);
    if (height() < before - 20) frames(drag(base, at, 0), 3);  // folded a section: open it again
  }
  for (const auto& [id, value] : values(base.set)) {
    const bool picker = id == "mood" || value.contains(' ');  // these open a popup instead
    expect(picker || answered.contains(id), id + " answers the mouse");
  }

  const State moved = [&] {
    State s = base;
    s.set = parse(s.set, "carving.skin 1.7");
    return s;
  }();
  int undone = 0;
  for (const glm::vec2 at : widgets(base)) undone += text(drag(moved, at, 0, 1).set) == text(base.set);
  expect(undone == 1, "right-clicking a knob puts it back");
}

void state() {
  Settings off = start().set;
  expect(text(worn(off)) == text(off), "sections that are on are left alone");
  off.carving.on = off.paint.on = off.shade.on = off.finish.on = false;
  const Settings w = worn(off);
  expect(w.carving.skin == 0 && w.paint.clean == 0 && w.shade.glint == 0 && w.finish.fringe == 0,
         "sections that are off fall back to the earlier look");

  State s = start();
  s.turn = true;
  const auto distance = [](const Camera& c) { return glm::length(glm::vec2{c.pos.x, c.pos.z}); };
  const auto aim = [](const Camera& c) { return forward(c).x * c.pos.z - forward(c).z * c.pos.x; };
  const Camera first = s.cam;
  for (int i = 0; i < 1440; ++i) s = step(s, {}, 1 / 60.0f);
  expect(std::abs(distance(s.cam) - distance(first)) < 0.01f && std::abs(aim(s.cam) - aim(first)) < 0.01f,
         "walking around keeps its distance and keeps facing the elephant");
}

}  // namespace

int main() {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1600, 6000};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  io.ConfigWindowsMoveFromTitleBarOnly = true;
  saving();
  state();
  mouse();
  std::printf("%d failed\n", failures);
  return failures > 0;
}
