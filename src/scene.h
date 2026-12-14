#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include "model.h"

// The arena blockout as one model. `floor` holds the sand maps: color, normal, ARM.
Model arena(std::vector<Image> floor);

// Everything in the level, already placed in world space.
std::expected<std::vector<Model>, std::string> world(const std::filesystem::path& assets);
