// Tunes a lamp. Shows how to use knobs, and tests them: ends with 0 if everything works.
#include <imgui.h>

#include <cstdio>

#include "kit/knobs/fake_mouse.h"
#include "kit/knobs/knobs.h"

namespace {

// 1. Any plain struct with your values.
struct Lamp {
  bool on = true;
  float height = 2;
  glm::vec3 color{8, 4, 2};
};

// 2. One function that lists its knobs.
knobs::List lamp_knobs(Lamp& l) {
  return {
      {"lamp.on", "On", "", &l.on},
      {"lamp.height", "Height", "In meters.", &l.height, 0, 5},
      {"lamp.color", "Color", "", &l.color, 0, 100},
  };
}

// 3. Draw them every frame, between ImGui's Begin and End.
Lamp lamp_panel(Lamp l) {
  Lamp start;
  ImGui::Begin("Lamp");
  knobs::draw(lamp_knobs(l), lamp_knobs(start));
  ImGui::End();
  return l;
}

// 4. Save and load.
std::string lamp_text(Lamp l) { return knobs::save(lamp_knobs(l)); }

Lamp lamp_from(std::string_view text) {
  Lamp l;
  knobs::load(lamp_knobs(l), text);
  return l;
}

int failures = 0;

void expect(bool ok, const char* what) {
  if (ok) return;
  std::printf("FAIL %s\n", what);
  ++failures;
}

void test_text() {
  expect(lamp_text({}) == "lamp.on 1\nlamp.height 2\nlamp.color 8 4 2\n", "text is one `id value` per line");
  const char* other = "lamp.on 0\nlamp.height 3.25\nlamp.color 1 0.5 0\n";
  expect(lamp_text(lamp_from(other)) == other, "saved text loads back the same");
  expect(lamp_from("lamp.height 900").height == 5, "a number out of range is limited");
  expect(lamp_text(lamp_from("rubbish\n\nlamp.height\nlamp.height x\nlamp.height nan\nlamp.color 1 2\n\xff 3")) ==
             lamp_text({}),
         "lines that make no sense are skipped");

  Lamp now = lamp_from(other), start;
  knobs::reset(lamp_knobs(now), lamp_knobs(start), "lamp.h");
  expect(now.height == 2 && !now.on, "reset only touches its group");
}

void test_mouse() {
  Lamp lamp;
  const auto draw = [&] { lamp = lamp_panel(lamp); };
  fake_mouse::open({800, 600});
  fake_mouse::frame(draw, 5);

  const std::vector<glm::vec2> at = fake_mouse::widgets(draw, "Lamp", {15});
  int boxes = 0, sliders = 0, undone = 0;
  for (const glm::vec2 p : at) {
    lamp = {};
    fake_mouse::drag(draw, p, 0);
    boxes += !lamp.on;
    fake_mouse::close_popups();
    lamp = {};
    fake_mouse::drag(draw, p, 50);
    sliders += lamp.height != 2;
    fake_mouse::close_popups();
    lamp = {.height = 4};
    fake_mouse::drag(draw, p, 0, 1);
    undone += lamp.height == 2;
    fake_mouse::close_popups();
  }
  expect(boxes == 1, "clicking the box turns the lamp off");
  expect(sliders == 1, "dragging the slider changes the height");
  expect(undone == 1, "a right-click puts the height back");
}

}  // namespace

int main() {
  test_text();
  test_mouse();
  std::printf("%d failed\n", failures);
  return failures > 0;
}
