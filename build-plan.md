# Autonomous Warehouse Swarm & 3D AS/RS Digital Twin — Development Plan

A phase-by-phase build plan for an OpenGL (GLUT) computer graphics project: an industrial digital twin of an Amazon/Flipkart-style automated fulfillment center, with a swarm of shuttle robots storing and retrieving boxes from multi-level racks.

---

## 0. Instructions for the AI coding agent (read first)

1. **Work one phase at a time, in order.** Do not start Phase N+1 until every acceptance criterion of Phase N passes.
2. **Every phase must end in a program that compiles and runs.** No half-wired features left in `main`.
3. After each phase: run it, confirm the acceptance checklist, update `PROGRESS.md` (what was done, what is deferred, known bugs), and make a git commit tagged `phase-N`.
4. Keep the code modular (see section 6). No single 3000-line `main.cpp`. No new dependencies beyond the ones listed in section 2 without asking first.
5. All tunable numbers live in `config.h`. No magic numbers scattered in draw code.
6. Separate **simulation** (fixed timestep, no GL calls) from **rendering** (reads sim state, no state changes).
7. Do not refactor finished phases unless a later phase needs it. Say so in `PROGRESS.md` when you do.
8. When a design choice is not specified here, pick the simplest option that satisfies the acceptance criteria and note it in `PROGRESS.md`.
9. Prefer clear, commented code. The author will need to explain it in a viva.

---

## 1. Project summary

| Item | Description |
|---|---|
| Scene | Indoor automated warehouse: textured floor, walls, ceiling lights, multi-level storage racks, pallets, delivery bay with conveyor, charging stations |
| Actors | A swarm of shuttle robots (hierarchical model, spinning wheels, scissor-lift platform, gripper, rotating amber beacon) |
| Behavior | Orders arrive (auto or manual), a dispatcher assigns the nearest idle robot, the robot plans a path, drives to the aisle cell next to the rack slot, lifts, picks the box, brings it to the delivery bay, drops it, then returns or charges |
| Digital twin angle | Live dashboard (throughput, utilization, battery, event log), 2D schematic minimap with robot paths, failure injection, what-if mode (add/remove robots) |
| Cameras | Factory overview (orbit), robot POV, chase cam, free-fly, cinematic flythrough, top-down minimap inset |
| Lighting | Overhead lights, per-robot headlights, rotating amber beacons, emergency (red) mode |
| Sound | Positional backup beeps, motor hum, lift whir, thuds, alarm, ambient hum |
| Textures | Real image textures with mipmaps and anisotropic filtering on all major surfaces, plus animated conveyor texture |

---

## 2. Tech stack and assumptions

| Item | Choice |
|---|---|
| Language | C++17 |
| Graphics API | OpenGL 2.1 compatibility profile, **fixed-function pipeline** (matches the glut* style of the project) |
| Windowing | freeglut (`glutIdleFunc` drives the main loop) |
| Extensions loader | GLEW (only if an extension is needed; most features below work without it) |
| Image loading | `stb_image.h` (single header) |
| Audio | `miniaudio.h` (single header, cross-platform, supports 3D positional sound) |
| Math | Own small `vec2/vec3` structs (or GLM headers-only if allowed) |
| Build | CMake, one executable |
| Platform | Windows/Linux first. macOS only has legacy GL 2.1 and a deprecated GLUT; avoid features that need newer GL |

**Optional (Stretch only):** GLSL 1.20 shaders for normal-mapped floor and shadow mapping.

If the existing project differs (for example different language or loader), adapt but keep the phase order and acceptance criteria.

---

## 3. Rubric traceability

Map each rubric item to the phase and code that delivers it. Fill in the exact rubric wording.

| Rubric item | Delivered by | Where |
|---|---|---|
| "3 I's" (camera switching between factory overview and robot POV) | Phases 1, 10 | `camera.cpp` |
| Lighting (ambient/diffuse/specular, spotlights, beacons) | Phase 9 | `lighting.cpp` |
| Sound (backup beeps etc.) | Phase 11 | `audio.cpp` |
| Texture mapping | Phase 2, 3, 4, 14 | `textures.cpp`, `draw_utils.cpp` |
| Hierarchical modelling and animation | Phase 4, 6 | `robot_model.cpp` |
| Interaction (keyboard, mouse picking, menus) | Phase 12 | `input.cpp`, `picking.cpp` |
| Advanced (stencil shadows, blending, fog, multi-viewport) | Phases 10, 14 | `effects.cpp` |

---

## 4. Scope tiers

- **[MVP]** Phases 0-8. A working simulation with textures, models, and a swarm. **Stop here and run a full demo before continuing.**
- **[RUBRIC]** Phases 9-12. Lighting, cameras, sound, interaction. Needed to score the rubric.
- **[WOW]** Phases 13-15. Dashboard, effects, failure injection. Differentiators.
- **[MUST]** Phase 16. Performance, QA, docs. Always done last, never skipped.
- **[STRETCH]** Phase 17. Only if everything else is done.

---

## 5. World specification

Units: **1 world unit = 1 meter**. Y is up. The floor is at `y = 0`.

| Constant | Value |
|---|---|
| Cell size | 1.5 m |
| Grid | 24 (X) x 12 (Z) cells |
| Rack levels | 4 (shelf heights 0.3, 1.2, 2.1, 3.0 m) |
| Rack height | 3.6 m |
| Ceiling height | 6.0 m |
| Robot body | 0.9 x 0.35 x 0.9 m |
| Robot max speed | 2.0 m/s, accel 3.0 m/s², turn rate 180°/s |
| Lift speed | 1.5 m/s, lift range 0 to 3.3 m |
| Box | 0.6 x 0.4 x 0.5 m |
| Sim tick | fixed 60 Hz |

Illustrative layout (generate from config, do not hardcode the strings in rendering code):

```
Legend:  #=rack cell   .=aisle   B=delivery bay (conveyor)   C=charging station

x:  012345678901234567890123
z0  C.C.C.C.C...............
z1  ........................
z2  .##.##.##.##.##.........
z3  .##.##.##.##.##.........
z4  .##.##.##.##.##.........
z5  .##.##.##.##.##......BBB
z6  .##.##.##.##.##......BBB
z7  .##.##.##.##.##......BBB
z8  .##.##.##.##.##.........
z9  .##.##.##.##.##.........
z10 .##.##.##.##.##.........
z11 ........................
```

Rules:
- Every rack cell is adjacent to at least one aisle cell. That aisle cell is the **access cell** for the rack cell.
- Slot address = `(rackX, rackZ, level)`. A robot serves a slot from its access cell, facing the rack.
- Robots only drive on non-rack cells. Bay cells and charger cells are drivable.
- Walls enclose the grid with a 1-cell margin. Ceiling lights are strips above the aisles.

---

## 6. Repository structure

```
warehouse_twin/
├─ CMakeLists.txt
├─ PROGRESS.md
├─ README.md
├─ CREDITS.md                  # texture and sound sources and licenses
├─ assets/
│  ├─ textures/
│  └─ sounds/
├─ third_party/                # stb_image.h, miniaudio.h
└─ src/
   ├─ main.cpp                 # GLUT setup and callbacks only
   ├─ config.h                 # every constant
   ├─ math_utils.h
   ├─ app.cpp / app.h          # top-level state, update + render orchestration
   ├─ sim/
   │  ├─ grid.cpp/h            # map, cell types, access cells
   │  ├─ pathfinding.cpp/h     # A*
   │  ├─ reservation.cpp/h     # cell locking, deadlock recovery
   │  ├─ robot.cpp/h           # Robot state + FSM
   │  ├─ tasks.cpp/h           # orders, dispatcher, inventory
   │  └─ stats.cpp/h           # throughput, utilization, event log
   ├─ render/
   │  ├─ textures.cpp/h        # TextureManager
   │  ├─ draw_utils.cpp/h      # textured box, cylinder, quad helpers
   │  ├─ environment.cpp/h     # floor, walls, racks, pallets, bay
   │  ├─ robot_model.cpp/h     # hierarchical robot drawing
   │  ├─ lighting.cpp/h        # light manager
   │  ├─ camera.cpp/h          # all camera modes
   │  ├─ effects.cpp/h         # shadows, fog, glow, particles
   │  ├─ hud.cpp/h             # HUD + minimap
   │  └─ picking.cpp/h
   ├─ audio.cpp/h
   └─ input.cpp/h
```

---

## 7. Core data structures (skeletons)

```cpp
// config.h (excerpt)
constexpr float CELL = 1.5f;
constexpr int   GRID_W = 24, GRID_H = 12, LEVELS = 4;
constexpr float SIM_DT = 1.0f / 60.0f;

// grid.h
enum class Cell : uint8_t { AISLE, RACK, BAY, CHARGER };
struct Int2 { int x, z; };

// robot.h
enum class RobotState {
  IDLE, TO_RACK, ALIGN, LIFT_UP, PICK, LIFT_DOWN,
  TO_BAY, DROP, TO_CHARGER, CHARGING, BROKEN, WAITING
};

struct Robot {
  int id;
  vec3 pos;  float heading, targetHeading;   // radians, around Y
  float speed;  float liftHeight;  float wheelAngle;  float beaconAngle;
  float battery;                              // 0..1
  RobotState state;  int taskId;  bool carrying;
  std::vector<Int2> path;  size_t pathIdx;
  Int2 cell, nextCell;  float waitTimer;
};

// tasks.h
struct Task {
  int id; Int2 rackCell; int level; Int2 accessCell; Int2 bayCell;
  enum { PENDING, ASSIGNED, PICKED, DONE, FAILED } status;
  float createdAt, completedAt; int robotId;
};

// textures.h
struct TexOpts { bool repeat=true; bool mipmaps=true; float aniso=8.0f; bool alpha=false; };
class TextureManager {
public:
  GLuint load(const std::string& key, const std::string& path, TexOpts o = {});
  void   bind(const std::string& key);
  void   unbind();
};

// draw_utils.h
// Textured cuboid with per-face UVs tiled by physical size (no stretching).
void drawTexturedBox(float w, float h, float d, float texMetersPerRepeat = 1.0f);
void drawTexturedCylinder(float r, float h, int slices, float uRepeat = 1.0f);
void drawTexturedQuad(float w, float d, float uRepeat, float vRepeat, int subdiv = 1);
```

---

## 8. Phases

### Phase 0 — Project setup and skeleton `[MVP]`

**Goal:** A window with a fixed-timestep loop, input plumbing, and an asset pipeline.

**Tasks**
- CMake project, freeglut + (GLEW if needed), `stb_image`, `miniaudio` in `third_party/`.
- Window with double buffering, depth buffer, **stencil buffer** (`GLUT_STENCIL`), multisampling if available (`GLUT_MULTISAMPLE`).
- Main loop with an accumulator: `while (acc >= SIM_DT) { sim.update(SIM_DT); acc -= SIM_DT; }`. Clamp frame delta to 0.1 s.
- Basic GL state: depth test, back-face culling, `GL_NORMALIZE`, smooth shading, clear color.
- FPS counter in window title.
- `PROGRESS.md`, `CREDITS.md`, `README.md` stubs.

**Acceptance**
- Window opens, shows a rotating test cube, FPS in title, ESC quits cleanly.
- Resizing the window keeps the correct aspect ratio.
- Simulation speed does not depend on frame rate.

---

### Phase 1 — Cameras and input foundation `[MVP]`

**Goal:** Navigate the scene comfortably from the start.

**Tasks**
- `Camera` base class with `apply()` (sets projection + view).
- **Overview orbit camera:** left-drag to orbit, wheel to zoom, clamp pitch and distance, target = warehouse center.
- **Free-fly camera:** WASD + QE for movement, mouse look, shift for speed.
- Keys `1` (overview) and `4` (free-fly) to switch.
- Debug overlay (key `D`): world axes and a line grid on the floor.

**Files:** `camera.cpp/h`, `input.cpp/h`

**Acceptance**
- Smooth orbit and zoom, no gimbal flip, no camera inside the floor.
- Switching cameras never breaks the projection.

---

### Phase 2 — Texture system and textured primitives `[MVP]`

**Goal:** A reusable texture pipeline, so every later phase gets quality textures for free.

**Tasks**
- `TextureManager`: load via `stbi_load` (call `stbi_set_flip_vertically_on_load(1)`), `glGenTextures`, `glTexParameteri` for wrap, **mipmaps** (`gluBuild2DMipmaps` or `GL_GENERATE_MIPMAP`), `GL_LINEAR_MIPMAP_LINEAR` minification, `GL_LINEAR` magnification.
- **Anisotropic filtering** if `GL_EXT_texture_filter_anisotropic` is present (`GL_TEXTURE_MAX_ANISOTROPY_EXT` = `0x84FE`, query max via `0x84FF`). Floor textures viewed at grazing angles must look sharp.
- Texture environment `GL_MODULATE` so textures respond to lighting.
- `glLightModeli(GL_LIGHT_MODEL_COLOR_CONTROL, GL_SEPARATE_SPECULAR_COLOR)` so specular highlights are added **after** texturing.
- **Do not use `glutSolidCube` for textured geometry.** It has no texture coordinates. Write `drawTexturedBox` with correct normals and UVs, tiled by physical size (`texMetersPerRepeat`) so a long wall and a short wall have the same texel density.
- Also `drawTexturedCylinder` (wheels) and `drawTexturedQuad` (tessellated into `subdiv x subdiv` cells so per-vertex lighting works later).
- Texture test scene: a box per texture on a floor.
- Load all textures from the manifest in section 10 (placeholders are acceptable until the final art is ready, but filenames must match).

**Files:** `textures.cpp/h`, `draw_utils.cpp/h`

**Acceptance**
- Every manifest texture loads without error; missing files produce a visible magenta checker fallback and a console warning.
- No stretching, no seams on tiled surfaces, no shimmering at distance (mipmaps work).
- Floor stays sharp at a shallow viewing angle (anisotropy works, or the log says it is unavailable).

---

### Phase 3 — Environment: floor, walls, ceiling, racks, bay `[MVP]`

**Goal:** A believable, fully textured warehouse with nothing moving yet.

**Tasks**
- Generate `Grid` from the map in section 5 (cell types, access cells).
- Textured floor with lane markings, hazard stripes around the bay and chargers, bay floor decal (alpha-blended decals drawn with a tiny y-offset and `glPolygonOffset`).
- Walls (corrugated metal) and ceiling with light-fixture panels (emissive quads for now).
- Racks: uprights, shelf beams, 4 levels, textured steel. Randomly pre-fill about 60% of slots with cardboard boxes (slot occupancy stored in an `inventory` array).
- Pallets (wood texture) near the bay.
- Delivery bay: conveyor belt segments with an **animated belt texture** (translate the texture matrix: `glMatrixMode(GL_TEXTURE); glTranslatef(0, scroll, 0)`).
- Charging stations: small textured pedestals with an emissive status panel.
- Static geometry compiled into **display lists** (`glNewList`). Boxes that change occupancy are drawn separately.

**Files:** `grid.cpp/h`, `environment.cpp/h`

**Acceptance**
- The overview camera shows a convincing warehouse with consistent texel density.
- Static geometry draws in one or a few display-list calls. FPS stays at 60+ on the target machine.
- The map comes from config, so changing `GRID_W` or the map rows regenerates the scene.

---

### Phase 4 — Robot model (hierarchical) `[MVP]`

**Goal:** A well-built, textured shuttle robot.

**Tasks**
- Hierarchy with `glPushMatrix/glPopMatrix`:
  - Chassis (painted metal texture with panel lines)
  - 4 wheels (rubber tire texture, rotate with `wheelAngle`)
  - Mast + **scissor lift** (two cross arms per side; arm angle derived from `liftHeight`) + platform
  - Gripper arms or forks on the platform
  - Beacon on top (amber dome, rotates with `beaconAngle`)
  - Carried box (drawn on the platform when `carrying`)
- `drawRobot(const Robot&)` takes only state, never mutates it.
- A test scene with one robot cycling through lift up/down and spinning wheels.

**Files:** `robot_model.cpp/h`

**Acceptance**
- Lift height from 0 to 3.3 m looks mechanically right (arms scissor, platform stays level).
- Wheels spin in proportion to speed with no visible slipping.
- The robot looks good close up and from the overview camera.

---

### Phase 5 — Grid map and pathfinding `[MVP]`

**Goal:** Robots can compute valid routes.

**Tasks**
- 4-connected A* over drivable cells with Manhattan heuristic.
- Path post-processing: keep the cell list, but also compute turn points (for smooth heading changes).
- Function `findPath(start, goal, blockedCells)` where `blockedCells` allows temporary obstacles (other robots, broken robots).
- Debug overlay (key `T`): draw the path as a glowing polyline on the floor.

**Files:** `pathfinding.cpp/h`

**Acceptance**
- Paths never cross rack cells and are always shortest.
- Unreachable goals return an empty path without crashing.
- Unit-style test at startup in debug builds (a few known start/goal pairs).

---

### Phase 6 — Robot motion and state machine `[MVP]`

**Goal:** One robot completes a full task autonomously.

**Tasks**
- Movement: follow `path` cell to cell with acceleration, deceleration before turns, and heading interpolation (shortest angular difference). Rotate in place at corners.
- State machine: `IDLE → TO_RACK → ALIGN → LIFT_UP → PICK → LIFT_DOWN → TO_BAY → DROP → IDLE`.
  - `ALIGN`: face the rack.
  - `LIFT_UP`: raise to the slot's shelf height.
  - `PICK`: transfer the box from rack inventory to the robot (`carrying = true`).
  - `DROP`: place the box on the bay conveyor and mark the task `DONE`.
- Wheel angle and beacon angle update every tick. Battery drains with distance and lifting.
- Keyboard `SPACE` dispatches the single robot to a random occupied slot (temporary dispatcher).

**Files:** `robot.cpp/h`

**Acceptance**
- The robot picks a box from the correct slot, brings it to the bay, and the rack slot is empty afterwards.
- No teleporting, no jitter, no sliding sideways.
- Behavior is identical at 30 FPS and 144 FPS.

---

### Phase 7 — Tasks, inventory, dispatcher `[MVP]`

**Goal:** Orders flow through the system.

**Tasks**
- `Task` queue. Auto-order generator with a configurable rate (toggle with `O`). Manual orders with `SPACE`.
- Dispatcher: each tick, assign the oldest pending task to the **nearest idle robot** (path length, not straight-line).
- Inventory: occupied slot flags; a slot reserved by an assigned task cannot be assigned twice.
- Optional **put-away tasks** (bring a box from the bay to an empty slot) so inventory does not run out. Alternate pick and put-away tasks.
- Stats module: tasks completed, average completion time, orders per minute (rolling window), robot utilization.

**Files:** `tasks.cpp/h`, `stats.cpp/h`

**Acceptance**
- With 4 robots, orders complete continuously without any manual input.
- No slot is double-assigned; no task is ever lost.
- Stats numbers are plausible and update live (print to console until the HUD exists).

---

### Phase 8 — Multi-robot coordination `[MVP]`

**Goal:** A swarm that does not collide or deadlock.

**Tasks**
- **Cell locking:** a robot must lock the next cell before entering it and releases the previous cell when it leaves. If locked, it enters `WAITING`.
- One-way aisle rule for vertical aisles (optional, reduces head-on conflicts): odd aisles go north, even aisles go south. Cross aisles are bidirectional with locking.
- **Deadlock recovery:** if a robot waits longer than `WAIT_TIMEOUT` (for example 2 s), replan with the blocking cells marked as obstacles. If still stuck after 2 replans, back up one cell into a free neighbor, then retry.
- Robots never plan through chargers or bays unless that is their goal.
- Stress test mode: 12 robots, orders every 0.5 s, for 5 minutes.

**Files:** `reservation.cpp/h`

**Acceptance (the MVP gate)**
- 12 robots run for 5 minutes with **zero overlaps** (assert in debug builds) and **no permanent deadlocks**.
- Idle robots park on dedicated parking cells, not in the middle of aisles.
- Full MVP demo recorded as a screen capture.

> **STOP HERE.** Run a full demo before continuing. Everything below is incremental.

---

### Phase 9 — Lighting system `[RUBRIC]`

**Goal:** Rich, readable lighting that supports the visuals and the rubric.

**Light budget (fixed-function limit is 8):**

| Light | Use |
|---|---|
| `GL_LIGHT0` | Directional dim key light (global fill from above) |
| `GL_LIGHT1` | Warm positional light above warehouse center |
| `GL_LIGHT2`–`GL_LIGHT7` | Headlight spotlights for the **6 robots nearest the current camera**, reassigned every frame with hysteresis to avoid flicker |

**Tasks**
- `LightManager` that sets all light positions **after** applying the camera view matrix every frame.
- Materials per object: ambient, diffuse, specular, shininess (shiny steel racks, matte cardboard, glossy robot paint). Use `glColorMaterial` where convenient.
- Headlights: `GL_SPOT_CUTOFF` ~30°, `GL_SPOT_EXPONENT`, attenuation (constant/linear/quadratic).
- **Rotating amber beacons:** emissive dome material plus an additive glow billboard (Phase 14 adds the billboard). The beacon rotation angle drives a rotating sweep cone light on the nearest 1-2 robots if budget allows.
- Ceiling light fixtures are emissive quads. Lights are *simulated* by LIGHT0/1, so tessellated floors (Phase 2 `subdiv`) are essential for per-vertex lighting to look right.
- **Emergency mode (key `E`):** main lights drop to ~15% with a red tint, beacons flash faster, the alarm sound plays (Phase 11).
- Key `L` toggles ceiling lights on or off (fixtures go dark, ambient drops).
- `glLightModelfv(GL_LIGHT_MODEL_AMBIENT)` set low so lights are noticeable.

**Files:** `lighting.cpp/h`

**Acceptance**
- Headlights visibly pool on the floor and racks; specular highlights visible on steel.
- Beacons look like they are rotating.
- Emergency mode is dramatic and obvious. Normal mode is restored exactly after.
- No light popping when headlight assignment changes.

---

### Phase 10 — Cameras II: POV, chase, minimap, flythrough `[RUBRIC]`

**Goal:** All the camera modes the rubric wants, with smooth transitions.

**Tasks**
- **Robot POV camera (key `2`):** eye at the front top of the selected robot, looking along its heading. When lifting, raise the eye with the platform and look slightly toward the rack. Optional subtle head-bob proportional to speed.
- **Chase camera (key `3`):** behind and above the selected robot with a damped spring so it follows smoothly.
- **Cinematic flythrough (key `5`):** a Catmull-Rom spline through preset waypoints with look-at targets. Loops.
- **Selected robot:** `TAB` / `Shift+TAB` cycles. The selected robot gets a highlight ring or tinted beacon.
- **Smooth transitions:** blending camera position and target over ~0.8 s when switching.
- **Minimap inset (key `M`):** a second viewport in a screen corner with a top-down orthographic view. Use `glViewport` + `glScissor` + `glClear(GL_DEPTH_BUFFER_BIT)` for the inset only. Draw lighting-off colored quads: racks (gray), aisles (dark), bay (green), chargers (yellow), robots (colored by state), planned paths as lines, selected robot highlighted.
- POV camera must **not** render the selected robot's own model (or only its platform), so the view is not blocked.

**Files:** `camera.cpp/h`, `hud.cpp/h`

**Acceptance**
- Switching overview ↔ POV is instant to trigger and smooth to see.
- POV feels immersive: you see racks pass by, the lift moving, the box being picked.
- Minimap is crisp, correctly oriented, and clipped to its rectangle.

---

### Phase 11 — Sound `[RUBRIC]`

**Goal:** A convincing, positional soundscape.

**Tasks**
- Initialize `ma_engine`. Set the listener position and orientation from the **active camera** every frame.
- Sounds (see section 11): backup beep, motor hum, lift whir, pick click, box thud, charging hum, alarm siren, conveyor loop, ambient warehouse hum, UI click.
- Robot sounds are **3D positional** with inverse-distance attenuation (min distance ~2 m, max ~25 m).
- Behaviors:
  - Backup beep loops while a robot is moving (or only while reversing/turning, a design choice to note).
  - Motor hum pitch scales with speed.
  - Lift whir plays during `LIFT_UP/DOWN`.
  - Thud when dropping on the bay.
- Voice limiting: only the 8 robots nearest the listener play looping sounds.
- Key `N` mutes or unmutes. A master volume with `,` and `.`.
- If asset files are missing, generate a fallback square-wave beep with `ma_waveform` so the project never crashes.
- **Never use a blocking beep call** (for example Windows `Beep()`); it freezes the render loop.

**Files:** `audio.cpp/h`

**Acceptance**
- Walking the free-fly camera toward a moving robot makes its beep louder and spatially correct (left/right).
- No audio glitches when robots spawn or despawn.
- Muting works instantly. Emergency alarm plays only in emergency mode.

---

### Phase 12 — Interaction: picking, menus, keymap `[RUBRIC]`

**Goal:** Intuitive control.

**Tasks**
- **Mouse picking of rack slots (left click):** render a picking pass with unique flat colors per slot (lighting, textures, and fog off), read the pixel with `glReadPixels`, decode the slot index, and dispatch the nearest idle robot to it. Highlight the hovered slot.
- Click a robot to select it (same technique).
- Right-click context menu via `glutCreateMenu` with the same actions as the key map.
- On-screen help overlay (`F1`) listing all controls.
- Full key map in section 9.

**Files:** `picking.cpp/h`, `input.cpp/h`

**Acceptance**
- Clicking any slot on any level selects exactly that slot, from any camera.
- Clicking empty space does nothing. Menu actions work.
- Every key in section 9 does what it says.

---

### Phase 13 — HUD and digital twin dashboard `[WOW]`

**Goal:** It must *feel* like a control-room digital twin.

**Tasks**
- HUD drawn in an orthographic overlay with lighting and depth test disabled, using semi-transparent panels and a bitmap font (`glutBitmapString`) or a font atlas texture.
- Panels:
  - **Top-left, Twin status:** "DIGITAL TWIN — LIVE", sim time, sim speed, mode (NORMAL / EMERGENCY).
  - **Stats:** orders/min, tasks done, average completion time, robot utilization %, rack occupancy %.
  - **Top-right, Selected robot:** id, state, battery bar, speed, lift height, current task, position (cell).
  - **Bottom, Event log:** last 6 events ("Robot 3 picked box at R(7,4,L2)", "Robot 5 BROKEN", "Emergency ON").
  - **Bottom-center, Fleet bar:** one colored tile per robot by state.
- Toggles: `H` HUD, `M` minimap, `G` traffic heatmap, `T` path overlay, `D` debug overlay.
- Rolling throughput graph (last 60 s, simple line strip).

**Files:** `hud.cpp/h`, `stats.cpp/h`

**Acceptance**
- HUD text is readable at 720p and 1080p and never z-fights with the scene.
- All numbers match the simulation state.
- Toggling any panel is instant and leaves no state behind.

---

### Phase 14 — Effects and polish `[WOW]`

**Goal:** Visual quality jump.

**Tasks**
- **Planar shadows with stencil** (robots and carried boxes): build the shadow projection matrix from the main light and the floor plane `y = 0.02`. Draw the floor writing stencil = 1, then draw shadow geometry with `glStencilFunc(GL_EQUAL, 1, 1)` and `glStencilOp(GL_KEEP, GL_KEEP, GL_ZERO)` so overlapping shadows do not double-darken. Black color with alpha ~0.45, blending on, lighting and texturing off, depth write off. Static rack shadows may be baked into the environment display list. Toggle with `X`.
- **Fog (key `F`):** `GL_EXP2`, low density, color matched to ambient. Disabled for the minimap.
- **Beacon glow billboards:** additive blending (`glBlendFunc(GL_SRC_ALPHA, GL_ONE)`), depth write off, camera-facing quads using a soft radial glow texture. Draw all transparent items **last**, sorted back to front.
- **Light cones:** faint translucent cone mesh for rotating beacons.
- **Dust particles** floating in light beams (a few hundred points or tiny quads, additive).
- **Pick/drop sparks and conveyor dust** (short-lived particles).
- Texture polish: grime/decal overlays on the floor near aisles, subtle box-label textures (several cardboard variants), warning decals on robots.

**Files:** `effects.cpp/h`

**Acceptance**
- Shadows are soft-looking, never flicker, never double-darken, and sit on the floor with no z-fighting.
- Glow billboards face the camera, never clip the geometry incorrectly, and are not drawn in the minimap.
- Each effect can be toggled off and the FPS cost is noted in `PROGRESS.md`.

---

### Phase 15 — Failure injection, charging, what-if, heatmap `[WOW]`

**Goal:** Digital twin storytelling.

**Tasks**
- **Charging:** below 20% battery a robot finishes its task if it can, otherwise drops it, then goes to the nearest free charger (`TO_CHARGER → CHARGING`) and returns to `IDLE` at 90%. Beacon color by state: amber normal, red broken/low, green charging.
- **Failure injection (key `B`):** break the selected robot (`BROKEN`): it stops, beacon flashes red, a smoke/spark effect plays, its cell becomes a blocked obstacle, and its task returns to the queue. Press again to repair.
- **Rerouting:** other robots replan around broken robots automatically (Phase 8 mechanism).
- **What-if mode:** `+` / `-` add or remove robots at runtime (removal only when idle, with a spawn/despawn effect). The HUD shows throughput so the effect is visible.
- **Traffic heatmap (key `G`):** per-cell visit counts with exponential decay, drawn as additive colored quads on the floor (blue → red).
- **Sim speed:** `[` and `]` change speed (0.25x to 8x), `P` pauses.

**Acceptance**
- Breaking a robot in a busy aisle causes a visible, correct reroute with no deadlock.
- Adding robots increases throughput up to a point, then saturates (this makes a good demo talking point).
- Heatmap matches actual traffic.

---

### Phase 16 — Performance, QA, documentation `[MUST]`

**Goal:** Ship-quality.

**Performance targets:** 60 FPS with 20 robots, shadows, fog, and HUD enabled on the target machine.

**Tasks**
- Profile frame time (CPU sim vs draw). Fixes in order: display lists for static geometry, vertex arrays for repeated meshes (boxes), fewer state changes (sort draws by texture), cull robots far outside the view (simple distance or frustum test), limit particles.
- Texture memory check: total under ~200 MB; use 1024² for most textures and 2048² for the floor only.
- Run the full QA checklist (section 14).
- `README.md`: build steps, controls, features, screenshots.
- `CREDITS.md`: every texture and sound with its source and license.
- Demo script (section 16) rehearsed once end to end.

**Acceptance**
- Section 14 checklist is all ticked.
- A clean build from scratch works with the README steps.

---

### Phase 17 — Stretch goals `[STRETCH]`

Only after Phase 16 is fully done:

- **Reflective polished floor:** stencil-masked mirror pass. Draw the floor into the stencil, draw the scene mirrored (`glScalef(1, -1, 1)`, flipped light positions, reversed face winding) only where stencil = 1, then draw the floor with blending (alpha ~0.7) on top.
- **Multitexturing** (needs `glActiveTexture` via GLEW): floor diffuse + grime/wear map.
- **GLSL 1.20 normal-mapped floor and racks** (needs shaders; keep the fixed-function path as a fallback).
- **Shadow mapping** instead of planar shadows.
- **Robot trails** (fading ribbons).
- **Replay/record:** record sim events and play them back with scrubbing.
- **Day/night skylights:** light shafts through ceiling windows.

---

## 9. Controls

| Input | Action |
|---|---|
| `1` / `2` / `3` / `4` / `5` | Overview / Robot POV / Chase / Free-fly / Cinematic |
| `TAB` / `Shift+TAB` | Next / previous robot |
| Left-drag, wheel | Orbit, zoom (overview); look (free-fly) |
| `W A S D`, `Q E`, `Shift` | Free-fly move, down/up, fast |
| Left-click rack slot | Dispatch nearest idle robot to that slot |
| Left-click robot | Select robot |
| Right-click | Context menu |
| `SPACE` | Dispatch random task |
| `O` | Toggle automatic orders |
| `B` | Break / repair selected robot |
| `E` | Emergency mode |
| `L` | Ceiling lights on/off |
| `H` | HUD on/off |
| `M` | Minimap on/off |
| `G` | Traffic heatmap |
| `T` | Path overlay |
| `D` | Debug overlay (grid, cell coordinates, locks) |
| `F` | Fog |
| `X` | Shadows |
| `V` | Reflective floor (stretch) |
| `+` / `-` | Add / remove a robot |
| `[` / `]` | Sim speed down / up |
| `P` | Pause |
| `N`, `,` `.` | Mute, volume down/up |
| `F1` | Help overlay |
| `F11` | Fullscreen (`glutFullScreenToggle`) |
| `ESC` | Quit |

---

## 10. Texture manifest

Use seamless, tileable, power-of-two textures. Prefer CC0 sources (for example ambientCG, Poly Haven, Kenney) and record each in `CREDITS.md`. Use PNG (alpha) or JPG (opaque).

| Key | Used on | Size | Notes |
|---|---|---|---|
| `floor_concrete` | Main floor | 2048² | Polished concrete, tiles every 3 m |
| `floor_lane` | Lane markings | 512² | Alpha decal, drawn with polygon offset |
| `floor_hazard` | Bay and charger surroundings | 512² | Yellow/black diagonal stripes |
| `floor_grime` | Wear overlay | 1024² | Alpha decal, optional |
| `wall_corrugated` | Walls | 1024² | Metal sheet, horizontal tiling |
| `ceiling_panel` | Ceiling | 1024² | Industrial panels |
| `rack_steel` | Uprights and beams | 512² | Blue or orange painted steel |
| `box_cardboard_a/b/c` | Boxes | 512² | 3 variants with tape and labels |
| `pallet_wood` | Pallets | 512² | Wooden planks |
| `robot_body` | Chassis and mast | 512² | Painted metal with panel lines and decals |
| `robot_tire` | Wheels | 256² | Rubber tread |
| `robot_warning` | Robot decal | 256² | Alpha |
| `conveyor_belt` | Belt (animated) | 512² | Scrolled with the texture matrix |
| `glow_soft` | Beacon glow, dust | 128² | Soft radial gradient, alpha |
| `hud_font` | HUD (optional) | 512² | Font atlas, if not using GLUT bitmap fonts |

Texture rules:
- Use the same texel density everywhere (about 256 px per meter on the floor, 512 px per meter on props).
- Always generate mipmaps, enable anisotropic filtering where available.
- Missing file → magenta checker fallback, never a crash.

---

## 11. Sound manifest

CC0 sources: freesound.org (check license), pixabay, Kenney. WAV or OGG, mono for 3D sounds.

| Key | Type | Notes |
|---|---|---|
| `beep_backup` | 3D loop | Classic reversing beeper, about 1 kHz |
| `motor_hum` | 3D loop | Pitch scales with speed |
| `lift_whir` | 3D loop | During lift up/down |
| `pick_click` | 3D one-shot | On pick |
| `box_thud` | 3D one-shot | On drop |
| `charge_hum` | 3D loop | At charging stations |
| `alarm_siren` | 2D loop | Emergency mode |
| `conveyor_loop` | 3D loop | At the bay |
| `ambient_hum` | 2D loop | Quiet background |
| `ui_click` | 2D one-shot | Menu and toggles |

---

## 12. Lighting budget summary

| Slot | Assignment |
|---|---|
| `LIGHT0` | Directional dim key light |
| `LIGHT1` | Warm positional overhead |
| `LIGHT2–7` | Headlights of the 6 robots nearest the camera (hysteresis) |

Everything else (ceiling fixtures, beacons, charger panels, glow) is emissive geometry and additive billboards, not real GL lights.

---

## 13. Performance budget and techniques

| Technique | Where |
|---|---|
| Display lists | Static environment (floor, walls, racks, pallets, bay) |
| Vertex arrays | Repeated boxes and robot parts |
| Texture sorting | Group draws by bound texture |
| Distance culling | Skip far robots, particles, and small details |
| Fixed-timestep sim | Independent of FPS |
| Voice limiting | Audio: 8 nearest robots |
| Light assignment | Only 6 dynamic headlights |

Targets: 60 FPS, 20 robots, shadows + fog + HUD on.

---

## 14. QA checklist

**Visual**
- [ ] No stretched or seamed textures; mipmaps and anisotropy work
- [ ] No z-fighting on decals, shadows, or the minimap
- [ ] Transparent objects sorted and drawn last
- [ ] Lighting correct in overview and POV; headlights stable; emergency mode restores correctly
- [ ] Minimap clipped properly; HUD readable

**Simulation**
- [ ] 12 robots, 5 minutes, no overlaps, no permanent deadlocks
- [ ] No slot double-assigned; no lost tasks
- [ ] Break/repair works in a busy aisle; reroute is correct
- [ ] Charging triggers and releases correctly
- [ ] Behavior identical at 30 and 144 FPS; pause and speed control work

**Interaction**
- [ ] Every key and menu entry works
- [ ] Picking selects the right slot or robot from every camera
- [ ] Camera transitions are smooth

**Audio**
- [ ] Positional sound correct; no glitches; mute works; no blocking calls

**Robustness**
- [ ] Missing textures/sounds fall back gracefully
- [ ] Window resize and fullscreen are fine
- [ ] Clean build from scratch with README steps
- [ ] No memory growth over a 30-minute run

---

## 15. Known pitfalls (read before coding)

1. **`glutSolidCube` has no texture coordinates.** Use custom geometry for anything textured.
2. **Scaling breaks normals.** Enable `GL_NORMALIZE` (or `GL_RESCALE_NORMAL` for uniform scales).
3. **Per-vertex lighting on one big quad looks flat.** Tessellate floors and walls, otherwise spotlights will not show.
4. **Set light positions after the camera transform** every frame, otherwise lights move with the wrong frame.
5. **Specular on textured surfaces vanishes** unless `GL_SEPARATE_SPECULAR_COLOR` is set.
6. **Z-fighting:** use `glPolygonOffset`, small y-offsets, a near plane of at least 0.1, and a sensible far plane.
7. **Transparency order:** draw opaque first, then transparent sorted back to front with depth write off.
8. **Texture flipping:** `stbi_set_flip_vertically_on_load(1)`, otherwise textures appear upside down.
9. **Minimap inset needs scissor** so clearing depth does not wipe the main view.
10. **Thousands of `glutSolidCube` calls per frame will tank FPS.** Use display lists or vertex arrays.
11. **Clamp the frame delta** (max 0.1 s) or the sim explodes after a stall.
12. **Never block the render thread** with sound or file I/O.
13. **Only 8 GL lights exist.** Do not try to add one per ceiling fixture.
14. **Stencil buffer must be requested** at window creation (`GLUT_STENCIL`).
15. **macOS:** GLUT is deprecated and only legacy GL 2.1 is available; stick to the fixed-function features used here.

---

## 16. Demo script and viva prep

**5-minute demo flow**
1. Overview camera: a slow orbit; point out textures, racks, bay, chargers (30 s)
2. Press `5` for the cinematic flythrough (30 s)
3. Orders arrive automatically; show the HUD stats and the minimap with paths (45 s)
4. Press `2`: robot POV, follow a pick from lift to bay; listen to the beeps (60 s)
5. Click a rack slot to dispatch manually (20 s)
6. Press `E`: emergency mode with red lighting and the alarm (30 s)
7. Press `B`: break a robot, watch the reroute; `G` for the heatmap (45 s)
8. `+` add robots, show throughput saturating (30 s)

**Concept → code map (for the report)**

| Concept | Location |
|---|---|
| Hierarchical modelling | `robot_model.cpp` |
| Viewing transforms, multiple viewports | `camera.cpp`, minimap in `hud.cpp` |
| Lighting model (ambient/diffuse/specular, spot, attenuation) | `lighting.cpp` |
| Texture mapping (UV, mipmaps, filtering, wrap, MODULATE, animated texture matrix) | `textures.cpp`, `draw_utils.cpp`, conveyor in `environment.cpp` |
| Blending | decals, shadows, glow, HUD |
| Stencil buffer | planar shadows, reflective floor |
| Fog | `effects.cpp` |
| Display lists | `environment.cpp` |
| Picking (color-ID rendering) | `picking.cpp` |
| Animation (interpolation, easing, FSM) | `robot.cpp` |
| Positional audio | `audio.cpp` |

**Likely viva questions**
- *Why can't you use `glutSolidCube` for textured boxes?* No texture coordinates.
- *What does `GL_MODULATE` do?* Multiplies the texel color by the lit fragment color.
- *Why mipmaps and anisotropic filtering?* Remove shimmering and blur at distance and grazing angles.
- *Why a fixed timestep?* Deterministic, frame-rate-independent simulation.
- *How do you avoid double-dark shadows?* Stencil test with `GL_ZERO` after the first write.
- *How does color picking work?* Render IDs as unique flat colors, read the pixel, decode.
- *How do you avoid robot collisions and deadlocks?* Cell locking, wait timeout, replanning, back-off.
- *Why only 6 headlights?* Fixed-function allows 8 lights; two are used by the environment.

---

## 17. Definition of done

- [ ] All MVP, RUBRIC, and MUST phases complete; WOW phases complete or explicitly deferred in `PROGRESS.md`
- [ ] Section 14 checklist all ticked
- [ ] 60 FPS with 20 robots and effects on
- [ ] README, CREDITS, and PROGRESS up to date
- [ ] Demo script rehearsed once end to end