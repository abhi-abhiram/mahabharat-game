# Mahabharat

A small, Arcane-style 3D action demo set in a single arena. For now the scene holds only the elephant, while the lighting is worked out. Custom C++ engine on SDL3.

## Build

Needs CMake 3.28+, a C++23 compiler, Python 3 and Blender 5.3 with glTF export. SDL3, GLM, Dear ImGui, fastgltf, stb and the Slang shader compiler are found on the system or downloaded by CMake. The first configure also runs `tools/fetch_assets.py`, which builds the elephant with Blender into `assets/` (not committed) if it is missing. The script can also download CC0 assets from [Poly Haven](https://polyhaven.com); none are used right now.

```sh
cmake -S . -B build
cmake --build build -j
./build/bin/game
```

`./build/bin/game --shot out.png` renders a few frames, saves a screenshot and quits. Add `--cam x,y,z,yaw,pitch` to choose the view, `--look 1` to `--look 4` to choose the lighting mood, `--knobs file` to use saved tuning, `--before` for the earlier elephant and `--panel` to include the panel.

The editable elephant is `assets/models/arcane_elephant/arcane_elephant.blend`, and `tools/arcane/make.sh` rebuilds it from scratch.

`./check` builds and tests everything without opening a window. It needs clang-format, clang-tidy, `spirv-dis` (package `spirv-tools`) and the Vulkan validation layers (package `vulkan-validation-layers`).

## Rendering

- HDR rendering with 4x MSAA, tonemapped with AgX (Blender's default view transform) plus contrast and saturation
- Metallic-roughness materials (glTF), lit in hard painted steps whose edges wobble like brush strokes
- A lighting mood (`Look` in `src/look.*`) sets the sun, a colored edge light that follows the camera, sky and ground fill, and the backdrop. The tuning panel switches moods and changes every value
- Bloom on gold, gems and bright edges
- Three cascaded, texel-snapped sun shadow maps with PCF

## Tuning the elephant

The game starts with a panel for changing the carving, paint, light and picture live. Three versions save themselves to `assets/models/arcane_elephant/tuning/version-<n>.txt`.

The panel works on `live.glb`, a full-density model (9.7M triangles) painted per vertex by `tools/arcane/live.py`. It carries a smoothed copy of its normals, the relief and the first paint, which the shaders mix. Without that file the game shows `arcane_elephant.glb`, and the carving knobs do nothing. Once the look is settled, it is meant to be baked into the light model.

`tools/arcane/make.sh` does not work at the moment: the sculpt is finer and split into more pieces than `finish.py bake` expects.

## Controls

| Key | Action |
|---|---|
| Right mouse (hold) | Look around |
| W A S D | Move |
| Q / E | Down / up |
| Shift | Move faster |
| F1 | Show or hide the tuning panel |
| F12 | Screenshot |
| Esc | Quit |

## Layout

```
shaders/          Slang shaders, compiled to SPIR-V at build time
tools/            Asset download and elephant build scripts
src/rhi/rhi.h     GPU interface the renderer talks to
src/rhi/sdlgpu/   SDL GPU backend (the only code that calls SDL GPU)
src/renderer.*    Draws a frame: shadows, painted scene + backdrop, bloom, tonemap, UI
src/shadow.*      Cascaded shadow fitting
src/look.*        Lighting moods
src/gpu_data.h    Data sent to the shaders
src/panel.*       The elephant's tuning panel
kit/              Small modules for any project; each has an example that is also its test
src/model.*       glTF loading, materials, placement
src/image.*       Image decoding
src/scene.*       What is in the level
src/mesh.*        Procedural shapes
src/state.*       Game state: start() and step(state, input, dt)
src/camera.*      Free-fly camera
src/input.*       Reads keyboard and mouse into an Input snapshot
```

The game logic is pure functions over plain data (`next = step(state, input, dt)`). Side effects (window, GPU, input) stay at the edges.
