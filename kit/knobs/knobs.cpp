#include "kit/knobs/knobs.h"

#include <imgui.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace knobs {
namespace {

constexpr ImVec4 changed_color{1, 0.82f, 0.45f, 1};

std::vector<float> read(const Knob& k) {
  if (const auto* number = std::get_if<float*>(&k.value)) return {**number};
  if (const auto* box = std::get_if<bool*>(&k.value)) return {**box ? 1.0f : 0.0f};
  const glm::vec3 c = *std::get<glm::vec3*>(k.value);
  return {c.x, c.y, c.z};
}

// Expects as many numbers as read() gives.
void write(const Knob& k, const std::vector<float>& v) {
  if (const auto* number = std::get_if<float*>(&k.value))
    **number = v[0];
  else if (const auto* box = std::get_if<bool*>(&k.value))
    **box = v[0] != 0;
  else
    *std::get<glm::vec3*>(k.value) = {v[0], v[1], v[2]};
}

float brightest(glm::vec3 c) { return std::max({c.x, c.y, c.z, 1e-3f}); }

// Values are linear, but a color is picked the way it looks on screen.
void draw_color(const Knob& k, glm::vec3& value) {
  const bool light = k.hi > 1;
  const float power = light ? brightest(value) : 1;
  glm::vec3 shown = glm::pow(glm::max(value / power, 0.0f), glm::vec3{1 / 2.2f});
  if (ImGui::ColorEdit3(k.label, glm::value_ptr(shown), ImGuiColorEditFlags_NoInputs))
    value = glm::pow(shown / (light ? brightest(shown) : 1), glm::vec3{2.2f}) * power;
}

void draw_one(const Knob& now, const Knob& start) {
  const bool changed = read(now) != read(start);
  ImGui::PushID(now.id.c_str());
  if (changed) ImGui::PushStyleColor(ImGuiCol_Text, changed_color);
  if (const auto* number = std::get_if<float*>(&now.value))
    ImGui::SliderFloat(now.label, *number, now.lo, now.hi, now.hi > 60 ? "%.0f" : "%.2f", ImGuiSliderFlags_AlwaysClamp);
  else if (const auto* box = std::get_if<bool*>(&now.value))
    ImGui::Checkbox(now.label, *box);
  else
    draw_color(now, *std::get<glm::vec3*>(now.value));
  if (changed) ImGui::PopStyleColor();
  if (*now.help) ImGui::SetItemTooltip("%s", now.help);
  if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) write(now, read(start));
  ImGui::PopID();
}

std::vector<std::string_view> split(std::string_view text, char at) {
  std::vector<std::string_view> out;
  for (size_t end = text.find(at); end != std::string_view::npos; end = text.find(at)) {
    out.push_back(text.substr(0, end));
    text.remove_prefix(end + 1);
  }
  out.push_back(text);
  return out;
}

// Not a number when the word isn't one.
float number(std::string_view word) {
  float v = NAN;
  std::from_chars(word.data(), word.data() + word.size(), v);
  return v;
}

}  // namespace

void draw(const List& now, const List& start, std::string_view group) {
  for (size_t i = 0; i < now.size(); ++i)
    if (now[i].id.starts_with(group)) draw_one(now[i], start[i]);
}

void reset(const List& now, const List& start, std::string_view group) {
  for (size_t i = 0; i < now.size(); ++i)
    if (now[i].id.starts_with(group)) write(now[i], read(start[i]));
}

std::string save(const List& list) {
  std::string out;
  for (const Knob& k : list) {
    out += k.id;
    for (const float v : read(k)) out += std::format(" {}", v);
    out += '\n';
  }
  return out;
}

void load(const List& list, std::string_view text) {
  for (const std::string_view line : split(text, '\n')) {
    const auto words = split(line, ' ');
    const auto knob = std::ranges::find(list, words[0], &Knob::id);
    if (knob == list.end() || words.size() != read(*knob).size() + 1) continue;

    std::vector<float> values;
    for (size_t i = 1; i < words.size(); ++i) values.push_back(std::clamp(number(words[i]), knob->lo, knob->hi));
    if (std::ranges::all_of(values, [](float v) { return std::isfinite(v); })) write(*knob, values);
  }
}

}  // namespace knobs
