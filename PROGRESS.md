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
- **No GLU dependency.** `gluLookAt` is replaced by a small local look-at matrix
  in `camera.cpp`, matching the Phase 0 decision to use `glFrustum` directly.
- **Debug grid centred at the origin.** The real 24x12 warehouse grid arrives in
  Phase 3; centring the debug grid on the origin keeps the Phase 0 test cube and
  the orbit target aligned. Phase 3 will replace it and set the target to the
  warehouse centre.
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
