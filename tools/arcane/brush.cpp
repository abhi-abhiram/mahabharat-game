// Paints a texture with oriented brush strokes that live on the 3D surface, so they
// run across UV seams. Reads flat float arrays and writes 8-bit base color and ORM.
//
//   brush <folder> <size>
//
// Inputs are size*size texels: pos (xyz), nrm (xyz), way (fold direction), info (material, accent, cavity), ao (1).
// A texel with material < 0 is empty.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
#include <span>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

struct V {
  float x{}, y{}, z{};
  friend V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
  friend V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
  friend V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
  friend V operator*(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
};
float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V unit(V a) { return a * (1 / std::max(std::sqrt(dot(a, a)), 1e-9f)); }
V mix(V a, V b, float t) { return a + (b - a) * t; }
float step(float a, float b, float x) {
  const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
  return t * t * (3 - 2 * t);
}

uint32_t scramble(uint32_t h) {
  h ^= h >> 16, h *= 0x7feb352d, h ^= h >> 15, h *= 0x846ca68b;
  return h ^ h >> 16;
}
float cell(int x, int y, int z) {
  return scramble(uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u ^ uint32_t(z) * 83492791u) / 4294967295.f;
}
float noise(V p) {
  const int x = std::floor(p.x), y = std::floor(p.y), z = std::floor(p.z);
  const float u = step(0, 1, p.x - x), v = step(0, 1, p.y - y), w = step(0, 1, p.z - z);
  const auto row = [&](int j, int k) { return std::lerp(cell(x, j, k), cell(x + 1, j, k), u); };
  const auto face = [&](int k) { return std::lerp(row(y, k), row(y + 1, k), v); };
  return std::lerp(face(z), face(z + 1), w);
}
float cloud(V p) { return .55f * noise(p) + .3f * noise(p * 2.1f + V{7, 3, 1}) + .15f * noise(p * 4.3f + V{1, 9, 4}); }

V rgb(int r, int g, int b) { return {r / 255.f, g / 255.f, b / 255.f}; }

// Each surface is mixed from four pigments, dark to light. Shadows lean violet, lights lean warm.
struct Palette { V deep, shade, body, light; float rough, metal; };
enum Mat { hide, nail, mouth, ivory, gold, cloth, eyeball, tassel, rope, gem };
const std::array<Palette, 10> pigments{{
    {rgb(34, 29, 60), rgb(74, 69, 100), rgb(132, 123, 138), rgb(212, 196, 186), .78f, 0},
    {rgb(56, 42, 56), rgb(104, 84, 86), rgb(156, 134, 120), rgb(216, 194, 164), .55f, 0},
    {rgb(34, 10, 26), rgb(82, 26, 42), rgb(140, 58, 64), rgb(196, 106, 98), .5f, 0},
    {rgb(84, 56, 66), rgb(152, 118, 98), rgb(212, 186, 144), rgb(250, 236, 204), .42f, 0},
    {rgb(52, 22, 26), rgb(128, 70, 32), rgb(206, 144, 54), rgb(255, 226, 142), .36f, .6f},
    {rgb(40, 8, 32), rgb(92, 14, 38), rgb(150, 26, 44), rgb(206, 78, 66), .8f, 0},
    {rgb(18, 8, 14), rgb(60, 26, 16), rgb(150, 78, 24), rgb(236, 168, 66), .12f, 0},
    {rgb(42, 14, 30), rgb(94, 30, 38), rgb(146, 54, 44), rgb(208, 120, 74), .8f, 0},
    {rgb(44, 24, 34), rgb(100, 64, 46), rgb(158, 112, 66), rgb(220, 178, 112), .8f, 0},
    {rgb(8, 34, 56), rgb(16, 92, 110), rgb(48, 164, 168), rgb(204, 246, 232), .08f, 0},
}};
const Palette teal{rgb(10, 22, 44), rgb(14, 54, 74), rgb(24, 98, 108), rgb(94, 166, 156), .8f, 0};

V blend(const Palette& p, float t) {
  return t < .33f   ? mix(p.deep, p.shade, std::max(t, 0.f) / .33f)
         : t < .66f ? mix(p.shade, p.body, (t - .33f) / .33f)
                    : mix(p.body, p.light, std::min((t - .66f) / .34f, 1.f));
}

struct Texel { V pos, nrm, way; float mat, accent, cavity, ao; };

// The hide carries its nails and mouth in the accent channel, and ceremonial paint as a fraction of its number.
int kind(const Texel& t) {
  const int m = int(t.mat + .5f);
  return m != hide ? m : t.accent > .5f ? nail : t.accent < -.5f ? mouth : hide;
}

// Gold line work: embroidery on the cloth, paint on the hide.
float thread(const Texel& t) {
  if (kind(t) == hide) return step(.4f, .6f, t.mat / .45f);
  if (kind(t) != cloth) return 0;
  return step(.3f, .5f, t.accent > 1.5f ? t.accent - 2 : t.accent);
}

// Paint never crosses from one material, or one side of an embroidered line, to another.
int patch(const Texel& t) { return kind(t) * 4 + (t.accent > 1.5f) * 2 + (thread(t) > .5f); }

// The painted light: soft top light, cool bounce from below, dirt in the folds.
float value(const Texel& t) {
  const V key = unit({.42f, .3f, .86f});
  const float lit = .5f + .5f * dot(t.nrm, key);
  const float form = .08f + .7f * std::pow(lit, 1.35f);
  return form * (.42f + .58f * std::max(t.ao, .85f)) - .3f * std::max(-t.cavity, 0.f) + .2f * std::max(t.cavity, 0.f);
}

// Light falls in a few flat tones with hard, slightly wandering borders, as if each were cut with one loaded brush.
float cel(float v, V p) {
  const float x = (v + .035f * (cloud(p * .06f) - .5f)) * 5.f, k = std::floor(x);
  return std::lerp(v, (k + step(.42f, .58f, x - k)) / 5.f, .85f);
}

V wash(const Texel& t) {
  const int m = kind(t);
  const V p = t.pos;
  const float v = cel(value(t), p);
  if (m == gem) {
    const float facet = std::pow(.5f + .5f * dot(t.nrm, unit({.55f, .25f, .8f})), 3.f);
    return blend(pigments[gem], .1f + .62f * facet + .24f * (cloud(p * V{.5f, .5f, .12f}) - .5f));
  }
  if (m == cloth) {
    const V field = blend(t.accent > 1.5f ? teal : pigments[cloth], v + .1f * (cloud(p * .05f) - .5f));
    return mix(field, blend(pigments[gold], v * 1.05f + .08f), thread(t));
  }
  V c = blend(pigments[m], v + (m == gold ? .1f : 0) + .06f * (cloud(p * .02f) - .5f));
  if (m == hide) {
    // Warm, rubbed skin on the trunk, ears, face and belly folds, and a teal cast underneath.
    const float face = step(20, 90, p.x) * step(300, 350, p.z), blotch = step(.35f, .75f, cloud(p * .022f + V{3, 1, 8}));
    const float ear = step(52, 74, std::abs(p.y)) * step(290, 330, p.z);
    c = mix(c, c * V{1.32f, .96f, .88f} + V{.03f, 0, 0}, std::min(.95f, .4f * face + .55f * ear + .2f) * blotch);
    c = mix(c, V{.13f, .25f, .31f}, .42f * step(.1f, .95f, -t.nrm.z) * (.5f + .5f * t.ao));
    c = mix(c, c * V{.86f, .78f, .72f}, .7f * step(70, 8, p.z));  // dust and mud on the feet
    c = mix(c, c * V{.9f, .93f, 1.12f}, .5f * step(.45f, .75f, cloud(p * .018f)));
    c = mix(c, blend(pigments[gold], v + .3f), thread(t));
  } else if (m == ivory) {
    c = mix(c, c * V{.74f, .56f, .46f}, step(190, 138, p.x) * .8f);
  } else if (m == gold) {
    c = mix(c, V{.2f, .36f, .34f}, .5f * step(.5f, .2f, t.ao));  // verdigris
  }
  return c;
}

struct Dab { V pos, nrm, along, across, color; float length, width, load; uint32_t seed; int patch; };
struct Layer { float spacing, length, width, load, jitter; float detail; };

// The way the hand moves: around the trunk and limbs, down the flanks, along the ivory.
V flow(const Texel& t, float swing) {
  const int m = kind(t);
  const V p = t.pos;
  V way{0, 0, 1};
  if (m == ivory) way = unit({1, 0, .5f});
  else if (m == cloth) way = unit({.55f, 0, -.83f});
  else if (p.x > 118 && p.z > 330) way = {0, 1, 0};
  else if (p.z > 285 && p.x > 20) way = unit({.5f, .2f, 1});
  else if (p.x > 60) way = unit({1, 0, .15f});
  const float w = (cloud(p * .02f + V{5, 5, 5}) - .5f) * 3 + swing;
  const V u = unit(way - t.nrm * dot(way, t.nrm)), v = cross(t.nrm, u);
  const V free = u * std::cos(w) + v * std::sin(w);
  // Where the sculpt has folds, run along them.
  const float sure = std::sqrt(dot(t.way, t.way));
  const V fold = t.way * (dot(t.way, free) < 0 ? -1.f : 1.f);
  const V go = free * (1 - step(.1f, .5f, sure)) + fold * 2.5f;
  return unit(go - t.nrm * dot(go, t.nrm));
}

template <class F>
void each(size_t n, F f) {
  std::atomic<size_t> next = 0;
  std::vector<std::jthread> crew;
  for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency() - 2); ++i)
    crew.emplace_back([&] {
      for (size_t a; (a = next.fetch_add(4096)) < n;)
        for (size_t k = a; k < std::min(n, a + 4096); ++k) f(k);
    });
}

std::vector<float> load(const std::string& path, size_t n) {
  std::vector<float> v(n);
  std::ifstream in(path, std::ios::binary);
  if (!in.read(reinterpret_cast<char*>(v.data()), n * sizeof(float))) throw std::runtime_error("cannot read " + path);
  return v;
}

int main(int argc, char** argv) try {
  if (argc != 3) throw std::runtime_error("usage: brush <folder> <size>");
  const std::string folder = std::string(argv[1]) + "/";
  const size_t n = std::stoul(argv[2]), count = n * n;

  std::vector<Texel> texels(count);
  std::vector<uint32_t> used;
  {
    const auto pos = load(folder + "pos.raw", count * 3), nrm = load(folder + "nrm.raw", count * 3),
               way = load(folder + "way.raw", count * 3), info = load(folder + "info.raw", count * 3), ao = load(folder + "ao.raw", count);
    for (size_t i = 0; i < count; ++i) {
      const auto at = [i](const std::vector<float>& a) { return V{a[3 * i], a[3 * i + 1], a[3 * i + 2]}; };
      const V k = at(info);
      texels[i] = {at(pos), unit(at(nrm)), at(way), k.x, k.y, k.z, ao[i]};
      if (k.x >= 0) used.push_back(i);
    }
  }
  if (used.empty()) throw std::runtime_error("nothing to paint");

  std::vector<V> paint(count);
  each(used.size(), [&](size_t k) { paint[used[k]] = wash(texels[used[k]]); });

  // Broad strokes block in the form, narrower ones follow the carving.
  const Layer layers[] = {{6.4f, 24, 9.5f, .6f, .035f, 0}, {3.8f, 15, 5.0f, .55f, .03f, 0}, {1.9f, 9, 1.7f, .6f, .02f, .08f}};
  std::mt19937 rng(11);
  std::uniform_real_distribution<float> any(0, 1);
  uint32_t seed = 1;
  for (const Layer& layer : layers) {
    // One stroke per surface cell gives an even spread whatever the texel density.
    std::vector<uint32_t> order = used;
    std::shuffle(order.begin(), order.end(), rng);
    std::unordered_map<uint64_t, bool> taken;
    std::vector<Dab> dabs;
    const auto key = [](int x, int y, int z) { return uint64_t(x + 1024) << 42 | uint64_t(y + 1024) << 21 | uint64_t(z + 1024); };
    for (uint32_t i : order) {
      const Texel& t = texels[i];
      const float s = layer.spacing;
      const int side = std::abs(t.nrm.x) > .6f ? (t.nrm.x > 0 ? 1 : 2) : t.nrm.y > 0 ? 3 : 4;
      const uint64_t home = key(std::floor(t.pos.x / s), std::floor(t.pos.y / s), std::floor(t.pos.z / s)) * 5 + side;
      if (!taken.try_emplace(home, true).second) continue;
      const int m = kind(t);
      if (m == eyeball || m == gem || (layer.detail > 0 && std::abs(t.cavity) < layer.detail)) continue;
      const bool small = m == gold || m == rope || m == tassel || m == nail || (m == cloth && layer.width > 3.2f);
      const float size = (small ? .45f : 1.f) * (.7f + .6f * any(rng));
      const V u = flow(t, .5f * (any(rng) - .5f));
      const float dv = layer.jitter * (any(rng) - .5f) * 2, dh = .06f * (any(rng) - .5f);
      const V c = wash(t) * V{1 + dv + dh, 1 + dv, 1 + dv - dh};
      dabs.push_back({t.pos, t.nrm, u, cross(t.nrm, u), c, layer.length * size, layer.width * size, layer.load, seed++, patch(t)});
    }

    const float bin = layer.length * .75f;
    std::unordered_map<uint64_t, std::vector<uint32_t>> bins;
    for (uint32_t d = 0; d < dabs.size(); ++d) {
      const V p = dabs[d].pos;
      const float r = dabs[d].length * .55f;
      const auto lo = [&](float a) { return int(std::floor((a - r) / bin)); };
      const auto hi = [&](float a) { return int(std::floor((a + r) / bin)); };
      for (int x = lo(p.x); x <= hi(p.x); ++x)
        for (int y = lo(p.y); y <= hi(p.y); ++y)
          for (int z = lo(p.z); z <= hi(p.z); ++z) bins[key(x, y, z)].push_back(d);
    }
    each(used.size(), [&](size_t k) {
      const Texel& t = texels[used[k]];
      const auto near = bins.find(key(std::floor(t.pos.x / bin), std::floor(t.pos.y / bin), std::floor(t.pos.z / bin)));
      if (near == bins.end() || kind(t) == eyeball || kind(t) == gem) return;
      V& c = paint[used[k]];
      const int home = patch(t);
      for (uint32_t i : near->second) {
        const Dab& d = dabs[i];
        if (d.patch != home) continue;
        const V q = t.pos - d.pos;
        const float a = dot(q, d.along) / (d.length * .5f), b = dot(q, d.across) / (d.width * .5f);
        if (std::abs(a) > 1 || std::abs(b) > 1.1f || std::abs(dot(q, d.nrm)) > d.width || dot(t.nrm, d.nrm) < .45f) continue;
        // Bristles run the length of the stroke; paint runs out towards its tail.
        const float hair = noise({b * 2.6f + (d.seed % 997), a * .9f, float(d.seed % 61)});
        const float ragged = std::abs(b) + .1f * (noise({a * 3 + (d.seed % 313), b, 2}) - .5f);
        const float edge = step(1.f, .78f, ragged) * step(1.f, .8f, std::abs(a) + .14f * (hair - .5f));
        const float dry = step(-.5f, .2f, hair + .35f * (1 - a) - .05f);
        c = mix(c, d.color, d.load * edge * dry);
      }
    });
    std::cout << "strokes " << dabs.size() << '\n';
  }

  // Crisp accents over the strokes: ink in the grooves, broken light along raised edges.
  std::vector<uint8_t> base(count * 3), orm(count * 3);
  each(used.size(), [&](size_t k) {
    const uint32_t i = used[k];
    const Texel& t = texels[i];
    const int m = kind(t);
    V c = paint[i];
    const float cut = step(.14f, .34f, -t.cavity), crest = step(.16f, .32f, t.cavity);
    c = mix(c, c * V{.3f, .24f, .36f}, .85f * cut);
    if (m == cloth || m == hide) {  // a drawn line round every painted or embroidered shape
      const float x = m == hide ? t.mat / .45f : t.accent > 1.5f ? t.accent - 2 : t.accent;
      c = mix(c, c * V{.34f, .28f, .4f}, .8f * step(.08f, .2f, x) * step(m == hide ? .45f : .36f, .26f, x));
    }
    c = mix(c * V{.4f, .36f, .5f}, c, step(.05f, .62f, t.ao));
    const Palette& p = pigments[m];
    c = mix(c, mix(c * 1.25f, p.light, .55f), (m == gold ? .8f : m == hide ? .34f : .5f) * crest * (.35f + .65f * t.ao));
    if (m == eyeball) {
      // Local frame: iris looks out sideways, slightly forward.
      const V out = unit({.3f, t.pos.y > 0 ? 1.f : -1.f, .02f});
      const float r = std::sqrt(std::max(0.f, 1 - std::pow(std::max(dot(t.nrm, out), 0.f), 2.f)));
      const V up{0, 0, 1};
      const float high = dot(t.nrm, up);
      const float spoke = noise({std::atan2(high, t.nrm.x) * 9, r * 3, 1});
      const V iris = mix(rgb(74, 34, 16), rgb(226, 142, 48), step(.35f, -.35f, high) * (.55f + .45f * spoke));
      c = r < .3f ? rgb(12, 6, 10) : r < .62f ? iris : mix(rgb(58, 34, 34), rgb(164, 140, 126), step(.68f, .85f, r));
      c = mix(c, rgb(16, 8, 12), step(.5f, .6f, r) * step(.72f, .62f, r) * .85f);
      const V glint = t.nrm - unit(out + V{.12f, 0, .36f});
      if (dot(glint, glint) < .016f) c = {1, .97f, .9f};
    }
    const float gilt = m == cloth ? thread(t) : 0;
    const float rough = std::lerp(p.rough, .5f, gilt) + .05f * (cloud(t.pos * .1f) - .5f) - .1f * crest;
    const float metal = std::lerp(p.metal, .45f, gilt) * (1 - .6f * cut);
    const auto byte = [](float x) { return uint8_t(std::clamp(x, 0.f, 1.f) * 255 + .5f); };
    base[3 * i] = byte(c.x), base[3 * i + 1] = byte(c.y), base[3 * i + 2] = byte(c.z);
    orm[3 * i] = byte(t.ao), orm[3 * i + 1] = byte(rough), orm[3 * i + 2] = byte(metal);
  });

  // Bleed colors past island edges so mipmaps don't pick up the background.
  std::vector<uint8_t> full(count);
  for (uint32_t i : used) full[i] = 1;
  std::vector<uint32_t> rim = used;
  for (int pass = 0; pass < 12; ++pass) {
    std::vector<uint32_t> next;
    for (uint32_t i : rim) {
      const size_t x = i % n, y = i / n;
      for (auto [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
        if ((x == 0 && dx < 0) || (y == 0 && dy < 0) || x + dx >= n || y + dy >= n) continue;
        const uint32_t j = i + dx + dy * int(n);
        if (full[j]) continue;
        full[j] = 1;
        std::copy_n(&base[3 * i], 3, &base[3 * j]);
        std::copy_n(&orm[3 * i], 3, &orm[3 * j]);
        next.push_back(j);
      }
    }
    rim = std::move(next);
  }
  std::ofstream(folder + "base.rgb", std::ios::binary).write(reinterpret_cast<char*>(base.data()), base.size());
  std::ofstream(folder + "orm.rgb", std::ios::binary).write(reinterpret_cast<char*>(orm.data()), orm.size());
} catch (const std::exception& e) {
  std::cerr << "brush: " << e.what() << '\n';
  return 1;
}
