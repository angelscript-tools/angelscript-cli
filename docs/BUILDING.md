# Building

**[English](BUILDING.md)** | **[Español](BUILDING.es.md)**

Use a C++20 compiler, CMake 3.21+ and Ninja. Use an x64 developer terminal for MSVC. Node.js enables the DAP test. Use an x86 developer terminal (`amd64_x86`) for **windows-x86**, and install `g++-multilib` for **linux-x86**. Choose **windows-x64**, **windows-x86**, **linux-x64**, **linux-x86**, **linux-arm64** or **macos**.

```sh
git clone https://github.com/angelscript-tools/angelscript-cli.git
cd angelscript-cli
git submodule update --init
cmake --preset windows-x64
cmake --build --preset windows-x64
ctest --preset windows-x64
```

The `--dump-predefined` stub dumper comes from [angelscript-api-dumper](https://github.com/angelscript-tools/angelscript-api-dumper) (`external/angelscript-api-dumper`); the build uses only its `include/` directory, so its nested submodules do not need to be initialized.

## JIT (optional)

The interpreter is the default. The JIT is [angelscript-jit](https://github.com/angelscript-tools/angelscript-jit), a fork of [angelsea](https://github.com/asumagic/angelsea) kept working on the current AngelScript release. It needs AngelScript 2.33 or later and a 64-bit Windows or Linux x86-64 target, or arm64 (experimental). Fetch its dependencies and set the option:

```sh
git submodule update --init external/angelscript-jit
git -C external/angelscript-jit submodule update --init vendor/mir vendor/fmt
cmake --preset windows-x64 -DANGELSCRIPT_CLI_JIT=angelsea
```

`angelscript --version` then contains `jit: angelsea`. `--no-jit` and debugger sessions (`--dap-port`) keep using the interpreter. The JIT is alpha software; [the roadmap](ROADMAP.md) compares it with the other AngelScript JITs.

## Ahead of time

To skip the JIT compile at start-up, compile the script ahead of time. `--aot-export` writes the C, you build it with clang or gcc, and `--aot` loads it (use `-DASEA_ABI_MSVC=1` and a `.dll` on Windows):

```sh
angelscript --aot-export game game.as
clang -shared -O2 -DASEA_SUPPORT=1 -fPIC game.c -o game.so
angelscript --aot game game.as
```

The library only fits the same build of the CLI and the same script; otherwise its functions are skipped and run normally.

## Other AngelScript releases

The current release builds as it is. Older ones are downloaded, checked against a SHA-256 and patched by [angelscript-engine](https://github.com/angelscript-tools/angelscript-engine) (`external/angelscript-engine`):

```sh
python scripts/build-engine.py 2.36.1
python scripts/build-engine.py 2.39.0 --jit
```

Every release also publishes a build for each supported AngelScript release (and a JIT build from 2.33), and the Windows setup offers them. [ENGINE_VERSIONS.md](https://github.com/angelscript-tools/angelscript-engine/blob/main/docs/ENGINE_VERSIONS.md) lists what each one supports. The release workflow publishes with the repository token, and a release created that way does not start another workflow, so these builds start only through a manual run: Actions > Engine builds > Run workflow, with the release tag.

## Pinned dependencies

Every submodule in `external/` is pinned to the commit of a stable release tag, never a development branch. The gitlink is the pin, `tag =` in [`.gitmodules`](../.gitmodules) names it, and CI checks that they match (`scripts/check-submodule-pins.py`). Exceptions live in [`scripts/submodule-pins.json`](../scripts/submodule-pins.json) with a reason. Never run `git submodule update --remote`. Stage the moved submodule and `.gitmodules` (`git add`) before running the gate: it compares the tag with the recorded gitlink and fails when the checkout differs.

To bump a submodule to a new stable tag:

```sh
git -C external/<name> fetch --tags
git -C external/<name> checkout <tag>
```

Update `tag = <tag>` for that submodule in [`.gitmodules`](../.gitmodules), then run the gate:

```sh
python scripts/check-submodule-pins.py --report
```
