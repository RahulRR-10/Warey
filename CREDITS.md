# Credits and licences

## Third-party code

| Component | Version | Source | Licence |
|---|---|---|---|
| freeglut | 3.8.0 | https://github.com/freeglut/freeglut | X Consortium / MIT-style (see `third_party/freeglut/COPYING`) |
| stb_image | master snapshot, downloaded 2026-10-24 | https://github.com/nothings/stb | Public domain / MIT (dual) |
| miniaudio | master snapshot, downloaded 2026-10-24 | https://github.com/mackron/miniaudio | Public domain / MIT-0 (dual) |

The freeglut release archive is vendored so the project builds on a machine
with no GLUT installed. Only the static library is built; demos and man pages
are disabled in `CMakeLists.txt`.

`stb_image.h` is compiled into the texture loader. `miniaudio.h` is compiled
into the Phase 11 audio subsystem (`src/audio.cpp`).

## Textures

The Phase 2/3 textures in `assets/textures/` are generated placeholders created
by `tools/generate_placeholder_textures.ps1`. `floor_lane.png` and
`floor_grime.png` are transparent alpha decals used by the Phase 3 floor;
`floor_hazard.png` remains an opaque hazard stripe texture. The Phase 4 robot
reuses the existing `robot_body`, `robot_tire` and `robot_warning` placeholders;
no new art files were added. All placeholder art is original project work
released as CC0-1.0/public domain. See
`assets/textures/README.md` for the manifest, sizes and regeneration command.
Final CC0 art sources will be listed here when they replace the placeholders.

## Sounds

The Phase 11 audio assets in `assets/sounds/` are synthesized 44.1 kHz 16-bit mono
PCM WAV files created by `tools/generate_sounds.ps1`. All audio assets are original
synthesized waveforms and effects released as CC0-1.0 / public domain.

| Sound Key | File | Type | Description |
|---|---|---|---|
| `beep_backup` | `beep_backup.wav` | 3D loop | Pulsing ~1050 Hz industrial backup warning beeper |
| `motor_hum` | `motor_hum.wav` | 3D loop | Electric drive traction motor hum with harmonics |
| `lift_whir` | `lift_whir.wav` | 3D loop | Frequency-modulated electric scissor lift actuator whir |
| `pick_click` | `pick_click.wav` | 3D one-shot | Solenoid/gripper mechanical latch transient |
| `box_thud` | `box_thud.wav` | 3D one-shot | Damped cardboard package impact thud |
| `charge_hum` | `charge_hum.wav` | 3D loop | Electrical inductive charging transformer drone |
| `alarm_siren` | `alarm_siren.wav` | 2D loop | Emergency mode wailing siren (580 Hz - 1100 Hz) |
| `conveyor_loop` | `conveyor_loop.wav` | 3D loop | Motorized roller conveyor belt rumble |
| `ambient_hum` | `ambient_hum.wav` | 2D loop | Quiet warehouse HVAC background tone |
| `ui_click` | `ui_click.wav` | 2D one-shot | Sharp mechanical UI selection blip |

If sound assets are ever removed, `AudioManager` synthesizes a square-wave fallback
using `ma_waveform` so execution never halts.

## Project plan

The development plan in `build-plan.md` was provided by the project author.
