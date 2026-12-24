// Drives the tuning panel with a simulated mouse. No window or graphics card needed.
#include "panel.h"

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

#include "kit/knobs/fake_mouse.h"

namespace {

using Values = std::map<std::string, std::string>;

constexpr const char* window = "Tune the elephant";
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

// One frame of the panel, always from the same state, so no click affects the next.
fake_mouse::Draw showing(const State& s) {
  return [s] { panel(s); };
}

std::vector<glm::vec2> widgets(const State& s) {
  return fake_mouse::widgets(showing(s), window, {88, 20});  // the middle of the sliders, and the on/off boxes
}

// What the panel makes of a drag.
State after_drag(State s, glm::vec2 from, float dx) {
  fake_mouse::drag([&] { s = panel(s); }, from, dx);
  return s;
}

// Clicks, and if that folds a section, opens it again.
State click_open(const State& s, glm::vec2 at, float dx) {
  const float before = fake_mouse::height(window);
  const State out = after_drag(s, at, dx);
  fake_mouse::close_popups();
  fake_mouse::frame(showing(s), 3);
  if (fake_mouse::height(window) < before - 20) {
    after_drag(s, at, 0);
    fake_mouse::frame(showing(s), 3);
  }
  return out;
}

// Opens every folded section, from the bottom up so the ones above stay in place.
void unfold(const State& s) {
  std::vector<glm::vec2> at = widgets(s);
  std::ranges::sort(at, std::greater{}, &glm::vec2::y);
  for (const glm::vec2 p : at) click_open(s, p, 0);
}

void saving() {
  const Settings base = start().set;
  expect(text(parse(base, text(base))) == text(base), "saved settings load back the same");
  for (const auto& [id, value] : values(base)) {
    std::string other = id == "mood" ? " 3" : id.ends_with(".on") ? " 0" : "";
    if (other.empty()) {
      std::istringstream numbers(value);
      for (float f = 0; numbers >> f;) other.append(" ").append(std::to_string(f * 0.5f + 0.13f));
    }
    const Settings s = parse(base, id + other + "\n");
    expect(changed(base, s).contains(id), id + " can be loaded");
    expect(id == "mood" || changed(base, s).size() == 1, id + " changes nothing else");
    expect(text(parse(base, text(s))) == text(s), id + " survives saving and loading");
  }
}

void mouse() {
  const State base = start();
  fake_mouse::open({1600, 6000});
  fake_mouse::frame(showing(base), 5);
  unfold(base);  // sections
  unfold(base);  // the materials inside them

  std::set<std::string> answered;
  for (const glm::vec2 at : widgets(base)) {
    const auto moved = changed(base.set, click_open(base, at, at.x > 50 ? 37 : 0).set);
    expect(moved.size() <= 1, "one drag moves one knob, not " + std::to_string(moved.size()));
    answered.insert(moved.begin(), moved.end());
  }
  for (const auto& [id, value] : values(base.set)) {
    const bool picker = id == "mood" || value.contains(' ');  // these open a popup instead
    expect(picker || answered.contains(id), id + " answers the mouse");
  }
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
  saving();
  state();
  mouse();
  std::printf("%d failed\n", failures);
  return failures > 0;
}
