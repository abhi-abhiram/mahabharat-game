# Agent guide

Small, semi-realistic 3D action demo based on the Mahabharata, set in a single arena (colosseum). Custom C++23 engine on SDL3 (SDL GPU API). No Unity, Unreal, Godot or other full engines. Keep scope small and add libraries only when a concrete need shows up.

## Code rules

1. **Functional first.** Write in the style of "Functional Programming in Scala": pure functions, immutable values, plain structs in and out. Use mutation only where it's required (GPU resources, OS handles, event polling) or where it clearly improves performance.
2. **Super simple names and APIs.** Short verbs and nouns: `step`, `fly`, `draw`, `cube()`, `rhi::buffer(...)`. No managers, factories or class hierarchies.
3. **Few comments.** Comment only the non-obvious "why". Don't narrate the code.

## Architecture

- Functional core, imperative shell: `State next = step(state, input, dt)`. Side effects (window, GPU, input) stay in `main.cpp`, `input.cpp`, `app.cpp` and the RHI backend.
- `src/rhi/rhi.h` is the only GPU API the renderer and game use. Only `src/rhi/sdlgpu/` may include `SDL_gpu.h`, so the backend can be swapped (e.g. for Vulkan) without touching callers.
- Ownership through `rhi::Own<T>` (RAII); render passes end when their handle is destroyed.
- Shaders are Slang in `shaders/<name>.slang` with entry points `vs` and `fs`, registered with `add_shader(<name>)` in `CMakeLists.txt`. Shared helpers live in `shaders/common.slang`.
  - SDL GPU binding rule for SPIR-V: vertex samplers set 0, vertex uniforms set 1, fragment samplers set 2, fragment uniforms set 3.
  - Uniform structs in C++ must match the shader layout (use vec4/mat4).
  - SDL creates a Vulkan 1.0 device: compile to SPIR-V 1.0, and use `SV_VulkanVertexID`, not `SV_VertexID` (which needs draw-parameters support).
- Assets come from `tools/fetch_assets.py` (CC0, Poly Haven) and are not committed. Add new ones to that script.
- Colors in code are authored in sRGB and converted to linear before lighting.

## Build and check

```sh
cmake -S . -B build
cmake --build build -j
SDL_VIDEO_DRIVER=offscreen ./build/bin/game --shot /tmp/shot.png
```

- Keep builds free of warnings.
- Verify rendering changes headlessly with the offscreen driver and `--shot` (plus `--cam x,y,z,yaw,pitch` to frame a view), then look at the image. Never open a visible window on the user's desktop without asking.
- Also run a Debug build (`cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug`) after GPU changes: it enables SDL GPU checks and Vulkan validation, and must run without errors.

## Git

- Never commit directly to `develop` or `main`. Branch off `develop`: `feat/...`, `bug/...`, `docs/...`, `fix/...`, `refactor/...`.
- Conventional commits, split into atomic commits.
- GitHub account for this repo: `abhi-abhiram` (personal).
