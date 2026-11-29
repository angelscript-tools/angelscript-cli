---
name: addon-abi
description: Use when modifying include/angelscript-cli/addon.h, addon compatibility checks, or addon ABI documentation.
---

# Native Addon ABI

The host-addon C contract lives in `include/angelscript-cli/addon.h` (`ASC_ADDON_ABI`, currently `1`).

## When to Bump `ASC_ADDON_ABI`

- Bump `ASC_ADDON_ABI` only when `include/angelscript-cli/addon.h` changes incompatibly: modifying or removing fields of `asc_addon_info` or `asc_host_api`, or changing `asc_addon_get_info` / `asc_addon_register` signatures or semantics.
- Appending new fields at the end of `asc_host_api` does not require an ABI bump because `asc_host_api::size` carries `sizeof(asc_host_api)`. The loader sets `host.size = sizeof(host)` (`src/runtime/AddonLoader.cpp`), so an addon that can be loaded by an older CLI must check `size` before it reads an appended field.

## Runtime and Install Checks

Keep all ABI and AngelScript version gates consistent:
- `src/runtime/AddonLoader.cpp` (`AddonSet::Load`): rejects an addon if `asc_addon_get_info` / `asc_addon_register` are missing, `info->abi != ASC_ADDON_ABI`, or `info->angelscript_version != ANGELSCRIPT_VERSION`, and populates `asc_host_api` (`abi`, `size`, `angelscript_version`, `angelscript_options`, `active_context`, `log`, `addon_dir`).
- `src/runtime/AddonInstall.cpp` (`Validate`) and `src/cli/AddonCommand.cpp` (`Status`): validate `addon.json` `abi == ASC_ADDON_ABI` and, only when the manifest's `angelscript` value is nonempty, that it matches the CLI's AngelScript version.
- `tests/addons/sample/` and `tests/CMakeLists.txt`: `sample` tests valid loading (`sample_abi = 1`) and `badabi` (`SAMPLE_BAD_ABI`) tests rejection on ABI mismatch (`cli-addon-abi`). When `ASC_ADDON_ABI` changes, update `sample_abi` and the `badabi` value in `tests/CMakeLists.txt`, the expected messages in `tests/integration.cmake` (the `ABI 2 ... uses 1` check around line 139 and the install check around line 199), and the manifest values of the install fixtures.

## Documentation and Verification

1. Update `docs/ADDONS.md` and `docs/ADDONS.es.md` together whenever the ABI number, `addon.json` schema, search order, or addon commands change.
2. Build and run the addon tests:
   ```sh
   cmake --preset <preset>
   cmake --build --preset <preset>
   ctest --preset <preset> -R addon
   ```
   Expected result: `cli-addon`, `cli-addon-name`, `cli-addon-dump`, `cli-addon-abi`, `cli-addon-missing`, `cli-addon-unknown`, `cli-addon-only-addons`, and `cli-addon-manage` (when `curl` and `tar` exist) pass.
