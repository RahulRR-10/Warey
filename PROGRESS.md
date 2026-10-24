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
