---
name: build-and-test
description: Use when configuring, building, or running unit, integration, DAP, or JIT tests in angelscript-cli.
---

# Build and Test

Run commands from the repository root. Pick the preset for your host: `windows-x64`, `windows-x86`, `linux-x64`, `linux-x86`, `linux-arm64`, or `macos`. On Windows use an x64 (or `amd64_x86` for `windows-x86`) MSVC developer prompt; on `linux-x86` install `g++-multilib`.

## Standard Build and Suite

1. Initialize submodules (never use `--remote`):
   ```sh
   git submodule update --init
   ```
2. Configure, build, and test:
   ```sh
   cmake --preset <preset>
   cmake --build --preset <preset>
   ctest --preset <preset>
   ```
   Expected result: zero compiler warnings (`/W4 /WX` or `-Wall -Wextra -Wpedantic -Werror`), `build/<preset>/bin/angelscript` (or `.exe`) built, and all `cli-*` CTest cases passing (`cli-dap` needs Node.js on `PATH` and runs only for AngelScript 2.36 or later, where DAP support is enabled).

## Optional JIT Build

1. Fetch the JIT submodules and configure with `ANGELSCRIPT_CLI_JIT=angelsea` (AngelScript 2.33+ on 64-bit x86 Windows/Linux or experimental arm64 Linux/macOS):
   ```sh
   git submodule update --init external/angelscript-jit
   git -C external/angelscript-jit submodule update --init vendor/mir vendor/fmt
   cmake -S . -B build/jit -G Ninja -DCMAKE_BUILD_TYPE=Release -DANGELSCRIPT_CLI_JIT=angelsea
   cmake --build build/jit
   ctest --test-dir build/jit --output-on-failure
   ```
   Expected result: `build/jit/bin/angelscript --version` contains `jit: angelsea` and all tests pass.

## Other AngelScript Releases

```sh
python scripts/build-engine.py <version>
python scripts/build-engine.py <version> --jit
```
Expected result: builds the current release from the bundled SDK, and older releases through `external/angelscript-engine`, and installs `angelscript-<version>[-jit]` to `~/.local/bin` (override with `--prefix`).

## Rules

- Never edit files inside `external/`.
- Never commit build directories (`build/`) or personal paths.
