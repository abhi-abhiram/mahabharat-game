#pragma once

// Sliders, color pickers and boxes that change plain C++ values while the program runs, and save them as text.
// Needs Dear ImGui and GLM. example.cpp shows all of it in use.

#include <glm/vec3.hpp>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace knobs {

struct Knob {
  std::string id;                                 // its name in saved text; the part before the last dot is its group
  const char* label;                              // what the user reads
  const char* help;                               // shown when the mouse rests on it; may be empty
  std::variant<float*, glm::vec3*, bool*> value;  // a slider, a color or a box
  float lo = 0, hi = 1;                           // a color that may go above 1 is a light: picking keeps its strength
};

using List = std::vector<Knob>;

// `now` and `start` come from the same function, called on the values in use and on their starting values.
// `group` picks the knobs whose id begins with it.

// Draws the knobs into the current ImGui window. Changed ones turn yellow; a right-click puts one back.
void draw(const List& now, const List& start, std::string_view group = "");
void reset(const List& now, const List& start, std::string_view group = "");

// One `id value` per line.
std::string save(const List& list);
// Limits numbers to their range, and skips lines that make no sense.
void load(const List& list, std::string_view text);

}  // namespace knobs
