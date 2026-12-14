# Mahabharat

A small, semi-realistic 3D action demo set in a single arena. Custom C++ engine on SDL3.

## Build

Needs CMake 3.28+, a C++23 compiler and Python 3. SDL3, GLM, Dear ImGui, fastgltf, stb and the Slang shader compiler are found on the system or downloaded by CMake. The first configure also runs `tools/fetch_assets.py`, which downloads about 30 MB of CC0 assets from [Poly Haven](https://polyhaven.com) into `assets/` (not committed).

```sh
cmake -S . -B build
cmake --build build -j
./build/bin/game
```

`./build/bin/game --shot out.png` renders a few frames, saves a screenshot and quits. Add `--cam x,y,z,yaw,pitch` to choose the view.

A Debug build (`-DCMAKE_BUILD_TYPE=Debug`) turns on SDL GPU checks and the Vulkan validation layers (package `vulkan-validation-layers`).

## Rendering

- HDR rendering, tonemapped with AgX (Blender's default view transform, so assets look like they do in Blender)
- Metallic-roughness PBR with normal maps (glTF materials)
- Sky lighting baked from an HDRI: spherical harmonics for diffuse, mipmapped reflections for specular. The sun is cut out of the HDRI and becomes the shadow-casting light, so they always agree
- Three cascaded, texel-snapped sun shadow maps with PCF

## Controls

| Key | Action |
|---|---|
| Right mouse (hold) | Look around |
| W A S D | Move |
| Q / E | Down / up |
| Shift | Move faster |
| F1 | Toggle debug panel |
| F12 | Screenshot |
| Esc | Quit |

## Layout

```
shaders/          Slang shaders, compiled to SPIR-V at build time
tools/            Asset download script
src/rhi/rhi.h     GPU interface the renderer talks to
src/rhi/sdlgpu/   SDL GPU backend (the only code that calls SDL GPU)
src/renderer.*    Draws a frame: shadows, PBR scene + sky, tonemap, UI
src/shadow.*      Cascaded shadow fitting
src/sky.*         Bakes sun, SH lighting and reflections from an HDRI
src/model.*       glTF loading, materials, placement
src/image.*       Image and HDR decoding
src/scene.*       Arena blockout and the level
src/mesh.*        Procedural shapes
src/state.*       Game state: start() and step(state, input, dt)
src/camera.*      Free-fly camera
src/input.*       Reads keyboard and mouse into an Input snapshot
```

The game logic is pure functions over plain data (`next = step(state, input, dt)`). Side effects (window, GPU, input) stay at the edges.
