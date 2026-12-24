#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

// 8-bit RGBA pixels. `srgb` marks color data (base color) as opposed to data maps (normals, roughness).
struct Image {
  glm::uvec2 size{0};
  std::vector<uint8_t> rgba;
  bool srgb = false;
};

std::expected<Image, std::string> load_image(const std::filesystem::path& path);
std::expected<Image, std::string> load_image(std::span<const std::byte> bytes);

Image solid(std::array<uint8_t, 4> rgba, bool srgb);
