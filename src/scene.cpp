#include "scene.h"

std::expected<std::vector<assets::Model>, std::string> world(const std::filesystem::path& folder) {
  const auto dir = folder / "models" / "arcane_elephant";
  std::vector<assets::Model> out;
  for (const char* name : {"live.glb", "arcane_elephant.glb"}) {
    if (!std::filesystem::exists(dir / name)) continue;
    auto elephant = assets::load(dir / name);
    if (!elephant) return std::unexpected(elephant.error());
    out.push_back(assets::stand(std::move(*elephant), 6.0f));
  }
  if (out.empty()) return std::unexpected("no elephant in " + dir.string());
  return out;
}
