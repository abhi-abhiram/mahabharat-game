// Writes a small model file, loads it and looks inside. Also the test: ends with 0 if everything works.
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "kit/assets/assets.h"

namespace {

// One triangle, 2 wide and 4 tall, moved 10 to the right. `_HEAT` is a value of our own.
constexpr const char* triangle = R"({
  "asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
  "nodes": [{"mesh": 0, "translation": [10, 0, 0]}],
  "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "_HEAT": 1}, "material": 0}]}],
  "materials": [{"name": "leaf", "pbrMetallicRoughness": {"roughnessFactor": 0.5, "baseColorTexture": {"index": 0}}}],
  "textures": [{"source": 0}], "images": [{"uri": "dot.png"}],
  "accessors": [
    {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [2, 4, 0]},
    {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC3"}],
  "bufferViews": [{"buffer": 0, "byteLength": 36}, {"buffer": 0, "byteOffset": 36, "byteLength": 36}],
  "buffers": [{"uri": "triangle.bin", "byteLength": 72}]})";
constexpr std::array<float, 18> numbers{0, 0, 0, 2, 0, 0, 0, 4, 0, .1f, 0, 0, .2f, 0, 0, .3f, 0, 0};
// A PNG of one orange pixel.
constexpr std::array<unsigned char, 69> orange_dot{
    137, 80, 78, 71, 13, 10, 26,  10,  0,   0,   0,   13, 73, 72, 68, 82, 0,  0,  0,   1,   0,  0,   0,
    1,   8,  2,  0,  0,  0,  144, 119, 83,  222, 0,   0,  0,  12, 73, 68, 65, 84, 120, 218, 99, 248, 223,
    192, 0,  0,  4,  1,  1,  128, 251, 215, 203, 241, 0,  0,  0,  0,  73, 69, 78, 68,  174, 66, 96,  130};

int failures = 0;

void expect(bool ok, const std::string& what) {
  if (ok) return;
  std::printf("FAIL %s\n", what.c_str());
  ++failures;
}

void write(const std::filesystem::path& path, const void* bytes, size_t count) {
  std::ofstream(path, std::ios::binary).write(static_cast<const char*>(bytes), static_cast<std::streamsize>(count));
}

void write(const std::filesystem::path& path, std::string_view text) { write(path, text.data(), text.size()); }

void test(const std::filesystem::path& dir) {
  write(dir / "triangle.gltf", triangle);
  write(dir / "triangle.bin", numbers.data(), sizeof numbers);
  write(dir / "dot.png", orange_dot.data(), orange_dot.size());

  const auto model = assets::load(dir / "triangle.gltf");
  expect(model.has_value(), model ? "" : model.error());
  if (!model) return;

  // A model is a list of parts; each says which mesh to draw, with which material, and where.
  const assets::Part& part = model->parts.at(0);
  const assets::Mesh& mesh = model->meshes.at(part.mesh);
  const assets::Material& material = model->materials.at(part.material);
  expect(model->parts.size() == 1 && part.at[3].x == 10, "the part is where the file puts it");
  expect(mesh.verts.size() == 3 && mesh.idx.size() == 3 && mesh.verts[2].pos.y == 4, "the triangle is all there");
  expect(mesh.verts[0].color == glm::vec3{1}, "vertices are white unless the file colors them");
  expect(mesh.extra.at("_HEAT").at(1).x == .2f, "our own value came along");
  expect(material.name == "leaf" && material.rough == .5f, "the material has its name and roughness");

  const assets::Image& picture = model->images.at(material.base);
  expect(picture.srgb && picture.size == glm::uvec2{1, 1}, "the picture is loaded, and known to hold colors");
  expect(picture.rgba == std::vector<uint8_t>{255, 128, 0, 255}, "the picture is orange");

  // Six units tall, standing on the ground, centered.
  const assets::Model tall = assets::stand(*model, 6);
  const auto corner = [&](size_t i) { return glm::vec3{tall.parts[0].at * glm::vec4{mesh.verts[i].pos, 1}}; };
  expect(corner(0) == glm::vec3{-1.5f, 0, 0} && corner(2) == glm::vec3{-1.5f, 6, 0}, "stand resizes and centers");

  // Bad files give an error that names the file.
  std::filesystem::remove(dir / "dot.png");
  write(dir / "junk.glb", "not a model");
  write(dir / "empty.gltf", R"({"asset": {"version": "2.0"}})");
  for (const char* name : {"missing.glb", "junk.glb", "empty.gltf", "triangle.gltf"}) {
    const auto bad = assets::load(dir / name);
    expect(!bad && bad.error().contains(name), std::string(name) + " gives an error that names it");
  }
}

}  // namespace

int main() {
  const auto dir = std::filesystem::temp_directory_path() / "kit_assets_example";
  std::filesystem::create_directories(dir);
  test(dir);
  std::filesystem::remove_all(dir);
  std::printf("%d failed\n", failures);
  return failures > 0;
}
