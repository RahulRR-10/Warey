# Autonomous Warehouse Swarm & 3D AS/RS Digital Twin

An OpenGL (freeglut) digital twin of an automated fulfilment centre. A swarm of
shuttle robots stores and retrieves boxes from multi-level racks, with a live
dashboard, minimap, cameras, positional audio and failure injection.

The full phased development plan is in [`build-plan.md`](build-plan.md).

**Current status: Phase 3 complete** — project skeleton, fixed-timestep loop,
overview/free-fly cameras, reusable texture pipeline, and the static warehouse
environment (floor, walls, ceiling, racks, inventory, delivery bay, animated
conveyors, chargers and decals). The robot model arrives in Phase 4.

## Requirements

- C++17 compiler (tested with MSVC 19.42 / Visual Studio 2022)
- CMake 3.20 or newer
- OpenGL 2.1 compatible driver
- Windows or Linux desktop session

All third-party code is vendored in `third_party/`, so no package manager or
network access is needed at build time:

- freeglut 3.8.0 (static library, built from source)
- `third_party/stb/stb_image.h` (compiled into the texture loader)
- `third_party/miniaudio/miniaudio.h` (vendored for Phase 11)

The placeholder textures are generated, not downloaded. They live in
`assets/textures/` and are documented in `assets/textures/README.md`.

## Build (Windows, Visual Studio)

From the repository root:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\bin\Release\warehouse_twin.exe
```

## Build (Linux)

Install the X11/OpenGL development headers required by freeglut first (for
example `libx11-dev libxi-dev libxrandr-dev libgl1-mesa-dev libglu1-mesa-dev`),
then:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bin/warehouse_twin
```

## Controls (Phase 3)

| Input | Action |
|---|---|
| `1` | Overview orbit camera |
| `4` | Free-fly camera |
| Left-drag | Orbit (overview) / mouse look (free-fly) |
| Mouse wheel | Zoom in/out (overview) |
| `W` `A` `S` `D` | Free-fly movement |
| `Q` / `E` | Free-fly down / up |
| `Shift` | Free-fly fast movement |
| `D` | Toggle debug grid and world axes |
| `ESC` | Quit cleanly |

The overview camera targets the centre of the 36 x 18 m warehouse. The `D`
debug grid is aligned to warehouse cells (24 x 12 cells, 1.5 m each). More
camera modes arrive in Phase 10.

## Warehouse scene (Phase 3)

The current scene is the static warehouse from build-plan section 5:

- 24 x 12 cell map: 90 rack cells, 9 delivery-bay cells and 5 charging cells.
- Four-level racks with uprights, perimeter beams, top rails and steel shelf
  plates under 226 of 360 possible slots (62.8%, about 60%) filled with three
  carton variants.
- Textured concrete floor with alpha lane markings, grime patches, charger
  hazard squares and a yellow/black hazard border around the bay.
- Corrugated walls and a panel ceiling with emissive light strips. Walls and
  ceiling use inward normals: the overview camera sees a cutaway, while the
  free-fly camera inside sees a closed room.
- Three conveyor segments in the delivery bay with an animated belt texture
  (texture-matrix translation), four wooden pallets and five charging pedestals
  with green status panels.

Static geometry is compiled into display lists. Inventory boxes are drawn
separately because occupancy will change in later phases. All 17 textures load
from `assets/textures/`; a missing file logs a warning and renders a magenta
checker fallback instead of crashing. Mipmaps and 8x anisotropic filtering are
enabled when the driver exposes `GL_EXT_texture_filter_anisotropic`.

Run from the repository root so `assets/textures/` resolves directly. The loader
also searches parent directories, so running the executable from
`build/bin/Release` works too.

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
simulation duration at 30, 60 and 144 FPS. The Phase 3 `grid` test checks map
counts, rack access cells, deterministic inventory bounds, carton variants and
slot-centre heights. The texture loader is validated by the startup log
(`loaded 17/17 textures`) and by the `--frames` smoke test; it needs a GL
context, so it is not part of the headless CTest suite.

## Project layout

```
CMakeLists.txt
build-plan.md
PROGRESS.md            # phase status, decisions, known issues
CREDITS.md             # third-party licences and asset sources
assets/textures/       # 17 generated placeholders + manifest notes
assets/sounds/         # populated in Phase 11
third_party/           # freeglut source, stb/, miniaudio/
tools/                 # placeholder texture generator
src/
  main.cpp             # GLUT setup and callbacks only
  config.h             # every tunable constant, map and warehouse layout
  math_utils.h
  app.cpp / app.h      # application state, update + render orchestration
  input.cpp / input.h  # keyboard/mouse state and per-frame deltas
  render/camera.cpp/h  # camera base, orbit, free-fly, camera selection
  render/environment.cpp/h # warehouse display lists, inventory, belts, decals
  render/textures.cpp/h # manifest, stb_image loading, mipmaps, fallback
  render/draw_utils.cpp/h # textured quad/box/cylinder primitives
  sim/fixed_timestep.h # frame-rate-independent simulation clock
  sim/grid.cpp/h       # map parsing, access cells, deterministic inventory
tests/
  test_fixed_timestep.cpp
  test_grid.cpp
```
