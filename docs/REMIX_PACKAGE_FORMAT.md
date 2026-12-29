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
| `game_id` | string | Optional secondary guard matching the engine's verified `game_id`. Primary target identity and ROM SHA-256 verification are enforced by the engine's mod package system (`manifest.toml`). If `game_id` is present in `remix.json`, it must match the running game's `game_id` or loading fails closed. |
| `hud` | object | Optional HUD masking rules (never hard-coded in the core or engine). `layer_ids` lists 2D layer IDs (0..4) treated as HUD; `rect` specifies `[x0, y0, x1, y1]` in base pixels; `widescreen_left_col` / `widescreen_right_col` configure optional widescreen HUD sprite edge columns (0 disables edge column snapping). |
| `overrides` | array | List of declarative world, layer, sprite (`oam/hash/<hex>`, `oam/tile/<hex>`), or 3D draw overrides. |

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
