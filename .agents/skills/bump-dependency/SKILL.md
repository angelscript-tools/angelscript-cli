---
name: bump-dependency
description: Use when updating one of the pinned git submodules in external/ to a new stable release tag.
---

# Bump a Pinned Submodule

Every submodule in `external/` is pinned by its gitlink to a stable release tag named by `tag =` in `.gitmodules`.

## Steps

1. Fetch tags inside the target submodule (`angelscript`, `angelscript-api-dumper`, `angelscript-dap`, `angelscript-engine`, or `angelscript-jit`) and check out the target stable tag (no `-rc`, `-beta`, `-alpha`, `-dev`, `-pre`, `-snapshot`):
   ```sh
   git -C external/<name> fetch --tags
   git -C external/<name> checkout <tag>
   ```
   Expected result: `external/<name>` HEAD points to the peeled commit of `<tag>`.
2. Update `tag = <tag>` under `[submodule "external/<name>"]` in `.gitmodules` to match.
3. Stage the new gitlink and `.gitmodules` (`git add external/<name> .gitmodules`); the gate compares the indexed gitlink, so it fails before this step. Then run the pin gate from the repository root:
   ```sh
   python scripts/check-submodule-pins.py --report
   ```
   Expected result: exit code `0`, printing `ok   external/<name>: <tag>` for every submodule (or `skip` only if listed with a reason in `scripts/submodule-pins.json`).
4. Rebuild and run the suite using the `build-and-test` skill (`cmake --build --preset <preset>` and `ctest --preset <preset>`).
   Expected result: clean build and all tests passing against the updated dependency.

## Rules

- Never run `git submodule update --remote`.
- Never edit files inside `external/`.
- Only use `scripts/submodule-pins.json` (`{"external/<name>": "<reason>"}`) for an explicit, justified exception.
- Only the user commits or pushes the updated gitlink and `.gitmodules`.
