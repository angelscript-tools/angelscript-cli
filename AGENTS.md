# AngelScript CLI (`asc`)

`angelscript-cli` (`angelscript`, `asc`) is a C++20 CLI that runs, checks, and debugs standalone AngelScript scripts and loads native addons.

## Repository Layout

| Path | Contents |
| --- | --- |
| `src/cli/` | CLI argument parsing and subcommands (`addon`, `check`, `run`, etc.) |
| `src/runtime/` | Engine setup, script execution, stdlib, sockets, JIT, addon loading/install |
| `src/debug/` | DAP session adapter (`DapSession`) |
| `include/angelscript-cli/` | Public native addon C ABI header (`addon.h`) |
| `tests/` | Unit tests (`tests/unit/`), integration cases (`tests/integration.cmake`), DAP test (`tests/dap/`), test addons (`tests/addons/sample/`) |
| `docs/` | English and Spanish documentation (`*.md`, `*.es.md`), roadmap |
| `scripts/` | Pin gate (`check-submodule-pins.py`), engine builder (`build-engine.py`), installers, packaging |
| `external/` | Pinned submodules (`angelscript`, `angelscript-dap`, `angelscript-engine`, `angelscript-jit`) |

## Build and Test

Use a C++20 compiler, CMake 3.21+, and Ninja (see [docs/BUILDING.md](docs/BUILDING.md)). Presets: `windows-x64`, `windows-x86`, `linux-x64`, `linux-x86`, `linux-arm64`, `macos`.

```sh
git submodule update --init
cmake --preset windows-x64
cmake --build --preset windows-x64
ctest --preset windows-x64
```

- Optional JIT (`external/angelscript-jit` with `vendor/mir` and `vendor/fmt`): configure with `-DANGELSCRIPT_CLI_JIT=angelsea`.
- Other AngelScript releases: `python scripts/build-engine.py <version>` (add `--jit` for JIT builds).

## Code, Pin, and Hygiene Rules

- **C++ style**: C++20, RAII, smart pointers, zero warnings (`/W4 /WX` on MSVC; `-Wall -Wextra -Wpedantic -Werror` on GCC/Clang). Follow `.clang-format` (Allman, 4 spaces, 120 columns), `.clang-tidy`, and `.editorconfig` (LF). Format Python with `ruff format`.
- **Pinned dependencies**: Every submodule in `external/` is pinned by its gitlink to a stable release tag named by `tag =` in `.gitmodules`. CI runs `python scripts/check-submodule-pins.py --report`. Exceptions live in `scripts/submodule-pins.json` with a reason. Never run `git submodule update --remote`, and never edit files inside `external/`.
- **Docs and i18n**: English everywhere; keep existing Spanish mirrors (`docs/*.es.md`) in sync when editing a mirrored document. Keep `CHANGELOG.md` in Keep a Changelog format with a `**Full Changelog**` link line.
- **Privacy**: Never commit personal paths, emails, or usernames in source, tests, fixtures, or docs.
- **Git**: Only the user commits, tags, or pushes. Commit format: `type(scope): short imperative description` without a trailing period.

## Skills

- [build-and-test](.agents/skills/build-and-test/SKILL.md) — Configure, build, and run unit, integration, and DAP tests (with optional JIT and legacy engine builds).
- [bump-dependency](.agents/skills/bump-dependency/SKILL.md) — Update a pinned submodule in `external/` to a new stable tag and verify the pin gate.
- [release](.agents/skills/release/SKILL.md) — Prepare a version bump and changelog entry for the automated `main` release workflow.
- [addon-abi](.agents/skills/addon-abi/SKILL.md) — Change `ASC_ADDON_ABI` safely, verify `AddonLoader.cpp` checks, and sync `docs/ADDONS.md` and `docs/ADDONS.es.md`.
