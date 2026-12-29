/* SPDX-License-Identifier: MIT
 * recomp_remix_api.h — Console-neutral, compile-time presentation interface
 * for optional visual remix cores in RetroPortingToolKit engines.
 *
 * Design rules:
 *   - Direct C11 function calls only: no runtime library loading (dlopen /
 *     LoadLibrary), no function-pointer plugin table, no environment-variable
 *     plugin discovery.
 *   - Presentation only, read-only inputs: zero RAM pointers, RAM read/write,
 *     checkpoints, pause control, Lua scripting, sockets, HTTP clients,
 *     keyboard/mouse events, or clipboard access. Any developer-only tooling
 *     lives in a separate header inside the private core and is never declared
 *     here or compiled into release builds.
 *   - Compile-time version checking: implementations MUST check
 *     RECOMP_REMIX_API_VERSION_MAJOR and RECOMP_REMIX_API_VERSION_MINOR at
 *     compile time (e.g. via _Static_assert) so a mismatched core fails the
 *     build instead of misbehaving at runtime.
 *   - Package confinement: implementations read package data strictly inside
 *     RrmxCreateDesc.package_root and fail closed on unknown schema_version,
 *     unsafe paths, or malformed files.
 */
#ifndef RECOMP_REMIX_API_H
#define RECOMP_REMIX_API_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Semantic API version checked at compile time by cores and at runtime in
 * RrmxCreateDesc.api_version. */
#define RECOMP_REMIX_API_VERSION_MAJOR 1u
#define RECOMP_REMIX_API_VERSION_MINOR 0u
#define RECOMP_REMIX_API_VERSION_PATCH 1u
#define RECOMP_REMIX_API_VERSION                                              \
  (((RECOMP_REMIX_API_VERSION_MAJOR) << 16) |                                 \
   ((RECOMP_REMIX_API_VERSION_MINOR) << 8) |                                  \
   (RECOMP_REMIX_API_VERSION_PATCH))

/* Package JSON schema_version currently understood by v1.0.x implementations. */
#define RECOMP_REMIX_PACKAGE_SCHEMA_VERSION 1u

/* Maximum output frame width or height in pixels, matching host HD surface
 * clamping rules. */
#define RECOMP_REMIX_MAX_OUTPUT_DIM 16384

#define RECOMP_REMIX_MODE_2D 1u
#define RECOMP_REMIX_MODE_3D 2u

#define RECOMP_REMIX_MAX_LAYERS 5u
#define RECOMP_REMIX_MAX_SPRITES 128u
#define RECOMP_REMIX_MAX_DRAWS_3D 1024u

typedef struct RrmxContext RrmxContext;

typedef enum RrmxStatus {
  RRMX_STATUS_OK = 0,
  RRMX_STATUS_CORE_ABSENT = 1,
  RRMX_STATUS_PLATFORM_UNSUPPORTED = 2,
  RRMX_STATUS_INVALID_ARGUMENT = 3,
  RRMX_STATUS_API_VERSION_MISMATCH = 4,
  RRMX_STATUS_PACKAGE_NOT_FOUND = 5,
  RRMX_STATUS_PACKAGE_UNSUPPORTED_VERSION = 6,
  RRMX_STATUS_PACKAGE_INVALID = 7,
  RRMX_STATUS_PACKAGE_PATH_UNSAFE = 8,
  RRMX_STATUS_GAME_MISMATCH = 9,
  RRMX_STATUS_OUT_OF_MEMORY = 10,
} RrmxStatus;

/* Swappable GPU compute backend identifier. Each backend is a build option
 * sitting behind one common internal backend interface and chosen at runtime.
 * Machines without a compiled/supported GPU backend fall back cleanly with
 * RRMX_STATUS_PLATFORM_UNSUPPORTED rather than slow CPU rendering. */
typedef enum RrmxBackendId {
  RRMX_BACKEND_AUTO = 0,
  RRMX_BACKEND_NONE = 1,
  RRMX_BACKEND_METAL = 2,
  RRMX_BACKEND_VULKAN = 3,
  RRMX_BACKEND_OPENGL43 = 4,
  RRMX_BACKEND_WEBGPU = 5,
} RrmxBackendId;

typedef enum RrmxBackendMask {
  RRMX_BACKEND_MASK_NONE = 0u,
  RRMX_BACKEND_MASK_METAL = 1u << 0,
  RRMX_BACKEND_MASK_VULKAN = 1u << 1,
  RRMX_BACKEND_MASK_OPENGL43 = 1u << 2,
  RRMX_BACKEND_MASK_WEBGPU = 1u << 3,
} RrmxBackendMask;

typedef struct RrmxBuildInfo {
  uint32_t api_version;
  bool core_present;
  bool platform_supported;
  const char *core_version;     /* e.g. "stub", "sample-1.0.0", "1.0.0" */
  const char *version_tag;      /* e.g. "" for stub, "remix-core-1.0.0" for core */
  const char *default_backend;  /* e.g. "none", "metal", "vulkan" */
  uint32_t compiled_backends_mask;
} RrmxBuildInfo;

typedef struct RrmxCreateDesc {
  uint32_t api_version;            /* Must equal RECOMP_REMIX_API_VERSION */
  uint32_t mode;                   /* RECOMP_REMIX_MODE_2D or RECOMP_REMIX_MODE_3D */
  RrmxBackendId preferred_backend; /* RRMX_BACKEND_AUTO for runtime selection */
  const char *engine;              /* e.g. "snesrecomp" */
  const char *platform;            /* e.g. "snes" */
  const char *game_id;             /* Verified game identity from engine package system */
  const char *display_name;        /* Human-readable title */
  const char *package_root;        /* Required: root directory of enabled mod package */
  const char *entry_file;          /* Optional relative path inside package_root (default "remix.json") */
} RrmxCreateDesc;

typedef struct RrmxTileCell2D {
  uint64_t tile_hash64;
  uint16_t tile_id;
  uint8_t pal;
  uint8_t prio;
} RrmxTileCell2D;

typedef struct RrmxTileGrid2D {
  int32_t cols;
  int32_t rows;
  int32_t tile_px;
  int32_t scroll_x;
  int32_t scroll_y;
  const RrmxTileCell2D *cells;
} RrmxTileGrid2D;

/* Separated 2D video plane (e.g. BG1..BG4, OBJ).
 *
 * z_plane describes generic depth ordering (0=far BG, 1=mid BG, 2=near BG,
 * 3=OBJ); engines MUST NOT hard-code any layer as HUD. Whether a layer is
 * treated as HUD is configured in the remix package data.
 *
 * Buffer lifetime: pixels_argb and tile_grid pointers are borrowed ONLY for
 * the duration of rrmx_api_submit_layers_2d(). Implementations copy any data
 * they retain across the frame. */
typedef struct RrmxLayer2D {
  uint8_t layer_id;   /* Console layer index (e.g. 0=BG1, 1=BG2, 2=BG3, 3=BG4, 4=OBJ) */
  uint8_t z_plane;    /* Generic depth plane: 0=far, 1=mid, 2=near, 3=OBJ */
  int16_t scroll_x;
  int16_t scroll_y;
  int width;
  int height;
  size_t stride_pixels;
  const uint32_t *pixels_argb; /* 0 = transparent, 0xFFRRGGBB = opaque */
  const RrmxTileGrid2D *tile_grid; /* Optional; NULL if unavailable */
} RrmxLayer2D;

/* Live hardware sprite descriptor for 2D consoles.
 *
 * hash64 contract (pixel-only):
 *   Canonical unflipped 64-bit FNV-1a hash of the sprite's dimensions (w, h)
 *   and decoded unflipped tile pixel color indices ONLY (starting from offset
 *   basis 14695981039346656037ULL, prime 1099511628211ULL, hashing w, h, then
 *   each pixel's (color_index + 1u) in row-major unflipped order). Neither
 *   tile_id nor palette_id is mixed into hash64, so identical sprite art
 *   placed in two VRAM slots or re-colored with a different palette produces
 *   the same hash64. Packs that need palette- or slot-specific matching check
 *   palette_id / tile_id explicitly.
 *
 * Buffer lifetime: pixels_argb is borrowed ONLY for the duration of
 * rrmx_api_submit_sprites_2d(). */
typedef struct RrmxSprite2D {
  uint16_t tile_id;
  uint8_t palette_id;
  uint8_t priority;
  int16_t x;
  int16_t y;
  uint8_t w;
  uint8_t h;
  bool hflip;
  bool vflip;
  bool is_hud;
  uint64_t hash64;
  const uint32_t *pixels_argb; /* Oriented w*h ARGB8888 pixels; 0 = transparent */
} RrmxSprite2D;

typedef enum RrmxDraw3DFlags {
  RRMX_3D_DRAW_NONE = 0u,
  RRMX_3D_DRAW_TRANSLUCENT = 1u << 0,
  RRMX_3D_DRAW_HUD = 1u << 1,
  RRMX_3D_DRAW_SKYBOX = 1u << 2,
  RRMX_3D_DRAW_EMISSIVE_HINT = 1u << 3,
  RRMX_3D_DRAW_WIREFRAME = 1u << 4,
} RrmxDraw3DFlags;

typedef struct RrmxDrawCall3D {
  uint64_t mesh_hash64;
  uint64_t texture_hash64;
  uint32_t flags; /* Bitmask of RrmxDraw3DFlags */
  int16_t bbox_x;
  int16_t bbox_y;
  int16_t bbox_w;
  int16_t bbox_h;
  float depth_min;
  float depth_max;
  float world_pos[3];
  float light_rgb[3];
} RrmxDrawCall3D;

/* Per-frame 3D metadata submitted before rrmx_api_on_frame_argb().
 * Buffer lifetime: all pointers inside RrmxFrame3D are borrowed ONLY for the
 * duration of rrmx_api_submit_frame_3d(). */
typedef struct RrmxFrame3D {
  int width;
  int height;
  const float *depth_01;
  size_t depth_stride_floats;
  const float *view_matrix_4x4;
  const float *proj_matrix_4x4;
  const RrmxDrawCall3D *draws;
  size_t draw_count;
  const uint32_t *hud_mask_argb;
} RrmxFrame3D;

/* Compile-time / build capability queries. These perform no disk I/O, do not
 * probe or load GPU drivers, and emit no log output. Runtime GPU availability
 * is checked lazily by rrmx_api_platform_supported(). */
uint32_t rrmx_api_version(void);
void rrmx_api_get_build_info(RrmxBuildInfo *out);
bool rrmx_api_core_present(void);

/* Query whether a real-time remix GPU backend is available on this platform
 * and machine. If false and notice_buf != NULL, writes a concise human-readable
 * explanation (e.g. "Visual Remix is not supported on this platform yet.").
 * Callers should invoke and surface this ONLY when a remix package is enabled. */
bool rrmx_api_platform_supported(char *notice_buf, size_t notice_cap);

/* Create a presentation-only remix instance bound to an enabled mod package
 * directory. Reads strictly inside desc->package_root, checks schema_version
 * and desc->game_id, and fails closed on any error (setting *out_ctx = NULL
 * and writing a clear explanation into err_buf). */
RrmxStatus rrmx_api_create(const RrmxCreateDesc *desc, RrmxContext **out_ctx,
                           char *err_buf, size_t err_cap);

/* Destroy an active remix instance. Hosts MUST call rrmx_api_destroy() BEFORE
 * freeing host-owned layer/sprite staging pools during shutdown. */
void rrmx_api_destroy(RrmxContext *ctx);

/* Per-frame read-only scene submission. */
void rrmx_api_submit_layers_2d(RrmxContext *ctx, const RrmxLayer2D *layers, size_t count);
void rrmx_api_submit_sprites_2d(RrmxContext *ctx, const RrmxSprite2D *sprites, size_t count);
void rrmx_api_submit_frame_3d(RrmxContext *ctx, const RrmxFrame3D *frame);

/* Process one completed base frame (ARGB8888, row stride in pixels).
 * Returns true when the remix core produced modified pixels (either in place
 * or via rrmx_api_get_output_frame_argb()). */
bool rrmx_api_on_frame_argb(RrmxContext *ctx, uint32_t *pixels, size_t stride_pixels,
                            int width, int height);

/* Query the latest upscaled/composited ARGB8888 output buffer.
 * Returned dimensions are always clamped to [1, RECOMP_REMIX_MAX_OUTPUT_DIM].
 * Pointer remains valid until the next rrmx_api_on_frame_argb() or
 * rrmx_api_destroy() call. */
bool rrmx_api_get_output_frame_argb(const RrmxContext *ctx, const uint32_t **out_pixels,
                                    int *out_width, int *out_height, int *out_scale);

bool rrmx_api_has_active_overrides(const RrmxContext *ctx);
const char *rrmx_api_active_backend_name(const RrmxContext *ctx);
const char *rrmx_api_status_message(RrmxStatus status);

#ifdef __cplusplus
}
#endif

#endif /* RECOMP_REMIX_API_H */
