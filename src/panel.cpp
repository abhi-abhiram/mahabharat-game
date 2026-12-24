#include "panel.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <format>
#include <string>

#include "kit/knobs/knobs.h"

namespace {

struct SurfaceName {
  const char *id, *label;
};

constexpr std::array<SurfaceName, surface_count> surfaces{{{"skin", "Skin"},
                                                           {"gold", "Gold"},
                                                           {"red", "Red cloth"},
                                                           {"green", "Green cloth"},
                                                           {"tusks", "Tusks"},
                                                           {"gems", "Gems"},
                                                           {"eyes", "Eyes"}}};

struct View {
  const char* name;
  Camera cam;
};

std::array<View, 6> views() {
  return {{{"Whole body", start().cam},
           {"Face", {.pos = {2.6f, 4.6f, 1.9f}, .yaw = -52, .pitch = 0}},
           {"Eye", {.pos = {1.9f, 4.55f, 1.5f}, .yaw = -50, .pitch = 0, .fov = 38}},
           {"Cloth", {.pos = {-1.6f, 2.6f, 4.2f}, .yaw = 3, .pitch = -2, .fov = 42}},
           {"Side", {.pos = {0.6f, 2.9f, 9.5f}, .yaw = 0, .pitch = 1, .fov = 42}},
           {"Back", {.pos = {-7.5f, 3.2f, 5.5f}, .yaw = 54, .pitch = 0, .fov = 42}}}};
}

// Every knob except the sections' on/off boxes. Add a knob here and it can be tuned, saved and loaded.
knobs::List dials(Settings& s) {
  knobs::List out{
      {"carving.skin", "Skin wrinkles", "How deep the wrinkles and folds are. 0 is smooth, 1 is as made.",
       &s.carving.skin, 0, 2},
      {"carving.gold", "Gold ornaments", "How much the patterns stand out on the gold.", &s.carving.gold, 0, 2},
      {"carving.cloth", "Cloth pattern", "How much the embroidery stands out on the cloth.", &s.carving.cloth, 0, 2},
      {"carving.creases", "Dark lines in creases",
       "Draws darker lines inside every groove, like ink. Below 0 makes them lighter.", &s.carving.creases, -1, 1},
      {"carving.ridges", "Bright raised edges", "Brightens everything that sticks out. Below 0 makes it darker.",
       &s.carving.ridges, -1, 1},
      {"carving.corners", "Shade in corners", "Soft shade where things touch, such as under the headpiece and ears.",
       &s.carving.corners, 0, 1},

      {"paint.clean", "Clean paint", "1 is clean. 0 is the first paint, with dirt and wear.", &s.paint.clean, 0, 1},

      {"light.yaw", "Sun: left / right", "Which side the sunlight comes from.", &s.look.sun_yaw, -180, 180},
      {"light.pitch", "Sun: low / high", "Low sun gives long shadows.", &s.look.sun_pitch, 2, 89},
      {"light.sun", "Sun strength", "How bright the sunny side is.", &s.shade.sun, 0, 3},
      {"light.sun_color", "Sun color", "", &s.look.sun, 0, 100},
      {"light.shadow", "Shadow darkness", "How dark the side away from the sun gets.", &s.shade.shadow, 0, 1},
      {"light.sky", "Shadow color, from above", "", &s.look.sky, 0, 100},
      {"light.ground", "Shadow color, from below", "", &s.look.ground, 0, 100},
      {"light.bands", "Painted steps", "0 is smooth like a photo. 1 is flat steps of light, like a painting.",
       &s.shade.bands, 0, 1},
      {"light.tones", "Number of steps", "Fewer steps look more like a cartoon.", &s.shade.tones, 1, 8},
      {"light.ragged", "Rough brush edges", "How uneven the edges of the light steps are.", &s.shade.ragged, 0, 1},
      {"light.glint", "Sparkle", "Bright spots on gold and gems.", &s.shade.glint, 0, 3},
      {"light.glint_size", "Sparkle size", "", &s.shade.glint_size, 0.2f, 4},
      {"light.edge", "Outline light", "The thin bright line around the elephant.", &s.shade.edge, 0, 3},
      {"light.edge_width", "Outline width", "", &s.shade.edge_width, 0.05f, 0.8f},
      {"light.edge_soft", "Outline softness", "", &s.shade.edge_soft, 0.02f, 0.6f},
      {"light.rim", "Outline color", "", &s.look.rim, 0, 100},

      {"picture.exposure", "Brightness", "", &s.finish.exposure, -3, 3},
      {"picture.contrast", "Contrast", "The difference between dark and bright.", &s.finish.contrast, 0.8f, 2},
      {"picture.saturation", "Color strength", "0 is black and white.", &s.finish.saturation, 0, 2},
      {"picture.glow", "Glow", "Soft light around the brightest spots.", &s.finish.glow, 0, 0.6f},
      {"picture.fringe", "Color fringe", "Slight color split near the edges of the screen, like a camera lens.",
       &s.finish.fringe, 0, 4},
      {"picture.corners", "Dark screen corners", "", &s.finish.corners, 0, 0.5f},
      {"picture.backdrop", "Background brightness", "", &s.finish.backdrop, 0, 3},
      {"picture.high", "Background, top", "", &s.look.back_high, 0, 1},
      {"picture.middle", "Background, middle", "", &s.look.back_glow, 0, 1},
      {"picture.low", "Background, bottom", "", &s.look.back_low, 0, 1},
  };
  for (size_t i = 0; i < surface_count; ++i) {
    const std::string id = std::string("paint.") + surfaces[i].id;
    Tint& t = s.paint.tints[i];
    out.push_back({id + ".color", "Tint", "White keeps the painted color.", &t.color});
    out.push_back({id + ".bright", "Brightness", "", &t.bright, 0, 3});
    out.push_back({id + ".rich", "Color strength", "0 is grey.", &t.rich, 0, 2.5f});
    out.push_back({id + ".shine", "Shine", "0 is dull like chalk, 2 is polished.", &t.shine, 0, 2});
  }
  return out;
}

knobs::List switches(Settings& s) {
  return {
      {"carving.on", "##on", "Untick to see the elephant without its fine carving.", &s.carving.on},
      {"paint.on", "##on", "Untick to see the first paint.", &s.paint.on},
      {"light.on", "##on", "Untick to see the first, softer light.", &s.shade.on},
      {"picture.on", "##on", "Untick to see the first picture settings.", &s.finish.on},
  };
}

// The mood's place in looks(), from 1. Saved like a knob.
knobs::Knob mood_knob(float& place) { return {"mood", "", "", &place, 1, static_cast<float>(looks().size())}; }

// Where every knob starts, in this mood.
Settings fresh(const Look& mood) {
  const auto it = std::ranges::find(looks(), mood.name, &Look::name);
  return {.look = it == looks().end() ? looks().front() : *it};
}

void help(const char* text) {
  if (*text) ImGui::SetItemTooltip("%s", text);
}

Settings draw_dials(Settings s, std::string_view group) {
  Settings start = fresh(s.look);
  knobs::draw(dials(s), dials(start), group);
  return s;
}

Settings draw_paint(Settings s) {
  s = draw_dials(s, "paint.clean");
  for (const auto& [id, label] : surfaces) {
    if (!ImGui::TreeNode(label)) continue;
    s = draw_dials(s, std::string("paint.") + id + ".");
    ImGui::TreePop();
  }
  return s;
}

Settings draw_light(Settings s) {
  if (ImGui::BeginCombo("Mood", s.look.name)) {
    for (const Look& l : looks())
      if (ImGui::Selectable(l.name, l.name == s.look.name)) s.look = l;
    ImGui::EndCombo();
  }
  help("A ready-made set of light colors. Changes the sun and all light and background colors.");
  return draw_dials(s, "light.");
}

// A foldable part of the panel with its own on/off box and reset button.
Settings section(Settings s, const std::string& group, const char* name, bool on, Settings (*body)(Settings),
                 ImGuiTreeNodeFlags flags = 0) {
  Settings start = fresh(s.look);
  ImGui::PushID(group.c_str());
  knobs::draw(switches(s), switches(start), group);
  ImGui::SameLine();
  if (ImGui::CollapsingHeader(name, flags)) {
    ImGui::BeginDisabled(!on);
    s = body(s);
    ImGui::EndDisabled();
    if (ImGui::Button("Reset this section")) {
      knobs::reset(dials(s), dials(start), group);
      knobs::reset(switches(s), switches(start), group);
    }
    ImGui::Spacing();
  }
  ImGui::PopID();
  return s;
}

State camera(State s) {
  const auto all = views();
  for (size_t i = 0; i < all.size(); ++i) {
    if (i % 3) ImGui::SameLine();
    if (ImGui::Button(all[i].name, {112, 0})) s.cam = all[i].cam;
  }
  ImGui::Checkbox("Walk around it", &s.turn);
  help("Slowly circles the elephant.");
  ImGui::SliderFloat("Zoom", &s.cam.fov, 70.0f, 12.0f, "");
  ImGui::SliderFloat("Move speed", &s.speed, 1.0f, 20.0f, "%.0f");
  return s;
}

}  // namespace

std::string text(const Settings& settings) {
  Settings s = settings;
  float mood = static_cast<float>(std::ranges::find(looks(), s.look.name, &Look::name) - looks().begin() + 1);
  return knobs::save({mood_knob(mood)}) + knobs::save(switches(s)) + knobs::save(dials(s));
}

Settings parse(Settings s, std::string_view text) {
  float mood = 0;
  knobs::load({mood_knob(mood)}, text);
  if (mood > 0) s.look = looks()[static_cast<size_t>(mood) - 1];  // first, as the knobs below change parts of it
  knobs::load(switches(s), text);
  knobs::load(dials(s), text);
  return s;
}

State panel(State s) {
  ImGui::SetNextWindowPos({12, 12}, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize({400, ImGui::GetIO().DisplaySize.y - 24}, ImGuiCond_FirstUseEver);
  ImGui::Begin("Tune the elephant");
  ImGui::PushItemWidth(170);

  ImGui::Checkbox("Show the old version", &s.before);
  help("Compare with the elephant before these changes. Your settings are kept.");
  ImGui::Checkbox("Plain grey clay", &s.set.paint.clay);
  help("Hides all colors, so you can judge the shape and carving alone.");

  ImGui::SeparatorText("Camera");
  s = camera(s);

  ImGui::SeparatorText("Knobs");
  if (s.before) ImGui::TextColored({1, 0.6f, 0.4f, 1}, "Showing the old version: knobs do nothing.");
  ImGui::BeginDisabled(s.before);
  s.set = section(
      s.set, "carving.", "Carving", s.set.carving.on, [](Settings v) { return draw_dials(v, "carving."); },
      ImGuiTreeNodeFlags_DefaultOpen);
  s.set = section(s.set, "paint.", "Paint and colors", s.set.paint.on, draw_paint);
  s.set = section(s.set, "light.", "Light", s.set.shade.on, draw_light);
  s.set = section(s.set, "picture.", "Whole picture", s.set.finish.on,
                  [](Settings v) { return draw_dials(v, "picture."); });
  ImGui::EndDisabled();

  ImGui::SeparatorText("My versions");
  for (int i = 1; i <= 3; ++i) {
    ImGui::RadioButton(std::format("Version {}", i).c_str(), &s.slot, i);
    if (i < 3) ImGui::SameLine();
  }
  ImGui::TextDisabled("Every change is saved by itself.");
  if (ImGui::Button("Start over...")) ImGui::OpenPopup("reset");
  if (ImGui::BeginPopup("reset")) {
    ImGui::Text("Put every knob of version %d back?", s.slot);
    if (ImGui::Button("Yes, start over")) {
      s.set = fresh(looks().front());
      ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("No")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }

  ImGui::SeparatorText("Help");
  ImGui::TextDisabled("Yellow name: you changed it");
  ImGui::TextDisabled("Right-click a knob: undo that change");
  ImGui::TextDisabled("Hold right mouse + W A S D: fly around");
  ImGui::TextDisabled("F1: hide this panel    F12: save a picture");
  if (ImGui::TreeNode("For developers")) {
    const float fps = ImGui::GetIO().Framerate;
    ImGui::Text("%.0f fps  %.2f ms", fps, 1000.0f / fps);
    ImGui::Text("%.2f,%.2f,%.2f,%.0f,%.0f  fov %.0f", s.cam.pos.x, s.cam.pos.y, s.cam.pos.z, s.cam.yaw, s.cam.pitch,
                s.cam.fov);
    ImGui::Checkbox("show shadow cascades", &s.cascades);
    ImGui::TreePop();
  }
  ImGui::PopItemWidth();
  ImGui::End();
  return s;
}
