#include "renderer.h"

#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/matrix.hpp>

#include "mesh.h"
#include "ui.h"

namespace {

// Uniform layouts must match shaders/mesh.slang.
struct VsData {
  glm::mat4 view_proj;
  glm::mat4 model;
  glm::mat4 normal;
};

struct FsData {
  glm::vec4 color;  // w: 1 for a checker pattern
  glm::vec4 sun;
  glm::vec4 eye;
  glm::vec4 sky;
};

constexpr glm::vec3 sky{0.30f, 0.50f, 0.95f};

// Same tonemap + gamma as the shader, so the clear color matches the fog.
glm::vec3 display(glm::vec3 x) {
  const glm::vec3 t = glm::clamp((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f), 0.0f, 1.0f);
  return glm::pow(t, glm::vec3{1.0f / 2.2f});
}

// Colors are authored in sRGB (like CSS); lighting needs linear values.
glm::vec3 linear(glm::vec3 srgb) { return glm::pow(srgb, glm::vec3{2.2f}); }

GpuMesh upload(rhi::Gpu& gpu, const Mesh& m) {
  return {rhi::buffer(gpu, rhi::Use::vertex, std::span{m.verts}), rhi::buffer(gpu, rhi::Use::index, std::span{m.idx}),
          static_cast<uint32_t>(m.idx.size())};
}

void fit(Renderer& r, rhi::Gpu& gpu, glm::uvec2 size) {
  if (r.color && rhi::size(*r.color) == size) return;
  r.color = rhi::texture(gpu, rhi::Format::screen, size);
  r.depth = rhi::texture(gpu, rhi::Format::depth, size);
}

}  // namespace

std::expected<Renderer, std::string> renderer(rhi::Gpu& gpu) {
  auto pipe = rhi::pipeline(gpu, {.shader = "mesh",
                                  .layout = {rhi::Attr::vec3, rhi::Attr::vec3},
                                  .vs_uniforms = 1,
                                  .fs_uniforms = 1});
  if (!pipe) return std::unexpected(pipe.error());

  std::vector<GpuMesh> meshes;
  for (const Mesh& m : {plane(), cube(), cylinder(32)}) meshes.push_back(upload(gpu, m));

  return Renderer{std::move(*pipe), std::move(meshes), nullptr, nullptr};
}

void render(Renderer& r, rhi::Gpu& gpu, const State& s, std::span<const Item> items) {
  auto frame = rhi::begin(gpu);
  if (!frame) return;

  const glm::uvec2 size = rhi::size(*frame);
  fit(r, gpu, size);

  const float aspect = static_cast<float>(size.x) / static_cast<float>(size.y);
  const glm::mat4 view_proj = proj(s.cam, aspect) * view(s.cam);
  const glm::vec4 sun_dir{sun(s.set), 0};
  const glm::vec4 eye{s.cam.pos, 1};

  {
    auto pass = rhi::pass(*frame, *r.color, r.depth.get(), glm::vec4{display(sky), 1});
    rhi::bind(*pass, *r.pipe);
    for (const Item& it : items) {
      rhi::push(*frame, rhi::Stage::vertex, 0, VsData{view_proj, it.model, glm::transpose(glm::inverse(it.model))});
      rhi::push(*frame, rhi::Stage::fragment, 0, FsData{{linear(it.color), it.checker ? 1 : 0}, sun_dir, eye, {sky, 0}});
      const GpuMesh& m = r.meshes[static_cast<size_t>(it.shape)];
      rhi::draw(*pass, *m.verts, *m.idx, m.count);
    }
  }

  ui::draw(*frame, *r.color);
  rhi::blit(*frame, *r.color);
  rhi::submit(std::move(frame));
}
