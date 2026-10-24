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

`stb_image.h` and `miniaudio.h` are vendored but are not compiled yet. They are
wired in during Phase 2 (textures) and Phase 11 (audio) respectively.

## Textures

No textures are included yet. Phase 2 populates `assets/textures/` from CC0
sources (ambientCG, Poly Haven, Kenney) and each file will be listed here with
its source URL and licence.

## Sounds

No sounds are included yet. Phase 11 populates `assets/sounds/` from CC0
sources (freesound.org, Pixabay, Kenney) and each file will be listed here with
its source URL and licence.

## Project plan

The development plan in `build-plan.md` was provided by the project author.
