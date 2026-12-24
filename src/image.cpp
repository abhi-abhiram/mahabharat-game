#include "image.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_GIF
#define STBI_NO_PSD
#define STBI_NO_PIC
#define STBI_NO_PNM
#include <stb_image.h>

namespace {

std::expected<Image, std::string> wrap(stbi_uc* pixels, int w, int h, const std::string& what) {
  if (!pixels) return std::unexpected(what + ": " + stbi_failure_reason());
  Image img{glm::uvec2(w, h), std::vector<uint8_t>(pixels, pixels + static_cast<size_t>(w) * h * 4)};
  stbi_image_free(pixels);
  return img;
}

}  // namespace

// Load into a local first: argument evaluation order would otherwise let wrap() see w and h before they're set.
std::expected<Image, std::string> load_image(const std::filesystem::path& path) {
  int w = 0, h = 0, n = 0;
  stbi_uc* pixels = stbi_load(path.c_str(), &w, &h, &n, 4);
  return wrap(pixels, w, h, path.string());
}

std::expected<Image, std::string> load_image(std::span<const std::byte> bytes) {
  int w = 0, h = 0, n = 0;
  const auto* data = reinterpret_cast<const stbi_uc*>(bytes.data());
  stbi_uc* pixels = stbi_load_from_memory(data, static_cast<int>(bytes.size()), &w, &h, &n, 4);
  return wrap(pixels, w, h, "embedded image");
}

Image solid(std::array<uint8_t, 4> rgba, bool srgb) { return {{1, 1}, {rgba.begin(), rgba.end()}, srgb}; }
