#include "renderer.h"

#include <ranges>

#include <glm/exponential.hpp>
#include <glm/gtc/packing.hpp>
#include <glm/matrix.hpp>

#include "shadow.h"
#include "ui.h"

namespace {

// Uniform layouts below must match the structs in shaders/*.slang.
struct MeshVs {
  glm::mat4 view_proj;
  glm::mat4 model;
  glm::mat4 normal;
};

struct ShadowVs {
  glm::mat4 view_proj;
  glm::mat4 model;
};

struct Light {
  std::array<glm::mat4, cascade_count> cascades;
  glm::vec4 splits;
  glm::vec4 texel;
  glm::vec4 sun;
  glm::vec4 sun_color;
  glm::vec4 eye;
  glm::vec4 forward;
  glm::vec4 misc;
  std::array<glm::vec4, 9> sh;
};

struct MaterialFs {
  glm::vec4 color;
  glm::vec4 pbr;
};

struct SkyFs {
  glm::mat4 inv_view_proj;
  glm::vec4 eye;
};

struct ToneFs {
  glm::vec4 params;
};

enum Default { white_srgb, white, flat_normal };

std::vector<uint16_t> halves(const HdrImage& img) {
  std::vector<uint16_t> out;
  out.reserve(img.rgb.size() * 4);
  for (const glm::vec3& c : img.rgb)
    for (float v : {c.r, c.g, c.b, 1.0f}) out.push_back(glm::packHalf1x16(v));
  return out;
}

rhi::Own<rhi::Texture> upload(rhi::Gpu& gpu, const Image& img) {
  auto tex = rhi::texture(gpu, {img.srgb ? rhi::Format::srgb8 : rhi::Format::rgba8, img.size, 1, true});
  rhi::upload(gpu, *tex, std::as_bytes(std::span{img.rgba}));
  return tex;
}

GpuMesh upload(rhi::Gpu& gpu, const Mesh& m) {
  return {rhi::buffer(gpu, rhi::Use::vertex, std::span{m.verts}), rhi::buffer(gpu, rhi::Use::index, std::span{m.idx}),
          static_cast<uint32_t>(m.idx.size())};
}

void add(Renderer& r, rhi::Gpu& gpu, const Model& model) {
  const auto mesh0 = static_cast<uint32_t>(r.meshes.size());
  const auto mat0 = static_cast<uint32_t>(r.materials.size());
  const size_t tex0 = r.textures.size();

  for (const Image& img : model.images) r.textures.push_back(upload(gpu, img));
  for (const Mesh& m : model.meshes) r.meshes.push_back(upload(gpu, m));

  const auto map = [&](int i, Default fallback) {
    return (i >= 0 ? r.textures[tex0 + i] : r.textures[fallback]).get();
  };
  for (const Material& m : model.materials)
    r.materials.push_back({m, {map(m.base, white_srgb), map(m.normal, flat_normal), map(m.mr, white), map(m.ao, white)}});

  for (const Part& p : model.parts) r.items.push_back({mesh0 + p.mesh, mat0 + p.material, p.at});
}

void fit(Renderer& r, rhi::Gpu& gpu, glm::uvec2 size) {
  if (r.hdr && rhi::size(*r.hdr) == size) return;
  r.hdr = rhi::texture(gpu, {rhi::Format::rgba16f, size});
  r.depth = rhi::texture(gpu, {rhi::Format::depth, size});
  r.ldr = rhi::texture(gpu, {rhi::Format::screen, size});
}

Light light(const Renderer& r, const State& s, const Cascades& c) {
  const auto sh = r.light.sh | std::views::transform([](glm::vec3 v) { return glm::vec4{v, 0}; });
  Light l{
      .cascades = c.view_proj,
      .splits = {c.ends, 1.0f / shadow_size},
      .texel = {c.texel, 0},
      .sun = {sun(s.set), 0},
      .sun_color = {r.light.sun_color * s.set.sun_power, 0},
      .eye = {s.cam.pos, static_cast<float>(rhi::mips(*r.env))},
      .forward = {forward(s.cam), 0},
      .misc = {s.set.sky_power, s.set.cascades ? 1 : 0, 0, 0},
      .sh = {},
  };
  std::ranges::copy(sh, l.sh.begin());
  return l;
}

}  // namespace

std::expected<Renderer, std::string> renderer(rhi::Gpu& gpu, const std::vector<Model>& world, Sky sky) {
  using rhi::Attr;
  using rhi::Format;
  const std::vector<Attr> layout{Attr::vec3, Attr::vec3, Attr::vec2};

  auto mesh = rhi::pipeline(gpu, {.shader = "mesh", .layout = layout, .colors = {Format::rgba16f},
                                  .vs_uniforms = 1, .fs_uniforms = 2, .fs_samplers = 6});
  auto shadow = rhi::pipeline(gpu, {.shader = "shadow", .layout = layout, .colors = {},
                                    .cull = rhi::Cull::none, .bias = true, .vs_uniforms = 1});
  auto sky_pipe = rhi::pipeline(gpu, {.shader = "sky", .colors = {Format::rgba16f}, .depth_write = false,
                                      .cull = rhi::Cull::none, .fs_uniforms = 1, .fs_samplers = 1});
  auto tonemap = rhi::pipeline(gpu, {.shader = "tonemap", .colors = {Format::screen}, .depth = false,
                                     .cull = rhi::Cull::none, .fs_uniforms = 1, .fs_samplers = 1});
  for (const auto* p : {&mesh, &shadow, &sky_pipe, &tonemap})
    if (!*p) return std::unexpected(p->error());

  Renderer r{
      .mesh = std::move(*mesh),
      .shadow = std::move(*shadow),
      .sky = std::move(*sky_pipe),
      .tonemap = std::move(*tonemap),
      .repeat = rhi::sampler(gpu, {.aniso = 8}),
      .clamp = rhi::sampler(gpu, {.wrap = rhi::Wrap::clamp}),
      .compare = rhi::sampler(gpu, {.wrap = rhi::Wrap::clamp, .compare = true}),
  };

  for (const Image& img : {solid({255, 255, 255, 255}, true), solid({255, 255, 255, 255}, false),
                           solid({128, 128, 255, 255}, false)})
    r.textures.push_back(upload(gpu, img));

  r.env = rhi::texture(gpu, {Format::rgba16f, sky.env.size, 1, true});
  const auto env = halves(sky.env);
  rhi::upload(gpu, *r.env, std::as_bytes(std::span{env}));
  sky.env = {};
  r.light = std::move(sky);

  r.shadow_map = rhi::texture(gpu, {Format::depth, {shadow_size, shadow_size}, cascade_count});

  for (const Model& m : world) add(r, gpu, m);
  return r;
}

void render(Renderer& r, rhi::Gpu& gpu, const State& s) {
  auto frame = rhi::begin(gpu);
  if (!frame) return;

  const glm::uvec2 size = rhi::size(*frame);
  fit(r, gpu, size);

  const float aspect = static_cast<float>(size.x) / static_cast<float>(size.y);
  const glm::mat4 view_proj = proj(s.cam, aspect) * view(s.cam);
  const Cascades shadows = cascades(s.cam, aspect, sun(s.set));

  for (int c = 0; c < cascade_count; ++c) {
    auto pass = rhi::pass(*frame, {.depth = r.shadow_map.get(), .layer = static_cast<uint32_t>(c)});
    rhi::bind(*pass, *r.shadow);
    for (const Item& it : r.items) {
      rhi::push(*frame, rhi::Stage::vertex, 0, ShadowVs{shadows.view_proj[c], it.at});
      const GpuMesh& m = r.meshes[it.mesh];
      rhi::draw(*pass, *m.verts, *m.idx, m.count);
    }
  }

  {
    auto pass = rhi::pass(*frame, {.color = r.hdr.get(), .depth = r.depth.get(), .clear = glm::vec4{0}});
    rhi::bind(*pass, *r.mesh);
    rhi::push(*frame, rhi::Stage::fragment, 0, light(r, s, shadows));
    for (const Item& it : r.items) {
      const GpuMaterial& mat = r.materials[it.material];
      rhi::push(*frame, rhi::Stage::vertex, 0, MeshVs{view_proj, it.at, glm::transpose(glm::inverse(it.at))});
      rhi::push(*frame, rhi::Stage::fragment, 1, MaterialFs{mat.m.color, {mat.m.metal, mat.m.rough, mat.m.tile, 0}});
      rhi::textures(*pass, rhi::Stage::fragment,
                    {{mat.maps[0], r.repeat.get()},
                     {mat.maps[1], r.repeat.get()},
                     {mat.maps[2], r.repeat.get()},
                     {mat.maps[3], r.repeat.get()},
                     {r.env.get(), r.repeat.get()},
                     {r.shadow_map.get(), r.compare.get()}});
      const GpuMesh& m = r.meshes[it.mesh];
      rhi::draw(*pass, *m.verts, *m.idx, m.count);
    }

    rhi::bind(*pass, *r.sky);
    rhi::push(*frame, rhi::Stage::fragment, 0, SkyFs{glm::inverse(view_proj), {s.cam.pos, s.set.sky_power}});
    rhi::textures(*pass, rhi::Stage::fragment, {{r.env.get(), r.repeat.get()}});
    rhi::draw(*pass, 3);
  }

  {
    auto pass = rhi::pass(*frame, {.color = r.ldr.get(), .clear = glm::vec4{0, 0, 0, 1}});
    rhi::bind(*pass, *r.tonemap);
    rhi::push(*frame, rhi::Stage::fragment, 0, ToneFs{{glm::exp2(s.set.exposure), 0, 0, 0}});
    rhi::textures(*pass, rhi::Stage::fragment, {{r.hdr.get(), r.clamp.get()}});
    rhi::draw(*pass, 3);
  }

  ui::draw(*frame, *r.ldr);
  rhi::blit(*frame, *r.ldr);
  rhi::submit(std::move(frame));
}
