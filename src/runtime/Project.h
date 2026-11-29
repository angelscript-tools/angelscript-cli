#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace runtime
{
/** @brief What a project's `as.json` declares that the CLI acts on. */
struct Project
{
    std::filesystem::path file;
    std::vector<std::string> addons; // Names as written, and paths made absolute against the file's folder.
};

/**
 * @brief Finds `as.json` in `start` or the nearest parent folder and reads its `"addons"` array.
 * @param[in] start A folder to begin at; a file path begins at its folder.
 * @param[out] error Why an `as.json` that was found could not be used; empty when none was found or it is fine.
 * @return std::nullopt when there is no `as.json` or it is invalid (check `error`).
 * @note Other keys are ignored, so the file can grow into the package manifest planned in docs/ROADMAP.md.
 */
std::optional<Project> FindProject(const std::filesystem::path& start, std::string& error);

/**
 * @brief The addons to load for a run: those of the nearest as.json first, then the `--addon` values, each once.
 * @param[in] start The script's path, or the folder to search from.
 * @param[in] ignoreProject True to skip as.json (`--no-project`).
 * @param[in] flagged The `--addon` values in command-line order.
 * @return The names and paths, or std::nullopt after printing why an as.json could not be used.
 */
std::optional<std::vector<std::string>> CollectAddonSpecs(const std::filesystem::path& start, bool ignoreProject,
                                                          std::span<const std::string_view> flagged);

/** @brief Whether an addon value is a path (it has a separator or a library suffix) rather than a name. */
bool IsAddonPath(const std::string& value);
} // namespace runtime
