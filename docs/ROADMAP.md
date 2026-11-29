# Roadmap

## Phase 2 · Package management

Each project has an `as.json` manifest with `name`, `version` and a `dependencies` map. Each key is a GitHub repository in `user/repo` form and its value is a tag. The package manager accepts `user/repo@tag`, resolves the tag to a commit, then fetches the GitHub tarball for that commit. It installs the contents under `as_modules/<user>/<repo>/`.

Commit `as.lock` with the project. Each entry records the repository, tag, resolved commit and SHA-256 of the archive. Reinstalls use the locked commit and verify the archive hash before extraction. An explicit dependency update can resolve a tag again and replace its lock entry. Cache verified archives by hash so locked projects can reinstall offline. Report which dependency is missing if the cache cannot satisfy an offline install.

Use the existing `IncludeResolver`. For `#include "user/repo/file.as"`, try the matching dependency and its subpath under the project's `as_modules` directory before the existing relative lookup from the containing script. [ScriptLoader.h](../src/runtime/ScriptLoader.h)

Extend the existing command registry. [Commands.cpp](../src/cli/Commands.cpp)

- **init** creates a starter manifest.
- **install** restores the dependency tree from the manifest and lockfile. With a `user/repo@tag` argument it adds the dependency and updates the lock.
- **run** continues to run explicit scripts and uses the project-aware include resolver when the script belongs to a project.

Native addons ([ADDONS.md](ADDONS.md)) already have their own `angelscript addon install user/repo@tag`, which downloads the release archive of an addon for the host platform and unpacks it under `~/.angelscript/addons/<name>/`. The package manager would fold that into `install`, with `as.json` listing both script packages and addons, and would pin the addon's checksum in `as.lock`.

The installer runs no package scripts. Pin hashes in the lockfile, validate package paths before extraction and reject entries that can escape the destination.

### Open questions

- Should the first release resolve transitive dependencies? If so, how should it handle two tags for the same repository?
- How should projects choose a default script for run, and how should nested manifests affect project discovery?
- Where should the cache live on each OS, and when should unused archives be pruned?

## Phase 3 · Environment profiles

`as.json` gains `"engine"` (an AngelScript version, checked against `asc --version` and later selected through the [angelscript-engine](https://github.com/angelscript-tools/angelscript-engine) legacy builds) and named `"profiles"` (each combining an engine version and addons). Choose a profile with `--profile <name>` or `ASC_PROFILE`; top-level `"addons"` continues to work as the default profile. `asc env show` prints the resolved profile. The goal is that the terminal and VS Code F5 run the same reproducible environment, without generating a binary.

### Open questions

- What happens when `engine` differs from the installed release? Error with the install hint, never a silent switch.

## Phase 4 · `asc pack`

Self-contained executables with no C++ compiler:

- The stub is the released `asc` binary. `asc pack` copies it and appends a payload: a JSON manifest (profile, addons, script names) plus optional files, followed by a fixed trailer (`ASCPACK1` magic, payload offset, payload size, and SHA-256 of the payload).
- At startup the binary reads its own last bytes (`GetModuleFileNameW` on Windows, `/proc/self/exe` on Linux, `_NSGetExecutablePath` on macOS). With no trailer, it behaves as the plain CLI.
- `asc pack --env [--profile x] -o runner.exe`: dropping a `.as` script onto the executable runs it in that environment; it pauses before exit only when it owns its console (Windows: `GetConsoleProcessList` lists this process as the only one attached to the console), so a double click does not flash and vanish.
- `asc pack main.as -o app.exe`: embeds the script as well, or the `SaveByteCode` output (bound to the AngelScript version, so source is the default; whether one file can serve 32-bit and 64-bit hosts is a pack-format choice to settle then).
- Addon libraries ship beside the executable or are extracted to a per-hash cache folder.
- Known limit: appending breaks an Authenticode or macOS signature; sign after packing.

### Timing

Build Phases 3 and 4 when the JIT reaches a stable milestone — defined as a JIT 1.0 that passes the full suite on x64 and arm64 — so "compile your AngelScript script to a fast native executable" ships with the JIT.

## JIT

`JitProvider` selects the JIT at build time (`ANGELSCRIPT_CLI_JIT`). The default is `NullJit`, the interpreter. `-DANGELSCRIPT_CLI_JIT=angelsea` builds [angelscript-jit](https://github.com/angelscript-tools/angelscript-jit) in, a fork of [angelsea](https://github.com/asumagic/angelsea) that is kept working on the current AngelScript release, and passes the whole test suite on Windows x64 and Linux x64 with AngelScript 2.37, 2.38 and 2.39. The fork exists because upstream angelsea dropped the script exceptions that application functions raise (an out of bounds array index), so a hot function crashed instead of reporting the error; it also adds a differential test that runs every script on the interpreter and with the JIT and compares the output. The interpreter stays active in DAP sessions and with `--no-jit`, because angelsea does not preserve breakpoints, stepping or inspection (it compiles without line cues).

The three existing AngelScript JITs, read from their sources:

| JIT | Backend and targets | AngelScript | License | What it lacks |
| --- | --- | --- | --- | --- |
| [angelsea](https://github.com/asumagic/angelsea) (used here as [angelscript-jit](https://github.com/angelscript-tools/angelscript-jit)) | C translated to native code by MIR. Windows (MSVC, MinGW) and Linux x86-64; arm64 on Linux and macOS (experimental). | 2.33 and later (`asIJITCompiler` V1 up to 2.36, `asIJITCompilerV2` from 2.37); angelsea pins 2.38.0 and angelscript-jit pins 2.39.0; 2.38 and 2.39 have the same bytecodes and JIT interface. | BSD-2-Clause (MIR and fmt: MIT) | Alpha. Falls back to the interpreter for `SUSPEND`, `CallPtr`, `FuncPtr`, `ALLOC`/`FREE`, list and `POW` instructions. No 32-bit x86 and no macOS x64. Needs a fork of MIR. Reads the engine's internal headers. |
| [BlindMindStudios JIT](https://github.com/BlindMindStudios/AngelScript-JIT-Compiler) | Hand-written x86 and x86-64 emitter for Windows and Linux. | 2.31.0 (`asIJITCompiler`, the first interface). | MIT | Unmaintained since 2016. It predates `asBC_TryBlock` (try/catch, 2.33), has open x64 call bugs, and has no arm64. |
| [sven_jit](https://github.com/DrAbcOfficial/sven_jit) | A Metamod plugin for the Sven Co-op server over `angelscript_jit_x86` (AsmJit). 32-bit x86 only. | 2.36.1 | GPL-3.0 | Not a library: it patches Sven Co-op's own AngelScript. GPL would make a binary that links it GPL, and it has no x64 or arm64. |

Only angelsea fits this CLI, through the fork: it is a library, its license is compatible with MIT, and it supports the current engine. Before it can be enabled by default it needs the debugger fixtures with a JIT-aware policy, release builds for each target, and a beta release.
