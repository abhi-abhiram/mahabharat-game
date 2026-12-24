#pragma once

#include <string>
#include <string_view>

#include "state.h"

// Settings as text, one `name value` per line.
std::string text(const Settings& s);
// Applies such text on top of `s`. Skips lines it doesn't know.
Settings parse(Settings s, std::string_view text);

// Draws the tuning panel and returns the state the user picked.
State panel(State s);
