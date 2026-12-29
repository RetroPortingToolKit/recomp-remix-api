/* SPDX-License-Identifier: MIT
 * Small public sample implementation of recomp_remix_api.h with no private
 * game content or proprietary rendering code.
 *
 * Demonstrates and tests:
 *   - Compile-time API version assertion
 *   - Strict path confinement inside package_root (rejecting '..', absolute
 *     paths, and symlinks)
 *   - Package schema_version validation (fail closed on unknown versions)
 *   - Game identity verification against desc->game_id
 *   - Output dimension clamping to RECOMP_REMIX_MAX_OUTPUT_DIM (16384)
 *   - Simple deterministic presentation-only tint/upscale transform
 */
#if !defined(_WIN32) && !defined(_XOPEN_SOURCE)
#define _XOPEN_SOURCE 700
#endif

#include "recomp_remix_api.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

_Static_assert(RECOMP_REMIX_API_VERSION_MAJOR == 1u &&
                   RECOMP_REMIX_API_VERSION_MINOR == 0u,
               "sample_core requires recomp-remix-api v1.0.x");

struct RrmxContext {
  char game_id[128];
  int scale;
  float gain_r;
  float gain_g;
  float gain_b;
  uint32_t *out_argb;
  size_t out_cap;
  int out_w;
  int out_h;
  int out_scale;
  bool out_valid;
};

static void sample_err(char *buf, size_t cap, const char *msg) {
  if (buf && cap > 0u) snprintf(buf, cap, "%s", msg ? msg : "");
}

/* Reject empty paths, absolute paths, drive letters, backslashes, or '..' segments. */
static bool sample_rel_path_is_safe(const char *rel) {
  if (!rel || !rel[0]) return false;
  if (rel[0] == '/' || rel[0] == '\\') return false;
  if (isalpha((unsigned char)rel[0]) && rel[1] == ':') return false;

  const char *p = rel;
  while (*p) {
    const char *seg_start = p;
    while (*p && *p != '/') {
      if (*p == '\\') return false;
      p++;
    }
    size_t seg_len = (size_t)(p - seg_start);
    if (seg_len == 0u) return false; /* double slash or trailing slash */
    if (seg_len == 2u && seg_start[0] == '.' && seg_start[1] == '.') return false;
    if (*p == '/') p++;
  }
  return true;
}

static bool sample_join_confined(const char *root, const char *rel,
                                 char *out_path, size_t out_cap,
                                 char *err_buf, size_t err_cap) {
  if (!root || !root[0] || !sample_rel_path_is_safe(rel)) {
    sample_err(err_buf, err_cap, "remix package path escapes package root");
    return false;
  }
  size_t rlen = strlen(root);
  while (rlen > 1u && (root[rlen - 1u] == '/' || root[rlen - 1u] == '\\')) rlen--;

  int n = snprintf(out_path, out_cap, "%.*s/%s", (int)rlen, root, rel);
  if (n <= 0 || (size_t)n >= out_cap) {
    sample_err(err_buf, err_cap, "remix package path too long");
    return false;
  }

#if defined(_WIN32)
  DWORD attrs = GetFileAttributesA(out_path);
  if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) {
    sample_err(err_buf, err_cap, "symlinks/reparse points are not permitted inside remix packages");
    return false;
  }
#else
  /* Check every intermediate component inside package_root for symlinks. */
  char walk[1024];
  if (rlen + 1u >= sizeof(walk)) return false;
  memcpy(walk, root, rlen);
  walk[rlen] = '\0';
  const char *p = rel;
  while (*p) {
    const char *seg = p;
    while (*p && *p != '/') p++;
    size_t slen = (size_t)(p - seg);
    size_t cur = strlen(walk);
    if (cur + 1u + slen + 1u >= sizeof(walk)) {
      sample_err(err_buf, err_cap, "remix package path too long");
      return false;
    }
    walk[cur] = '/';
    memcpy(walk + cur + 1u, seg, slen);
    walk[cur + 1u + slen] = '\0';
    struct stat st;
    if (lstat(walk, &st) == 0 && S_ISLNK(st.st_mode)) {
      sample_err(err_buf, err_cap, "symlinks are not permitted inside remix packages");
      return false;
    }
    if (*p == '/') p++;
  }
#endif
  return true;
}

static const char *sample_json_skip_ws(const char *p) {
  while (p && *p && isspace((unsigned char)*p)) p++;
  return p;
}

static const char *sample_json_skip_string(const char *p) {
  if (!p || *p != '"') return NULL;
  p++;
  while (*p) {
    if (*p == '\\') {
      p++;
      if (!*p) return NULL;
      p++;
    } else if (*p == '"') {
      return p + 1;
    } else {
      p++;
    }
  }
  return NULL;
}

static const char *sample_json_skip_compound(const char *p, char open_c, char close_c) {
  if (!p || *p != open_c) return NULL;
  p++;
  int depth = 1;
  while (*p && depth > 0) {
    if (*p == '"') {
      p = sample_json_skip_string(p);
      if (!p) return NULL;
      continue;
    }
    if (*p == open_c) depth++;
    else if (*p == close_c) depth--;
    p++;
  }
  return depth == 0 ? p : NULL;
}

static const char *sample_json_skip_value(const char *p) {
  p = sample_json_skip_ws(p);
  if (!p || !*p) return NULL;
  if (*p == '"') return sample_json_skip_string(p);
  if (*p == '{') return sample_json_skip_compound(p, '{', '}');
  if (*p == '[') return sample_json_skip_compound(p, '[', ']');
  if (strncmp(p, "true", 4) == 0) return p + 4;
  if (strncmp(p, "false", 5) == 0) return p + 5;
  if (strncmp(p, "null", 4) == 0) return p + 4;
  if (*p == '-' || isdigit((unsigned char)*p)) {
    char *end = NULL;
    (void)strtod(p, &end);
    return (end && end != p) ? end : NULL;
  }
  return NULL;
}

static bool sample_json_validate_object(const char *text) {
  const char *p = sample_json_skip_ws(text);
  if (!p || *p != '{') return false;
  p++;
  bool expect_key_or_end = true;
  for (;;) {
    p = sample_json_skip_ws(p);
    if (!p || !*p) return false;
    if (*p == '}') {
      p = sample_json_skip_ws(p + 1);
      return p && *p == '\0';
    }
    if (!expect_key_or_end) {
      if (*p != ',') return false;
      p = sample_json_skip_ws(p + 1);
      if (!p || *p == '}') return false;
    }
    if (*p != '"') return false;
    p = sample_json_skip_string(p);
    if (!p) return false;
    p = sample_json_skip_ws(p);
    if (!p || *p != ':') return false;
    p = sample_json_skip_value(p + 1);
    if (!p) return false;
    expect_key_or_end = false;
  }
}

static bool sample_json_find_key(const char *json, const char *key, const char **out_val) {
  char pat[128];
  int n = snprintf(pat, sizeof(pat), "\"%s\"", key);
  if (n <= 0 || (size_t)n >= sizeof(pat)) return false;
  const char *p = strstr(json, pat);
  if (!p) return false;
  p += n;
  while (*p && isspace((unsigned char)*p)) p++;
  if (*p != ':') return false;
  p++;
  while (*p && isspace((unsigned char)*p)) p++;
  *out_val = p;
  return true;
}

static bool sample_json_int(const char *json, const char *key, int *out) {
  const char *v = NULL;
  if (!sample_json_find_key(json, key, &v)) return false;
  if (!(*v == '-' || isdigit((unsigned char)*v))) return false;
  char *end = NULL;
  errno = 0;
  long long parsed = strtoll(v, &end, 10);
  if (end == v || errno == ERANGE || parsed < INT_MIN || parsed > INT_MAX) return false;
  if (*end == '.' || *end == 'e' || *end == 'E') return false;
  *out = (int)parsed;
  return true;
}

static bool sample_json_float(const char *json, const char *key, float *out) {
  const char *v = NULL;
  if (!sample_json_find_key(json, key, &v)) return false;
  if (!(*v == '-' || isdigit((unsigned char)*v))) return false;
  char *end = NULL;
  float parsed = strtof(v, &end);
  if (end == v) return false;
  *out = parsed;
  return true;
}

static bool sample_json_string(const char *json, const char *key, char *out, size_t cap) {
  const char *v = NULL;
  if (!sample_json_find_key(json, key, &v) || *v != '"') return false;
  v++;
  size_t w = 0u;
  while (*v && *v != '"') {
    if (*v == '\\' && v[1]) v++;
    if (w + 1u < cap) out[w++] = *v;
    v++;
  }
  if (*v != '"') return false;
  if (cap > 0u) out[w] = '\0';
  return true;
}

static uint8_t sample_clamp_u8(float v) {
  if (v <= 0.0f) return 0u;
  if (v >= 255.0f) return 255u;
  return (uint8_t)(v + 0.5f);
}

uint32_t rrmx_api_version(void) { return RECOMP_REMIX_API_VERSION; }

void rrmx_api_get_build_info(RrmxBuildInfo *out) {
  if (!out) return;
  out->api_version = RECOMP_REMIX_API_VERSION;
  out->core_present = true;
  out->platform_supported = true;
  out->core_version = "sample-1.0.1";
  out->version_tag = "remix-sample-1.0.1";
  out->default_backend = "sample-cpu";
  out->compiled_backends_mask = RRMX_BACKEND_MASK_NONE;
}

bool rrmx_api_core_present(void) { return true; }

bool rrmx_api_platform_supported(char *notice_buf, size_t notice_cap) {
  sample_err(notice_buf, notice_cap, "");
  return true;
}

RrmxStatus rrmx_api_create(const RrmxCreateDesc *desc, RrmxContext **out_ctx,
                           char *err_buf, size_t err_cap) {
  if (out_ctx) *out_ctx = NULL;
  if (!desc || !out_ctx || !desc->package_root || !desc->package_root[0]) {
    sample_err(err_buf, err_cap, "missing package_root in RrmxCreateDesc");
    return RRMX_STATUS_INVALID_ARGUMENT;
  }
  if (desc->api_version != RECOMP_REMIX_API_VERSION) {
    sample_err(err_buf, err_cap, "RrmxCreateDesc.api_version mismatch");
    return RRMX_STATUS_API_VERSION_MISMATCH;
  }

  const char *entry = (desc->entry_file && desc->entry_file[0]) ? desc->entry_file : "remix.json";
  char full_path[1024];
  if (!sample_join_confined(desc->package_root, entry, full_path, sizeof(full_path),
                            err_buf, err_cap)) {
    return RRMX_STATUS_PACKAGE_PATH_UNSAFE;
  }

  FILE *f = fopen(full_path, "rb");
  if (!f) {
    sample_err(err_buf, err_cap, "remix package entry file not found");
    return RRMX_STATUS_PACKAGE_NOT_FOUND;
  }
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    sample_err(err_buf, err_cap, "failed to seek remix package entry file");
    return RRMX_STATUS_PACKAGE_INVALID;
  }
  long sz = ftell(f);
  if (sz <= 0 || sz > 4 * 1024 * 1024) {
    fclose(f);
    sample_err(err_buf, err_cap, "remix package entry file is empty or exceeds 4 MiB");
    return RRMX_STATUS_PACKAGE_INVALID;
  }
  rewind(f);
  char *buf = (char *)malloc((size_t)sz + 1u);
  if (!buf) {
    fclose(f);
    sample_err(err_buf, err_cap, "out of memory reading remix package");
    return RRMX_STATUS_OUT_OF_MEMORY;
  }
  size_t got = fread(buf, 1u, (size_t)sz, f);
  fclose(f);
  buf[got] = '\0';

  if (!sample_json_validate_object(buf)) {
    free(buf);
    sample_err(err_buf, err_cap, "malformed remix JSON (expected valid complete object)");
    return RRMX_STATUS_PACKAGE_INVALID;
  }

  int schema_ver = 0;
  if (!sample_json_int(buf, "schema_version", &schema_ver)) {
    free(buf);
    sample_err(err_buf, err_cap, "remix package is missing required integer field 'schema_version'");
    return RRMX_STATUS_PACKAGE_UNSUPPORTED_VERSION;
  }
  if ((uint32_t)schema_ver != RECOMP_REMIX_PACKAGE_SCHEMA_VERSION) {
    free(buf);
    snprintf(err_buf, err_cap,
             "unsupported remix package schema_version %d (supported: %u)",
             schema_ver, RECOMP_REMIX_PACKAGE_SCHEMA_VERSION);
    return RRMX_STATUS_PACKAGE_UNSUPPORTED_VERSION;
  }

  char pack_game_id[128] = {0};
  if (sample_json_string(buf, "game_id", pack_game_id, sizeof(pack_game_id)) &&
      pack_game_id[0] && desc->game_id && desc->game_id[0] &&
      strcmp(pack_game_id, desc->game_id) != 0) {
    free(buf);
    snprintf(err_buf, err_cap,
             "remix package game_id '%s' does not match running game '%s'",
             pack_game_id, desc->game_id);
    return RRMX_STATUS_GAME_MISMATCH;
  }

  char vox_path[256] = {0};
  if (sample_json_string(buf, "vox_path", vox_path, sizeof(vox_path)) && vox_path[0]) {
    char vox_full[1024];
    if (!sample_join_confined(desc->package_root, vox_path, vox_full, sizeof(vox_full),
                              err_buf, err_cap)) {
      free(buf);
      return RRMX_STATUS_PACKAGE_PATH_UNSAFE;
    }
  }

  RrmxContext *ctx = (RrmxContext *)calloc(1u, sizeof(*ctx));
  if (!ctx) {
    free(buf);
    sample_err(err_buf, err_cap, "out of memory allocating sample remix context");
    return RRMX_STATUS_OUT_OF_MEMORY;
  }
  snprintf(ctx->game_id, sizeof(ctx->game_id), "%s", desc->game_id ? desc->game_id : "");
  ctx->scale = 1;
  ctx->gain_r = 1.0f;
  ctx->gain_g = 1.0f;
  ctx->gain_b = 1.0f;
  (void)sample_json_int(buf, "hd_scale", &ctx->scale);
  if (ctx->scale < 1) ctx->scale = 1;
  if (ctx->scale > 4) ctx->scale = 4;
  (void)sample_json_float(buf, "gain_r", &ctx->gain_r);
  (void)sample_json_float(buf, "gain_g", &ctx->gain_g);
  (void)sample_json_float(buf, "gain_b", &ctx->gain_b);
  free(buf);

  *out_ctx = ctx;
  return RRMX_STATUS_OK;
}

void rrmx_api_destroy(RrmxContext *ctx) {
  if (!ctx) return;
  free(ctx->out_argb);
  free(ctx);
}

void rrmx_api_submit_layers_2d(RrmxContext *ctx, const RrmxLayer2D *layers, size_t count) {
  (void)ctx;
  (void)layers;
  (void)count;
}

void rrmx_api_submit_sprites_2d(RrmxContext *ctx, const RrmxSprite2D *sprites, size_t count) {
  (void)ctx;
  (void)sprites;
  (void)count;
}

void rrmx_api_submit_frame_3d(RrmxContext *ctx, const RrmxFrame3D *frame) {
  (void)ctx;
  (void)frame;
}

bool rrmx_api_on_frame_argb(RrmxContext *ctx, uint32_t *pixels, size_t stride_pixels,
                            int width, int height) {
  if (!ctx || !pixels || width <= 0 || height <= 0 || stride_pixels < (size_t)width) return false;
  if (width > RECOMP_REMIX_MAX_OUTPUT_DIM || height > RECOMP_REMIX_MAX_OUTPUT_DIM) return false;

  int scale = ctx->scale;
  while (scale > 1 && ((int64_t)width * scale > RECOMP_REMIX_MAX_OUTPUT_DIM ||
                       (int64_t)height * scale > RECOMP_REMIX_MAX_OUTPUT_DIM)) {
    scale--;
  }
  int out_w = width * scale;
  int out_h = height * scale;
  if (out_w > RECOMP_REMIX_MAX_OUTPUT_DIM) out_w = RECOMP_REMIX_MAX_OUTPUT_DIM;
  if (out_h > RECOMP_REMIX_MAX_OUTPUT_DIM) out_h = RECOMP_REMIX_MAX_OUTPUT_DIM;

  for (int y = 0; y < height; ++y) {
    uint32_t *row = pixels + (size_t)y * stride_pixels;
    for (int x = 0; x < width; ++x) {
      uint32_t c = row[x];
      uint8_t r = sample_clamp_u8((float)((c >> 16) & 0xFFu) * ctx->gain_r);
      uint8_t g = sample_clamp_u8((float)((c >> 8) & 0xFFu) * ctx->gain_g);
      uint8_t b = sample_clamp_u8((float)(c & 0xFFu) * ctx->gain_b);
      row[x] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    }
  }

  if (scale > 1) {
    size_t need = (size_t)out_w * (size_t)out_h;
    if (need > ctx->out_cap) {
      uint32_t *grown = (uint32_t *)realloc(ctx->out_argb, need * sizeof(uint32_t));
      if (!grown) {
        ctx->out_valid = false;
        return true;
      }
      ctx->out_argb = grown;
      ctx->out_cap = need;
    }
    for (int hy = 0; hy < out_h; ++hy) {
      int sy = hy / scale;
      const uint32_t *srow = pixels + (size_t)sy * stride_pixels;
      uint32_t *drow = ctx->out_argb + (size_t)hy * (size_t)out_w;
      for (int hx = 0; hx < out_w; ++hx) {
        drow[hx] = srow[hx / scale];
      }
    }
    ctx->out_w = out_w;
    ctx->out_h = out_h;
    ctx->out_scale = scale;
    ctx->out_valid = true;
  } else {
    ctx->out_valid = false;
  }
  return true;
}

bool rrmx_api_get_output_frame_argb(const RrmxContext *ctx, const uint32_t **out_pixels,
                                    int *out_width, int *out_height, int *out_scale) {
  if (!ctx || !ctx->out_valid || !ctx->out_argb) return false;
  if (out_pixels) *out_pixels = ctx->out_argb;
  if (out_width) *out_width = ctx->out_w;
  if (out_height) *out_height = ctx->out_h;
  if (out_scale) *out_scale = ctx->out_scale;
  return true;
}

bool rrmx_api_has_active_overrides(const RrmxContext *ctx) { return ctx != NULL; }

const char *rrmx_api_active_backend_name(const RrmxContext *ctx) {
  return ctx ? "sample-cpu" : "none";
}

const char *rrmx_api_status_message(RrmxStatus status) {
  switch (status) {
  case RRMX_STATUS_OK: return "ok";
  case RRMX_STATUS_CORE_ABSENT: return "remix core not compiled in";
  case RRMX_STATUS_PLATFORM_UNSUPPORTED: return "not supported on this platform yet";
  case RRMX_STATUS_INVALID_ARGUMENT: return "invalid argument";
  case RRMX_STATUS_API_VERSION_MISMATCH: return "recomp-remix-api version mismatch";
  case RRMX_STATUS_PACKAGE_NOT_FOUND: return "remix package file not found";
  case RRMX_STATUS_PACKAGE_UNSUPPORTED_VERSION: return "unsupported remix package schema_version";
  case RRMX_STATUS_PACKAGE_INVALID: return "malformed remix package data";
  case RRMX_STATUS_PACKAGE_PATH_UNSAFE: return "remix package path escapes package root";
  case RRMX_STATUS_GAME_MISMATCH: return "remix package game_id does not match running game";
  case RRMX_STATUS_OUT_OF_MEMORY: return "out of memory";
  default: return "unknown error";
  }
}
