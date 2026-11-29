---
name: release
description: Use when preparing a new angelscript-cli version bump and changelog entry for the automated release workflow.
---

# Prepare a Release

`.github/workflows/release.yml` runs automatically after `CI` (`ci.yml`) succeeds on a push to `main`. If `v<version>` from `CMakeLists.txt` has no GitHub release yet, the workflow creates the tag and release using the matching `CHANGELOG.md` section and uploads the `CI` archives, installers, and `SHA256SUMS`. `.github/workflows/engine-builds.yml` attaches per-engine builds and updated Windows setups. The release is created with `github.token`, whose events do not start other workflows, so run it by hand after the release exists: Actions > Engine builds > Run workflow, input `tag` set to `v<version>`.

## Steps

1. Update the version in `CMakeLists.txt`:
   `project(angelscript-cli VERSION X.Y.Z LANGUAGES CXX)`
2. Move `[Unreleased]` notes in `CHANGELOG.md` into a new `## [X.Y.Z] - YYYY-MM-DD` section (Keep a Changelog format: `### Added`, `### Changed`, `### Fixed`) with a non-empty body and a link line at the end of the section:
   `**Full Changelog**: https://github.com/angelscript-tools/angelscript-cli/compare/v<prev>...vX.Y.Z`
   (`release.yml` fails if `## [X.Y.Z]` is missing or empty, and `ci.yml` verifies `angelscript --version` matches `X.Y.Z`.)
3. Verify the submodule pin gate and full build/test suite pass locally before handing off:
   ```sh
   python scripts/check-submodule-pins.py --report
   cmake --preset <preset>
   cmake --build --preset <preset>
   ctest --preset <preset>
   ```
   Expected result: exit code `0` from the pin gate and all CTest targets passing.
4. Hand off to the user to commit and push to `main`.

## Rules

- Never run `git commit`, `git tag`, or `git push`; only the user commits, pushes, or creates manual tags.
- Keep `CHANGELOG.md` free of personal paths, emails, or usernames.
- Do not change the `## [X.Y.Z]` heading format; `release.yml` parses `^## [<version>]` literally.
