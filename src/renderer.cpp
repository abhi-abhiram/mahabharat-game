#include "renderer.h"

#include <algorithm>
#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/matrix.hpp>
#include <ranges>
#include <string_view>
#include <tuple>

#include "shadow.h"
#include "ui.h"

namespace {

// Uniform layouts below must match the structs in shaders/*.slang.
struct MeshVs {
  glm::mat4 view_proj;
  glm::mat4 model;
  glm::mat4 normal;
  glm::vec4 carve;
};

struct ShadowVs {
  glm::mat4 view_proj;
  glm::mat4 model;
  glm::vec4 carve;
};

struct Light {
  std::array<glm::mat4, cascade_count> cascades;
  glm::vec4 splits;
  glm::vec4 texel;
  glm::vec4 sun;
  glm::vec4 sun_color;
  glm::vec4 rim;
  glm::vec4 rim_color;
  glm::vec4 sky;
  glm::vec4 ground;
  glm::vec4 eye;
  glm::vec4 forward;
};

struct MaterialFs {
  glm::vec4 color;
  glm::vec4 pbr;
};

struct KnobsFs {
  glm::vec4 steps;                              // tones, ragged, clay, clean
  glm::vec4 glints;                             // glint, glint size, edge start, edge end
  glm::vec4 relief;                             // creases, ridges, corners, edge strength
  std::array<glm::vec4, surface_count> tints;   // rgb, richness
  std::array<glm::vec4, surface_count> shines;  // x: shine
};

struct SkyFs {
  glm::mat4 inv_view_proj;
  glm::vec4 eye;
  glm::vec4 high;
  glm::vec4 glow;
  glm::vec4 low;
};

struct BloomFs {
  glm::vec4 params;
};

struct ToneFs {
  glm::vec4 params;
  glm::vec4 lens;
};

constexpr int samples = 4;
constexpr int bloom_levels = 6;

enum Default { white_srgb, white, flat_normal };

rhi::Own<rhi::Texture> upload(rhi::Gpu& gpu, const Image& img) {
  auto tex = rhi::texture(gpu, {img.srgb ? rhi::Format::srgb8 : rhi::Format::rgba8, img.size, 1, true});
  rhi::upload(gpu, *tex, std::as_bytes(std::span{img.rgba}));
  return tex;
}

GpuMesh upload(rhi::Gpu& gpu, const Mesh& m) {
  return {rhi::buffer(gpu, rhi::Use::vertex, std::span{m.verts}), rhi::buffer(gpu, rhi::Use::index, std::span{m.idx}),
          static_cast<uint32_t>(m.idx.size())};
}

Surface surface(std::string_view name) {
  static constexpr std::array<std::string_view, surface_count> names{"skin", "gold", "cloth", "green",
                                                                     "tusk", "gem",  "eye"};
  const auto it = std::ranges::find(names, name);
  return it == names.end() ? eyes : static_cast<Surface>(it - names.begin());
}

void add(Renderer& r, rhi::Gpu& gpu, const Model& model, uint32_t version) {
  const auto mesh0 = static_cast<uint32_t>(r.meshes.size());
  const auto mat0 = static_cast<uint32_t>(r.materials.size());
  const size_t tex0 = r.textures.size();

  for (const Image& img : model.images) r.textures.push_back(upload(gpu, img));
  for (const Mesh& m : model.meshes) r.meshes.push_back(upload(gpu, m));

  const auto map = [&](int i, Default fallback) {
    return (i >= 0 ? r.textures[tex0 + i] : r.textures[fallback]).get();
  };
  for (const Material& m : model.materials)
    r.materials.push_back({m,
                           surface(m.name),
                           {map(m.base, white_srgb), map(m.normal, flat_normal), map(m.mr, white), map(m.ao, white)}});

  for (const Part& p : model.parts) r.items.push_back({version, mesh0 + p.mesh, mat0 + p.material, p.at});
}

void fit(Renderer& r, rhi::Gpu& gpu, glm::uvec2 size) {
  if (r.hdr && rhi::size(*r.hdr) == size) return;
  r.color = rhi::texture(gpu, {.format = rhi::Format::rgba16f, .size = size, .samples = samples});
  r.depth = rhi::texture(gpu, {.format = rhi::Format::depth, .size = size, .samples = samples});
  r.hdr = rhi::texture(gpu, {rhi::Format::rgba16f, size});
  r.ldr = rhi::texture(gpu, {rhi::Format::screen, size});
  r.down.clear();
  r.up.clear();
  for (int i = 1; i <= bloom_levels; ++i) {
    const glm::uvec2 half = glm::max(size >> static_cast<unsigned>(i), 1u);
    r.down.push_back(rhi::texture(gpu, {rhi::Format::rgba16f, half}));
    if (i < bloom_levels) r.up.push_back(rhi::texture(gpu, {rhi::Format::rgba16f, half}));
  }
}

Light light(const State& s, const Cascades& c) {
  const Look& l = s.set.look;
  const Shade& shade = s.set.shade;
  return {
      .cascades = c.view_proj,
      .splits = {c.ends, 1.0f / shadow_size},
      .texel = {c.texel, 0},
      .sun = {sun(l), shade.bands},
      .sun_color = {l.sun, shade.sun},
      .rim = {rim(l, forward(s.cam)), 0},
      .rim_color = {l.rim, 0},
      .sky = {l.sky, 1 - shade.shadow},
      .ground = {l.ground, 0},
      .eye = {s.cam.pos, s.cascades ? 1 : 0},
      .forward = {forward(s.cam), 0},
  };
}

KnobsFs knobs(const Settings& s) {
  const auto& [c, p, l] = std::tie(s.carving, s.paint, s.shade);
  KnobsFs out{
      .steps = {l.tones, l.ragged, p.clay ? 1 : 0, p.clean},
      .glints = {l.glint, l.glint_size, 1 - l.edge_width, 1 - l.edge_width + l.edge_soft},
      .relief = {c.creases, c.ridges, c.corners, l.edge},
  };
  for (size_t i = 0; i < surface_count; ++i) {
    out.tints[i] = {p.tints[i].color * p.tints[i].bright, p.tints[i].rich};
    out.shines[i].x = p.tints[i].shine;
  }
  return out;
}

glm::vec4 carve(const Carving& c, Surface s) {
  return {s == skin ? c.skin : s == gold ? c.gold : s == red_cloth ? c.cloth : 1, 0, 0, 0};
}

// Shrinks the highlights step by step, then adds the steps back up into one wide, soft glow.
void bloom(Renderer& r, rhi::Frame& frame) {
  enum Mode { pick, shrink, grow };
  const auto run = [&](rhi::Texture& out, const rhi::Texture& src, const rhi::Texture& add, Mode mode) {
    auto pass = rhi::pass(frame, {.color = &out, .clear = glm::vec4{0}});
    rhi::bind(*pass, *r.bloom);
    rhi::push(frame, rhi::Stage::fragment, 0, BloomFs{{1.0f / glm::vec2{rhi::size(src)}, mode, 0}});
    rhi::textures(*pass, rhi::Stage::fragment, {{&src, r.clamp.get()}, {&add, r.clamp.get()}});
    rhi::draw(*pass, 3);
  };
  run(*r.down[0], *r.hdr, *r.hdr, pick);
  for (int i = 1; i < bloom_levels; ++i) run(*r.down[i], *r.down[i - 1], *r.down[i - 1], shrink);
  for (int i = bloom_levels - 2; i >= 0; --i)
    run(*r.up[i], i == bloom_levels - 2 ? *r.down[i + 1] : *r.up[i + 1], *r.down[i], grow);
}

}  // namespace

std::expected<Renderer, std::string> renderer(rhi::Gpu& gpu, const std::vector<Model>& world) {
  using rhi::Attr;
  using rhi::Format;
  const std::vector<Attr> layout{Attr::vec3, Attr::vec3, Attr::vec2, Attr::vec3, Attr::vec3, Attr::vec4, Attr::vec4};

  auto mesh = rhi::pipeline(gpu, {.shader = "mesh",
                                  .layout = layout,
                                  .colors = {Format::rgba16f},
                                  .samples = samples,
                                  .vs_uniforms = 1,
                                  .fs_uniforms = 3,
                                  .fs_samplers = 5});
  auto shadow = rhi::pipeline(
      gpu,
      {.shader = "shadow", .layout = layout, .colors = {}, .cull = rhi::Cull::none, .bias = true, .vs_uniforms = 1});
  auto sky_pipe = rhi::pipeline(gpu, {.shader = "sky",
                                      .colors = {Format::rgba16f},
                                      .depth_write = false,
                                      .cull = rhi::Cull::none,
                                      .samples = samples,
                                      .fs_uniforms = 1});
  auto bloom_pipe = rhi::pipeline(gpu, {.shader = "bloom",
                                        .colors = {Format::rgba16f},
                                        .depth = false,
                                        .cull = rhi::Cull::none,
                                        .fs_uniforms = 1,
                                        .fs_samplers = 2});
  auto tonemap = rhi::pipeline(gpu, {.shader = "tonemap",
                                     .colors = {Format::screen},
                                     .depth = false,
                                     .cull = rhi::Cull::none,
                                     .fs_uniforms = 1,
                                     .fs_samplers = 2});
  for (const auto* p : {&mesh, &shadow, &sky_pipe, &bloom_pipe, &tonemap})
    if (!*p) return std::unexpected(p->error());

  Renderer r{
      .mesh = std::move(*mesh),
      .shadow = std::move(*shadow),
      .sky = std::move(*sky_pipe),
      .bloom = std::move(*bloom_pipe),
      .tonemap = std::move(*tonemap),
      .repeat = rhi::sampler(gpu, {.aniso = 8}),
      .clamp = rhi::sampler(gpu, {.wrap = rhi::Wrap::clamp}),
      .compare = rhi::sampler(gpu, {.wrap = rhi::Wrap::clamp, .compare = true}),
  };

  for (const Image& img :
       {solid({255, 255, 255, 255}, true), solid({255, 255, 255, 255}, false), solid({128, 128, 255, 255}, false)})
    r.textures.push_back(upload(gpu, img));

  r.shadow_map = rhi::texture(gpu, {Format::depth, {shadow_size, shadow_size}, cascade_count});

  for (uint32_t i = 0; i < world.size(); ++i) add(r, gpu, world[i], i);
  return r;
}

void render(Renderer& r, rhi::Gpu& gpu, const State& state) {
  State s = state;
  if (s.before) s.set.carving.on = s.set.paint.on = s.set.shade.on = s.set.finish.on = false;
  s.set = worn(s.set);
  const uint32_t version = s.before ? r.items.back().version : 0;
  auto shown = r.items | std::views::filter([&](const Item& it) { return it.version == version; });

  auto frame = rhi::begin(gpu);
  if (!frame) return;

  const glm::uvec2 size = rhi::size(*frame);
  fit(r, gpu, size);

  const float aspect = static_cast<float>(size.x) / static_cast<float>(size.y);
  const glm::mat4 view_proj = proj(s.cam, aspect) * view(s.cam);
  const Cascades shadows = cascades(s.cam, aspect, sun(s.set.look));

  for (int c = 0; c < cascade_count; ++c) {
    auto pass = rhi::pass(*frame, {.depth = r.shadow_map.get(), .layer = static_cast<uint32_t>(c)});
    rhi::bind(*pass, *r.shadow);
    for (const Item& it : shown) {
      rhi::push(*frame, rhi::Stage::vertex, 0,
                ShadowVs{shadows.view_proj[c], it.at, carve(s.set.carving, r.materials[it.material].surface)});
      const GpuMesh& m = r.meshes[it.mesh];
      rhi::draw(*pass, *m.verts, *m.idx, m.count);
    }
  }

  {
    auto pass = rhi::pass(
        *frame, {.color = r.color.get(), .depth = r.depth.get(), .resolve = r.hdr.get(), .clear = glm::vec4{0}});
    rhi::bind(*pass, *r.mesh);
    rhi::push(*frame, rhi::Stage::fragment, 0, light(s, shadows));
    rhi::push(*frame, rhi::Stage::fragment, 2, knobs(s.set));
    for (const Item& it : shown) {
      const GpuMaterial& mat = r.materials[it.material];
      rhi::push(*frame, rhi::Stage::vertex, 0,
                MeshVs{view_proj, it.at, glm::transpose(glm::inverse(it.at)), carve(s.set.carving, mat.surface)});
      rhi::push(*frame, rhi::Stage::fragment, 1,
                MaterialFs{mat.m.color, {mat.m.metal, mat.m.rough, mat.m.tile, mat.surface}});
      rhi::textures(*pass, rhi::Stage::fragment,
                    {{mat.maps[0], r.repeat.get()},
                     {mat.maps[1], r.repeat.get()},
                     {mat.maps[2], r.repeat.get()},
                     {mat.maps[3], r.repeat.get()},
                     {r.shadow_map.get(), r.compare.get()}});
      const GpuMesh& m = r.meshes[it.mesh];
      rhi::draw(*pass, *m.verts, *m.idx, m.count);
    }

    rhi::bind(*pass, *r.sky);
    const Look& l = s.set.look;
    const float dim = s.set.finish.backdrop;
    rhi::push(*frame, rhi::Stage::fragment, 0,
              SkyFs{glm::inverse(view_proj),
                    {s.cam.pos, 0},
                    {l.back_high * dim, 0},
                    {l.back_glow * dim, 0},
                    {l.back_low * dim, 0}});
    rhi::draw(*pass, 3);
  }

  bloom(r, *frame);

  {
    auto pass = rhi::pass(*frame, {.color = r.ldr.get(), .clear = glm::vec4{0, 0, 0, 1}});
    rhi::bind(*pass, *r.tonemap);
    const Finish& f = s.set.finish;
    rhi::push(*frame, rhi::Stage::fragment, 0,
              ToneFs{{glm::exp2(f.exposure), f.contrast, f.saturation, f.glow}, {f.fringe * 0.0022f, f.corners, 0, 0}});
    rhi::textures(*pass, rhi::Stage::fragment, {{r.hdr.get(), r.clamp.get()}, {r.up[0].get(), r.clamp.get()}});
    rhi::draw(*pass, 3);
  }

  ui::draw(*frame, *r.ldr);
  rhi::blit(*frame, *r.ldr);
  rhi::submit(std::move(frame));
}
