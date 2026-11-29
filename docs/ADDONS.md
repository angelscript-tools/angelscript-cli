# Addons

**[English](ADDONS.md)** | **[Español](ADDONS.es.md)**

An addon is a shared library that adds types and functions to the scripts the CLI runs: a graphics library, a physics engine, a database. The CLI loads it with `--addon`, so a script can call it without a C++ project of its own.

```sh
asc --addon raylib game.as
```

## Use an addon

`--addon` takes a name or a path, and can be repeated:

| Value | Meaning |
| --- | --- |
| `raylib` | The addon `raylib`, searched in the folders below |
| `build/raylib` | A folder that holds `raylib.dll` (`libraylib.so` or `libraylib.dylib` outside Windows) |
| `build/raylib/raylib.dll` | The library itself |

A name is searched in this order, as `<folder>/<name>/<library>`:

1. each folder of the `ASC_ADDON_PATH` environment variable (separated by `;` on Windows and `:` elsewhere);
2. `addons/` next to the executable;
3. `../share/angelscript-cli/addons/` from the executable (where the Linux and macOS installer puts the CLI);
4. `~/.angelscript/addons/`.

The installers keep an `addons/` folder across upgrades. The addon is loaded before the script is compiled, so its functions are visible to the compiler. If it cannot be loaded, the CLI prints why and exits with code **2**.

### Install and manage addons

```sh
asc addon install Gaftherman/angelscript-raylib          # the latest release of a GitHub repository
asc addon install Gaftherman/angelscript-raylib@v0.1.0   # a given tag
asc addon install --build Gaftherman/angelscript-raylib  # compile it here instead (git and cmake needed)
asc addon install ./my-addon                             # a folder with addon.json, or a .tar.gz
asc addon show                                           # the folders searched and what is installed
asc addon show raylib                                    # one addon: version, status, library, stub
asc addon remove raylib
```

`plugin` works as a synonym of `addon`. An addon is installed in `$ASC_ADDON_HOME`, or `~/.angelscript/addons` when that is not set (`--dir <folder>` picks another one). `addon show` prints that folder first, with the other folders it searches, and a table with each addon's version, the AngelScript release it was built for and whether it works with this CLI.

A release install downloads `<repo>-as<AngelScript version>-<windows|linux|macos>-<x64|x86|arm64>.tar.gz` from the repository's [release](https://docs.github.com/repositories/releasing-projects-on-github), and checks it against the `.sha256` file next to it when there is one. It needs `curl` and `tar`, which Windows 10 and later, macOS and Linux include. If the release has no build for your AngelScript version or system, `--build` clones the repository (with its submodules), runs `cmake` and installs `build/addon/<name>/`; run it from a Developer Command Prompt on Windows.

The install is atomic. The addon is unpacked beside its destination, checked (`addon.json`, the ABI number, the AngelScript version, the library) and only then moved into place, replacing an older version. If anything fails, nothing changes.

### Declare the addons of a project

A script cannot pass `--addon` when an editor starts it (VS Code's F5 sends only the script). Put an `as.json` next to the script, or in any folder above it:

```json
{
  "addons": [
    "raylib",
    "tools/my-addon"
  ]
}
```

The nearest `as.json` is read, a relative path is relative to that file, and the addons load before the ones given with `--addon`. `--no-project` ignores the file. Other keys are ignored: the file is the manifest that the package manager of [ROADMAP.md](ROADMAP.md) will extend.

### Editor support

`angelscript --dump-predefined --only-addons --addon raylib > raylib.as.predefined` writes the stub of the addon alone, so [AngelLSP](https://github.com/angelscript-tools/angelscript-lsp) completes and checks it next to `angelscript-cli.as.predefined` with nothing declared twice. By default the language server loads only one stub of the workspace; set `"angelscript.predefined.active": "all"` in `.vscode/settings.json` so it loads them all. Without `--only-addons` the stub holds the whole API, the addon's included. `--addon` may come before or after `--dump-predefined`, and the addons of the `as.json` in the current folder are loaded too.

## Write an addon

The contract is the header [`include/angelscript-cli/addon.h`](../include/angelscript-cli/addon.h). An addon exports two C functions and includes only `angelscript.h`: the interface of the engine is made of virtual methods, so it links no AngelScript library.

```cpp
#include <angelscript-cli/addon.h>

ASC_ADDON_INFO("sample", "0.1.0")

static int Add(int a, int b) { return a + b; }

ASC_ADDON_EXPORT int asc_addon_register(asIScriptEngine* engine, const asc_host_api* host)
{
    (void)host;
    return engine->RegisterGlobalFunction("int sample_add(int a, int b)", asFUNCTION(Add), asCALL_CDECL);
}
```

Return a negative value from `asc_addon_register` to refuse to load. A complete working example, built by the test suite, is in [`tests/addons/sample`](../tests/addons/sample).

`asc_host_api` gives the addon `active_context` (the CLI's `asGetActiveContext`, for functions called from a script), `log`, `addon_dir` (where its library sits, for its own data files) and the AngelScript version and options of the CLI.

### Rules

- **Same AngelScript.** The CLI loads an addon only if its ABI number (`ASC_ADDON_ABI`) and the AngelScript version it was compiled against equal the ones of the CLI. Build the addon against the `angelscript.h` of the release the CLI uses (`asc --version`).
- **Same compiler family.** MSVC on Windows, GCC or Clang elsewhere. A function that takes a `string` or another C++ type from the standard library relies on the layout the compiler gives it.
- **Memory stays on its side.** The Windows CLI links the C runtime statically, so each module has its own heap. Never free what the other side allocated; take `string &in` arguments, read them, and copy what you keep.
- **Pass small values.** Register functions that take `const Vector2 &in` or plain numbers, not structs by value: the native calling convention of a struct by value differs between x64 System V, Windows and arm64.
- **No threads into the engine.** Call the engine only from the thread that runs the script.
- **Do not use the AngelScript add-ons of the host.** `CScriptArray` and the other add-ons live in the CLI and are not exported; register the types you need yourself, or use the generic calling convention.

The ABI number changes only when `addon.h` changes incompatibly; the CLI then names both numbers in its error.

### Publish an addon

So that `asc addon install user/repo` works, the repository follows three conventions ([angelscript-raylib](https://github.com/Gaftherman/angelscript-raylib) is the model):

- **`addon.json`** in the addon folder. `name` is the folder and library name; `angelscript` is the release the addon was built for.

  ```json
  {
    "name": "raylib",
    "version": "0.1.0",
    "abi": 1,
    "angelscript": "2.39.0",
    "description": "…"
  }
  ```

- **A folder `<name>/`** with `addon.json`, the library (`<name>.dll`, `lib<name>.so` or `lib<name>.dylib`) and the stub `<name>.as.predefined`. A release asset is that folder in a `.tar.gz`, named `<repo>-as<AngelScript version>-<system>-<arch>.tar.gz` (no version of the addon in the name, so `releases/latest/download/` works), with a `<asset>.sha256` file next to it.
- **For `--build`**, a `CMakeLists.txt` that leaves that same folder in `build/addon/<name>/`.
