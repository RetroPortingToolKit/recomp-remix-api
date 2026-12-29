# Visual Remix Package Format (`schema_version = 1`)

Remix packages are plain, unencrypted data distributed through each engine's
existing data-only mod package format (for `snesrecomp`, a `.snesmod` archive).
Packages contain **data only** (JSON configuration and optional MagicaVoxel
`.vox` assets) and never carry native binaries, scripts, or library paths.

## Package Layout

Inside a `.snesmod` archive (or installed version directory under
`mods/preloaded/packages/<package_id>/<version>/`):

```text
manifest.toml          # Standard engine mod package manifest
remix.json             # Visual remix configuration (schema_version = 1)
assets/
  example.vox          # Optional MagicaVoxel .vox meshes (relative paths only)
```

In `manifest.toml`, the remix feature activates the trusted presentation-only
plugin ID registered by the engine (for `snesrecomp`: `snesrecomp.visual_remix`):

```toml
format_version = 1
id = "example.visual-remix"
version = "1.0.0"
name = "Example Visual Remix"
author = "Example Author"
description = "Data-only presentation remix package."
license = "MIT"
resolver = "declarative"
save_compatibility = "shared"

[[target]]
game_id = "example-game-us"
rom_sha256 = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

[[feature]]
id = "visual-remix"
name = "Visual Remix"
description = "Applies the data-only visual remix pack for this game."
group = "Display"
default_enabled = false
presentation_only = true

[[plugin]]
feature = "visual-remix"
id = "snesrecomp.visual_remix"
```

## `remix.json` Schema (`schema_version = 1`)

```json
{
  "schema_version": 1,
  "name": "Example Game - Sample Visual Remix",
  "game_id": "example-game-us",
  "hud": {
    "layer_ids": [2],
    "rect": [0, 0, 256, 32],
    "widescreen_left_col": 25,
    "widescreen_right_col": 216
  },
  "overrides": [
    {
      "target_path": "world/atmosphere",
      "hd_scale": 4,
      "exposure": 1.08,
      "ambient_darkness": 0.18,
      "bloom_strength": 0.45,
      "vignette": 0.15
    }
  ]
}
```

### Required & Checked Top-Level Fields

| Field | Type | Rules |
| --- | --- | --- |
| `schema_version` | integer | **Required.** Must equal `1` (`RECOMP_REMIX_PACKAGE_SCHEMA_VERSION`). Any missing or unknown version fails closed with a clear diagnostic message and disables the remix package while the game runs normally. |
| `name` | string | Human-readable pack title. |
| `game_id` | string | **Required** whenever the engine provides a non-empty `game_id` (optional only when the caller passes an empty `game_id`). Primary target identity and ROM SHA-256 verification are enforced by the engine's mod package system (`manifest.toml`). When present or required, `game_id` must match the running game's verified `game_id` exactly or loading fails closed. |
| `hud` | object | Optional HUD masking rules (never hard-coded in the core or engine). `layer_ids` lists 2D layer IDs (0..4) treated as HUD; `rect` specifies `[x0, y0, x1, y1]` in base pixels; `widescreen_left_col` / `widescreen_right_col` configure optional widescreen HUD sprite edge columns (0 disables edge column snapping). |
| `overrides` | array | List of declarative world, layer, sprite (`oam/hash/<hex>`, `oam/tile/<hex>`), or 3D draw overrides. |

### Complete `remix.json` Key Reference (v1.0.x)

Every JSON key recognized by the v1.0.x package parser is grouped below.
Unknown extra keys are ignored safely; wrong-typed recognized fields, invalid
enum/color/target values, invalid paths, and out-of-range versions fail closed.

#### Top-Level Fields

| Key | Type | Notes |
| --- | --- | --- |
| `schema_version` | integer | **Required.** Exact integer `1` (`RECOMP_REMIX_PACKAGE_SCHEMA_VERSION`). |
| `name` | string | Human-readable pack title. |
| `game_id` | string | Required when the engine passes a non-empty `game_id`; must match exactly. |
| `depth_normal_path` | string | Optional confined relative path to an `RMDN` depth/normal map file. |
| `hud` | object | Optional HUD masking configuration (see below). |
| `overrides` | array | Required array of override objects (`ops` accepted as legacy alias). |

#### `hud` Object Fields

| Key | Type | Notes |
| --- | --- | --- |
| `layer_ids` | int array | Layer IDs (`0..4`) treated as HUD (never hardcoded by core). |
| `rect` | int[4] | `[x0, y0, x1, y1]` base-pixel HUD rectangle (adjusted for widescreen). |
| `widescreen_left_col` | integer | Optional left widescreen HUD split column (`0` disables). |
| `widescreen_right_col` | integer | Optional right widescreen HUD split column (`0` disables). |

#### Override Addressing & Matching Keys

| Key | Type | Notes |
| --- | --- | --- |
| `target_path` | string | Target matcher: `world`, `world/atmosphere`, `world/lamp/<name>`, `bg/<0-4>`, `oam/*`, `oam/*_pal<n>`, `oam/tile/<hex>`, `oam/hash/<hex64>`, `oam/<hex>`, `tile/<hex64>`, `tex/<hex64>`, `mesh/<hex64>`, `draw/<index>`. |
| `node_path` | string | Legacy alias for `target_path`. |
| `color_match` | hex color | `#RRGGBB` color filter for matching pixels. |
| `color_tol` | integer | Per-channel match tolerance (`0..128`). |
| `lock_palette` | bool | Require matching `palette_id` alongside `oam/hash/<hex>` or tile ID. |
| `palette_id` | integer | Sprite palette index (`0..15`). |
| `hue_class` | string | HD-2D auto-rule hue filter (`water`, `foliage`, `stone`, `wood`, `roof`, `warm_emissive`, `brick`). |
| `min_edge` | float | Minimum edge contrast threshold for hue classification. |
| `min_dark` | float | Minimum darkness ratio for hue classification. |
| `min_luma` | float | Minimum luminance threshold for hue classification. |
| `max_luma` | float | Maximum luminance threshold for hue classification. |

#### World Presentation, Scaling & Color Grading Keys

| Key | Type | Notes |
| --- | --- | --- |
| `hd_scale` | integer | Output scale factor (`0` = auto, `1..4`). Clamped to `16384` px max. |
| `projection` | string | `flat_2d` or `hd2d_diorama` (alias `hd2d`). |
| `geometry_mode` | string | Optional geometry mode override (`flat`, `lit_25d`, `voxel_extrude`, `voxel_mesh`). |
| `use_base_albedo` | bool | Use composited base framebuffer albedo instead of isolated BG layers. |
| `gain_r`, `gain_g`, `gain_b` | float | Per-channel RGB multiplier. |
| `albedo_color` | hex color | Optional surface albedo tint. |
| `exposure` | float | Exposure multiplier (`0.3..2.5`). |
| `ambient_darkness` | float | Foreground ambient darkening (`0.0..0.988`). |
| `bg_far_darkness` | float | Far-background ambient darkening (`0.0..0.992`). |
| `obj_ambient` | float | Sprite ambient lighting retention (`0.1..1.3`). |
| `bg1_tint`, `bg2_tint` | hex color | Background layer color tints. |
| `grade_tint` | hex color | Final color-grading tint. |
| `grade_saturation` | float | Saturation multiplier. |
| `grade_contrast` | float | Contrast multiplier. |
| `sharpen` | float | Edge-preserving sharpen amount (`0.0..1.5`). |
| `vignette` | float | Corner vignette strength (`0.0..0.65`). |
| `normal_strength` | float | Screen-space / depth-normal relief strength. |
| `bg1_ao_radius`, `bg1_ao_alpha` | float | BG1-to-BG2 contact ambient occlusion radius and opacity. |
| `bg2_dof_blur` | float | Background depth-of-field blur strength. |
| `ssao_radius`, `ssao_strength` | float | 3D SSAO sampling radius and intensity. |
| `rim_color` | hex color | 3D material rim-light color. |
| `rim_strength` | float | 3D material rim-light strength. |
| `hud_x0`, `hud_y0`, `hud_x1`, `hud_y1` | integer | World-level HUD rectangle bounds (prefer `hud.rect` in new packs). |

#### Lighting, Bloom, Shadows, Fog, Weather & Atmosphere Keys

| Key | Type | Notes |
| --- | --- | --- |
| `emissive` | float | Emissive extraction multiplier. |
| `emission_energy` | float | Alias for emissive energy intensity. |
| `emissive_threshold` | float | Global HDR emissive extraction threshold (`0.15..3.0`). |
| `auto_emissive_obj` | bool | Enable heuristic emissive detection on bright sprites. |
| `auto_emissive_threshold` | float | Luminance threshold for automatic sprite emission. |
| `auto_emissive_light_radius` | float | Default point-light radius for auto-emissive sprites. |
| `auto_emissive_light_intensity` | float | Default point-light intensity for auto-emissive sprites. |
| `bloom_strength` | float | Half-resolution 2-octave Gaussian HDR bloom strength. |
| `glow` | float | Per-rule glow contribution. |
| `light_source` | bool | Emit a dynamic point light from matching tiles/sprites. |
| `light_enabled` | bool | Enable point light for an HD-2D rule/tile. |
| `sample_color` | bool | Derive light color from matching pixel color instead of `light_color`. |
| `light_color` | hex color | Fixed light color. |
| `reach` | float | Point-light radius in base pixels (2D compositor). |
| `light_radius` | float | Point-light radius (HD-2D / 3D alias). |
| `falloff` | float | Radial attenuation exponent. |
| `light_intensity` | float | Point-light intensity multiplier. |
| `bg1_light_weight`, `bg2_light_weight` | float | Per-layer dynamic light reception weights. |
| `lamp_world_x`, `lamp_world_y` | float | Fixed world coordinates for `world/lamp/<name>` entries. |
| `cast_shadow` | bool | Cast directional shadow from matching light/sprite. |
| `bg_shadow_occlude` | bool | Allow opaque BG1 pixels to occlude point lights. |
| `shadow_stretch` | float | Cast-shadow elongation factor. |
| `shadow_enabled`, `obj_shadow_enabled` | bool | Enable drop shadows for rules or all sprites. |
| `shadow_dx`, `shadow_dy`, `obj_shadow_dx`, `obj_shadow_dy` | integer | Drop-shadow X/Y pixel offsets. |
| `obj_shadow_blur` | float | Drop-shadow blur radius (`0.0..12.0`). |
| `shadow_alpha`, `obj_shadow_alpha` | float | Drop-shadow opacity (`0.0..0.95`). |
| `shadow_strength` | float | HD-2D directional sun shadow strength (`0.0..0.95`). |
| `cast_shaft` | bool | Emit volumetric light shaft from matching light source. |
| `shaft_angle` | float | Volumetric shaft angle in degrees. |
| `shaft_length` | float | Volumetric shaft length in base pixels. |
| `shaft_intensity` | float | Volumetric shaft brightness multiplier. |
| `volumetric_shafts` | float | Global volumetric shaft multiplier. |
| `fog_color` | hex color | 3D atmospheric depth-fog color. |
| `fog_density`, `fog_start`, `fog_end` | float | 3D depth-fog density (`0.0..2.5`), start (`0.0..0.98`), and end (`0.05..1.0`). |
| `mist_color`, `mist_opacity`, `mist_scale` | hex / float | Animated mist drift color, opacity, and spatial scale. |
| `haze_color`, `haze_opacity` | hex / float | Atmospheric haze color and opacity. |
| `horizon_color`, `horizon_glow` | hex / float | Horizon glow tint and strength (`0.0..2.0`). |
| `weather` | string | Weather preset (`none`, `rain`, `snow`, `embers`). |
| `weather_density` | float | Weather particle density. |
| `particles_enabled` | bool | Enable pixel-anchored sprite particle emitters. |
| `particle_style` | string | Emitter style (`embers`, `sparks`, `dust`, `drips`, `motes`). |
| `particle_rate`, `particle_density` | float | Emission rate and density multipliers. |
| `particle_color` | hex color | Particle tint color. |

#### HD-2D Diorama Camera, Terrain & Voxel Keys

| Key | Type | Notes |
| --- | --- | --- |
| `archetype` | string | Tile geometry archetype: `floor`, `wall_box`, `billboard_upright`, `water`, `waterfall`, `emissive`, `voxel_mesh`. |
| `tile_px` | integer | World grid tile size in base pixels (`8` or `16`). |
| `height`, `wall_height` | float | Extrusion height for `wall_box` / `waterfall` / rule overrides. |
| `water_level` | float | Water surface Z offset in base pixels. |
| `camera_pitch` | float | Virtual diorama camera pitch in degrees (`6.0..62.0`). |
| `camera_fov` | float | Virtual diorama camera vertical FOV in degrees (`18.0..64.0`). |
| `camera_height` | float | Camera distance/height multiplier (`0.55..1.85`). |
| `focal_y` | float | Normalized vertical tilt-shift focal band (`0.10..0.90`). |
| `dof_strength` | float | Tilt-shift depth-of-field bokeh strength. |
| `sun_azimuth`, `sun_elevation` | float | Directional sun angles in degrees. |
| `reflection_strength` | float | Water specular/planar reflection strength. |
| `cloud_shadow_strength`, `cloud_shadow_speed` | float | Drifting cloud-shadow opacity and speed. |
| `auto_classify` | bool | Enable automatic hue/edge archetype classification for unmatched tiles. |
| `vox_path` | string | Confined relative path to a MagicaVoxel `.vox` file inside `package_root`. |
| `voxel_depth` | integer | Procedural voxel extrusion depth. |
| `voxel_tilt_x`, `voxel_tilt_y` | float | Voxel extrusion tilt axes. |

### Path Confinement Rules

Every relative asset path inside `remix.json` (such as `vox_path` or
`depth_normal_path`):

1. Must be a relative path using forward slashes (`/`).
2. Must not start with `/` or a Windows drive prefix (`C:`), must not contain
   `\` or `..` path segments, and must not traverse symlinks or reparse points.
3. Must resolve strictly inside the enabled package's root directory returned
   by the engine (`snes_mod_runtime_package_root_c()` in `snesrecomp`).

Any violation fails closed with `RRMX_STATUS_PACKAGE_PATH_UNSAFE`, disables
the remix package with a clear message, and leaves the game running normally.

### Output Size Clamping

Output frame dimensions produced by any core are always clamped to
`[1, RECOMP_REMIX_MAX_OUTPUT_DIM]` (`16384` pixels on either axis), matching
the host engine's HD surface limits.

### Sprite `hash64` Keying (`oam/hash/<16-hex>`)

For 2D engines, `RrmxSprite2D.hash64` is the canonical unflipped 64-bit FNV-1a
hash of `(w, h)` followed by each pixel's `(color_index + 1)` in row-major
unflipped order. Neither VRAM tile slot (`tile_id`) nor palette index
(`palette_id`) is mixed into `hash64`. Identical sprite art in two VRAM slots
or with two palettes yields the same `hash64`. Packs that want palette-specific
matching set `lock_palette: true` and `palette_id` alongside the hash.
