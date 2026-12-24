#include "model.h"

#include <algorithm>
#include <limits>
#include <span>

#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace {

using ImageResult = std::expected<Image, std::string>;

ImageResult decode(const fastgltf::Asset& a, const fastgltf::Image& img, const std::filesystem::path& dir) {
  const auto bytes = [](const std::byte* p, size_t n) { return load_image(std::span{p, n}); };
  return std::visit(
      fastgltf::visitor{
          [&](const fastgltf::sources::URI& src) -> ImageResult { return load_image(dir / src.uri->fspath()); },
          [&](const fastgltf::sources::Array& src) { return bytes(src.bytes.data(), src.bytes.size()); },
          [&](const fastgltf::sources::BufferView& src) -> ImageResult {
            const auto& view = a.bufferViews[src.bufferViewIndex];
            const auto* buf = std::get_if<fastgltf::sources::Array>(&a.buffers[view.bufferIndex].data);
            if (!buf) return std::unexpected("unsupported image buffer");
            return bytes(buf->bytes.data() + view.byteOffset, view.byteLength);
          },
          [](const auto&) -> ImageResult { return std::unexpected("unsupported image source"); },
      },
      img.data);
}

template <class Info>
int image_of(const fastgltf::Asset& a, const Info& info) {
  if (!info) return -1;
  const auto& tex = a.textures[info->textureIndex];
  return tex.imageIndex ? static_cast<int>(*tex.imageIndex) : -1;
}

Material material(const fastgltf::Asset& a, const fastgltf::Material& m) {
  const auto& c = m.pbrData.baseColorFactor;
  return {
      .name = std::string(m.name),
      .color = {c[0], c[1], c[2], c[3]},
      .metal = m.pbrData.metallicFactor,
      .rough = m.pbrData.roughnessFactor,
      .base = image_of(a, m.pbrData.baseColorTexture),
      .normal = image_of(a, m.normalTexture),
      .mr = image_of(a, m.pbrData.metallicRoughnessTexture),
      .ao = image_of(a, m.occlusionTexture),
  };
}

template <class T>
std::vector<T> read(const fastgltf::Asset& a, const fastgltf::Primitive& p, std::string_view name, size_t count) {
  std::vector<T> out(count, T{0});
  const auto it = p.findAttribute(name);
  if (it == p.attributes.end()) return out;
  fastgltf::iterateAccessorWithIndex<T>(a, a.accessors[it->accessorIndex], [&](T v, size_t i) { out[i] = v; });
  return out;
}

// Visits an attribute of three or four numbers per vertex, if the mesh has it.
template <class F>
void each(const fastgltf::Asset& a, const fastgltf::Primitive& p, std::string_view name, F f) {
  const auto it = p.findAttribute(name);
  if (it == p.attributes.end()) return;
  const auto& attr = a.accessors[it->accessorIndex];
  if (attr.type == fastgltf::AccessorType::Vec4)
    fastgltf::iterateAccessorWithIndex<glm::vec4>(a, attr, f);
  else
    fastgltf::iterateAccessorWithIndex<glm::vec3>(a, attr, [&](glm::vec3 v, size_t i) { f(glm::vec4{v, 1}, i); });
}

Mesh mesh(const fastgltf::Asset& a, const fastgltf::Primitive& p) {
  const auto& positions = a.accessors[p.findAttribute("POSITION")->accessorIndex];
  const size_t count = positions.count;
  const auto pos = read<glm::vec3>(a, p, "POSITION", count);
  const auto normal = read<glm::vec3>(a, p, "NORMAL", count);
  const auto uv = read<glm::vec2>(a, p, "TEXCOORD_0", count);

  Mesh m;
  m.verts.reserve(count);
  for (size_t i = 0; i < count; ++i) m.verts.push_back({pos[i], normal[i], uv[i]});
  each(a, p, "COLOR_0", [&](glm::vec4 v, size_t i) { m.verts[i].color = m.verts[i].old = v; });
  each(a, p, "_OLD", [&](glm::vec4 v, size_t i) { m.verts[i].old = v; });
  for (Vertex& v : m.verts) v.soft = {v.normal, 0};
  each(a, p, "_SOFT", [&](glm::vec4 v, size_t i) { m.verts[i].soft = v; });
  each(a, p, "_FORM", [&](glm::vec4 v, size_t i) { m.verts[i].form = v; });
  const auto& indices = a.accessors[*p.indicesAccessor];
  m.idx.resize(indices.count);
  fastgltf::copyFromAccessor<uint32_t>(a, indices, m.idx.data());
  return m;
}

glm::mat4 to_glm(const fastgltf::math::fmat4x4& m) { return glm::make_mat4(m.data()); }

}  // namespace

std::expected<Model, std::string> load_model(const std::filesystem::path& path) {
  auto data = fastgltf::GltfDataBuffer::FromPath(path);
  if (data.error() != fastgltf::Error::None) return std::unexpected(path.string() + ": cannot read");

  fastgltf::Parser parser;
  constexpr auto options = fastgltf::Options::LoadExternalBuffers | fastgltf::Options::GenerateMeshIndices;
  auto asset = parser.loadGltf(data.get(), path.parent_path(), options);
  if (asset.error() != fastgltf::Error::None)
    return std::unexpected(path.string() + ": " + std::string(fastgltf::getErrorMessage(asset.error())));
  const fastgltf::Asset& a = asset.get();

  Model model;
  for (const auto& img : a.images) {
    auto decoded = decode(a, img, path.parent_path());
    if (!decoded) return std::unexpected(decoded.error());
    model.images.push_back(std::move(*decoded));
  }

  for (const auto& m : a.materials) model.materials.push_back(material(a, m));
  for (const auto& m : model.materials)
    if (m.base >= 0) model.images[m.base].srgb = true;
  model.materials.push_back(Material{});
  const auto fallback = static_cast<uint32_t>(model.materials.size() - 1);

  std::vector<std::vector<Part>> parts_of(a.meshes.size());
  for (size_t i = 0; i < a.meshes.size(); ++i) {
    for (const auto& p : a.meshes[i].primitives) {
      if (p.type != fastgltf::PrimitiveType::Triangles || p.findAttribute("POSITION") == p.attributes.end()) continue;
      const auto mat = p.materialIndex ? static_cast<uint32_t>(*p.materialIndex) : fallback;
      parts_of[i].push_back({static_cast<uint32_t>(model.meshes.size()), mat});
      model.meshes.push_back(mesh(a, p));
    }
  }

  fastgltf::iterateSceneNodes(a, a.defaultScene.value_or(0), fastgltf::math::fmat4x4(),
                              [&](const fastgltf::Node& node, const fastgltf::math::fmat4x4& m) {
                                if (!node.meshIndex) return;
                                for (Part p : parts_of[*node.meshIndex]) {
                                  p.at = to_glm(m);
                                  model.parts.push_back(p);
                                }
                              });
  return model;
}

Model place(Model m, const glm::mat4& at) {
  for (Part& p : m.parts) p.at = at * p.at;
  return m;
}

Bounds bounds(const Model& m) {
  constexpr float inf = std::numeric_limits<float>::infinity();
  Bounds b{glm::vec3{inf}, glm::vec3{-inf}};
  for (const Part& p : m.parts) {
    for (const Vertex& v : m.meshes[p.mesh].verts) {
      const glm::vec3 w{p.at * glm::vec4{v.pos, 1}};
      b = {glm::min(b.min, w), glm::max(b.max, w)};
    }
  }
  return b;
}

glm::mat4 fit(const Model& m, float height) {
  const Bounds b = bounds(m);
  const float scale = height / std::max(b.max.y - b.min.y, 1e-4f);
  const glm::vec3 base{(b.min.x + b.max.x) * 0.5f, b.min.y, (b.min.z + b.max.z) * 0.5f};
  return glm::translate(glm::scale(glm::mat4{1}, glm::vec3{scale}), -base);
}
