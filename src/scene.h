#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include "kit/assets/assets.h"

// The elephant, placed in world space: the detailed one first, then the earlier version to compare it with.
std::expected<std::vector<assets::Model>, std::string> world(const std::filesystem::path& folder);
