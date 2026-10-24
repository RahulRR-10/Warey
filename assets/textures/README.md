# Phase 2/3 placeholder textures

These are generated placeholder textures, not final art. They exist so the
texture pipeline and every later phase can be developed with the correct
filenames, channel layout, power-of-two sizes and physical tiling behaviour.

Regenerate them from the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/generate_placeholder_textures.ps1
```

The generator is original project code; the generated images are released as
CC0-1.0/public domain along with the rest of the placeholder art. Replace them
with final CC0 textures and update `CREDITS.md` when the art pass happens.

## Manifest

| Key | File | Placeholder size | Intended use |
|---|---|---|---|
| `floor_concrete` | `floor_concrete.png` | 1024 | Tiled warehouse floor, 3 m repeat |
| `floor_lane` | `floor_lane.png` | 512 | Alpha lane-marking decal (transparent background) |
| `floor_hazard` | `floor_hazard.png` | 512 | Hazard-striped floor patches |
| `floor_grime` | `floor_grime.png` | 512 | Alpha oil/dirt decal (transparent background) |
| `wall_corrugated` | `wall_corrugated.png` | 512 | Corrugated wall panels |
| `ceiling_panel` | `ceiling_panel.png` | 512 | Suspended ceiling and lights |
| `rack_steel` | `rack_steel.png` | 512 | Rack uprights and beams |
| `box_cardboard_a` | `box_cardboard_a.png` | 512 | Cardboard carton variant A |
| `box_cardboard_b` | `box_cardboard_b.png` | 512 | Cardboard carton variant B |
| `box_cardboard_c` | `box_cardboard_c.png` | 512 | Cardboard carton variant C |
| `pallet_wood` | `pallet_wood.png` | 512 | Wooden pallets |
| `robot_body` | `robot_body.png` | 512 | Shuttle robot body |
| `robot_tire` | `robot_tire.png` | 256 | Rubber wheels |
| `robot_warning` | `robot_warning.png` | 256 | Alpha warning decal |
| `conveyor_belt` | `conveyor_belt.png` | 512 | Conveyor belt surface |
| `glow_soft` | `glow_soft.png` | 128 | Soft light/beacon sprite |
| `hud_font` | `hud_font.png` | 512 | Optional HUD glyph atlas |

`floor_concrete` is a 1024 px placeholder; the final art target in the plan is
2048 px. The texture manager does not depend on a specific size.

All images are RGBA PNGs. The loader flips them vertically, builds mipmaps and
sets `GL_REPEAT`; the Phase 3 floor decals are alpha-blended with a small
y-offset and `glPolygonOffset`. Decals that must not tile will need per-texture
wrap modes in a later phase.
