#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include "model.h"

// The elephant, placed in world space: the detailed one first, then the earlier version to compare it with.
std::expected<std::vector<Model>, std::string> world(const std::filesystem::path& assets);
