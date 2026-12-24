#include "knobs.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <functional>
#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <ranges>
#include <span>
#include <vector>

namespace {

enum Section { carving, paint, light, picture, section_count };

struct Knob {
  Section section;
  std::string id;
  const char* label;
  const char* help;
  float lo, hi;
  std::function<std::span<float>(Settings&)> at;  // one number for a slider, three for a color
};

struct Toggle {
  const char* id;
  std::function<bool&(Settings&)> at;
};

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

const std::array<View, 6> views{{{"Whole body", start().cam},
                                 {"Face", {.pos = {2.6f, 4.6f, 1.9f}, .yaw = -52, .pitch = 0}},
                                 {"Eye", {.pos = {1.9f, 4.55f, 1.5f}, .yaw = -50, .pitch = 0, .fov = 38}},
                                 {"Cloth", {.pos = {-1.6f, 2.6f, 4.2f}, .yaw = 3, .pitch = -2, .fov = 42}},
                                 {"Side", {.pos = {0.6f, 2.9f, 9.5f}, .yaw = 0, .pitch = 1, .fov = 42}},
                                 {"Back", {.pos = {-7.5f, 3.2f, 5.5f}, .yaw = 54, .pitch = 0, .fov = 42}}}};

const std::vector<Knob>& knobs() {
  static const std::vector<Knob> all = [] {
    const auto one = [](auto pick) { return [pick](Settings& s) { return std::span<float>{&pick(s), 1}; }; };
    const auto color = [](auto pick) {
      return [pick](Settings& s) { return std::span<float>{glm::value_ptr(pick(s)), 3}; };
    };
#define AT(field) [](Settings& s) -> auto& { return s.field; }
    std::vector<Knob> k{
        {carving, "carving.skin", "Skin wrinkles", "How deep the wrinkles and folds are. 0 is smooth, 1 is as made.", 0,
         2, one(AT(carving.skin))},
        {carving, "carving.gold", "Gold ornaments", "How much the patterns stand out on the gold.", 0, 2,
         one(AT(carving.gold))},
        {carving, "carving.cloth", "Cloth pattern", "How much the embroidery stands out on the cloth.", 0, 2,
         one(AT(carving.cloth))},
        {carving, "carving.creases", "Dark lines in creases",
         "Draws darker lines inside every groove, like ink. Below 0 makes them lighter.", -1, 1,
         one(AT(carving.creases))},
        {carving, "carving.ridges", "Bright raised edges",
         "Brightens everything that sticks out. Below 0 makes it darker.", -1, 1, one(AT(carving.ridges))},
        {carving, "carving.corners", "Shade in corners",
         "Soft shade where things touch, such as under the headpiece and ears.", 0, 1, one(AT(carving.corners))},

        {paint, "paint.clean", "Clean paint", "1 is clean. 0 is the first paint, with dirt and wear.", 0, 1,
         one(AT(paint.clean))},

        {light, "light.yaw", "Sun: left / right", "Which side the sunlight comes from.", -180, 180,
         one(AT(look.sun_yaw))},
        {light, "light.pitch", "Sun: low / high", "Low sun gives long shadows.", 2, 89, one(AT(look.sun_pitch))},
        {light, "light.sun", "Sun strength", "How bright the sunny side is.", 0, 3, one(AT(shade.sun))},
        {light, "light.sun_color", "Sun color", "", 0, 100, color(AT(look.sun))},
        {light, "light.shadow", "Shadow darkness", "How dark the side away from the sun gets.", 0, 1,
         one(AT(shade.shadow))},
        {light, "light.sky", "Shadow color, from above", "", 0, 100, color(AT(look.sky))},
        {light, "light.ground", "Shadow color, from below", "", 0, 100, color(AT(look.ground))},
        {light, "light.bands", "Painted steps", "0 is smooth like a photo. 1 is flat steps of light, like a painting.",
         0, 1, one(AT(shade.bands))},
        {light, "light.tones", "Number of steps", "Fewer steps look more like a cartoon.", 1, 8, one(AT(shade.tones))},
        {light, "light.ragged", "Rough brush edges", "How uneven the edges of the light steps are.", 0, 1,
         one(AT(shade.ragged))},
        {light, "light.glint", "Sparkle", "Bright spots on gold and gems.", 0, 3, one(AT(shade.glint))},
        {light, "light.glint_size", "Sparkle size", "", 0.2f, 4, one(AT(shade.glint_size))},
        {light, "light.edge", "Outline light", "The thin bright line around the elephant.", 0, 3, one(AT(shade.edge))},
        {light, "light.edge_width", "Outline width", "", 0.05f, 0.8f, one(AT(shade.edge_width))},
        {light, "light.edge_soft", "Outline softness", "", 0.02f, 0.6f, one(AT(shade.edge_soft))},
        {light, "light.rim", "Outline color", "", 0, 100, color(AT(look.rim))},

        {picture, "picture.exposure", "Brightness", "", -3, 3, one(AT(finish.exposure))},
        {picture, "picture.contrast", "Contrast", "The difference between dark and bright.", 0.8f, 2,
         one(AT(finish.contrast))},
        {picture, "picture.saturation", "Color strength", "0 is black and white.", 0, 2, one(AT(finish.saturation))},
        {picture, "picture.glow", "Glow", "Soft light around the brightest spots.", 0, 0.6f, one(AT(finish.glow))},
        {picture, "picture.fringe", "Color fringe",
         "Slight color split near the edges of the screen, like a camera lens.", 0, 4, one(AT(finish.fringe))},
        {picture, "picture.corners", "Dark screen corners", "", 0, 0.5f, one(AT(finish.corners))},
        {picture, "picture.backdrop", "Background brightness", "", 0, 3, one(AT(finish.backdrop))},
        {picture, "picture.high", "Background, top", "", 0, 1, color(AT(look.back_high))},
        {picture, "picture.middle", "Background, middle", "", 0, 1, color(AT(look.back_glow))},
        {picture, "picture.low", "Background, bottom", "", 0, 1, color(AT(look.back_low))},
    };
#undef AT
    for (size_t i = 0; i < surface_count; ++i) {
      const std::string id = std::string("paint.") + surfaces[i].id;
      const auto tint = [i](auto member) {
        return [i, member](Settings& s) -> auto& { return s.paint.tints[i].*member; };
      };
      k.push_back({paint, id + ".color", "Tint", "White keeps the painted color.", 0, 1, color(tint(&Tint::color))});
      k.push_back({paint, id + ".bright", "Brightness", "", 0, 3, one(tint(&Tint::bright))});
      k.push_back({paint, id + ".rich", "Color strength", "0 is grey.", 0, 2.5f, one(tint(&Tint::rich))});
      k.push_back(
          {paint, id + ".shine", "Shine", "0 is dull like chalk, 2 is polished.", 0, 2, one(tint(&Tint::shine))});
    }
    return k;
  }();
  return all;
}

const std::array<Toggle, section_count>& toggles() {
  static const std::array<Toggle, section_count> all{
      {{"carving.on", [](Settings& s) -> bool& { return s.carving.on; }},
       {"paint.on", [](Settings& s) -> bool& { return s.paint.on; }},
       {"light.on", [](Settings& s) -> bool& { return s.shade.on; }},
       {"picture.on", [](Settings& s) -> bool& { return s.finish.on; }}}};
  return all;
}

// Where every knob starts, in this mood.
Settings fresh(const Look& mood) {
  const auto it = std::ranges::find(looks(), mood.name, &Look::name);
  return {.look = it == looks().end() ? looks().front() : *it};
}

bool same(std::span<const float> a, std::span<const float> b) { return std::ranges::equal(a, b); }

void help(const char* text) {
  if (*text) ImGui::SetItemTooltip("%s", text);
}

// Picks a color the way it looks on screen. Lights keep their strength, which has its own knob.
void swatch(const Knob& k, std::span<float> at) {
  const glm::vec3 c = glm::make_vec3(at.data());
  const float power = k.hi > 1 ? std::max({c.x, c.y, c.z, 1e-3f}) : 1.0f;
  glm::vec3 shown = glm::pow(glm::max(c / power, 0.0f), glm::vec3{1 / 2.2f});
  if (!ImGui::ColorEdit3(k.label, glm::value_ptr(shown), ImGuiColorEditFlags_NoInputs)) return;
  const float top = k.hi > 1 ? std::max({shown.x, shown.y, shown.z, 1e-3f}) : 1.0f;
  const glm::vec3 out = glm::pow(shown / top, glm::vec3{2.2f}) * power;
  std::ranges::copy(std::span{glm::value_ptr(out), 3}, at.begin());
}

Settings draw(const Knob& k, Settings s) {
  Settings base = fresh(s.look);
  const auto at = k.at(s), start = k.at(base);
  const bool moved = !same(at, start);
  ImGui::PushID(k.id.c_str());
  if (moved) ImGui::PushStyleColor(ImGuiCol_Text, {1, 0.82f, 0.45f, 1});
  if (at.size() == 3)
    swatch(k, at);
  else
    ImGui::SliderFloat(k.label, at.data(), k.lo, k.hi, k.hi > 60 ? "%.0f" : "%.2f", ImGuiSliderFlags_AlwaysClamp);
  if (moved) ImGui::PopStyleColor();
  help(k.help);
  if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) std::ranges::copy(start, at.begin());
  ImGui::PopID();
  return s;
}

Settings draw(std::string_view prefix, Settings s) {
  for (const Knob& k : knobs())
    if (k.id.starts_with(prefix)) s = draw(k, std::move(s));
  return s;
}

Settings reset(Section section, Settings s) {
  Settings base = fresh(s.look);
  for (const Knob& k : knobs())
    if (k.section == section) std::ranges::copy(k.at(base), k.at(s).begin());
  toggles()[section].at(s) = true;
  return s;
}

// A foldable part of the panel with its own on/off box and reset button.
Settings section(Section id, const char* name, const char* off, Settings s, Settings (*body)(Settings)) {
  ImGui::PushID(id);
  ImGui::Checkbox("##on", &toggles()[id].at(s));
  help(off);
  ImGui::SameLine();
  if (ImGui::CollapsingHeader(name, id == carving ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
    ImGui::BeginDisabled(!toggles()[id].at(s));
    s = body(std::move(s));
    ImGui::EndDisabled();
    if (ImGui::Button("Reset this section")) s = reset(id, std::move(s));
    ImGui::Spacing();
  }
  ImGui::PopID();
  return s;
}

Settings paint_body(Settings s) {
  s = draw("paint.clean", std::move(s));
  for (const auto& [id, label] : surfaces) {
    if (!ImGui::TreeNode(label)) continue;
    s = draw(std::string("paint.") + id + ".", std::move(s));
    ImGui::TreePop();
  }
  return s;
}

Settings light_body(Settings s) {
  if (ImGui::BeginCombo("Mood", s.look.name)) {
    for (const Look& l : looks())
      if (ImGui::Selectable(l.name, l.name == s.look.name)) s.look = l;
    ImGui::EndCombo();
  }
  help("A ready-made set of light colors. Changes the sun and all light and background colors.");
  return draw("light.", std::move(s));
}

State camera(State s) {
  for (size_t i = 0; i < views.size(); ++i) {
    if (i % 3) ImGui::SameLine();
    if (ImGui::Button(views[i].name, {112, 0})) s.cam = views[i].cam;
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
  std::string out =
      std::format("mood {}\n", std::ranges::find(looks(), s.look.name, &Look::name) - looks().begin() + 1);
  for (const Toggle& t : toggles()) out += std::format("{} {}\n", t.id, t.at(s) ? 1 : 0);
  for (const Knob& k : knobs()) {
    out += k.id;
    for (const float v : k.at(s)) out += std::format(" {}", v);
    out += '\n';
  }
  return out;
}

Settings parse(Settings s, std::string_view text) {
  const auto number = [](std::string_view word) {
    float v = NAN;
    std::from_chars(word.data(), word.data() + word.size(), v);
    return v;
  };
  for (const auto row : text | std::views::split('\n')) {
    const auto words = std::string_view(row) | std::views::split(' ') |
                       std::views::transform([](auto w) { return std::string_view(w); }) |
                       std::ranges::to<std::vector>();
    const auto values = words | std::views::drop(1) | std::views::transform(number) | std::ranges::to<std::vector>();
    if (values.empty() || !std::ranges::all_of(values, [](float v) { return std::isfinite(v); })) continue;

    if (words[0] == "mood")
      s.look = looks()[static_cast<size_t>(std::clamp(values[0], 1.0f, static_cast<float>(looks().size()))) - 1];
    for (const Toggle& t : toggles())
      if (words[0] == t.id) t.at(s) = values[0] != 0;
    for (const Knob& k : knobs()) {
      const auto at = k.at(s);
      if (words[0] == k.id && values.size() == at.size())
        std::ranges::transform(values, at.begin(), [&](float v) { return std::clamp(v, k.lo, k.hi); });
    }
  }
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
  s.set = section(carving, "Carving", "Untick to see the elephant without its fine carving.", std::move(s.set),
                  [](Settings v) { return draw("carving.", std::move(v)); });
  s.set = section(paint, "Paint and colors", "Untick to see the first paint.", std::move(s.set), paint_body);
  s.set = section(light, "Light", "Untick to see the first, softer light.", std::move(s.set), light_body);
  s.set = section(picture, "Whole picture", "Untick to see the first picture settings.", std::move(s.set),
                  [](Settings v) { return draw("picture.", std::move(v)); });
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
