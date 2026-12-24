#include "kit/assets/assets.h"

#include <algorithm>
#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <limits>
#include <span>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_GIF
#define STBI_NO_PSD
#define STBI_NO_PIC
#define STBI_NO_PNM
#include <stb_image.h>

namespace assets {
namespace {

using ImageResult = std::expected<Image, std::string>;

ImageResult decode(std::span<const std::byte> file) {
  int w = 0, h = 0, n = 0;
  const auto* data = reinterpret_cast<const stbi_uc*>(file.data());
  stbi_uc* pixels = stbi_load_from_memory(data, static_cast<int>(file.size()), &w, &h, &n, 4);
  if (!pixels) return std::unexpected(std::string("picture: ") + stbi_failure_reason());
  Image img{glm::uvec2(w, h), std::vector<uint8_t>(pixels, pixels + static_cast<size_t>(w) * h * 4)};
  stbi_image_free(pixels);
  return img;
}

ImageResult image(const fastgltf::Asset& a, const fastgltf::Image& img) {
  if (const auto* own = std::get_if<fastgltf::sources::Array>(&img.data)) return decode(own->bytes);
  if (const auto* shared = std::get_if<fastgltf::sources::BufferView>(&img.data)) {
    const auto& view = a.bufferViews[shared->bufferViewIndex];
    if (const auto* buffer = std::get_if<fastgltf::sources::Array>(&a.buffers[view.bufferIndex].data))
      return decode(std::span{buffer->bytes}.subspan(view.byteOffset, view.byteLength));
  }
  return std::unexpected("picture: stored in a way that isn't supported");
}

template <class Info>
int image_of(const fastgltf::Asset& a, const Info& info) {
  if (!info) return -1;
  const auto& tex = a.textures[info->textureIndex];
  return tex.imageIndex ? static_cast<int>(*tex.imageIndex) : -1;
}

Material material(const fastgltf::Asset& a, const fastgltf::Material& m) {
  return {
      .name = std::string(m.name),
      .color = glm::make_vec4(m.pbrData.baseColorFactor.data()),
      .metal = m.pbrData.metallicFactor,
      .rough = m.pbrData.roughnessFactor,
      .base = image_of(a, m.pbrData.baseColorTexture),
      .normal = image_of(a, m.normalTexture),
      .mr = image_of(a, m.pbrData.metallicRoughnessTexture),
      .ao = image_of(a, m.occlusionTexture),
  };
}

// Visits a value of every vertex, if the file has it.
template <class T, class F>
void each(const fastgltf::Asset& a, const fastgltf::Primitive& p, std::string_view name, F f) {
  const auto it = p.findAttribute(name);
  if (it != p.attributes.end()) fastgltf::iterateAccessorWithIndex<T>(a, a.accessors[it->accessorIndex], f);
}

// The same for values that may have three or four numbers.
template <class F>
void each_wide(const fastgltf::Asset& a, const fastgltf::Primitive& p, std::string_view name, F f) {
  const auto it = p.findAttribute(name);
  if (it == p.attributes.end()) return;
  const auto type = a.accessors[it->accessorIndex].type;
  if (type == fastgltf::AccessorType::Vec4) each<glm::vec4>(a, p, name, f);
  if (type == fastgltf::AccessorType::Vec3)
    each<glm::vec3>(a, p, name, [&](glm::vec3 v, size_t i) { f(glm::vec4{v, 1}, i); });
}

Mesh mesh(const fastgltf::Asset& a, const fastgltf::Primitive& p) {
  Mesh m;
  m.verts.resize(a.accessors[p.findAttribute("POSITION")->accessorIndex].count);
  each<glm::vec3>(a, p, "POSITION", [&](glm::vec3 v, size_t i) { m.verts[i].pos = v; });
  each<glm::vec3>(a, p, "NORMAL", [&](glm::vec3 v, size_t i) { m.verts[i].normal = v; });
  each<glm::vec2>(a, p, "TEXCOORD_0", [&](glm::vec2 v, size_t i) { m.verts[i].uv = v; });
  each_wide(a, p, "COLOR_0", [&](glm::vec4 v, size_t i) { m.verts[i].color = v; });
  for (const auto& attribute : p.attributes) {
    if (!attribute.name.starts_with('_')) continue;
    std::vector<glm::vec4> values(m.verts.size());
    each_wide(a, p, attribute.name, [&](glm::vec4 v, size_t i) { values[i] = v; });
    m.extra.emplace(attribute.name, std::move(values));
  }
  const auto& indices = a.accessors[*p.indicesAccessor];
  m.idx.resize(indices.count);
  fastgltf::copyFromAccessor<uint32_t>(a, indices, m.idx.data());
  return m;
}

}  // namespace

std::expected<Model, std::string> load(const std::filesystem::path& path) {
  const auto fail = [&](std::string_view why) { return std::unexpected(path.string() + ": " + std::string(why)); };
  auto data = fastgltf::GltfDataBuffer::FromPath(path);
  if (data.error() != fastgltf::Error::None) return fail("cannot read the file");

  fastgltf::Parser parser;
  constexpr auto options = fastgltf::Options::LoadExternalBuffers | fastgltf::Options::LoadExternalImages |
                           fastgltf::Options::GenerateMeshIndices;
  auto asset = parser.loadGltf(data.get(), path.parent_path(), options);
  if (asset.error() != fastgltf::Error::None) return fail(fastgltf::getErrorMessage(asset.error()));
  const fastgltf::Asset& a = asset.get();

  Model model;
  for (const auto& img : a.images) {
    auto decoded = image(a, img);
    if (!decoded) return fail(decoded.error());
    model.images.push_back(std::move(*decoded));
  }

  for (const auto& m : a.materials) model.materials.push_back(material(a, m));
  for (const auto& m : model.materials)
    if (m.base >= 0) model.images[m.base].srgb = true;
  const auto plain = static_cast<uint32_t>(model.materials.size());  // for parts that name no material
  model.materials.emplace_back();

  std::vector<std::vector<Part>> parts_of(a.meshes.size());
  for (size_t i = 0; i < a.meshes.size(); ++i) {
    for (const auto& p : a.meshes[i].primitives) {
      if (p.type != fastgltf::PrimitiveType::Triangles || p.findAttribute("POSITION") == p.attributes.end()) continue;
      parts_of[i].push_back({.mesh = static_cast<uint32_t>(model.meshes.size()),
                             .material = static_cast<uint32_t>(p.materialIndex.value_or(plain))});
      model.meshes.push_back(mesh(a, p));
    }
  }

  if (a.scenes.empty()) return fail("has no scene");
  fastgltf::iterateSceneNodes(a, a.defaultScene.value_or(0), fastgltf::math::fmat4x4(),
                              [&](const fastgltf::Node& node, const fastgltf::math::fmat4x4& at) {
                                if (!node.meshIndex) return;
                                for (const Part& p : parts_of[*node.meshIndex])
                                  model.parts.push_back({p.mesh, p.material, glm::make_mat4(at.data())});
                              });
  if (model.parts.empty()) return fail("has no triangles");
  return model;
}

Model stand(Model m, float height) {
  glm::vec3 low{std::numeric_limits<float>::max()}, high{std::numeric_limits<float>::lowest()};
  for (const Part& p : m.parts) {
    for (const Vertex& v : m.meshes[p.mesh].verts) {
      const glm::vec3 at{p.at * glm::vec4{v.pos, 1}};
      low = glm::min(low, at);
      high = glm::max(high, at);
    }
  }
  const float scale = height / std::max(high.y - low.y, 1e-4f);
  const glm::vec3 foot{(low.x + high.x) * 0.5f, low.y, (low.z + high.z) * 0.5f};
  const glm::mat4 move = glm::translate(glm::scale(glm::mat4{1}, glm::vec3{scale}), -foot);
  for (Part& p : m.parts) p.at = move * p.at;
  return m;
}

}  // namespace assets
