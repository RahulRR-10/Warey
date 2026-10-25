# Autonomous Warehouse Swarm & 3D AS/RS Digital Twin

An OpenGL (freeglut) digital twin of an automated fulfilment centre. A swarm of
hierarchical shuttle robots stores and retrieves cartons from multi-level racks,
featuring a control-room HUD dashboard, minimap inset, multi-camera viewing
pipeline, 3D spatialized positional audio, planar stencil shadows, atmospheric fog,
cooperative multi-robot traffic coordination, failure injection, inductive charging,
what-if fleet scaling and dynamic traffic heatmap visualization.

The original phased roadmap is detailed in [`build-plan.md`](build-plan.md).

**Current Status: Phase 16 Complete (Ship-Quality / Production Ready)**

---

## Key Features

1. **Hierarchical 3D Robot Models:**
   - Multi-articulated mobile shuttles featuring chassis paneling, spinning treaded wheels with hubcaps, telescoping scissor-lift masts, level platform forks, rotating amber/state beacons, and carried cardboard cartons.
   - Smooth animation blending with linear kinematics, corner turns, and scissor platform elevation (0.80 m to 3.30 m).

2. **Full Digital Twin Dashboard & HUD (Phase 13):**
   - High-tech semi-transparent dark glass aesthetic with cyan, gold, and emerald accents.
   - Top-left Live Telemetry Card: `DIGITAL TWIN - LIVE`, sim timestamp (`MM:SS.s`), simulation speed multiplier (`1.0x`..`8.0x` or `PAUSED`), and operational mode (`NORMAL` / `EMERGENCY`).
   - Throughput Telemetry: orders/minute, completed orders count, average order fulfillment latency (seconds), fleet utilization percentage, and rack capacity occupancy bar.
   - Rolling Throughput Graph: dynamic 60-second window plotting deliveries per minute with grid lines and gradient fills.
   - Selected Robot Telemetry: live readout of ID, operational state, graphic battery gauge, linear speed, scissor fork height, grid coordinates, and active task destination.
   - Bottom-Left Event Log: rolling FIFO event feed with timestamping and color-coded severity (`Info`, `Success`, `Warning`, `Alert`).
   - Bottom-Center Fleet Status Bar: interactive array of cards for every robot showing state dots, battery pips, gold selection outline, and direct click-selection.

3. **Cinematics & Multi-Camera System (Phases 1 & 10):**
   - `1: Overview Orbit`: spherical orbit with smooth left-drag rotation and mouse wheel zooming.
   - `2: Robot POV`: first-person driver perspective mounted on the scissor platform, looking through the forks.
   - `3: Chase Camera`: third-person spring-damper following camera positioned behind the active robot.
   - `4: Free-Fly 6DOF`: spectator camera with `WASD` translational movement, `Q`/`E` elevation, and `Shift` sprint.
   - `5: Cinematic Flythrough`: smooth closed Catmull-Rom spline path sweeping across the warehouse aisles, bay, and racks.
   - Top-right 2D schematic minimap inset with scissor-clipped viewport, showing rack occupancy, bay stations, chargers, and moving robot blips.

4. **Lighting & Visual Effects (Phases 9 & 14):**
   - 8-light fixed-function lighting budget: key directional light, warm warehouse overhead fill, and dynamic robot headlights with distance hysteresis.
   - Planar Stencil Shadows: exact shadow matrix projection onto the floor plane ($y = 0.02\text{ m}$) utilizing the stencil buffer to guarantee single-pass darkening and completely prevent overlapping shadow double-darkening.
   - Atmospheric Fog (`GL_EXP2`): subtle ambient haze that dynamically shifts to a crimson tint during emergency alarms (`E`).
   - Beacon Glow Billboards & Volumetric Light Cones: camera-facing radial glow billboards and sweeping translucent volumetric beam cones synchronized with rotating beacons.
   - Dynamic Particles: ambient dust motes drifting in light shafts, mechanical pick sparks, cardboard drop dust clouds, and sputtering sparks from broken robots.

5. **Cooperative Multi-Robot Coordination & Traffic (Phase 8):**
   - Cell reservation locking system preventing collisions and head-on deadlocks.
   - Wait-for graph cycle detection and dynamic priority dispatching.
   - Intelligent escalating replanning and cooperative yielding across the fleet.

6. **Storytelling, Charging & What-If Fleet Scaling (Phase 15):**
   - **Automated Inductive Charging:** Below 20% battery (`kRobotLowBatteryThreshold`), an idle robot or a robot that finishes its drop immediately routes to the nearest free charger (`TO_CHARGER -> CHARGING`), docks, and recharges to 90% (`kRobotChargedThreshold`) before re-entering fleet duty. Unpicked tasks are cleanly returned to the queue.
   - **Failure Injection (`B`):** Pressing `B` breaks the selected robot. It halts immediately, its beacon turns red with sputtering spark/smoke effects, its cell becomes a stationary blocked obstacle, and its active order is returned to the queue. Other robots dynamically replan detours around the obstacle. Pressing `B` again repairs the robot.
   - **What-If Mode (`+` / `-`):** Dynamically add or remove robots from the fleet at runtime (1 to 20 robots). Adding spawns a robot with a cyan spark ring effect; removing an idle robot triggers a golden despawn dissolution effect. The HUD throughput graph and stats immediately reflect fleet changes.
   - **Simulation Speed & Pause (`[` / `]` / `P`):** Scale simulation time from 0.25x to 8.0x or pause simulation entirely. Free-fly and orbit camera controls remain fluid and responsive even while simulation is paused.
   - **Traffic Heatmap (`G`):** Per-cell visit counts with exponential temporal decay, rendered as additive blended floor quads shifting from cold blue to vibrant cyan, green, amber, and hot red.

7. **3D Spatialized Audio (Phase 11):**
   - miniaudio soundscape featuring 3D positional inverse-rolloff audio for backup beepers, motor hums (pitch scaled to speed), scissor lift whirring, pick latches, drop box thuds, conveyor rumble, charger hums, and 2D ambient tones and emergency siren.
   - Graceful fallback synthesizer ensuring audio hardware absence never interrupts simulation.

---

## Controls Reference

| Input | Category | Action |
|---|---|---|
| `1` | Camera | Overview Orbit camera (drag to rotate, wheel to zoom) |
| `2` | Camera | Robot First-Person POV camera |
| `3` | Camera | Spring-Damper Chase camera |
| `4` | Camera | Free-Fly 6DOF spectator camera |
| `5` | Camera | Cinematic Catmull-Rom spline flythrough |
| `W A S D` | Navigation | Move spectator in Free-Fly mode |
| `Q` / `E` | Navigation | Fly Down / Up in Free-Fly mode |
| `Shift` | Navigation | Fast movement modifier in Free-Fly mode |
| `Left-Click` (Slot) | Interaction | Dispatch nearest robot to pick clicked rack slot |
| `Left-Click` (Robot) | Interaction | Select robot in 3D viewport |
| `Left-Click` (Tile) | Interaction | Select robot via bottom Fleet Bar |
| `TAB` / `Shift+TAB` | Fleet | Cycle robot selection forward / backward |
| `Right-Click` | Menu | Open hierarchical context menu |
| `SPACE` | Orders | Dispatch random pick order |
| `O` | Orders | Toggle automatic order generation |
| `B` | Storytelling | Break / repair selected robot (failure injection) |
| `C` | Storytelling | Send selected robot to nearest charger (drain to 15%) |
| `+` / `=` | What-If | Add robot to fleet (up to 20 robots) |
| `-` / `_` | What-If | Remove idle robot from fleet |
| `[` / `]` | Sim Control | Decrease / increase simulation speed (0.25x - 8.0x) |
| `P` | Sim Control | Pause / resume simulation |
| `E` | Environment | Toggle Emergency Mode (red lighting + alarm siren) |
| `L` | Environment | Toggle ceiling light fixtures on / off |
| `H` | Display | Toggle Digital Twin HUD dashboard |
| `M` | Display | Toggle 2D schematic minimap inset |
| `G` | Display | Toggle traffic heatmap floor overlay |
| `X` | Display | Toggle planar stencil shadows |
| `F` | Display | Toggle atmospheric volumetric fog |
| `T` | Display | Toggle robot path polyline overlay |
| `D` | Display | Toggle debug coordinate grid and axes |
| `N` | Audio | Mute / unmute audio |
| `,` / `.` | Audio | Volume down / up |
| `F1` | Help | Toggle on-screen controls help modal |
| `F11` | Window | Toggle fullscreen mode |
| `ESC` | System | Clean application exit |

---

## Build Instructions

### Prerequisites
- C++17 compatible compiler (MSVC 2022, GCC, or Clang)
- CMake 3.20+
- OpenGL 2.1 compatible GPU/driver

All third-party libraries (`freeglut`, `stb_image`, `miniaudio`) are vendored in `third_party/`: no external package manager is required.

### Windows (Visual Studio 2022)
```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
.\build\bin\Release\warehouse_twin.exe
```

### Linux
```bash
# Install X11 / OpenGL development headers
sudo apt-get install libx11-dev libxi-dev libxrandr-dev libgl1-mesa-dev libglu1-mesa-dev

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bin/warehouse_twin
```

---

## Command-Line Options

```powershell
# Set initial fleet size to 20 robots
.\warehouse_twin.exe --robots 20

# Run automated smoke test for 300 frames and exit
.\warehouse_twin.exe --frames 300

# Run high-load stress test with 20 robots for 10 seconds
.\warehouse_twin.exe --robots 20 --stress --stress-seconds 10
```

---

## Verification & Automated Test Suite

Run the full headless CTest test suite:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

### Test Suite Manifest (13/13 Passing)

| Test # | Target | Description | Result |
|---|---|---|---|
| 1 | `fixed_timestep` | Fixed 60 Hz accumulator determinism across 30, 60, and 144 FPS | PASS |
| 2 | `grid` | Map dimensions, rack access points, slot counts, inventory bounds | PASS |
| 3 | `pathfinding` | 4-connected A* search, heuristic optimality, detour around obstacles | PASS |
| 4 | `robot` | Kinematic acceleration, cornering, lift FSM, pick/drop operations | PASS |
| 5 | `tasks` | Order reservation, single-assignment, queue dispatch, stats | PASS |
| 6 | `reservation` | Cell locking, collision prevention, multi-robot coordination | PASS |
| 7 | `camera` | Orbit math, free-fly 6DOF, Catmull-Rom spline evaluation | PASS |
| 8 | `lighting` | Distance attenuation, spot cutoffs, headlight assignment | PASS |
| 9 | `audio` | miniaudio spatialization, 3D panning, fallback waveform generation | PASS |
| 10 | `picking` | Offscreen color-ID rendering, pixel decode, slot & robot picking | PASS |
| 11 | `hud` | Event log FIFO ring buffer, fleet bar coordinate hit detection | PASS |
| 12 | `effects` | Planar shadow projection matrices, particle physics integration | PASS |
| 13 | `charging_whatif` | Charger selection, low-battery charging FSM, failure rerouting, sim speed | PASS |

---

## Performance & QA Metrics

- **Framerate Target:** ≥ 60 FPS with 20 robots, planar stencil shadows, atmospheric fog, and HUD enabled.
- **Measured Development Machine Performance (GTX 1650 Ti / 1080p):**
  - 4 Robots (Normal Fleet): ~200 - 240 FPS
  - 12 Robots (Stress Test): ~160 - 180 FPS
  - 20 Robots (Full Swarm + Full Effects): **~138 - 158 FPS** (exceeds budget by >2.3x)
- **Zero Deadlocks & Zero Collisions:** 0 deadlocks or robot overlaps across continuous 300-second stress simulations.
- **Memory Footprint:** 17 textures loaded consuming ~15 MB of VRAM (well below the 200 MB budget).
