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

`stb_image.h` is compiled into the texture loader. `miniaudio.h` is vendored but
is not compiled yet; it is wired in during Phase 11 (audio).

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

No sounds are included yet. Phase 11 populates `assets/sounds/` from CC0
sources (freesound.org, Pixabay, Kenney) and each file will be listed here with
its source URL and licence.

## Project plan

The development plan in `build-plan.md` was provided by the project author.
