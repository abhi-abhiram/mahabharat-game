#include "scene.h"

std::expected<std::vector<Model>, std::string> world(const std::filesystem::path& assets) {
  const auto dir = assets / "models" / "arcane_elephant";
  std::vector<Model> out;
  for (const char* name : {"live.glb", "arcane_elephant.glb"}) {
    if (!std::filesystem::exists(dir / name)) continue;
    auto elephant = load_model(dir / name);
    if (!elephant) return std::unexpected(elephant.error());
    const auto at = fit(*elephant, 6.0f);
    out.push_back(place(std::move(*elephant), at));
  }
  if (out.empty()) return std::unexpected("no elephant in " + dir.string());
  return out;
}
