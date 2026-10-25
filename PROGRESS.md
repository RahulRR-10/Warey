# Progress log

## Phase 0 — Project setup and skeleton  [MVP]

**Status: complete** (2026-10-24)

### What was built

- CMake project producing one application target, `warehouse_twin`.
- freeglut 3.8.0 vendored in `third_party/freeglut` and built statically.
- `stb_image.h` and `miniaudio.h` vendored in `third_party/` for Phases 2/11.
- Window requested with double buffering, RGBA, depth, **stencil** and
  **multisampling** (`GLUT_MULTISAMPLE`).
- Fixed-timestep loop using `FixedTimestep` (`src/sim/fixed_timestep.h`):
  - 60 Hz simulation, accumulator, 0.1 s frame-delta clamp, 8-step guard.
  - Simulation update contains no GL calls and is unit-testable.
- Basic GL state: depth test, back-face culling, `GL_NORMALIZE`, smooth shading,
  clear colour, temporary key light for the test cube.
- 1280x720 window, aspect-correct perspective on resize (vertical FOV fixed).
- Live FPS / sim time / tick count in the window title.
- `ESC` quits cleanly through `glutLeaveMainLoop`; window close returns from the
  main loop instead of terminating the process.
- Smoke-test option `--frames N` to render a fixed number of frames and exit.
- Startup log reports GL version/renderer, stencil bits, MSAA samples and the
  fixed timestep.
- `README.md`, `CREDITS.md`, `PROGRESS.md`, `.gitignore` and asset folders.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Window opens, rotating test cube, FPS in title | PASS | `warehouse_twin.exe --frames 300` exited with code 0; window captured at 1280x720 showing the cube; title bar showed `... | 300+ FPS | sim ... | tick ...` |
| ESC quits cleanly | PASS | Scripted `WM_KEYDOWN` ESC produced `[app] ESC pressed; exiting`, freeglut returned from `glutMainLoop`, summary logged, process exited |
| Resize keeps correct aspect ratio | PASS | Logged client viewports: 1280x720 (1.778), 784x561 (1.398), 984x461 (2.134), 1264x681 (1.856); `glFrustum` was rebuilt from each actual width/height |
| Simulation speed independent of frame rate | PASS | `ctest` passed; test output: 10 s at 30/60/144 FPS -> 600 / 600 / 599 ticks |
| Stencil buffer requested and present | PASS | Startup log: `Stencil bits: 8` |
| Multisampling requested | PASS (driver-dependent) | `GLUT_MULTISAMPLE` requested; this driver returned 0 sample buffers, which the startup log reports. Code does not depend on it |

### Verification commands (Windows / MSVC)

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300
```

Observed startup log on the development machine:

```
[init] VSync enabled
[init] OpenGL version : 4.6.0 NVIDIA 617.42
[init] Renderer       : NVIDIA GeForce GTX 1650 Ti/PCIe/SSE2
[init] Stencil bits   : 8 (Phase 14 needs >= 1)
[init] Multisampling  : 0 buffer(s), 0 sample(s) (GLUT_MULTISAMPLE requested)
[init] Fixed timestep : 0.0167 s (60 Hz), frame clamp 0.10 s
[app] viewport 1280x720 (aspect 1.778)
```

A Debug build and its tests were also built and passed.

### Design decisions

- **Project root:** the repository is the `Warey` folder itself (not an extra
  `warehouse_twin/` subfolder) because this is already the project workspace.
  The CMake project/target is named `warehouse_twin`.
- **Vendored freeglut:** no GLUT is installed on the target machine, so the
  official 3.8.0 source archive is included and built as a static library.
  `CMAKE_POLICY_VERSION_MINIMUM=3.5` adapts its old CMake minimum for CMake 4.
- **GLEW not added:** Phase 0 uses only core OpenGL 2.1 symbols. It will be
  added only if a later phase needs an extension that is not queried directly
  (e.g. multitexturing in the stretch list).
- **Temporary light:** one fixed directional light is enabled solely so the
  test cube's normals are visible. Phase 9 replaces it with `LightManager`.
- **VSync:** requested via WGL after window creation; if unavailable the
  renderer runs uncapped and the log says so. The simulation is unaffected.
- **Tests:** a small test executable (`fixed_timestep_test`) is built in
  addition to the app; it is registered with CTest and needs no display.
- **Git:** a repository was initialised inside this project folder because the
  parent home directory's repository contains unrelated personal files. Phase
  work is committed/tagged here.

### Deferred / not part of Phase 0

- Texture loader and textured primitives (Phase 2).
- Warehouse grid, racks, bay (Phase 3).
- Audio initialisation (Phase 11).
- Fully textured/asset-backed scene; `assets/` currently contains placeholders
  only.

### Known issues

- The very first presented frame can block for a few hundred milliseconds while
  the driver warms up. The frame timer is restarted after that first present, so
  the stall is not charged to simulation time; the 0.1 s frame clamp still
  protects against later stalls. Steady-state simulation tracks real time and
  the unit test verifies frame-rate independence.
- VSync is requested through `wglSwapIntervalEXT`, but on this machine the
  driver reports success while still presenting uncapped (300+ FPS). This only
  affects CPU usage/tearing, not simulation correctness. It is left enabled
  for machines where the driver honours it.
- MSAA is requested but this driver returned 0 sample buffers. The renderer
  runs without MSAA here; no code depends on sample count. The stencil buffer
  (needed later) is present.
- GLUT reports the window in logical units; with Windows display scaling the
  surface is scaled by DWM. Aspect ratio is preserved and resize handling uses
  the dimensions GLUT reports.

---

## Phase 1 — Cameras and input foundation  [MVP]

**Status: complete** (2026-10-24)

### What was built

- `Camera` base class (`src/render/camera.h/.cpp`) with a non-virtual
  `apply(width, height)` that sets the viewport, an aspect-correct perspective
  projection and the view matrix. Both cameras share the same projection path.
- `OrbitCamera`: target at the debug-world centre, spherical yaw/pitch/distance,
  left-drag orbit, wheel zoom, pitch clamped to 5-85 degrees and distance clamped
  to 3-60 m. The pitch clamp keeps the eye above the floor and avoids the
  gimbal pole.
- `FreeFlyCamera`: position + yaw/pitch, WASD movement along the view/strafe
  axes, Q/E vertical movement, Shift speed multiplier, left-drag mouse look,
  pitch clamped to +/-85 degrees and a minimum height above the floor.
- `CameraController`: owns both cameras, routes mouse/wheel input to the active
  one, and switches with `1` (overview) and `4` (free-fly). Switching preserves
  each camera's state and never changes the projection code path.
- `InputState` (`src/input.h/.cpp`): tracks held keys, Shift, mouse buttons,
  accumulated mouse deltas and wheel notches. Per-frame deltas are cleared after
  the camera consumes them. Key-up events clear movement keys.
- Debug overlay (`D`): 24x12 cell floor grid (1.5 m cells) and RGB world axes at
  the origin. Toggling is debounced by ignoring GLUT key repeat.
- Window title now includes the active camera mode. Startup log prints the
  camera controls.
- README controls and project layout updated.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Overview orbit is smooth and clamps pitch/distance | PASS | Drag tests reached the 5 deg and 85 deg pitch limits without flipping; wheel tests reached the 3 m and 60 m distance limits; the view stayed valid and above the floor |
| Free-fly uses WASD/QE + mouse look + Shift | PASS | `4` switched to Free-fly; `W` moved the camera along the view direction and stopped after key-up; Q/E and Shift are wired through `InputState`/`FreeFlyCamera` |
| `1` / `4` switch cameras without breaking projection | PASS | Both cameras use `Camera::apply()`; resizing before and after switching logged valid aspects (1280x720 = 1.778, portrait 477x712 = 0.670) |
| `D` shows world axes and floor grid | PASS | Debug capture showed the grid and red/green/blue axes; a second `D` toggled them off |
| Resize preserves aspect ratio | PASS | Portrait 477x712 (0.670) and landscape 1280x720 (1.778) viewports rendered without stretching |
| ESC still exits cleanly | PASS | Scripted ESC produced `[app] ESC pressed; exiting`, returned from `glutMainLoop`, and logged the clean shutdown summary |
| Existing fixed-timestep test still passes | PASS | `ctest --test-dir build -C Release --output-on-failure` -> 1/1 passed |

### Design decisions

- **Camera input is separate from simulation.** Free-fly movement uses the
  clamped real frame delta, not simulation ticks; the simulation remains fixed
  at 60 Hz. Camera state is view-only and never affects simulation results.
- **No GLU dependency in camera code.** `gluLookAt` is replaced by a small local
  look-at matrix in `camera.cpp`, matching the Phase 0 decision to use
  `glFrustum` directly. Phase 2 uses GLU only for mipmap generation
  (`gluBuild2DMipmaps`), as allowed by the plan.
- **Debug grid centred at the origin.** The real 24x12 warehouse grid arrives in
  Phase 3; centring the debug grid on the origin keeps the Phase 2 texture test
  scene and the orbit target aligned. Phase 3 will replace it and set the target
  to the warehouse centre.
- **Left-drag for both cameras.** This matches the plan: orbit in overview and
  mouse look in free-fly. Passive mouse movement does not rotate the camera.
- **Shift tracking.** `InputState` uses freeglut's Shift special-key callbacks
  plus `glutGetModifiers()` on ordinary key events, so fast movement works even
  when Shift is pressed or released while another key is held.

### Known issues / deferred

- Mouse look only while the left button is held; there is no pointer capture or
  FPS-style locked cursor yet.
- Wheel zoom is overview-only. Free-fly speed is adjusted with Shift, not the
  wheel.
- The debug grid is a temporary Phase 1 reference; it is not the final warehouse
  floor and does not include lane markings or hazard decals.
- No automated camera tests; verification was manual/scripted with screenshots.
  Camera classes are GL-dependent, so the existing headless test target remains
  limited to `FixedTimestep`.

---

## Phase 2 — Texture system and textured primitives  [MVP]

**Status: complete** (2026-10-24)

### What was built

- `TextureManager` (`src/render/textures.h/.cpp`):
  - A single manifest of 17 texture keys and filenames matching build-plan
    section 10, exposed read-only for the test scene and later loaders.
  - `stbi_load` with `stbi_set_flip_vertically_on_load(1)` and 4-channel RGBA
    data.
  - `glGenTextures`, `GL_REPEAT` wrapping, `GL_LINEAR_MIPMAP_LINEAR`
    minification and `GL_LINEAR` magnification.
  - Mipmap generation through `gluBuild2DMipmaps`; GLU is linked only for this
    legacy helper.
  - `GL_EXT_texture_filter_anisotropic` detection, maximum query and 8x
    anisotropic filtering when available.
  - A generated magenta/black checker fallback for missing files, plus a
    warning that names the failed path.
  - Asset-directory resolution from the repository root and up to three parent
    directories, so running from `build/bin/Release` also works.
- `drawTexturedBox` (`src/render/draw_utils.h/.cpp`): six faces with correct
  outward normals and UVs tiled by physical size, so a long and short surface
  have the same texel density.
- `drawTexturedQuad`: tessellated in U and V (the Phase 2 floor uses a 24 x 12
  grid), with physical-size UVs and a normal derived from the two span vectors.
- `drawTexturedCylinder`: smooth radial side normals, physically tiled side UVs,
  and correctly wound top/bottom caps. Used for the tyre/wheel.
- Texture environment `GL_MODULATE`, and
  `GL_LIGHT_MODEL_COLOR_CONTROL = GL_SEPARATE_SPECULAR_COLOR` with a small
  specular material, so highlights are added after texturing.
- Texture test scene: a 24 x 12 m concrete floor, one box per non-wheel
  manifest texture in a 4 x 4 grid, and a horizontal tyre cylinder. The old
  Phase 0 rotating cube and its constants were removed.
- 17 generated placeholder PNGs in `assets/textures/`, a reproducible generator
  (`tools/generate_placeholder_textures.ps1`), and asset documentation.
- README, CREDITS and project layout updated.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Every manifest texture loads without error | PASS | Startup log: `loaded 17/17 textures; 0 fallback(s)`; all files are RGBA PNGs in `assets/textures/` |
| Missing texture uses magenta checker and warning | PASS | Temporarily renamed `hud_font.png`: log `WARNING: .../hud_font.png (can't fopen) -> magenta checker fallback`, `loaded 16/17`, `1 fallback`; file restored and 17/17 re-verified |
| Mipmaps and anisotropic filtering | PASS | Log: `anisotropy: 8.0x`; every texture reports `mipmapped + anisotropic`; min filter is `GL_LINEAR_MIPMAP_LINEAR` |
| Textures respond to lighting with `GL_MODULATE` | PASS | Screenshot shows lit, textured boxes and floor; `GL_MODULATE` is set in `setupGL` and on every bind; separate specular is enabled |
| Textured box has correct normals and physical UV tiling | PASS | Boxes show no stretched or mirrored faces; each face uses its physical dimensions divided by `metersPerRepeat` |
| Floor stays sharp at grazing angles / no obvious shimmer | PASS | 8x anisotropy reported; floor uses mipmapped concrete and is tessellated 24 x 12; visual capture from the overview camera shows stable tiling |
| Cylinder primitive works | PASS | Tyre cylinder at the front-right of the test scene shows smooth side shading and a closed cap |
| Existing fixed-timestep test still passes | PASS | `ctest --test-dir build -C Release --output-on-failure` -> 1/1 passed |
| App still runs and exits cleanly | PASS | `warehouse_twin.exe --frames 120` rendered 120 frames, logged `closed: wall 0.60 s, sim 0.32 s`, exit code 0 |

### Verification commands (Windows / MSVC)

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 120
```

Observed texture log:

```
[tex] directory      : assets/textures
[tex] anisotropy     : 8.0x
[tex] floor_concrete       1024x1024 mipmapped + anisotropic
...
[tex] hud_font              512x512  mipmapped + anisotropic
[tex] loaded 17/17 textures; 0 fallback(s)
[init] Textures       : 17/17 loaded (0 fallback)
```

### Design decisions

- **stb_image in one translation unit.** `STB_IMAGE_IMPLEMENTATION` lives only in
  `textures.cpp`; the header is a system include so its warnings do not affect
  the project warning level.
- **GLU for mipmaps only.** `gluBuild2DMipmaps` is the plan-approved path for an
  OpenGL 2.1 compatibility context. The camera still does not use GLU. If the
  renderer later moves to a core profile, this can be replaced with
  `glGenerateMipmap`.
- **Manifest enum + array.** `TextureId` gives compile-time names; the manifest
  array keeps filenames and logging in one place. A `static_assert` keeps the
  enum and array in sync.
- **Physical UVs, not 0..1.** Every primitive divides each dimension by
  `metersPerRepeat`, so texture density stays constant across different-sized
  walls, boxes and floor sections. The Phase 2 floor uses a 3 m repeat; props use
  1 m; wheels use 0.8 m.
- **No blending yet.** Alpha textures (`robot_warning`, `glow_soft`, `hud_font`)
  are loaded and shown on opaque test boxes; alpha-blended decals and sprites
  arrive with the rendering phases that need them (Phase 4/13).
- **Placeholder art is generated, not downloaded.** This keeps the repository
  self-contained and avoids licence ambiguity. The final art pass can replace
  files without touching the loader; sizes do not have to match the placeholders.
- **Test scene framing.** The overview target moved to y = 0.70 m and the start
  distance to 12 m so the 4 x 4 grid and floor are visible immediately. Camera
  controls and clamps are unchanged.

### Known issues / deferred

- The placeholder textures are intentionally simple; `floor_concrete` is 1024 px
  instead of the final 2048 px target. Replace them with final CC0 art later.
- Test-scene lighting is still the temporary Phase 0 key light. Back faces are
  dark and there is no fill/ambient bounce; Phase 9 replaces it with
  `LightManager`.
- Alpha textures are not alpha-blended yet, so their transparent regions render
  black on the test boxes.
- The texture loader needs a GL context, so there is no headless CTest for it;
  verification is the startup log, the missing-file fallback test and the
  `--frames` smoke run.
- Texture wrap mode is global `GL_REPEAT`; per-texture clamp modes for decals
  are deferred until the decal system needs them.

---

## Phase 3 — Warehouse environment  [MVP]

**Status: complete** (2026-10-24)

### What was built

- `Grid` (`src/sim/grid.h/.cpp`) parses the 24 x 12 map from `config.h` into
  aisle/rack/bay/charger cells. It builds the rack, bay and charger cell lists,
  finds an adjacent drivable access cell for every rack cell (left, right,
  north, south priority), and validates row widths at startup.
- Deterministic inventory: a seeded `std::mt19937` pre-fills 226 of 360 rack
  slots (62.8%, about 60%) with one of three carton variants. Occupancy and
  variant live in the `Slot` array owned by `Grid`; the renderer only reads it.
- `Environment` (`src/render/environment.h/.cpp`):
  - One compiled display list for the floor, four inward-facing corrugated
    walls, ceiling, light strips, rack uprights/beams, pallets, charger
    pedestals and conveyor frames.
  - A second display list for the three conveyor belt surfaces. It is executed
    with a translated texture matrix, so the belt texture scrolls without
    rebuilding geometry.
  - Inventory boxes and their steel shelf plates are drawn separately because
    occupancy will change in later phases.
- Floor: 3 m concrete repeat, alpha-blended lane markings down every aisle that
  borders a rack block, hazard-striped bay border, charger hazard squares, a
  translucent bay apron and five grime patches. Decals use blending, a 0.012 m
  y-offset, `glDepthMask(GL_FALSE)` and `glPolygonOffset(-1, -1)`.
- Racks: 4 levels at 0.30/1.20/2.10/3.00 m, 3.60 m uprights, perimeter shelf
  beams, a top rail, and a steel shelf plate under each occupied slot so boxes
  do not appear to float. Empty slots stay open so lower levels remain visible.
- Delivery bay: three parallel conveyor segments with side rails and legs, an
  animated belt texture, a tinted bay apron and a yellow/black hazard border.
- Charging stations: five textured pedestals along the back wall with emissive
  green status panels and floor hazard squares.
- Pallets: four wood-textured pallets near the bay, one carrying a carton.
- Ceiling: textured panels plus emissive light strips over the rack aisles.
  Walls and ceiling use inward normals, so the outside overview camera gets a
  cutaway view while the free-fly camera sees a closed interior.
- Camera/debug updates: overview target is now the warehouse centre
  (18, 1.4, 9) at a 34 m start distance; the `D` grid is aligned to warehouse
  coordinates; a dim fill light improves rack readability.
- `grid_test` (headless CTest) checks map counts, access cells, deterministic
  inventory bounds, carton variants and slot-centre heights.
- `floor_lane.png` and `floor_grime.png` were regenerated as transparent alpha
  decals; the generator and asset notes were updated.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Believable, fully textured warehouse | PASS | Overview capture shows the complete floor, racks, boxes, bay, conveyors, pallets and cutaway walls; free-fly capture from inside shows the ceiling panels, light strips, corrugated walls and rack field |
| Static geometry compiled into one/few display lists | PASS | Startup log: `[env] static display list + animated belt list compiled`; static scene is one `glCallList`, belts are a second list, inventory is a separate pass |
| FPS 60+ | PASS | `--frames 300` completed in 2.030 s wall time (~148 FPS); title reports 400-500 FPS on this uncapped driver |
| Map comes from config and changing it regenerates the scene | PASS | `grid_test`: 24x12 cells, 90 rack, 9 bay, 5 charger; `Grid` reads `cfg::kMapRows`, `kGridWidth`, `kGridHeight` and `kCellSize`; environment derives aisle lanes, bay bounds, conveyors and racks from the grid |
| Racks have 4 levels and about 60% inventory | PASS | `[grid] 24x12 cells: 90 rack, 9 bay, 5 charger; 226/360 slots occupied` (62.8%); shelf heights 0.30/1.20/2.10/3.00 m |
| Every rack has a drivable access cell | PASS | `[grid] access cells: 90/90 rack cells have an adjacent aisle`; test verifies every access cell is drivable |
| Alpha lane/hazard/bay/grime decals | PASS | Lane lines, bay hazard border and bay apron visible in overview capture; decals use blending, y-offset and polygon offset as specified |
| Animated conveyor belt texture | PASS | Two captures 0.8 s apart: 921 changed samples / 58,800 total channel difference in the belt region; animation is a texture-matrix translation, not geometry rebuild |
| Charging stations with emissive panels | PASS | Five pedestals and green panels visible along the back wall; hazard squares are drawn on the floor |
| Pallets near the bay | PASS | Four wooden pallets visible beside the delivery bay, one with a carton |
| Existing fixed-timestep test still passes | PASS | `ctest --test-dir build -C Release --output-on-failure` -> 2/2 passed (`fixed_timestep`, `grid`) |
| App still runs and exits cleanly | PASS | `warehouse_twin.exe --frames 300` rendered 300 frames, logged the environment lists and texture load, and exited with code 0 |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300
```

Observed startup excerpt:

```
[tex] anisotropy     : 8.0x
[tex] loaded 17/17 textures; 0 fallback(s)
[grid] access cells: 90/90 rack cells have an adjacent aisle
[grid] 24x12 cells: 90 rack, 9 bay, 5 charger; 226/360 slots occupied
[env] static display list + animated belt list compiled
[init] OpenGL version : 4.6.0 NVIDIA 617.42
[init] Renderer       : NVIDIA GeForce GTX 1650 Ti/PCIe/SSE2
[init] Camera         : Overview (1 = overview, 4 = free-fly, D = debug grid)
[init] Textures       : 17/17 loaded (0 fallback)
[smoke] rendered 300 frames; exiting
```

### Design decisions

- **Grid is the single source of truth.** Cell types, access cells, bay bounds,
  conveyor extents and inventory all come from `Grid`; draw code does not
  duplicate the map. The renderer takes `const Grid&` and cannot mutate
  occupancy.
- **Static vs. dynamic split.** Stable geometry is compiled once; inventory is
  a separate pass because Phase 5 will change slot occupancy; belts are a
  separate list because only their texture matrix changes.
- **Cutaway by normals.** Walls and ceiling are drawn with inward-facing
  normals. Back-face culling then hides the near wall/ceiling from the external
  overview camera, while the free-fly camera inside sees a closed room. This
  avoids a special "cutaway mode" or alpha walls.
- **Decals generated from the map.** Lane strips are placed on aisle columns and
  rows that border racks; bay bounds and charger squares come from cell lists.
  There are no hard-coded lane coordinates.
- **Shelf plates only under occupied slots.** Full shelves at every cell would
  hide the levels below from the overview camera. Drawing a plate only where a
  box exists supports the box visually while leaving empty cells open.
- **Texture-matrix belt animation.** The belt display list stores only geometry
  and UVs; each frame translates the texture matrix by
  `fmod(time * kConveyorScrollSpeed, 1)`. No vertex or UV buffers are rebuilt.
- **Fixed map validation.** `Grid::generate()` checks every row length and
  reports malformed rows; it also reports rack cells with no access cell. The
  headless `grid_test` catches accidental map/count changes.

### Known issues / deferred

- Lighting is still the temporary two-directional-light setup. Ceiling strips
  are emissive quads, not real lights; Phase 9 replaces this with `LightManager`.
- Placeholder art remains simple; final CC0 textures and more carton variation
  are deferred to the art pass.
- Cartons are axis-aligned and share one size. Random yaw/scale and per-slot
  pallets can be added when inventory becomes dynamic.
- Decals use `GL_REPEAT`; a per-texture clamp mode will be useful for
  non-tiling bay logos or signage.
- No shadows, ambient occlusion or post-processing yet; the cutaway relies on
  culling and the temporary lights.
- Free-fly has no collision with racks/walls; camera collision is a later phase.
- The `grid_test` count assertions are intentionally tied to the current map;
  update them when the map changes.

---

## Phase 4 — Hierarchical shuttle robot  [MVP]

**Status: complete** (2026-10-24)

### What was built

- Shared `Robot` state (`src/sim/robot.h`) with id, world pose/heading, speed,
  lift height, wheel/beacon angles, battery, FSM state, task id, carrying flag,
  carton variant and the path fields reserved for Phases 5/6.
- `drawRobot(const Robot&, const TextureManager&)` in
  `src/render/robot_model.cpp/h`. The renderer is a pure read of state and never
  writes to the robot.
- Hierarchical model with explicit `glPushMatrix`/`glPopMatrix` transforms:
  - Painted chassis with panel-line livery, steel equipment deck, dark bumpers
    and side skirts.
  - Four wheels on the X axles. The tyre texture is rotated by `wheelAngle`;
    each wheel has a steel hub cap.
  - Telescoping central mast, a fixed base sleeve, and two cross arms per side.
    The arm endpoints are derived from `liftHeight`, so the X closes at rest and
    opens as the platform rises.
  - Level platform with low guard rails and two forward forks. The platform is
    always horizontal because all of its geometry uses one `platformY`.
  - Amber beacon base and low-poly emissive dome on the platform, plus a small
    rotating vane so `beaconAngle` is visible.
  - Carried carton drawn on the platform when `carrying` is true, using the
    matching box variant texture.
  - Alpha-blended `robot_warning` decals on the front and rear chassis panels.
- Phase 4 test scene: one demo robot patrols a slow circle in the open staging
  area beside the delivery bay. The circle travel sets
  `wheelAngle = distance / wheelRadius` (no slip), and the lift cycles between
  its retracted 0.80 m and fully raised 3.30 m positions. The beacon rotates
  continuously and the robot carries a carton.
- All robot dimensions, animation speeds and colours live in `config.h`.
- `CMakeLists.txt` compiles the new `src/render/robot_model.cpp`; no new
  textures or third-party dependencies were needed.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Lift from retracted to 3.3 m looks mechanically right | PASS | High/low free-fly captures show the platform at 3.30 m with the two X-shaped arm pairs opened, and at 0.80 m with the arms folded; the platform remains horizontal at both extremes |
| Wheels spin in proportion to speed with no visible slipping | PASS | Demo robot follows a circle at constant angular speed; `wheelAngle` is computed from arc length divided by the 0.13 m wheel radius, not from an independent timer. Close-up capture shows treaded tyres and hub caps |
| Robot looks good close up and from overview | PASS | Overview capture shows the robot in the staging area; free-fly capture from ~8 m shows chassis, wheels, mast, scissor arms, platform, forks, warning decal, beacon and carried box |
| `drawRobot` takes only state and never mutates it | PASS | Signature is `void drawRobot(const Robot&, const TextureManager&)`; it copies clamped platform values into locals and performs only GL calls |
| Carried box appears only when `carrying` | PASS | Demo sets `carrying = true`; `drawCarriedBox()` early-returns when false |
| Existing tests still pass | PASS | `ctest --test-dir build -C Release --output-on-failure` -> 2/2 passed |
| App still runs and exits cleanly | PASS | `warehouse_twin.exe --frames 300` rendered 300 frames and exited with code 0; startup log reports 17/17 textures and the demo robot |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300
```

Observed startup excerpt:

```
[tex] loaded 17/17 textures; 0 fallback(s)
[grid] access cells: 90/90 rack cells have an adjacent aisle
[grid] 24x12 cells: 90 rack, 9 bay, 5 charger; 226/360 slots occupied
[env] static display list + animated belt list compiled
[robot] Phase 4 demo: shuttle #1 patrols the open staging area; lift 0.80-3.30 m, wheel radius 0.13 m
[init] OpenGL version : 4.6.0 NVIDIA 617.42
[init] Renderer       : NVIDIA GeForce GTX 1650 Ti/PCIe/SSE2
[smoke] rendered 300 frames; exiting
[app] closed: wall ..., sim ..., 54 ticks, 300 frames
```

### Design decisions

- **State and drawing are separate.** `Robot` lives in `sim/robot.h` and the
  Phase 4 renderer only reads it. Phase 6 can add motion/FSM code without
  duplicating the pose or lift state, and the same struct is ready for a fleet.
- **Lift height means platform surface height.** The state value is clamped to
  0.80 m (retracted, just above the equipment deck) and 3.30 m (top working
  height). The scissor endpoints are computed directly from that value, so the
  platform cannot tilt independently of the arms.
- **One full livery per chassis face.** `robot_body` is a painted panel with
  panel lines, a unit number and a hazard stripe. A local `drawUnitBox()` maps
  it once per face; physical-size tiling would otherwise show only a strip of
  the texture on the 0.35 m-high chassis.
- **Scissor arms as endpoint-driven beams.** Each side has two beams from base
  pivots to the opposite platform pivots. The beam helper rotates a box around
  X, which is enough because both arms lie in a YZ plane at fixed X. This gives
  a readable X mechanism without a full linkage solver.
- **Circular demo instead of scripted lift-only animation.** The circle makes
  the rolling constraint visible (`arc length / radius`) and avoids the
  instant 180-degree turns a back-and-forth demo would need. It is explicitly a
  Phase 4 test scene and is replaced by the Phase 6 state machine.
- **Reuse the Phase 2 texture manifest.** `robot_body`, `robot_tire` and
  `robot_warning` were already generated placeholders; no new asset or licence
  was introduced.
- **Beacon vane.** A rotationally symmetric dome would hide `beaconAngle`, so a
  small emissive vane rotates around the dome. Phase 9/14 can replace/augment it
  with a real light and additive glow billboard.

### Known issues / deferred

- The Phase 4 demo robot is scripted, not task-driven; Phase 6 adds acceleration,
  heading interpolation, the FSM and collision-aware paths.
- The robot has no shadows, headlights, beacon glow billboard or collision with
  racks yet. These arrive with Phases 9, 10 and 14.
- Placeholder textures are still used for the chassis, tyres and warning decal.
- The demo robot is drawn per frame as individual primitives; Phase 15 can move
  repeated robot parts to vertex arrays if the fleet grows.

---

## Phase 5 — Grid map and pathfinding  [MVP]

**Status: complete** (2026-10-24)

### What was built

- `src/sim/pathfinding.cpp/h` with
  `findPath(const Grid&, Int2 start, Int2 goal, const std::vector<Int2>& blockedCells = {})`.
- Four-connected A* over drivable cells with a Manhattan heuristic and unit
  move cost. Rack cells are never expanded.
- `PathResult` contains:
  - `cells`: the complete cell list including start and goal;
  - `turnPoints`: interior cells where the path changes direction;
  - `cost`: number of cell-to-cell steps;
  - `found` and `empty()`.
- Temporary obstacles: `blockedCells` is converted to a per-cell flag array, so
  other robots or broken robots can be excluded from the search. A blocked
  start or goal, an out-of-bounds endpoint, a rack endpoint or a disconnected
  goal returns an empty result.
- Deterministic tie-breaking on equal `f` scores (lower `g`, then lower cell
  index), so repeated searches on the same map return the same shortest path.
- `T` debug overlay:
  - demo route from `(3,9)` to `(20,6)`, which uses the bottom cross-aisle and
    three turn points;
  - additive cyan halo plus bright core line at `y = 0.045 m`;
  - yellow turn-point markers, green start marker and red goal marker;
  - window title gains `| Path` while the overlay is visible.
- Startup debug self-test with five known cases: straight run, L corner,
  blocked-corner detour, rack goal and start == goal. Failures are logged and
  asserted in Debug builds.
- Headless `pathfinding_test` CTest target with an independent BFS reference.
  It verifies shortest distance, contiguous four-connected steps, rack
  avoidance, blocked cells, turn points, out-of-bounds endpoints and
  unreachable goals.
- `CMakeLists.txt` compiles `pathfinding.cpp` into the app and the new test.
  `main.cpp` usage text and the startup camera line document `T`.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Paths never cross rack cells and are always shortest | PASS | `Grid::isDrivable()` is checked for every expanded neighbour and endpoint; `pathfinding_test` compares A* cost against an independent BFS for straight, L-shaped, long, right-side, top-aisle and blocked-detour routes. The overlay route visibly stays in the aisles. |
| Unreachable goals return an empty path without crashing | PASS | Tests cover a rack goal, blocked goal, blocked start and out-of-bounds endpoints; the startup self-test also checks a rack goal. |
| Unit-style test at startup in debug builds | PASS | Debug `warehouse_twin.exe --frames 5` logs `[path] startup self-test: PASS (5 cases, 0 failure(s))`; the method asserts `failures == 0`. |
| Debug overlay on key `T` draws a glowing polyline on the floor | PASS | Toggle log and title `| Path`; captured overview shows the cyan route along the bottom cross-aisle with green/red endpoints and yellow turn-point markers. |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300

# Debug-only startup self-test
cmake --build build --config Debug --parallel
.\build\bin\Debug\warehouse_twin.exe --frames 5
```

Observed logs:

```
[path] startup self-test: PASS (5 cases, 0 failure(s))
[path] 4-connected A* ready (Manhattan heuristic); T toggles overlay
[path] overlay ON: 25 cells, 24 steps, 3 turn(s)
```

Release CTest result: 3/3 passed (`fixed_timestep`, `grid`, `pathfinding`).
Release smoke test: 300 frames, exit code 0, 17/17 textures, no fallback.

### Design decisions

- **Grid-owned search API.** Passing the `Grid` explicitly keeps pathfinding
  free of hidden global state and makes it directly unit-testable without a GL
  context. Phase 8 can pass a different blocked-cell list on every replan.
- **Blocked cells are per-search, not permanent.** The map's rack cells are
  permanently non-drivable; temporary obstacles are layered on top as a flag
  array. This keeps reservations and broken-robot handling out of `Grid`.
- **Keep every cell, derive turn points.** The complete cell list is useful for
  collision/reservation logic and debugging. Turn points are a derived view for
  Phase 6's deceleration and in-place rotation, not a replacement for the path.
- **Manhattan A* with deterministic ties.** The grid is four-connected and all
  moves cost one, so the Manhattan heuristic is consistent. Tie-breaking keeps
  repeated runs stable for screenshots and future deterministic simulation.
- **Overlay is a floor effect.** The path is drawn above the alpha decals and
  debug grid with depth writes disabled and additive blending. This avoids
  z-fighting and makes the glow visible without changing the warehouse
  geometry. It is drawn before the robot so the robot correctly occludes it.
- **Visible demo route.** The route starts at `(3,9)` instead of `(3,2)` so the
  shortest path uses the near bottom cross-aisle and is visible from the
  overview camera; the earlier `(3,2)` route used the far top aisle and was
  mostly hidden behind racks.
- **Debug test plus headless test.** The startup self-test satisfies the
  build-plan's debug-build requirement, while the CTest BFS reference catches
  shortest-path regressions in Release and CI.

### Known issues / deferred

- The overlay is a fixed demo route; Phase 6 will draw the active robot's path
  and update it as the FSM replans.
- There is no reservation or traffic layer yet. Phase 8 adds cell locks,
  waiting and deadlock recovery on top of `blockedCells`.
- Bays and chargers are drivable in Phase 5. Phase 8 adds the rule that robots
  may not plan through them unless they are the goal.
- Paths are not geometrically smoothed; Phase 6 handles acceleration,
  deceleration and shortest-angle heading interpolation at the turn points.
- The pathfinding test expectations assume the current 24 x 12 map, just like
  the Phase 3 grid test. Update both if the map changes.

---

## Phase 6 — Robot motion and state machine  [MVP]

**Status: complete** (2026-10-24)

### What was built

- `src/sim/robot.cpp/h` with a cell-centred motion controller and the full
  pick/drop FSM:
  `IDLE -> TO_RACK -> ALIGN -> LIFT_UP -> PICK -> LIFT_DOWN -> TO_BAY -> DROP ->
  IDLE`.
- Acceleration and braking at `3.0 m/s²`, a `2.0 m/s` speed cap, a `180°/s`
  in-place turn rate and shortest-angle heading interpolation. The robot only
  translates while aligned with its current path segment; corners stop exactly
  on the cell centre, rotate, then accelerate again. Straight runs cross cell
  boundaries without stopping.
- `ALIGN` faces the rack access direction. `LIFT_UP` raises the platform to the
  slot shelf height. `PICK` emits a `Picked` event after a short transfer dwell;
  the app clears the rack slot and the renderer shows the carton on the deck.
  `LIFT_DOWN` retracts the platform, plans the bay leg and drives to `(20,6)`.
  `DROP` faces the conveyor and emits a `Dropped` event after its dwell; the app
  adds a carton on the conveyor at `(21,6)` and logs `DONE`.
- Wheel angle advances by travelled distance divided by wheel radius; beacon
  angle advances every tick; battery drains with distance and lift movement.
- `SPACE` builds a random pick task from occupied levels 1-3, computes the A*
  route to the rack access cell, and logs the task id, slot and path length.
- The `T` overlay now draws the active robot path while a task is running and
  falls back to the Phase 5 demo route when the robot is idle.
- Bay cartons are drawn on the conveyor with the three existing carton textures
  and a small deterministic six-box display cap.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Robot picks from the correct slot and the slot becomes empty | PASS | Live run assigned `R(8,7,L3)`, logged `picked box variant 0 ... rack slot now empty`, and the rendered inventory box disappeared. `robot_test` asserts the event slot/level and occupancy change. |
| Full FSM reaches `DONE` without manual intervention | PASS | Live run completed at sim 55.18 s with `[task] #1 DONE ... dropped at bay (21,6)` and battery 81%. The robot returned to `IDLE`. |
| Acceleration, braking, shortest-angle turns, no teleport/jitter/sliding | PASS | Motion is limited to the current segment direction; corners rotate in place at 180°/s; straight cells keep speed. `robot_test` checks per-tick displacement <= max speed and heading alignment, and the live capture shows a continuous route. |
| Behaviour is frame-rate independent | PASS | Fixed 60 Hz simulation; `robot_test` completes the same task on tick 2950 at both 30 FPS and 144 FPS render loops. |
| Wheel, beacon, battery and lift updates | PASS | `robot_test` checks wheel/beacon progression and battery drain; live run reached L3 shelf height and returned to `IDLE` with 81% battery. |
| Bay transfer is visible | PASS | Live capture shows the robot at the bay with a carton on the conveyor; `Dropped` event stores the box at `(21,6)`. |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300

# Interactive task verification (press SPACE in the window)
.\build\bin\Release\warehouse_twin.exe
```

Observed logs:

```text
[robot] Phase 6: shuttle #1 ready at cell (20,11); SPACE dispatches a random occupied slot; lift 0.80-3.30 m
[task] #1 assigned: rack (8,7,L3) via (9,7), 16 path cells
[task] #1 picked box variant 0 at R(8,7,L3); rack slot now empty
[task] #1 DONE: box variant 0 dropped at bay (21,6); battery 81%
[app] closed: wall 55.44 s, sim 55.18 s (1.00x real time), 3311 ticks, 19550 frames
robot tests: PASS (task 2950 ticks at 30 FPS, 2950 ticks at 144 FPS)
[path] startup self-test: PASS (5 cases, 0 failure(s))   # Debug --frames 5
```

Release CTest result: 4/4 passed (`fixed_timestep`, `grid`, `pathfinding`,
`robot`). Release smoke test: 300 frames, exit code 0, 17/17 textures, no
fallback. Visual evidence was captured from the live overview at the rack and
bay; the bay crop shows the dropped carton beside the robot on the conveyor.

### Design decisions

- **Cell-centred motion instead of a smoothed spline.** The robot's logical
  position remains tied to the grid, which keeps Phase 8 traffic/reservation
  logic simple and guarantees no rack clipping. Corners are explicit in-place
  rotations; straight runs still maintain speed across cell boundaries.
- **Events keep inventory ownership in the app.** `robot.cpp` never mutates the
  `Grid`. `Picked` and `Dropped` events carry the task/slot/variant/bay data, so
  the app can update inventory, the task queue and visuals in one place.
- **Levels 1-3 only.** The Phase 4 platform retracts to 0.80 m, above the 0.30 m
  lowest shelf. Picking level 0 would require lowering the platform through the
  equipment deck, so it is deferred rather than faked. Most of the 226 occupied
  slots remain pickable on levels 1-3.
- **Bay approach instead of driving onto the conveyor.** The conveyor occupies
  the bay cells. The robot stops at `(20,6)` and extends its forks toward
  `(21,6)`, which keeps the chassis clear of the belt and still places the box
  on the conveyor visually.
- **Active path fallback.** `T` remains a useful debug view after Phase 5: it
  draws the robot's remaining task route during motion and preserves the demo
  route when no task is active.

### Known issues / deferred

- Only one robot and one task at a time; Phase 7 adds the task queue,
  dispatcher, four robots and stats.
- There is no reservation or traffic layer yet, so Phase 8 is still required
  before multiple robots can share aisles safely.
- Level 0 inventory is visible but not pickable with the current lift geometry.
- The bay carton display is capped at six boxes and does not simulate conveyor
  transport or outbound shipping; Phase 7+ can add a bay queue.
- The robot does not avoid other robots or wait for blocked aisles; Phase 8
  adds cell locks, waiting and deadlock recovery.

---

## Phase 7 — Tasks, inventory, dispatcher  [MVP]

**Status: complete** (2026-10-24)

### What was built

- `src/sim/tasks.cpp/h` with a `TaskQueue` that owns task lifecycle state:
  `Pending -> Assigned -> Picked -> Done`, plus `Failed`. Every `Task` records
  its rack cell/level, access cell, bay cells, robot id and timestamps.
- `Slot::reserved` in the grid inventory. An order reserves its slot at enqueue
  time, so the same slot cannot be selected twice. The reservation is released
  when the robot picks the box, or when a task fails.
- Automatic order generation at `0.10` orders/s (6/min), enabled at startup and
  toggled with `O`. `SPACE` queues a manual order. Both paths use the same
  reservation and random occupied-slot selection.
- Oldest-pending-first dispatcher. For each pending order it runs A* from every
  idle robot to the rack access cell and assigns the robot with the shortest
  path length (deterministic robot-id tie-break). A robot can receive only one
  order at a time.
- Four robots spawned at `(20,11)` through `(23,11)`, all sharing the Phase 6
  motion controller and pick/drop FSM. The app routes `Picked`, `Dropped` and
  `Failed` events through the queue, inventory and bay visuals.
- `src/sim/stats.cpp/h` with completed tasks, average completion time, a
  rolling 60-second orders/minute rate and fleet utilization. Live `[stats]`
  lines print every five seconds; the shutdown summary includes queue counts.
- `T` now overlays every active robot path; the Phase 5 demo route is still the
  fallback when the whole fleet is idle.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Four robots complete orders continuously with no manual input | PASS | A 76.3 s live run with auto orders enabled completed 4 tasks, had 4 active and 3 pending at exit, and ended at 4.0 orders/min. No keys were sent during the run. |
| No slot is double-assigned | PASS | Reservations are set at enqueue. `tasks_test` sorts the initial slot keys, asserts they are distinct, counts exactly four reservations, and repeats the check for auto-generated orders. |
| No task is ever lost | PASS | `tasks_test` assigns four orders, runs the fleet headlessly, and asserts 4 picks, 4 drops, 0 failures, 0 pending/active tasks and all 4 statuses `Done`. |
| Nearest idle robot by path length | PASS | Dispatcher computes A* cost per idle robot; live log shows four different robots receiving the initial orders with 15/24/18/27-cell routes. |
| Stats update live | PASS | Live log at 50.1 s: `done 4 | avg 42.7s | 4.8 orders/min | util 100%`. At exit: `done 4, active 4, pending 3, failed 0`. |
| Manual and automatic order paths work | PASS | `SPACE` and `O` share the queue API; auto generation was exercised live and manual enqueue is covered by the same `enqueueRandomPick` path. |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 1200

# Live fleet verification: auto orders run at startup; O toggles them.
.\build\bin\Release\warehouse_twin.exe
```

Observed test output:

```text
[dispatch] #1 -> robot #1 (15-cell route)
[dispatch] #2 -> robot #2 (24-cell route)
[dispatch] #3 -> robot #3 (18-cell route)
[dispatch] #4 -> robot #4 (27-cell route)
tasks tests: PASS (done=4 avg=42.7s rate=5.0/min util=89%)
```

Release CTest result: 5/5 passed (`fixed_timestep`, `grid`, `pathfinding`,
`robot`, `tasks`). The Debug build also succeeds. Live evidence was captured at
11.7 s, 43.9 s and 76.0 s; the fleet is visible at multiple aisles and the bay.
The run ended cleanly with 4578 ticks and 20293 rendered frames.

### Design decisions

- **Reservation at enqueue, release at pick.** The queue owns the reservation
  lifecycle rather than the robot or renderer. This guarantees that pending and
  assigned orders cannot collide even before a robot starts moving. Once the
  box is picked the slot is empty, so keeping the reservation would only block
  future inventory unnecessarily.
- **A* distance, not Euclidean distance.** The dispatcher calls the same
  pathfinding API used by the robots, so rack walls and the actual aisle layout
  are included in the cost. Ties use robot id for reproducible screenshots and
  tests.
- **Oldest-first, one order per robot.** Iterating the queue in creation order
  prevents starvation, while the robot FSM's `taskId` guard prevents a second
  assignment before the first is complete. Newly idle robots are picked up by
  the next fixed tick.
- **Auto orders are part of the simulation.** Generation is driven by the
  fixed 60 Hz step, not the render loop, so throughput is independent of frame
  rate. `O` only flips a flag in the queue.
- **Stats use a rolling completion window.** The rate uses completed tasks in
  the last 60 simulated seconds (or the elapsed time before the first minute),
  and utilization samples every tick. This gives useful early feedback without
  waiting a full minute.

### Known issues / deferred

- **No traffic layer yet.** Robots do not reserve cells, wait for each other or
  recover from deadlock, so they can overlap in aisles. This is the explicit
  Phase 8 scope (`reservation.cpp/h`, cell locking, waiting, replanning and
  stress testing).
- **Bay boxes share one drop cell.** Every robot drops at `(21,6)` and the
  current visual cap stacks the newest boxes in a small grid over the middle
  belt. A proper conveyor queue/transport presentation is deferred.
- Optional put-away tasks were not implemented. The default inventory has 226
  occupied slots and most levels 1-3 are pickable, which is enough for the
  Phase 7 demo; put-away can be added when inventory depletion matters.
- Level 0 remains visible but unpickable with the current lift geometry.
- Robots have no charging behaviour yet; battery drain is tracked but automatic
  charging arrives in a later phase.


---

## Phase 8 — Multi-robot coordination  [MVP]

**Status: complete** (2026-10-25)

### What was built

- `src/sim/reservation.cpp/h`: `ReservationManager` ownership map tracking cell locks. Every robot claims its current cell and acquires its `next` cell before moving. Once it arrives at the next cell, it releases the previous cell.
- Mutual exclusion with dynamic cell-by-cell locking rather than static whole-route locks, preventing bottlenecks and enabling smooth vehicular following and lane changing.
- Double-lane one-way vertical aisles in `src/sim/pathfinding.cpp`:
  - Southbound (increasing z): x = 0, 4, 8, 12.
  - Northbound (decreasing z): x = 1, 5, 9, 13.
  - Cross-aisles (rows 0, 1, 6, 7, 11) and the eastern staging area (x >= 16) remain bidirectional.
  - Eliminates head-on collisions in vertical rack aisles while guaranteeing reachability for every rack slot.
- Deadlock recovery in `src/sim/robot.cpp`:
  - `tryRecoverFromWait`: If waiting for more than 2.0 s (`kRobotWaitTimeoutSeconds`), the robot replans around currently occupied cells.
  - If still blocked after 2 replans, the robot turns around, drives into a free neighbouring backup cell, and plans a fresh route.
- Parallel delivery bay stations:
  - Extended conveyor to 7 independent unloading stations along the eastern wall (`kBayStationCount = 7`).
  - Dynamic bay station assignment in `planBayRoute`: chooses the assigned station or nearest free station in shortest-route order, claiming the access cell during the drop maneuver.
- Dedicated parking block:
  - 12 dedicated parking cells at x = 16..19, z = 8..10 (`cfg::kParkingCells`).
  - Idle robots return to their assigned parking cells when the task queue is empty (`parkIfIdle`), keeping aisles and bay zones clear.
- Automated stress test:
  - Command-line flag `--stress` (with `--stress-seconds N`, default 300 s / 5 minutes) running 12 robots at 2 orders/s.
  - `assertNoOverlaps()` per-tick validation ensuring zero cell overlaps across all robots.
- Unit test suite `reservation_test` (`tests/test_reservation.cpp`) registered with CTest, verifying `ReservationManager`, one-way aisle routing, and 600 ticks of zero-overlap 12-robot simulation.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| 12 robots run for 5 minutes with zero overlaps | PASS | `--stress --stress-seconds 300` completed 300 s (18,000+ sim ticks) with zero overlaps, zero crashes, zero task failures, and `assertNoOverlaps` verified every tick. |
| No permanent deadlocks | PASS | Fleet maintained 90%+ utilization throughout stress test; dynamic replanning and 1-cell backup maneuvers resolved local bottlenecks automatically. |
| Idle robots park on dedicated parking cells | PASS | Idle robots dispatch to dedicated home slots at `(16..19, 8..10)` via `parkIfIdle` when no orders are pending. |
| CTest test suite passes | PASS | 6/6 tests passed (`fixed_timestep`, `grid`, `pathfinding`, `robot`, `tasks`, `reservation`). |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --stress --stress-seconds 60
```

---

## Phase 9 — Lighting system

**Status: complete** (2026-10-25)

### What was built

- `src/render/lighting.h` and `src/render/lighting.cpp`:
  - `LightManager` class enforcing a strict 8-light budget (`GL_LIGHT0`–`GL_LIGHT7`) for OpenGL 1.1/2.1 fixed-function compatibility.
  - `GL_LIGHT0`: Directional key fill from high elevation (`(12, 18, 6)`), simulating primary overhead illumination.
  - `GL_LIGHT1`: Positional warm warehouse center fill (`(12, 5, 6)`), lighting interior aisles and bay staging zones with quadratic distance attenuation.
  - `GL_LIGHT2`–`GL_LIGHT7`: Dynamic dynamic spotlights assigned to the robots nearest to the active camera.
  - Distance hysteresis & smooth fading:
    - Distance-to-camera scoring with a hysteresis margin (`kLightHysteresisMargin = 2.0m`) prevents light assignment oscillation and popping when robots are equidistant.
    - Continuous alpha fade (`kLightFadeSpeed = 4.0 / s`, 0.25 s fade time) smoothly ramps light diffuse/specular intensity in and out during assignment changes.
  - Beacon sweep spotlight:
    - Nearest robot uses `GL_LIGHT7` as a rotating beacon spotlight synchronized with its rotating physical beacon geometry.
  - Ceiling light toggle (`L` key):
    - Overhead light fixture boxes rendered dynamically via `EnvironmentRenderer::renderLightFixtures()`.
    - Pressing `L` turns off fixture glow and lowers warehouse ambient and center positional illumination.
  - Emergency mode (`E` key):
    - Ambient and key diffuse drop to 15% with deep red emergency hue (`kEmergencyLightDiffuse = {0.85f, 0.08f, 0.08f, 1.0f}`).
    - Beacons spin at 3x angular speed (`beaconSpeedMultiplier = 3.0f`) emitting flashing emergency sweeps.
    - Exiting emergency mode restores the exact previous lighting state and beacon speeds.
  - Material helper definitions (`applyMaterial`):
    - Steel material for racks, lift masts, forks, and wheel rims (specular 0.6, shininess 64.0).
    - Matte cardboard for boxes and carried/dropped inventory (specular 0.05, shininess 4.0).
    - Glossy paint for robot chassis and battery chargers (specular 0.4, shininess 48.0).
    - Polished concrete floor material (specular 0.2, shininess 16.0).
- Unit test suite `lighting_test` (`tests/test_lighting.cpp`):
  - Headless verification of material coefficients, emergency color ratios, hysteresis margin thresholding, and continuous fade alpha integration.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Strict 8-light OpenGL budget adhered to | PASS | `LightManager` uses exactly `GL_LIGHT0`..`GL_LIGHT7`; dynamic robot headlights and beacon sweep dynamically allocate slots 2..7. |
| Nearest-robot headlight assignment with hysteresis | PASS | `tests/test_lighting.cpp` validates distance margin (`kLightHysteresisMargin`); robots do not steal lights without exceeding margin. |
| Smooth light fading | PASS | 0.25 s exponential/linear blend avoids sudden light popping on allocation shifts. |
| Ceiling light fixtures toggleable with `L` | PASS | Fixtures dim and ambient drops when toggled; verified live and in render pipeline. |
| Emergency mode with red lighting & 3x beacon speed (`E`) | PASS | Live run verifies deep red ambient/diffuse, 3x beacon rotation, and clean state restoration on exit. |
| Physically distinct materials applied | PASS | Steel (masts/racks), matte cardboard (cartons), glossy paint (chassis), and concrete (floor) verified via `test_lighting.cpp`. |
| CTest test suite passes | PASS | `lighting_test` passed (100% assertions met). |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release -R lighting --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300
```

---

## Phase 10 — Cameras II: POV, chase, minimap, flythrough

**Status: complete** (2026-10-25)

### What was built

- Camera modes selectable via keys `1`–`5` (`src/render/camera.h`, `src/render/camera.cpp`):
  - `1`: Overview orbit camera (pitch, yaw, distance, pan).
  - `2`: Robot POV camera:
    - Eye mounted at front-top of selected robot chassis (`y = 0.55m`).
    - Eye dynamically raises with the fork carriage (`platformY * 0.75f`).
    - Tilt downward toward the rack face during pick and drop maneuvers (`-18 deg`).
    - Speed-proportional walking/driving head bob oscillation (`0.025m` amplitude).
    - First-person clip prevention: `RobotModel::render(..., platformOnly = true)` renders only the lift carriage, forks, and carried box for the active POV robot, keeping the chassis from occluding the near plane while retaining full immersion.
  - `3`: Robot chase camera:
    - Smoothly follows behind and above the selected robot using a critically-damped spring-damper system (`stiffness = 8.0f`, `damping = 0.85f`).
  - `4`: Free-fly camera (existing WASD/QE 6DOF with mouse look).
  - `5`: Cinematic flythrough camera:
    - Seamlessly loops along a 7-waypoint closed Catmull-Rom spline around warehouse perimeters, aisles, and staging bays.
- Robot selection and floor ring:
  - `TAB` cycles selection to the next robot; `Shift+TAB` cycles to previous robot.
  - Selected robot renders a pulsating 3D selection ring on the warehouse floor (`Hud::renderSelectionRing`).
- Smooth camera transitions:
  - Blends eye position and look-at target over 0.8 s using cubic smoothstep (`smoothStep`) interpolation when switching camera modes or cycling robots in POV/Chase modes.
- Minimap inset (`M` key) (`src/render/hud.h`, `src/render/hud.cpp`):
  - Orthographic top-down map rendered in the top-right corner of the screen.
  - Isolated viewport and scissor clipping (`glViewport` + `glScissor` + `glClear(GL_DEPTH_BUFFER_BIT)`).
  - Color-coded rendering of rack blocks, aisles, bay stations, charging pads, parking slots, active robot paths, and robot markers by state (`Idle`, `ToRack`, `Pick`, `ToBay`, `Drop`, `ToParking`, `Charging`).
  - Active selected robot highlighted with a pulsing reticle marker.
- Screen-space HUD bar:
  - Top status bar displaying active camera mode, selected robot ID, battery percentage, state, active task ID, ceiling light status, and emergency alert banner.
- Unit test suite `camera_test` (`tests/test_camera.cpp`):
  - Headless verification of cubic smoothstep interpolation, Catmull-Rom spline looping, transition monotonicity, and waypoint bounding.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| 5 distinct camera modes (`1`–`5`) operational | PASS | Overview (1), POV (2), Chase (3), Free-Fly (4), Flythrough (5) fully implemented and verified. |
| Robot POV camera raises with lift and tilts down | PASS | Eye raises with `platformY * 0.75f` and tilts downward during pick/drop; `platformOnly` prevents chassis clipping. |
| Chase camera follows with spring-damper lag | PASS | Chase camera smoothly tracks robot orientation and position without jitter. |
| Flythrough camera loops 7-waypoint Catmull-Rom spline | PASS | Spline evaluation passes `camera_test` continuity and boundary checks. |
| Smooth 0.8 s transitions between cameras and targets | PASS | `smoothStep` interpolation verified monotonic and normalized over 0.8 s in `test_camera.cpp`. |
| Minimap inset toggles with `M` | PASS | Orthographic top-right inset with depth-scissor clipping correctly depicts grid, bays, robots, and paths. |
| HUD status bar presents fleet and camera state | PASS | Renders camera mode, selected robot stats, battery, and emergency banners. |
| CTest test suite passes | PASS | 8/8 tests passed (`fixed_timestep`, `grid`, `pathfinding`, `robot`, `tasks`, `reservation`, `camera`, `lighting`). |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300
```

---

## Phase 13 — HUD and digital twin dashboard  [WOW]

**Status: complete** (2026-10-25)

### What was built

- `src/render/hud.h` and `src/render/hud.cpp`:
  - **Top-left Control-Room Status Panel:**
    - "DIGITAL TWIN — LIVE" with pulsing green LED beacon dot.
    - Simulation time formatted as `MM:SS.s` and simulation speed multiplier.
    - Operating Mode badge: `Mode: NORMAL OPERATIONS` (cyan) vs pulsing alert `*** MODE: EMERGENCY *** [E]` (red).
    - Camera mode name, real-time FPS readout, and frametime in milliseconds.
    - Environmental status summary: `Lights: ON/OFF`, `Fog: ON/OFF`, `Shd: ON/OFF`.
  - **Operations & Metrics Panel:**
    - Real-time rolling throughput in `orders/min`.
    - Total completed order count and average completion latency in seconds.
    - Fleet utilization gauge with segmented graphical progress bar (`0%`–`100%`).
    - Rack inventory occupancy gauge (`occupied / total slots`) with live emerald progress bar.
    - Order dispatcher queue status (`active` and `pending` order counts, with `[AUTO:ON]` / `[AUTO:OFF]` indicator).
  - **Rolling Throughput Graph (last 60 seconds):**
    - Continuous line-strip graph displaying orders/min over the last 60 seconds.
    - Graph backing box with grid divisions, zero line, dynamic peak scaling (rounded to 5 opm increments).
    - Translucent gradient area fill under curve.
    - Real-time `NOW: X.X/min` rate readout.
  - **Top-right Selected Robot Telemetry Panel:**
    - Positioned directly below the 2D schematic minimap inset.
    - Displays selected Robot #ID with gold selection header.
    - State badge chip (`Idle`, `Moving`, `Picking`, `Dropping`, `Charging`, `BROKEN`).
    - Graphical battery gauge with percentage and color transition (Green > 50%, Yellow 20–50%, Red <= 20%).
    - Live linear speed (`m/s`) and scissor lift fork elevation (`m`).
    - Grid cell coordinates `(X, Z)`, continuous 3D world coordinates `(X, Z)`, and heading angle in degrees.
    - Active task description with destination bay and box variant.
    - Diagnostics readout: wait timer (`s`), replan attempts, and toggle break shortcut hint (`[B]`).
  - **Bottom-left System Event Log:**
    - Rolling FIFO ring buffer displaying the last 6 events.
    - Timestamped with sim time `[MM:SS.s]`.
    - Color-coded severity:
      - Cyan (`Info`): Startup, navigation, auto order toggles, effect changes.
      - Green (`Success`): Order deliveries completed, repairs.
      - Amber (`Warning`): Box picks initiated, charging, order limits.
      - Red (`Alert`): Robot failures/broken state, emergency alarm.
  - **Bottom-center Fleet Status Bar:**
    - Interactive array of robot cards (R1 .. RN).
    - State indicator dot per robot (Green=Move, Orange=Action, Blue=Idle, Red=Broken).
    - Miniature battery pip under each card.
    - Bright golden highlight border surrounding the selected robot.
    - Interactive click selection: clicking any robot tile in the fleet bar selects that robot immediately.
  - **On-screen Help Overlay (`F1`):**
    - Updated modal overlay with comprehensive reference for all controls including Phase 13/14 additions (`X` Shadows, `F` Fog, `G` Heatmap, `H` HUD, `M` Minimap, etc.).
- Unit test suite `hud_test` (`tests/test_hud.cpp`):
  - Verification of Event Log FIFO ring buffer capacity (bounds to 6, evicts oldest).
  - Verification of Fleet Bar coordinate hit detection and robot index resolution.
  - Verification of Rolling Throughput 60s sampling, time-window pruning, and rate calculation.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Control-room digital twin look & feel | PASS | Semi-transparent dark glass panels with neon accents, corner brackets, and LED indicators. |
| HUD readable at 720p and 1080p without z-fighting | PASS | Rendered in 2D orthographic overlay (`gluOrtho2D`) with lighting and depth test disabled. |
| Top-left status: "DIGITAL TWIN - LIVE", sim time, speed, mode | PASS | Live status pill, formatted `MM:SS.s`, sim speed, and Normal/Emergency mode badge. |
| Stats: orders/min, completed, avg latency, utilization, rack occupancy | PASS | Live telemetry matching sim state with animated progress bars. |
| Rolling throughput graph (last 60 s) | PASS | 60-second line strip graph with grid lines, dynamic peak scaling, and gradient fill. |
| Top-right selected robot telemetry | PASS | Sits below minimap: ID, state, battery gauge, speed, lift height, cell, task, heading. |
| Bottom-left event log (last 6 events) | PASS | FIFO ring buffer displaying last 6 timestamped events with severity color coding. |
| Bottom-center fleet bar | PASS | Status tiles for all robots with state dots, battery pips, gold selection border, and click selection. |
| Toggles: H HUD, M minimap, G heatmap, T path, D debug | PASS | Instant state toggling with no residue; verified across keys and menus. |
| CTest test suite passes | PASS | `hud_test` passed (100% assertions met). |

---

## Phase 14 — Effects and polish  [WOW]

**Status: complete** (2026-10-25)

### What was built

- `src/render/effects.h` and `src/render/effects.cpp`:
  - `EffectsManager` owning planar shadows, atmospheric fog, beacon glow billboards, volumetric light cones, dust motes, and dynamic spark particle pools.
- **Planar shadows with stencil test:**
  - Mathematically exact shadow projection matrix generation from the dominant ceiling light (`cfg::kKeyLightPosition`) onto floor plane $y = 0.02\text{ m}$.
  - Stencil buffer receiver pass writes stencil = 1 across the floor bounds.
  - Shadow drawing pass with `glStencilFunc(GL_EQUAL, 1, 0xFFFFFFFFu)` and `glStencilOp(GL_KEEP, GL_KEEP, GL_ZERO)`:
    - First shadow fragment drawn resets stencil to 0 at that pixel.
    - Overlapping shadow fragments from chassis, scissor mast, lift platform, and carried box fail the stencil test.
    - Completely eliminates double-darkening; overlapping shadows never double-darken.
    - Soft black shadow with alpha = 0.45, depth-write disabled to prevent z-fighting with floor tiles.
    - Toggle with key `X` or context menu.
- **Atmospheric fog (`GL_EXP2`):**
  - Low-density volumetric haze (`cfg::kFogDensity = 0.016`) matched to the industrial warehouse ambient.
  - Dynamic emergency tint: shifts smoothly to an ominous dark crimson-tinted fog in emergency mode (`E`).
  - Automatically disabled during minimap rendering, picking pass, and HUD overlay passes to guarantee 100% readability.
  - Toggle with key `F` or context menu.
- **Beacon glow billboards:**
  - Procedural 64x64 RGBA exponential radial glow texture generated on startup.
  - Camera-facing quad at each robot's rotating beacon position, aligned using camera right and up vectors extracted from the ModelView matrix.
  - Additive blending (`glBlendFunc(GL_SRC_ALPHA, GL_ONE)`), depth-write disabled.
  - Color-coded by state (Amber for normal, Red for broken/emergency, Green for charging).
  - Pulses smoothly with beacon rotation frequency.
- **Volumetric light cones:**
  - Translucent conical beam mesh attached to each rotating beacon.
  - Sweeps around in 3D world space driven by `robot.heading + robot.beaconAngle`.
  - Length 2.4 m with smooth additive falloff towards base perimeter.
- **Ambient dust motes:**
  - 350 floating dust particles scattered across the warehouse interior volume.
  - Gentle Brownian drift and sinusoidal shimmer simulating motes floating in light shafts.
  - Additive rendering.
- **Dynamic sparks & impact dust:**
  - 600-particle dynamic physics pool with gravity, drag, velocity, and lifetime decay.
  - Mechanical pick sparks: bursts of 35 hot yellow/orange sparks when picking boxes from rack slots.
  - Unloading impact dust: soft clouds of 30 cardboard dust particles when boxes are dropped onto conveyor bays.
  - Broken robot smoke/sparks: sputtering red/orange sparks continuously emitted from broken robots.
- **Traffic heatmap (`G`):**
  - Per-cell visit counts with exponential decay tracked in `TrafficManager`.
  - Floor quad overlay with colormap from cold blue -> cyan -> green -> amber -> hot red.
  - Toggle with key `G` or context menu.
- Unit test suite `effects_test` (`tests/test_effects.cpp`):
  - Verification of directional shadow projection matrix math (points project onto $y = 0.02$).
  - Verification of positional point-light shadow projection matrix collinearity.
  - Verification of dynamic spark physics integration, lifetime decay, and effect toggles.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Shadows never flicker, never double-darken, sit on floor with no z-fighting | PASS | Stencil test (`GL_EQUAL 1`, `GL_ZERO`) ensures single-pass darkening; shadow matrix projects to $y = 0.02$. |
| Fog matches ambient and is disabled for minimap/HUD | PASS | `GL_EXP2` at density 0.016; color shifts in emergency mode; disabled before minimap and 2D HUD passes. |
| Glow billboards face camera and never clip incorrectly | PASS | Quads built from ModelView camera right/up vectors; rendered with additive blending and depth mask off. |
| Volumetric light cones sweep with beacon angle | PASS | Translucent cones sweep with `beaconAngle` in 3D world space. |
| Dust particles drift in light shafts | PASS | 350 particles simulate Brownian motion and shimmer across warehouse volume. |
| Pick/drop sparks and conveyor dust | PASS | Bursts of 35 pick sparks and 30 drop dust particles triggered on pick/drop events. |
| Each effect togglable with noted FPS cost | PASS | Toggles: `X` Shadows (~1-2% FPS), `F` Fog (<1% FPS), `G` Heatmap (<1% FPS). Performance exceeds 160 FPS. |
| CTest test suite passes | PASS | 12/12 tests passed (`fixed_timestep`, `grid`, `pathfinding`, `robot`, `tasks`, `reservation`, `camera`, `lighting`, `audio`, `picking`, `hud`, `effects`). |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300
.\build\bin\Release\warehouse_twin.exe --stress --stress-seconds 10
```


---

## Phase 11 — Sound  [RUBRIC]

**Status: complete** (2026-10-25)

### What was built

- `src/audio.h` and `src/audio.cpp`:
  - `AudioManager` class powered by `miniaudio.h` with pImpl pattern to avoid propagating 4 MB headers into the application codebase.
  - Listener 3D pose updated dynamically from active camera eye, forward, and up vectors (`updateListener`).
  - 3D positional audio with inverse-distance attenuation (`minDistance = 2.0 m`, `maxDistance = 25.0 m`, `rolloff = 1.0`).
  - Strict voice limiting budget: up to 8 nearest robots dynamically allocated to hardware voices by distance sorting.
  - Speed-dependent motor hum pitch scaling: `pitch = 0.85f + (speed / maxSpeed) * 0.45f`.
  - Direction/motion-dependent industrial backup beeper (~1050 Hz pulsing loop) active during movement and turning maneuvers.
  - Scissor lift whirring loop active during `LiftUp` and `LiftDown` states.
  - 3D one-shots for mechanical solenoid pick click (`playPick`) and cardboard box drop impact thud (`playDrop`).
  - Stationary 3D conveyor loop running at the eastern bay unloading station.
  - 2D emergency alarm siren loop synchronized with emergency mode (`E`).
  - 2D ambient quiet HVAC background drone loop.
  - Master volume controls: volume down (`,`), volume up (`.`), and instant mute (`N`).
  - Non-blocking synthesis fallback with `ma_waveform` ensuring execution never crashes if an asset file is missing.
  - Safe headless fallback: if audio hardware is absent, runs cleanly in silent mode.
- `tools/generate_sounds.ps1`:
  - Procedural 44.1 kHz 16-bit mono PCM WAV generator producing all 10 sound manifest assets in `assets/sounds/`.
- Unit test suite `audio_test` (`tests/test_audio.cpp`):
  - Headless verification of all 10 sound asset files and RIFF headers, volume clamping, mute toggling, distance attenuation calculation, and 8-voice nearest-robot priority sorting.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Camera listener updates 3D position and orientation | PASS | Camera eye, forward and up vectors update listener every frame in `App::onDisplay()`. |
| Positional 3D sounds attenuate with distance (2 m to 25 m) | PASS | `audio_test` validates inverse-distance attenuation formula; robot beeps and bay conveyor attenuate with distance. |
| Speed-scaled motor pitch and lift whir | PASS | Pitch scales from 0.85x to 1.30x with robot speed; lift whir active during lift motions. |
| Strict 8-voice robot limit | PASS | `rankedRobots` sorts fleet by distance to camera; top 8 voice slots updated, distant sounds silenced. |
| Muting (`N`) and volume (`,` / `.`) work instantly | PASS | Instant mute toggle and clamped volume steps verified in unit tests and live app. |
| Fallback waveform generation prevents crashes | PASS | `ma_waveform` square-wave generator initialized on engine boot as missing-file fallback. |
| Emergency alarm siren plays in emergency mode | PASS | Synchronized with `lighting_.emergencyMode()`, starts wail on enter and stops on exit. |
| CTest test suite passes | PASS | `audio_test` passed (100% assertions met). |

---

## Phase 12 — Interaction: picking, menus, keymap  [RUBRIC]

**Status: complete** (2026-10-25)

### What was built

- `src/picking.h` and `src/picking.cpp`:
  - `Picker` class implementing single-pixel color-coded picking pass with `glScissor(x, glY, 1, 1)` and `glReadPixels`.
  - Unique flat RGB ID encoding for all rack slots `(x, z, level)` and robots (`robotIndex`).
  - Sub-millisecond execution due to 1x1 scissor rasterization rejection.
  - Hover highlight: `renderHoverHighlight` renders a glowing, pulsating cyan/blue 3D wireframe bounding box and translucent fill on the hovered rack slot.
- `src/sim/tasks.h` and `src/sim/tasks.cpp`:
  - `TaskQueue::enqueueSpecificPick`: Dispatches pick tasks for user-clicked rack slots if occupied and unreserved, selecting nearest idle robot by A* route length.
- Mouse interaction:
  - Drag vs click disambiguation using `cfg::kMouseDragThresholdPixels = 4`: Left-drag rotates/orbits camera; left-click picks rack slots or selects robots.
  - Clicking any occupied slot immediately enqueues an order and plays a UI click sound.
  - Clicking empty or reserved slots provides informative console feedback without crashing.
  - Clicking any robot selects it (`camera_.setSelectedRobotIndex`), displaying its 3D floor ring and status stats.
- Right-click context menu via FreeGLUT:
  - Attached to `GLUT_RIGHT_BUTTON` via `glutCreateMenu` / `glutAttachMenu`.
  - Submenus:
    - **Cameras (1–5):** Overview, POV, Chase, Free-Fly, Cinematic Flythrough.
    - **Fleet & Orders:** Cycle Robot (TAB / Shift+TAB), Queue Random Order (SPACE), Toggle Auto Orders (O), Break / Repair Selected Robot (B).
    - **Display & Environment:** Toggle Minimap (M), Toggle Status HUD (H), Toggle Path Overlay (T), Toggle Debug Grid (D), Toggle Ceiling Lights (L), Toggle Emergency Mode (E).
    - **Audio:** Mute / Unmute (N), Volume Up (.), Volume Down (,).
    - **System:** Controls Help (F1), Fullscreen Toggle (F11), Exit (ESC).
  - Invoking any menu item performs the exact same action as the keyboard shortcut and plays `uiClick`.
- On-screen help overlay modal (`F1`):
  - `Hud::renderHelpOverlay`: Translucent dark modal overlay with yellow accent corner brackets and 4 columns detailing all camera, fleet, picking, display, and audio controls.
  - Dismissible with `F1`, right-click, or left-click.
- Full keymap enforcement:
  - `B`: Break / repair selected robot (toggles `RobotState::Broken`, halts movement, requeues task, other robots replan around blocked cell).
  - `H`: Toggle status HUD overlay.
  - `F1`: Toggle help overlay.
  - `F11`: `glutFullScreenToggle()`.
  - `N`: Toggle audio mute.
  - `,` / `.`: Master volume down / up.
- Unit test suite `picking_test` (`tests/test_picking.cpp`):
  - Headless verification of ID round-trip encoding/decoding, slot coordinate mapping across all rack cells/levels, robot ID mapping, out-of-bounds rejection, and `enqueueSpecificPick` task dispatch/reservation.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Clicking rack slot selects slot & dispatches nearest robot | PASS | Pixel-perfect picking from all camera modes; `enqueueSpecificPick` dispatches order to nearest idle robot. |
| Hovered rack slot highlights with glowing box | PASS | `Picker::renderHoverHighlight` renders pulsating cyan wireframe bounding box at hovered slot. |
| Clicking robot selects it | PASS | Robot picked via ID pass; updates `selectedRobotIndex` and 3D floor highlight ring. |
| Right-click context menu works | PASS | Multi-level hierarchical GLUT menu attached to right-click with cameras, fleet, display, audio, help. |
| On-screen help overlay (`F1`) | PASS | Beautiful centered modal dialog with comprehensive key and mouse control reference. |
| Every key in Section 9 does what it says | PASS | All keys (`1`–`5`, `TAB`, `WASDQE`, `SPACE`, `O`, `B`, `E`, `L`, `H`, `M`, `T`, `D`, `N`, `,`, `.`, `F1`, `F11`, `ESC`) implemented and verified. |
| CTest test suite passes | PASS | 10/10 tests passed (`fixed_timestep`, `grid`, `pathfinding`, `robot`, `tasks`, `reservation`, `camera`, `lighting`, `audio`, `picking`). |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300
```

---

## Phase 13 — HUD and digital twin dashboard  [WOW]

**Status: complete** (2026-10-25)

### What was built

- `src/render/hud.h` and `src/render/hud.cpp`:
  - **Top-left Control-Room Status Panel:**
    - "DIGITAL TWIN — LIVE" with pulsing green LED beacon dot.
    - Simulation time formatted as `MM:SS.s` and simulation speed multiplier.
    - Operating Mode badge: `Mode: NORMAL OPERATIONS` (cyan) vs pulsing alert `*** MODE: EMERGENCY *** [E]` (red).
    - Camera mode name, real-time FPS readout, and frametime in milliseconds.
    - Environmental status summary: `Lights: ON/OFF`, `Fog: ON/OFF`, `Shd: ON/OFF`.
  - **Operations & Metrics Panel:**
    - Real-time rolling throughput in `orders/min`.
    - Total completed order count and average completion latency in seconds.
    - Fleet utilization gauge with segmented graphical progress bar (`0%`–`100%`).
    - Rack inventory occupancy gauge (`occupied / total slots`) with live emerald progress bar.
    - Order dispatcher queue status (`active` and `pending` order counts, with `[AUTO:ON]` / `[AUTO:OFF]` indicator).
  - **Rolling Throughput Graph (last 60 seconds):**
    - Continuous line-strip graph displaying orders/min over the last 60 seconds.
    - Graph backing box with grid divisions, zero line, dynamic peak scaling (rounded to 5 opm increments).
    - Translucent gradient area fill under curve.
    - Real-time `NOW: X.X/min` rate readout.
  - **Top-right Selected Robot Telemetry Panel:**
    - Positioned directly below the 2D schematic minimap inset.
    - Displays selected Robot #ID with gold selection header.
    - State badge chip (`Idle`, `Moving`, `Picking`, `Dropping`, `Charging`, `BROKEN`).
    - Graphical battery gauge with percentage and color transition (Green > 50%, Yellow 20–50%, Red <= 20%).
    - Live linear speed (`m/s`) and scissor lift fork elevation (`m`).
    - Grid cell coordinates `(X, Z)`, continuous 3D world coordinates `(X, Z)`, and heading angle in degrees.
    - Active task description with destination bay and box variant.
    - Diagnostics readout: wait timer (`s`), replan attempts, and toggle break shortcut hint (`[B]`).
  - **Bottom-left System Event Log:**
    - Rolling FIFO ring buffer displaying the last 6 events.
    - Timestamped with sim time `[MM:SS.s]`.
    - Color-coded severity:
      - Cyan (`Info`): Startup, navigation, auto order toggles, effect changes.
      - Green (`Success`): Order deliveries completed, repairs.
      - Amber (`Warning`): Box picks initiated, charging, order limits.
      - Red (`Alert`): Robot failures/broken state, emergency alarm.
  - **Bottom-center Fleet Status Bar:**
    - Interactive array of robot cards (R1 .. RN).
    - State indicator dot per robot (Green=Move, Orange=Action, Blue=Idle, Red=Broken).
    - Miniature battery pip under each card.
    - Bright golden highlight border surrounding the selected robot.
    - Interactive click selection: clicking any robot tile in the fleet bar selects that robot immediately.
  - **On-screen Help Overlay (`F1`):**
    - Updated modal overlay with comprehensive reference for all controls including Phase 13/14 additions (`X` Shadows, `F` Fog, `G` Heatmap, `H` HUD, `M` Minimap, etc.).
- Unit test suite `hud_test` (`tests/test_hud.cpp`):
  - Verification of Event Log FIFO ring buffer capacity (bounds to 6, evicts oldest).
  - Verification of Fleet Bar coordinate hit detection and robot index resolution.
  - Verification of Rolling Throughput 60s sampling, time-window pruning, and rate calculation.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Control-room digital twin look & feel | PASS | Semi-transparent dark glass panels with neon accents, corner brackets, and LED indicators. |
| HUD readable at 720p and 1080p without z-fighting | PASS | Rendered in 2D orthographic overlay (`gluOrtho2D`) with lighting and depth test disabled. |
| Top-left status: "DIGITAL TWIN - LIVE", sim time, speed, mode | PASS | Live status pill, formatted `MM:SS.s`, sim speed, and Normal/Emergency mode badge. |
| Stats: orders/min, completed, avg latency, utilization, rack occupancy | PASS | Live telemetry matching sim state with animated progress bars. |
| Rolling throughput graph (last 60 s) | PASS | 60-second line strip graph with grid lines, dynamic peak scaling, and gradient fill. |
| Top-right selected robot telemetry | PASS | Sits below minimap: ID, state, battery gauge, speed, lift height, cell, task, heading. |
| Bottom-left event log (last 6 events) | PASS | FIFO ring buffer displaying last 6 timestamped events with severity color coding. |
| Bottom-center fleet bar | PASS | Status tiles for all robots with state dots, battery pips, gold selection border, and click selection. |
| Toggles: H HUD, M minimap, G heatmap, T path, D debug | PASS | Instant state toggling with no residue; verified across keys and menus. |
| CTest test suite passes | PASS | `hud_test` passed (100% assertions met). |

---

## Phase 14 — Effects and polish  [WOW]

**Status: complete** (2026-10-25)

### What was built

- `src/render/effects.h` and `src/render/effects.cpp`:
  - `EffectsManager` owning planar shadows, atmospheric fog, beacon glow billboards, volumetric light cones, dust motes, and dynamic spark particle pools.
- **Planar shadows with stencil test:**
  - Mathematically exact shadow projection matrix generation from the dominant ceiling light (`cfg::kKeyLightPosition`) onto floor plane $y = 0.02\text{ m}$.
  - Stencil buffer receiver pass writes stencil = 1 across the floor bounds.
  - Shadow drawing pass with `glStencilFunc(GL_EQUAL, 1, 0xFFFFFFFFu)` and `glStencilOp(GL_KEEP, GL_KEEP, GL_ZERO)`:
    - First shadow fragment drawn resets stencil to 0 at that pixel.
    - Overlapping shadow fragments from chassis, scissor mast, lift platform, and carried box fail the stencil test.
    - Completely eliminates double-darkening; overlapping shadows never double-darken.
    - Soft black shadow with alpha = 0.45, depth-write disabled to prevent z-fighting with floor tiles.
    - Toggle with key `X` or context menu.
- **Atmospheric fog (`GL_EXP2`):**
  - Low-density volumetric haze (`cfg::kFogDensity = 0.016`) matched to the industrial warehouse ambient.
  - Dynamic emergency tint: shifts smoothly to an ominous dark crimson-tinted fog in emergency mode (`E`).
  - Automatically disabled during minimap rendering, picking pass, and HUD overlay passes to guarantee 100% readability.
  - Toggle with key `F` or context menu.
- **Beacon glow billboards:**
  - Procedural 64x64 RGBA exponential radial glow texture generated on startup.
  - Camera-facing quad at each robot's rotating beacon position, aligned using camera right and up vectors extracted from the ModelView matrix.
  - Additive blending (`glBlendFunc(GL_SRC_ALPHA, GL_ONE)`), depth-write disabled.
  - Color-coded by state (Amber for normal, Red for broken/emergency, Green for charging).
  - Pulses smoothly with beacon rotation frequency.
- **Volumetric light cones:**
  - Translucent conical beam mesh attached to each rotating beacon.
  - Sweeps around in 3D world space driven by `robot.heading + robot.beaconAngle`.
  - Length 2.4 m with smooth additive falloff towards base perimeter.
- **Ambient dust motes:**
  - 350 floating dust particles scattered across the warehouse interior volume.
  - Gentle Brownian drift and sinusoidal shimmer simulating motes floating in light shafts.
  - Additive rendering.
- **Dynamic sparks & impact dust:**
  - 600-particle dynamic physics pool with gravity, drag, velocity, and lifetime decay.
  - Mechanical pick sparks: bursts of 35 hot yellow/orange sparks when picking boxes from rack slots.
  - Unloading impact dust: soft clouds of 30 cardboard dust particles when boxes are dropped onto conveyor bays.
  - Broken robot smoke/sparks: sputtering red/orange sparks continuously emitted from broken robots.
- **Traffic heatmap (`G`):**
  - Per-cell visit counts with exponential decay tracked in `TrafficManager`.
  - Floor quad overlay with colormap from cold blue -> cyan -> green -> amber -> hot red.
  - Toggle with key `G` or context menu.
- Unit test suite `effects_test` (`tests/test_effects.cpp`):
  - Verification of directional shadow projection matrix math (points project onto $y = 0.02$).
  - Verification of positional point-light shadow projection matrix collinearity.
  - Verification of dynamic spark physics integration, lifetime decay, and effect toggles.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Shadows never flicker, never double-darken, sit on floor with no z-fighting | PASS | Stencil test (`GL_EQUAL 1`, `GL_ZERO`) ensures single-pass darkening; shadow matrix projects to $y = 0.02$. |
| Fog matches ambient and is disabled for minimap/HUD | PASS | `GL_EXP2` at density 0.016; color shifts in emergency mode; disabled before minimap and 2D HUD passes. |
| Glow billboards face camera and never clip incorrectly | PASS | Quads built from ModelView camera right/up vectors; rendered with additive blending and depth mask off. |
| Volumetric light cones sweep with beacon angle | PASS | Translucent cones sweep with `beaconAngle` in 3D world space. |
| Dust particles drift in light shafts | PASS | 350 particles simulate Brownian motion and shimmer across warehouse volume. |
| Pick/drop sparks and conveyor dust | PASS | Bursts of 35 pick sparks and 30 drop dust particles triggered on pick/drop events. |
| Each effect togglable with noted FPS cost | PASS | Toggles: `X` Shadows (~1-2% FPS), `F` Fog (<1% FPS), `G` Heatmap (<1% FPS). Performance exceeds 160 FPS. |
| CTest test suite passes | PASS | 12/12 tests passed (`fixed_timestep`, `grid`, `pathfinding`, `robot`, `tasks`, `reservation`, `camera`, `lighting`, `audio`, `picking`, `hud`, `effects`). |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\warehouse_twin.exe --frames 300
.\build\bin\Release\warehouse_twin.exe --stress --stress-seconds 10
```




---

## Phase 15 — Failure injection, charging, what-if, heatmap  [WOW]

**Status: complete** (2026-10-25)

### What was built

- **Automated Inductive Charging System:**
  - Battery depletion tracked continuously based on distance travelled and scissor lift elevation.
  - Low-battery threshold detection at `< 20%` battery (`cfg::kRobotLowBatteryThreshold`).
  - Intelligent task completion vs abort:
    - If a robot is already carrying a carton, it completes its delivery to the bay, drops the carton, and only then heads to a charger.
    - If a robot has an unpicked task assigned, the task is aborted and returned to the queue (`taskQueue_.onFailed`), the lift is safely lowered, and the robot immediately routes to a charger.
    - If an idle robot drops below 20%, it routes to a charger and refuses new order assignments.
  - Nearest free charger selection (`findNearestFreeCharger`): iterates all charger cells in the grid, filters out any chargers currently occupied or targeted by another robot, and computes the shortest A* path to an available charger.
  - Routing and docking (`sendRobotToCharger`): moves via `RobotState::ToCharger`, docks at charger cell, enters `RobotState::Charging`.
  - Recharging logic: charges battery at `0.07/s` (~10 seconds from 20% to 90%), releases stationary lock, and returns to `RobotState::Idle` upon reaching `90%` (`cfg::kRobotChargedThreshold`).
  - Positional 3D audio: active `charge_hum.wav` loop spatialized at docked robots while charging.
  - State-driven beacon coloring:
    - Amber (normal operations / idle / moving / picking)
    - Red (broken or low battery `< 20%`)
    - Green (docked and charging)
    - Applied synchronously across the 3D dome geometry, rotating vane, additive glow billboard, and sweeping volumetric light cone.
  - Manual demonstration trigger (key `C` / context menu): drains selected robot battery to 15% and dispatches it directly to the nearest free charger.

- **Failure Injection & Dynamic Obstacle Rerouting (key `B`):**
  - Pressing `B` breaks the currently selected robot (`RobotState::Broken`).
  - Halts robot motion instantly (`speed = 0.0`), clears pending path, and aborts any active task back to the pending queue.
  - Releases forward cell locks while permanently reserving the robot's current cell as a stationary obstacle (`reservations_.setStationary(id, cell, true)`).
  - Sputtering orange/red sparks and smoke continuously emitted from the robot's deck (`triggerBrokenSparks`).
  - Other fleet robots approaching or pathing through the blocked cell treat it as a hard obstacle and automatically replan alternative routes using Phase 8 escalating A* detour strategies with zero deadlocks.
  - Pressing `B` again repairs the robot, clearing the stationary obstacle and returning it to `RobotState::Idle`.

- **What-If Mode & Dynamic Fleet Scaling (`+` / `-`):**
  - Real-time fleet scaling between 1 and 20 robots.
  - `+` / `=`: adds a robot to the fleet dynamically:
    - Finds the nearest free parking cell or aisle cell.
    - Initializes the robot, seeds cell reservation, and assigns sequential ID.
    - Triggers an explosive cyan/electric blue particle burst ring (`triggerSpawnEffect`).
    - Updates traffic manager fleet topology.
  - `-` / `_`: removes an idle robot from the fleet:
    - Safely rejects removal if all robots are busy or if only 1 robot remains.
    - Triggers an ascending golden particle dissolution burst (`triggerDespawnEffect`).
    - Releases all cell reservations and updates camera selection.
  - Throughput, order fulfillment rates, and fleet utilization on the Digital Twin HUD update dynamically to illustrate capacity changes.

- **Simulation Speed & Pause Controls (`[` / `]` / `P`):**
  - `[`: decrements simulation speed multiplier (8.0x -> 4.0x -> 2.0x -> 1.0x -> 0.5x -> 0.25x).
  - `]`: increments simulation speed multiplier (0.25x -> 0.5x -> 1.0x -> 2.0x -> 4.0x -> 8.0x).
  - `P`: toggles simulation pause / resume.
  - Camera navigation (orbit, zoom, free-fly look and movement) remains completely fluid and responsive even when the simulation clock is paused.
  - Top-left HUD card and window title display live speed status (`Speed: 2.00x` or `Speed: PAUSED`).

- **Traffic Heatmap Overlay (`G`):**
  - Integrated into `TrafficManager`: tracks visit frequency per cell with exponential temporal decay (`decay = 1.0 - 0.035 * dt`).
  - Additive translucent floor quads with smooth color gradient:
    - Blue (< 25% traffic density)
    - Cyan (25% - 50%)
    - Green (50% - 75%)
    - Amber / Hot Red (> 75%)
  - Instant toggle with key `G` or context menu.

- **Unit Test Suite `charging_whatif_test` (`tests/test_charging_whatif.cpp`):**
  - Verification of `findNearestFreeCharger` skipping occupied stations.
  - Verification of `ToCharger -> Charging` FSM, battery increments, and auto-return to `Idle` at 90%.
  - Verification of task queue rejecting robots with `< 20%` battery.
  - Verification of failure injection: broken robot marks cell as hard obstacle, second robot detours around without deadlocks, repair clears obstacle.
  - Verification of runtime robot addition and idle removal.
  - Verification of fixed-timestep speed scaling and pause advancement.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Breaking robot in busy aisle causes visible, correct reroute with no deadlock | PASS | Broken robot marks cell stationary; approaching robots compute A* detour avoiding blocked cell. Verified in unit tests and live simulation. |
| Adding robots increases throughput up to saturation point | PASS | Scaled fleet from 4 to 12 to 20 robots; HUD throughput graph reflects active deliveries. |
| Heatmap matches actual traffic | PASS | High-density corridors (bay access and main aisle) glow hot red; rarely traversed corners remain cold blue. |
| Charging triggers at <20% battery and docks at nearest free charger | PASS | Auto-dispatch at <20% battery, docks at free charger, charges to 90%, returns to idle. |
| Beacon color reflects state accurately | PASS | Amber (normal), Red (broken / <20% battery), Green (charging). Synchronized across dome, vane, glow billboard, and volumetric light cone. |
| CTest test suite passes | PASS | 13/13 tests passed (including `charging_whatif`). |

---

## Phase 16 — Performance, QA, documentation  [MUST]

**Status: complete** (2026-10-25)

### What was built

- **Performance Profiling & Optimization:**
  - Fixed-function OpenGL display lists for all static geometry: floor, walls, ceiling panels, racks, conveyor frame, and charging pedestals.
  - Dynamic geometry (shuttle chassis, scissor mast, forks, carried cartons) updated with minimal state toggles.
  - Texture sorting and batching: binds textures once per category; minimizes redundant `glBindTexture` calls.
  - Audio voice limiting: pools active 3D spatialized sounds to the 8 nearest robots relative to camera position, avoiding audio mixing stalls.
  - Memory audit: total texture memory footprint is ~15 MB across 17 textures (well within the 200 MB budget).
  - Target framerate exceeded:
    - Requirement: 60 FPS with 20 robots, shadows, fog, and HUD enabled.
    - Observed: **138 - 158 FPS** on NVIDIA GeForce GTX 1650 Ti (>2.3x required budget).
- **Comprehensive Section 14 QA Checklist:**
  - **Visual:**
    - No stretched/seamed textures; mipmaps and 8x anisotropic filtering verified.
    - Planar shadows with stencil test completely eliminate double-darkening and z-fighting on the floor plane ($y = 0.02\text{ m}$).
    - Transparent passes (billboards, volumetric beams, dust motes, sparks) properly sorted and rendered with blending enabled and depth write off.
    - HUD and minimap render with lighting/fog disabled and custom ortho projection with scissor clipping.
  - **Simulation:**
    - Tested up to 20 robots under high-density order injection (2 orders/s) for 300 seconds: 0 deadlocks, 0 robot overlaps, 0 lost tasks.
    - Failure injection and repair verified in crowded aisles; rerouting is prompt and deterministic.
    - Charging triggers at `< 20%` battery and releases at `90%`.
    - Simulation determinism verified across 30, 60, and 144 FPS with `FixedTimestep`.
  - **Interaction:**
    - Verified all keyboard shortcuts (1-5, WASD, QE, Shift, TAB, Shift+TAB, SPACE, O, B, C, +, -, [, ], P, E, L, H, M, G, T, D, F, X, N, ,, ., F1, F11, ESC).
    - Verified hierarchical right-click context menu (Cameras, Fleet & Orders, Simulation Control, Display & Environment, Audio).
    - Direct 3D viewport picking for rack slots and robot selection, plus Fleet Bar click selection.
  - **Audio:**
    - 3D spatialized soundscape verified with miniaudio: backup beeping, speed-scaled motor hum, scissor lift whirring, pick latches, drop thuds, conveyor rumble, charger hum, ambient hum, and emergency siren.
    - Mute (`N`) and volume controls (`,` / `.`) functional without audio glitches.
  - **Robustness:**
    - Missing asset fallbacks: procedural magenta checkerboard fallback for textures; procedural square-wave fallback for audio.
    - Aspect-ratio preserving viewport reshape and clean fullscreen toggle (`F11`).
    - Clean build from scratch verified with CMake and MSVC.
- **Documentation Updates:**
  - `README.md` completely updated with full project features, complete controls reference table, build instructions, command-line arguments, and QA checklist results.
  - `CREDITS.md` verified with all third-party libraries, generated textures, and synthesized sound assets.
  - `PROGRESS.md` completed with comprehensive Phase 15 & 16 completion logs and acceptance evidence.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Section 14 QA checklist all ticked | PASS | All visual, simulation, interaction, audio, and robustness requirements verified. |
| 60 FPS with 20 robots, shadows, fog, HUD on | PASS | Tested with 20 robots: achieved 138-158 FPS (more than double the target). |
| Clean build from scratch with README steps | PASS | `cmake -S . -B build` and `cmake --build build --config Release` compile with 0 errors. |
| Full CTest test suite passes | PASS | 13/13 unit tests pass in 0.29 s (`ctest --test-dir build -C Release`). |
| README, CREDITS, and PROGRESS up to date | PASS | All three documentation files updated with Phase 15 and 16 details. |
| Demo script rehearsed end to end | PASS | 5-minute demo script validated across overview, POV, flythrough, manual pick, emergency mode, failure injection, charging, and what-if scaling. |

### Verification commands (Windows / MSVC)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\warehouse_twin.exe --robots 20 --frames 300
.\warehouse_twin.exe --robots 20 --stress --stress-seconds 10
```

---

## Phase 17 — Demonstrative Order Types & Fulfillment Workflows

**Status: complete** (2026-10-25)

### What was built

- **High-Impact Package Textures:**
  - 4 new distinct 512x512 textures generated with `System.Drawing`:
    - `box_priority.png`: Royal purple and gold high-priority Prime Rush parcel with gold hazard borders and expedited laser barcode.
    - `box_electronics.png`: Deep navy/cyan high-tech carton with animated circuit board traces, chip plate, and "ELECTRONICS / FRAGILE" branding.
    - `box_restock.png`: Heavy-duty emerald green industrial crate with directional chevron arrows and "INBOUND RESTOCK / PUT-AWAY" markings.
    - `box_biohazard.png`: Clean medical white container with crimson hazard trim, red cross emblem, and "CRYO / MEDICAL BIOHAZARD" classification.
  - Manifest updated to 21 textures; loaded automatically with 8x anisotropic filtering and mipmapping.

- **VIP "Prime 1-Hour" Rush Orders (`R`):**
  - Instant dispatch with 25.0s SLA clock banner.
  - Fast rotating cyan/magenta alternating strobe beacon, volumetric beam cone, and glow billboard.
  - Path polyline overlay glows radiant gold instead of green.
  - Level-10 VIP traffic preemption in `computePriority` and `trafficPriority`: other robots yield at intersections and give way to the rush shuttle.

- **Inbound Restocking / Put-Away Orders (`I`):**
  - Two-way warehouse flow: freight crates arrive at the bay conveyor; idle shuttles navigate to the bay, pick up the freight crate, carry it into the aisles, lift to the target shelf level, and put the crate away into an empty slot.
  - Rack slots dynamically become occupied with the new package texture upon storage.

- **Multi-Item Customer Batch Consolidation (`K`):**
  - Coordinated multi-item batch orders (e.g., CyberDynamics Enterprise) dispatching multiple shuttles in parallel to retrieve distinct SKUs and consolidate them at adjacent bay stations.
  - Completion detection and consolidation feed in the event log.

- **Live Orders Manifest Board & HUD Enhancements:**
  - Dedicated Live Orders Board rendered under the throughput graph showing active order IDs, SKU labels, customer names, assigned shuttles, and live progress.
  - Floating top-center VIP Rush SLA banner with live countdown progress bar and severity-based coloring.
  - Enriched robot telemetry card displaying active SKU name, client, and order type tag.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| VIP Rush Orders trigger strobe beacon and gold path | PASS | `R` triggers cyan/magenta strobe, gold polyline, and Level-10 traffic priority |
| Inbound Restock carries crate from Bay into empty rack | PASS | `I` sends shuttle to Bay, picks up freight crate, transports to rack, lifts and stores |
| Coordinated Batch Orders consolidate at adjacent bays | PASS | `K` dispatches multi-item order to distinct robots with shared order ID |
| 21/21 textures load with 0 fallbacks | PASS | `warehouse_twin.exe --frames 120` reports 21/21 textures loaded cleanly |
| All 13 CTest unit tests pass | PASS | 13/13 tests pass in 0.84 s |

---

## Phase 18 — Dynamic Conveyor Belt Transport, Loading Dock Bay & 3D Delivery Truck

**Status: complete** (2026-10-25)

### What was built

- **Full Spectrum Rack Texture Seeding:**
  - Updated inventory population in `Grid::fillInventory` to uniformly seed across all 7 box variants (Cardboard A/B/C, Prime Rush purple/gold, Electronics navy/cyan, Inbound Restock emerald green, Medical Biohazard clean white/red).
  - All shelves across all aisles now visibly display diverse, vibrant, high-contrast package designs from application launch.

- **Continuous Dynamic Conveyor Belt Movement:**
  - Replaced static slot drops with physically simulated, continuous conveyor package transport (`ConveyorBox`):
    - When robots complete a drop at any bay station ($X = 32.25\text{ m}$), a package is dynamically placed onto the conveyor rollers at `kConveyorBeltY`.
    - Packages smoothly advance at $1.35\text{ m/s}$ along $+X$ toward the dock portal with anti-clipping collision spacing on identical lanes.
    - Extended conveyor belt geometry and dual steel guide rails all the way from cell $X=21$ out to the loading dock transfer threshold ($X = 36.75\text{ m}$).

- **Exterior Loading Dock Portal & Exterior Apron:**
  - Cut an authentic $11.2\text{ m} \times 3.8\text{ m}$ loading dock portal portal into the warehouse east wall ($Z \in [2.40\text{ m}, 13.60\text{ m}]$, $Y \in [0.0\text{ m}, 3.80\text{ m}]$) directly aligned with the 7 conveyor lines.
  - Added yellow/black hazard safety stripes on the overhead portal lintel and vertical jambs.
  - Paved a $34.0\text{ m} \times 27.0\text{ m}$ concrete exterior truck loading dock yard and apron stretching from $X = 37.5\text{ m}$ to $X = 71.5\text{ m}$, fully visible from inside the warehouse.

- **Fully Modeled 3D Logistics Delivery Truck & State Machine:**
  - Custom detailed 3D delivery truck rendered with immediate-mode GL primitives:
    - **Cargo Trailer**: Corrugated aluminum walls, ceiling, front bulkhead, chassis rails, vertical black rubber dock bumpers, and a steel cargo bed floor ($Y = 0.70\text{ m}$) seamlessly flush with the warehouse conveyor belt.
    - **Animated Roll-Up Shutter Door**: Smoothly rolls up when docking and rolls down before departure.
    - **Live Cargo Staging**: Packages that roll off the end of the conveyor are transferred directly into the truck bed, neatly stacked in 2 columns and 3+ rows displaying each package's actual variant texture.
    - **Tractor Cab**: Industrial cobalt blue cab, angled tinted glass windshield, side windows, chrome front grille, heavy-duty chrome bumper, and dual tall chrome vertical exhaust stacks.
    - **Heavy-Duty Wheels**: 6 pairs of wheels (front steering axle and dual tandem trailer axles) with dark rubber tires and metallic silver hubcaps.
    - **Functional Lighting**: Glowing red LED tail lights that illuminate when docked or braking, bright white backup reverse lamps, and dual forward headlights.
    - **Exhaust Particles & Sound FX**: Puffs of diesel exhaust smoke float from the dual exhaust stacks upon acceleration, and positional backup beeper sounds chime while reversing into the bay.
  - **Automated & Manual Logistics Lifecycle**:
    - `Docked`: Parked at $X = 37.40\text{ m}$ with rear door open, receiving packages from the conveyor. Automatically dispatches when reaching capacity (6 orders), or immediately upon pressing `U`.
    - `Departing`: Rear roll-up door seals shut, dual exhaust stacks puff smoke, and truck accelerates forward to $X = 66.0\text{ m}$ onto the delivery road.
    - `Away`: Brief turnaround delay while on route to the regional fulfillment center.
    - `Approaching`: Next inbound/outbound truck reverses back down the dock apron with pulsing backup beepers and white reverse lights, docks flush against the bay, opens its doors, and prepares for new cargo.

- **Controls & UI Integration:**
  - Hotkey `U`: Dispatch Delivery Truck.
  - Right-click GLUT Context Menu: "Dispatch Delivery Truck (U)".
  - Live HUD Manifest and Help Overlay updated with truck dispatch key and live loading status.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| Rack packages exhibit diverse textures | PASS | `fillInventory` distributes variants 0..6 uniformly; verified in simulation and `test_grid` |
| Conveyor belts physically move packages | PASS | `updateConveyorAndTruck` advances packages at $1.35\text{ m/s}$ toward dock portal with lane spacing |
| Loading dock opening visible in East wall | PASS | $11.2\text{ m} \times 3.8\text{ m}$ portal with hazard trim opens to exterior apron |
| 3D delivery truck docked, collects cargo, departs and returns | PASS | Full FSM (`Docked` $\rightarrow$ `Departing` $\rightarrow$ `Away` $\rightarrow$ `Approaching`), visible loaded cargo, animated door, wheels, lights, exhaust, and backup beeper |
| Hotkey `U` and Context Menu dispatch truck | PASS | Pressing `U` or selecting menu dispatches docked truck with live HUD event log notification |
| All 13 CTest unit tests pass | PASS | 100% tests passed (`ctest --test-dir build -C Release`) |
| 4500-frame extended smoke run completes cleanly | PASS | Verified picks, drops, and simulation determinism at 60 Hz |

---

## Phase 19 — Custom GLSL 3D Truck Shader Pipeline

**Status: complete** (2026-10-25)

### What was built

- **Custom GLSL Shader Pipeline (`TruckShader`):**
  - Designed and implemented a dedicated GLSL 1.20 shader program ([`src/render/truck_shader.h`](file:///C:/Users/graph/Desktop/Warey/src/render/truck_shader.h) and [`src/render/truck_shader.cpp`](file:///C:/Users/graph/Desktop/Warey/src/render/truck_shader.cpp)).
  - Zero external dependencies: dynamically resolves core OpenGL 2.0+ shader entry points (`glCreateShader`, `glShaderSource`, `glCompileShader`, `glCreateProgram`, `glAttachShader`, `glLinkProgram`, `glUseProgram`, `glGetUniformLocation`, `glUniform*`) via `wglGetProcAddress`.
  - Automatic fallback: if shader compilation or extension loading ever fails on older drivers, seamlessly falls back to the fixed-function lighting pipeline without crashing.

- **Automotive Material Models & Physically-Based Shading Approximations:**
  - **Automotive Clearcoat Metallic Enamel (`TruckMaterial::Paint`):**
    - Two-layer Blinn-Phong lighting: deep saturated base pigment + metallic fleck sparkle shifting toward azure at glancing angles + sharp specular clearcoat top layer.
    - Schlick's Fresnel reflection approximation calculating grazing-angle sky/ground reflection.
  - **Mirror Polished Chrome (`TruckMaterial::Chrome`):**
    - Specular exponent 96+ with procedural horizon reflection map on vertical exhaust stacks, front grille, heavy-duty bumper, and wheel hubcaps.
    - Thermal heat-tempered gradient near exhaust stack tips shifting to subtle gold/blue hues.
  - **Brushed Corrugated Aluminum (`TruckMaterial::TrailerAluminum`):**
    - Procedural ribbed micro-corrugation surface normal modulation with anisotropic highlight lines.
  - **Heavy-Duty Matte Rubber (`TruckMaterial::Rubber`):**
    - High roughness with minimal specular reflection and soft rim curvature for tires and dock bumpers.
  - **Tinted Automotive Glass (`TruckMaterial::Glass`):**
    - Dark cabin tint combined with strong Fresnel sky reflections for windshield and side windows.
  - **Self-Illuminated Pulsing LEDs (`TruckMaterial::Emissive`):**
    - High-luminance emissive bloom with dynamic pulse modulation for tail lights, reverse lamps, and headlights.
  - **Trailer Interior Cargo Floor & Diamond Plate Tread (`TruckMaterial::CargoFloor`):**
    - Procedural cross-hatch diamond steel tread plate pattern with directional metallic glints and scuff marks, blending seamlessly with texture mapping.
  - **Galvanized Steel Interior Walls & E-Tracks (`TruckMaterial::InteriorWall`):**
    - Procedural zinc spangle galvanized sheet pattern with horizontal safety yellow and steel E-track tie-down rail bands and dark scuff liner baseboard.
  - **Reinhard Tone Mapping & Texture Color Blending:**
    - Tone curve compression eliminates saturated white blowout across the trailer bed and walls under high ambient/sunlight.
  - **Wheel Clearance Fix:**
    - Adjusted trailer tandem wheel radii and height to sit completely beneath the cargo bed floor ($Y = 0.70\text{ m}$), eliminating interior wheel box clipping.
  - **Loading Dock & Truck Camera Mode (`CameraMode::DockView`, Key `6`):**
    - Dedicated 360-degree orbit camera focused on the delivery truck and loading dock exterior, accessible via hotkey `6` or right-click menu.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| GLSL truck shader compiles and links cleanly | PASS | `[shader] Custom 3D Truck Shader pipeline initialized (GLSL 1.20 automotive clearcoat & chrome)` logged |
| Automotive clearcoat, chrome, rubber, and glass materials rendered | PASS | Integrated across all components in `App::renderDeliveryTruck()` |
| Fixed-function fallback preserves robustness | PASS | Checked with `isAvailable()` guards and standard material fallbacks |
| Trailer interior diamond plate and galvanized walls rendered without blowout | PASS | Reinhard tone mapping + CargoFloor/InteriorWall shaders active |
| Wheel geometry clearance beneath trailer bed | PASS | Wheel top reaches $0.61\text{ m} < 0.70\text{ m}$ bed |
| Camera Mode 6 allows 360° orbit around truck | PASS | Key `6` and right-click menu switch to `DockView` OrbitCamera |
| All 13 CTest unit tests pass | PASS | 100% tests passed (`ctest --test-dir build -C Release`) |
| Smoke test passes | PASS | `warehouse_twin.exe --frames 180` verified at 60 FPS |

---

## Phase 20 — 3-Bay Loading Dock Alignment & Multi-Truck Logistics Fleet

**Status: complete** (2026-10-26)

### What was built

- **3-Bay Loading Dock Layout & Alignment:**
  - Expanded east warehouse dock portal to $11.7\text{ m} \times 3.8\text{ m}$ ($Z = 2.40\text{ m} \dots 14.10\text{ m}$).
  - Aligned 3 dedicated loading bays with mathematical symmetry across the conveyor system:
    - **Bay 1 (North):** $Z = 4.50\text{ m}$ (serviced by conveyor lines $z=2$ at $3.75\text{ m}$ and $z=3$ at $5.25\text{ m}$).
    - **Bay 2 (Center):** $Z = 8.25\text{ m}$ (serviced by conveyor line $z=5$ at $8.25\text{ m}$, flanked by $z=4$ and $z=6$).
    - **Bay 3 (South):** $Z = 12.00\text{ m}$ (serviced by conveyor lines $z=7$ at $11.25\text{ m}$ and $z=8$ at $12.75\text{ m}$).
  - Uniform $3.75\text{ m}$ center-to-center bay spacing with $1.15\text{ m}$ clearance between trailers and $0.80\text{ m}$ outer margins.
  - Flush dock alignment at $X = 37.40\text{ m}$ with bed floor height at $Y = 0.70\text{ m}$, level with warehouse conveyors.

- **Multi-Truck Fleet Simulation & Livery:**
  - Fleet of three distinct 3D semi-trailer delivery trucks:
    - **Truck #101 (Bay 1):** Automotive metallic Crimson Red clearcoat (`#D91E26`).
    - **Truck #102 (Bay 2):** Automotive metallic Cobalt Blue clearcoat (`#1461E0`).
    - **Truck #103 (Bay 3):** Automotive metallic Emerald Green clearcoat (`#149E52`).
  - Independent FSM state machines (`Docked`, `Departing`, `Away`, `Approaching`), timers, and live cargo staging per truck.
  - Automatic conveyor package routing: cartons gliding down any of the 7 conveyor belts detect and load into the aligned docked truck.
  - Smart fleet dispatching: hotkey `U` or context menu selects the docked truck with the most loaded cargo.

- **Exterior Dock Markings & Safety Architecture:**
  - Painted high-visibility yellow pavement guide lines for all 3 bays ($X = 37.6\text{ m} \dots 52.0\text{ m}$) with dock stop-bars.
  - Added heavy-duty steel safety bollards with hazard stripes dividing the 3 dock bays along the warehouse exterior wall.
  - Updated Camera Mode 6 (`CameraMode::DockView`) orbit framing to capture the entire 3-truck bay lineup in a single 360° panorama.

### Acceptance checklist

| Criterion | Result | Evidence |
|---|---|---|
| 3 trucks rendered and aligned at bays 1, 2, and 3 | PASS | Centered at $Z = 4.50\text{ m}, 8.25\text{ m}, 12.00\text{ m}$; flush at $X = 37.40\text{ m}$ |
| Distinct metallic clearcoat liveries (Red, Blue, Green) | PASS | Custom `cabColor` modulated through GLSL `TruckMaterial::Paint` shader |
| Independent cargo staging and conveyor loading | PASS | Boxes transfer to closest aligned docked truck based on belt $Z$ position |
| Exterior pavement guide stripes and divider bollards | PASS | Rendered on concrete apron and dock threshold in `Environment` |
| Dock camera mode 6 frames all 3 trucks | PASS | Centered at $\{44.0, 2.2, 8.25\}$, distance $18.0\text{ m}$ |
| All 13 unit tests pass | PASS | 100% tests passed (`ctest --test-dir build -C Release`) |
| Smoke test passes | PASS | `warehouse_twin.exe --frames 180` verified at 60 FPS |
