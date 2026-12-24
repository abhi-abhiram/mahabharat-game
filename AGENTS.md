# Agent guide

Small, semi-realistic 3D action demo based on the Mahabharata, set in a single arena (colosseum). Custom C++23 engine on SDL3 (SDL GPU API). No Unity, Unreal, Godot or other full engines. Keep scope small and add libraries only when a concrete need shows up.

## Code rules

1. **Functional first.** Write in the style of "Functional Programming in Scala": pure functions, immutable values, plain structs in and out. Use mutation only where it's required (GPU resources, OS handles, event polling) or where it clearly improves performance.
2. **Super simple names and APIs.** Short verbs and nouns: `step`, `fly`, `draw`, `cube()`, `rhi::buffer(...)`. No managers, factories or class hierarchies.
3. **Few comments.** Comment only the non-obvious "why". Don't narrate the code.

## Architecture

- Functional core, imperative shell: `State next = step(state, input, dt)`. Side effects (window, GPU, input) stay in `main.cpp`, `input.cpp`, `app.cpp` and the RHI backend.
- `src/rhi/rhi.h` is the only GPU API the renderer and game use. Only `src/rhi/sdlgpu/` includes `SDL_gpu.h`, so the backend can be swapped (e.g. for Vulkan) without touching callers.
- Ownership through `rhi::Own<T>` (RAII); render passes end when their handle is destroyed.
- Shaders are Slang in `shaders/<name>.slang` with entry points `vs` and `fs`, registered with `add_shader(<name>)` in `CMakeLists.txt`. Shared helpers live in `shaders/common.slang`.
  - SDL GPU binding rule for SPIR-V: vertex samplers set 0, vertex uniforms set 1, fragment samplers set 2, fragment uniforms set 3.
  - Data sent to shaders lives in `src/gpu_data.h`. Each struct has a twin of the same name in the shader; use only vec4 and mat4.
  - SDL creates a Vulkan 1.0 device: compile to SPIR-V 1.0, and use `SV_VulkanVertexID`, not `SV_VertexID` (which needs draw-parameters support).
- Assets come from `tools/fetch_assets.py` (CC0, Poly Haven) and are not committed. Add new ones to that script.
- Colors in code are authored in sRGB and converted to linear before lighting.
- Code that any project could use goes in `kit/<name>/`: `<name>.h` is its whole documentation, and `example.cpp` shows it in use and tests it. Kit code never uses the game's.

## Check

```sh
./check             # run before saying anything is done; about 20 seconds
./check rules lint  # only some steps
./check fix         # apply the code format
```

It covers module boundaries, format, warnings, shader data layout, lint, panel tests, and a run of the game with GPU validation on. Each failure says how to fix it.

- Where is what: read `MODULES` at the top of `./check`. It is the map of the code, and it is enforced.
- Made a mistake a machine could have caught? Add it to `./check` rather than a sentence to this file.
- `./check` can't tell whether a picture looks right. After a rendering change, take one and look at it: `SDL_VIDEO_DRIVER=offscreen ./build/bin/game --shot /tmp/shot.png` (`--cam x,y,z,yaw,pitch` frames a view, `--panel` includes the panel).
- Never open a visible window on the user's desktop without asking.

## Git

- Never commit directly to `develop` or `main`. Branch off `develop`: `feat/...`, `bug/...`, `docs/...`, `fix/...`, `refactor/...`.
- Conventional commits, split into atomic commits.
- GitHub account for this repo: `abhi-abhiram` (personal).
