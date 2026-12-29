# Versioning and Compatibility Policy

`recomp-remix-api` (public) and `recomp-remix-core` (private) are versioned
together under explicit compile-time and runtime rules so an engine build can
never silently link an incompatible core or load an unknown package format.

## 1. Public API Version (`RECOMP_REMIX_API_VERSION`)

`include/recomp_remix_api.h` defines:

```c
#define RECOMP_REMIX_API_VERSION_MAJOR 1u
#define RECOMP_REMIX_API_VERSION_MINOR 0u
#define RECOMP_REMIX_API_VERSION_PATCH 1u
#define RECOMP_REMIX_API_VERSION \
  (((RECOMP_REMIX_API_VERSION_MAJOR) << 16) | \
   ((RECOMP_REMIX_API_VERSION_MINOR) << 8) | \
   (RECOMP_REMIX_API_VERSION_PATCH))
```

- **MAJOR** increments on any breaking change to struct layouts, function
  signatures, or behavioral contracts.
- **MINOR** increments on additive changes to the public C interface.
- **PATCH** increments on documentation, build, test, or stub fixes that do not
  change the C interface.

Every core implementation (private `recomp-remix-core`, the stub, and the
sample core) checks `RECOMP_REMIX_API_VERSION_MAJOR` and
`RECOMP_REMIX_API_VERSION_MINOR` at compile time via `_Static_assert`. A
mismatched core fails the build immediately instead of misbehaving at runtime.

## 2. Tag Matching Rule (`recomp-remix-api` <-> `recomp-remix-core`)

- `recomp-remix-api` releases are tagged `api-v<MAJOR>.<MINOR>.<PATCH>` (for
  example, `api-v1.0.0`, `api-v1.0.1`).
- `recomp-remix-core` releases are tagged `core-v<API_MAJOR>.<API_MINOR>.<CORE_PATCH>`
  (for example, `core-v1.0.0`, `core-v1.0.1`).
- **Matching rule:** A `recomp-remix-core` tag `core-vX.Y.*` matches and builds
  against any `recomp-remix-api` tag `api-vX.Y.*` with the exact same `X.Y`
  (same `MAJOR` and `MINOR`).
- Engines pin `RetroPortingToolKit/recomp-remix-api` as a normal git submodule
  at a specific `api-vX.Y.Z` commit under `external/shared-cores/recomp-remix-api`.
- The private `RetroPortingToolKit/recomp-remix-core` repository is NEVER added
  to `.gitmodules` in any public repository. Official private build workflows
  check out the matching `core-vX.Y.*` tag to a git-ignored directory and pass
  `-DRECOMP_REMIX_CORE_DIR=<path>` to CMake.
- Every engine binary reports in its build version text whether the private
  core is compiled in (`RrmxBuildInfo.version_tag`).

## 3. Package Data Schema Version (`schema_version`)

- `remix.json` MUST carry an integer `"schema_version"` field.
- Current version: `RECOMP_REMIX_PACKAGE_SCHEMA_VERSION = 1`.
- At load time, the core validates `schema_version == 1`. Any missing or
  unknown `schema_version` fails closed (`RRMX_STATUS_PACKAGE_UNSUPPORTED_VERSION`)
  with a clear message surfaced to the player, disables the remix package, and
  allows the game to run normally.

## 4. Swappable GPU Backends

Inside `recomp-remix-core`, each GPU renderer (Metal, Vulkan, OpenGL 4.3,
WebGPU, etc.) sits behind one common internal backend interface, is controlled
by its own CMake build option, and is selected at runtime.

- Engines keep their existing OpenGL 3.1 and SDL presenters as the default;
  they behave identically whether or not a remix backend is compiled in.
- If a platform or machine has no compiled/supported real-time GPU backend
  (< 8 ms/frame at 4x on a real game), `rrmx_api_platform_supported()` returns
  `false` and `rrmx_api_create()` returns `RRMX_STATUS_PLATFORM_UNSUPPORTED`.
- The engine surfaces the "not supported on this platform yet" notice ONLY when
  a remix package is enabled (both in the Mods tab and in the log), and runs
  the game normally. With no remix package enabled, there is no notice and no
  log line.
