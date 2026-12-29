# recomp-remix-api

Console-neutral, compile-time presentation interface, zero-overhead stub, small
public sample core, and data-only package documentation for optional visual
remix support in RetroPortingToolKit engines.

## Overview

- **Public interface (`include/recomp_remix_api.h`)**: Plain C11 direct-call
  functions with compile-time API versioning (`RECOMP_REMIX_API_VERSION`).
  Presentation-only, read-only inputs — no `dlopen`/`LoadLibrary`, no runtime
  plugin loader, no RAM writes, no Lua, no sockets, no input/clipboard hooks.
- **Stub (`src/recomp_remix_stub.c`)**: Zero-overhead no-op implementation
  compiled whenever the optional private core is absent. Public builds and fork
  CI always build and pass using the stub alone.
- **Sample core (`samples/sample_core/recomp_remix_sample_core.c`)**: Minimal
  MIT-licensed implementation with no private game content for testing package
  validation, path confinement, and adapter integration.
- **Documentation & examples**:
  - [`docs/REMIX_PACKAGE_FORMAT.md`](docs/REMIX_PACKAGE_FORMAT.md)
  - [`docs/VERSIONING.md`](docs/VERSIONING.md)
  - [`examples/sample-remix-pack/`](examples/sample-remix-pack/)

## CMake Targets

- `recomp-remix-api::headers` — header-only interface target (`include/`).
- `recomp-remix-api::stub` — static no-op stub implementing `recomp_remix_api.h`.
- `recomp-remix-api::sample_core` — optional static sample core (built when
  `RECOMP_REMIX_API_BUILD_SAMPLE=ON` or `BUILD_TESTING=ON`).

Engines pin this repository as a normal submodule under
`external/shared-cores/recomp-remix-api` and optionally compile the private
core when `-DRECOMP_REMIX_CORE_DIR=<path>` is passed to CMake.

## Building and Running Tests

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
