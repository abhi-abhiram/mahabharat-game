# Mahabharat

A small, semi-realistic 3D action demo set in a single arena. Custom C++ engine on SDL3.

## Build

Needs CMake 3.28+ and a C++23 compiler. SDL3, GLM, Dear ImGui and the Slang shader compiler are found on the system or downloaded by CMake.

```sh
cmake -S . -B build
cmake --build build -j
./build/bin/game
```

`./build/bin/game --shot out.png` renders a few frames, saves a screenshot and quits.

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
src/rhi/rhi.h     GPU interface the renderer talks to
src/rhi/sdlgpu/   SDL GPU backend (the only code that calls SDL GPU)
src/renderer.*    Draws a frame
src/state.*       Game state: start() and step(state, input, dt)
src/camera.*      Free-fly camera
src/scene.*       Arena blockout
src/mesh.*        Procedural shapes
src/input.*       Reads keyboard and mouse into an Input snapshot
```

The game logic is pure functions over plain data (`next = step(state, input, dt)`). Side effects (window, GPU, input) stay at the edges.
