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
#include <glm/vec3.hpp>

// 8-bit RGBA pixels. `srgb` marks color data (base color) as opposed to data maps (normals, roughness).
struct Image {
  glm::uvec2 size{0};
  std::vector<uint8_t> rgba;
  bool srgb = false;
};

// Linear float RGB pixels, e.g. an equirectangular sky.
struct HdrImage {
  glm::uvec2 size{0};
  std::vector<glm::vec3> rgb;
};

std::expected<Image, std::string> load_image(const std::filesystem::path& path);
std::expected<Image, std::string> load_image(std::span<const std::byte> bytes);
std::expected<HdrImage, std::string> load_hdr(const std::filesystem::path& path);

Image solid(std::array<uint8_t, 4> rgba, bool srgb);
