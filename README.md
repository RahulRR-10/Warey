# Autonomous Warehouse Swarm & 3D AS/RS Digital Twin

An OpenGL (freeglut) digital twin of an automated fulfilment centre. A swarm of
shuttle robots stores and retrieves boxes from multi-level racks, with a live
dashboard, minimap, cameras, positional audio and failure injection.

The full phased development plan is in [`build-plan.md`](build-plan.md).

**Current status: Phase 0 complete** — project skeleton, fixed-timestep loop,
OpenGL window and rotating test cube. The warehouse itself arrives in Phase 3.

## Requirements

- C++17 compiler (tested with MSVC 19.42 / Visual Studio 2022)
- CMake 3.20 or newer
- OpenGL 2.1 compatible driver
- Windows or Linux desktop session

All third-party code is vendored in `third_party/`, so no package manager or
network access is needed at build time:

- freeglut 3.8.0 (static library, built from source)
- `stb_image.h`
- `miniaudio.h`

## Build (Windows, Visual Studio)

From the repository root:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\bin\Release\warehouse_twin.exe
```

## Build (Linux)

Install the X11/OpenGL development headers required by freeglut first (for
example `libx11-dev libxi-dev libxrandr-dev libgl1-mesa-dev`), then:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bin/warehouse_twin
```

## Controls (Phase 0)

| Input | Action |
|---|---|
| `ESC` | Quit cleanly |

Camera and interaction controls arrive in Phases 1 and 10-12.

## Smoke test

The application can render a fixed number of frames and exit, which is useful
for automated checks:

```powershell
.\build\bin\Release\warehouse_twin.exe --frames 120
```

Exit code `0` means the window, render loop and cleanup all worked.

## Tests

```powershell
ctest --test-dir build -C Release --output-on-failure
```

The Phase 0 test checks that the fixed-timestep clock produces the same
simulation duration at 30, 60 and 144 FPS.

## Project layout

```
CMakeLists.txt
build-plan.md
PROGRESS.md            # phase status, decisions, known issues
CREDITS.md             # third-party licences and (later) asset sources
assets/textures/       # populated in Phase 2
assets/sounds/         # populated in Phase 11
third_party/           # freeglut source, stb_image.h, miniaudio.h
src/
  main.cpp             # GLUT setup and callbacks only
  config.h             # every tunable constant
  math_utils.h
  app.cpp / app.h      # application state, update + render orchestration
  sim/fixed_timestep.h # frame-rate-independent simulation clock
tests/
  test_fixed_timestep.cpp
```
