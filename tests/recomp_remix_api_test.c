/* SPDX-License-Identifier: MIT */
#include "recomp_remix_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static RrmxCreateDesc make_desc(const char *root, const char *entry, const char *game_id) {
  RrmxCreateDesc d;
  memset(&d, 0, sizeof(d));
  d.api_version = RECOMP_REMIX_API_VERSION;
  d.mode = RECOMP_REMIX_MODE_2D;
  d.preferred_backend = RRMX_BACKEND_AUTO;
  d.engine = "snesrecomp";
  d.platform = "snes";
  d.game_id = game_id;
  d.display_name = "Example Game";
  d.package_root = root;
  d.entry_file = entry;
  return d;
}

int main(void) {
  CHECK(rrmx_api_version() == RECOMP_REMIX_API_VERSION);
  RrmxBuildInfo info;
  memset(&info, 0, sizeof(info));
  rrmx_api_get_build_info(&info);
  CHECK(info.api_version == RECOMP_REMIX_API_VERSION);

  char notice[256] = {0};
  char err[256] = {0};

#if RRMX_TEST_EXPECT_STUB
  CHECK(!rrmx_api_core_present());
  CHECK(!info.core_present);
  CHECK(info.version_tag && info.version_tag[0] == '\0');
  CHECK(!rrmx_api_platform_supported(notice, sizeof(notice)));
  CHECK(notice[0] != '\0');

  RrmxCreateDesc desc = make_desc(RRMX_TEST_EXAMPLES_DIR "/sample-remix-pack",
                                  "remix.json", "example-game-us");
  RrmxContext *ctx = (RrmxContext *)(uintptr_t)0x1;
  RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
  CHECK(st == RRMX_STATUS_CORE_ABSENT);
  CHECK(ctx == NULL);
  CHECK(err[0] != '\0');
  CHECK(!rrmx_api_on_frame_argb(NULL, NULL, 0, 0, 0));
  printf("PASS: recomp_remix_stub\n");
#else
  CHECK(rrmx_api_core_present());
  CHECK(info.core_present);
  CHECK(info.version_tag && info.version_tag[0] != '\0');
  CHECK(rrmx_api_platform_supported(notice, sizeof(notice)));

  /* 1. Valid sample pack loads and renders 2x output. */
  {
    RrmxCreateDesc desc = make_desc(RRMX_TEST_EXAMPLES_DIR "/sample-remix-pack",
                                    "remix.json", "example-game-us");
    RrmxContext *ctx = NULL;
    RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
    CHECK(st == RRMX_STATUS_OK);
    CHECK(ctx != NULL);
    CHECK(rrmx_api_has_active_overrides(ctx));

    uint32_t fb[16 * 16];
    for (int i = 0; i < 16 * 16; ++i) fb[i] = 0xFF808080u;
    CHECK(rrmx_api_on_frame_argb(ctx, fb, 16u, 16, 16));

    const uint32_t *hd_px = NULL;
    int hd_w = 0, hd_h = 0, hd_scale = 0;
    CHECK(rrmx_api_get_output_frame_argb(ctx, &hd_px, &hd_w, &hd_h, &hd_scale));
    CHECK(hd_px != NULL);
    CHECK(hd_w == 32 && hd_h == 32 && hd_scale == 2);
    CHECK(hd_w <= RECOMP_REMIX_MAX_OUTPUT_DIM && hd_h <= RECOMP_REMIX_MAX_OUTPUT_DIM);
    rrmx_api_destroy(ctx);
  }

  /* 2. Unknown schema_version fails closed with clear message. */
  {
    RrmxCreateDesc desc = make_desc(RRMX_TEST_EXAMPLES_DIR "/malformed-remix-pack/bad_version",
                                    "remix.json", "example-game-us");
    RrmxContext *ctx = NULL;
    err[0] = '\0';
    RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
    CHECK(st == RRMX_STATUS_PACKAGE_UNSUPPORTED_VERSION);
    CHECK(ctx == NULL);
    CHECK(strstr(err, "schema_version") != NULL);
  }

  /* 3. Path traversal in vox_path fails closed. */
  {
    RrmxCreateDesc desc = make_desc(RRMX_TEST_EXAMPLES_DIR "/malformed-remix-pack/bad_path",
                                    "remix.json", "example-game-us");
    RrmxContext *ctx = NULL;
    err[0] = '\0';
    RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
    CHECK(st == RRMX_STATUS_PACKAGE_PATH_UNSAFE);
    CHECK(ctx == NULL);
    CHECK(err[0] != '\0');
  }

  /* 4. Path traversal in entry_file fails closed. */
  {
    RrmxCreateDesc desc = make_desc(RRMX_TEST_EXAMPLES_DIR "/sample-remix-pack",
                                    "../malformed-remix-pack/bad_json/remix.json",
                                    "example-game-us");
    RrmxContext *ctx = NULL;
    RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
    CHECK(st == RRMX_STATUS_PACKAGE_PATH_UNSAFE);
    CHECK(ctx == NULL);
  }

  /* 5. Malformed JSON fails closed. */
  {
    RrmxCreateDesc desc = make_desc(RRMX_TEST_EXAMPLES_DIR "/malformed-remix-pack/bad_json",
                                    "remix.json", "example-game-us");
    RrmxContext *ctx = NULL;
    RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
    CHECK(st == RRMX_STATUS_PACKAGE_INVALID);
    CHECK(ctx == NULL);
  }

  /* 5b. Truncated JSON object must fail closed. */
  {
    const char *trunc_path = "rrmx_truncated_test.json";
    FILE *tf = fopen(trunc_path, "wb");
    CHECK(tf != NULL);
    const char *trunc_json = "{\"schema_version\":1,\"game_id\":\"example-game-us\"";
    CHECK(fwrite(trunc_json, 1u, strlen(trunc_json), tf) == strlen(trunc_json));
    fclose(tf);

    RrmxCreateDesc desc = make_desc(".", trunc_path, "example-game-us");
    RrmxContext *ctx = NULL;
    err[0] = '\0';
    RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
    (void)remove(trunc_path);
    CHECK(st == RRMX_STATUS_PACKAGE_INVALID);
    CHECK(ctx == NULL);
    CHECK(err[0] != '\0');
  }

  /* 6. Mismatched game_id fails closed. */
  {
    RrmxCreateDesc desc = make_desc(RRMX_TEST_EXAMPLES_DIR "/sample-remix-pack",
                                    "remix.json", "some-other-game");
    RrmxContext *ctx = NULL;
    RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
    CHECK(st == RRMX_STATUS_GAME_MISMATCH);
    CHECK(ctx == NULL);
  }

  /* 7. API version mismatch fails closed. */
  {
    RrmxCreateDesc desc = make_desc(RRMX_TEST_EXAMPLES_DIR "/sample-remix-pack",
                                    "remix.json", "example-game-us");
    desc.api_version = 0x00090000u;
    RrmxContext *ctx = NULL;
    RrmxStatus st = rrmx_api_create(&desc, &ctx, err, sizeof(err));
    CHECK(st == RRMX_STATUS_API_VERSION_MISMATCH);
    CHECK(ctx == NULL);
  }

  printf("PASS: recomp_remix_sample_core\n");
#endif
  return 0;
}
