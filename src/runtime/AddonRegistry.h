#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace runtime
{
/** @brief What `addon.json` says about an addon. Missing optional fields stay empty or zero. */
struct AddonManifest
{
    std::string name;
    std::string version;
    std::string description;
    std::string angelscript; // The AngelScript release it was built for; empty when the file does not say.
    int abi = 0;
};

/** @brief One addon folder found in a search root. */
struct InstalledAddon
{
    std::filesystem::path root;
    std::filesystem::path folder;
    std::filesystem::path library;
    std::filesystem::path stub; // Empty when the folder has no .as.predefined file.
    std::optional<AddonManifest> manifest;
    std::string manifestError;
    std::string name; // The folder name, which is the name `--addon` takes.
};

/** @brief UTF-8 text of a path, whatever the platform's native encoding. */
std::string Utf8(const std::filesystem::path& path);

/** @brief The path that UTF-8 text names. */
std::filesystem::path FromUtf8(std::string_view text);

/** @brief The environment variable's value, or an empty string when it is unset. */
std::string EnvironmentValue(const char* name);

/** @brief The shared library file name of an addon on this platform: `<name>.dll`, `lib<name>.so` or `lib<name>.dylib`.
 */
std::string LibraryFileName(const std::string& name);

/** @brief Whether the text is a valid addon name: letters, digits, '_' and '-'. */
bool IsValidAddonName(std::string_view name);

/** @brief The folder `addon install` writes to: `ASC_ADDON_HOME`, else `~/.angelscript/addons`. */
std::filesystem::path InstallRoot();

/** @brief The folders an addon name is searched in, in order, including the install folder. */
std::vector<std::filesystem::path> SearchRoots();

/** @brief Reads `<folder>/addon.json`; on failure fills `error` and returns std::nullopt. */
std::optional<AddonManifest> ReadManifest(const std::filesystem::path& folder, std::string& error);

/** @brief Every addon folder in the search roots (and in `extraRoot` when not empty), once per distinct folder. */
std::vector<InstalledAddon> ScanInstalled(const std::filesystem::path& extraRoot = {});
} // namespace runtime
