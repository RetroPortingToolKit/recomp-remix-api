/* SPDX-License-Identifier: MIT
 * Zero-overhead stub implementation of recomp_remix_api.h.
 * Compiled into public engine builds when RECOMP_REMIX_CORE_DIR is not set.
 * Performs no disk I/O, allocates no memory, and emits no log lines.
 */
#include "recomp_remix_api.h"

#include <stdio.h>

_Static_assert(RECOMP_REMIX_API_VERSION_MAJOR == 1u &&
                   RECOMP_REMIX_API_VERSION_MINOR == 0u,
               "recomp_remix_stub.c matches recomp_remix_api.h v1.0.x");

static void rrmx_stub_write_msg(char *buf, size_t cap, const char *msg) {
  if (buf && cap > 0u) {
    snprintf(buf, cap, "%s", msg ? msg : "");
  }
}

uint32_t rrmx_api_version(void) { return RECOMP_REMIX_API_VERSION; }

void rrmx_api_get_build_info(RrmxBuildInfo *out) {
  if (!out) return;
  out->api_version = RECOMP_REMIX_API_VERSION;
  out->core_present = false;
  out->platform_supported = false;
  out->core_version = "stub";
  out->version_tag = "";
  out->default_backend = "none";
  out->compiled_backends_mask = RRMX_BACKEND_MASK_NONE;
}

bool rrmx_api_core_present(void) { return false; }

bool rrmx_api_platform_supported(char *notice_buf, size_t notice_cap) {
  rrmx_stub_write_msg(notice_buf, notice_cap,
                      "Visual Remix is not supported in this build (remix core not compiled in).");
  return false;
}

RrmxStatus rrmx_api_create(const RrmxCreateDesc *desc, RrmxContext **out_ctx,
                           char *err_buf, size_t err_cap) {
  (void)desc;
  if (out_ctx) *out_ctx = NULL;
  rrmx_stub_write_msg(err_buf, err_cap,
                      "Visual Remix is not supported in this build (remix core not compiled in).");
  return RRMX_STATUS_CORE_ABSENT;
}

void rrmx_api_destroy(RrmxContext *ctx) { (void)ctx; }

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
  (void)ctx;
  (void)pixels;
  (void)stride_pixels;
  (void)width;
  (void)height;
  return false;
}

bool rrmx_api_get_output_frame_argb(const RrmxContext *ctx, const uint32_t **out_pixels,
                                    int *out_width, int *out_height, int *out_scale) {
  (void)ctx;
  if (out_pixels) *out_pixels = NULL;
  if (out_width) *out_width = 0;
  if (out_height) *out_height = 0;
  if (out_scale) *out_scale = 0;
  return false;
}

bool rrmx_api_has_active_overrides(const RrmxContext *ctx) {
  (void)ctx;
  return false;
}

const char *rrmx_api_active_backend_name(const RrmxContext *ctx) {
  (void)ctx;
  return "none";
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
