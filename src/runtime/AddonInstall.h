#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace runtime
{
/** @brief A GitHub repository, with the release tag when the user wrote `user/repo@tag`. */
struct RepoSpec
{
    std::string user;
    std::string repo;
    std::string tag; // Empty means the latest release.
};

/** @brief Reads `user/repo` or `user/repo@tag`; std::nullopt for anything else (a path, a URL, odd characters). */
std::optional<RepoSpec> ParseRepoSpec(std::string_view text);

/** @brief The operating system in a release asset name: `windows`, `linux` or `macos`. */
std::string AssetSystem();

/** @brief The architecture in a release asset name: `x64`, `x86` or `arm64`. */
std::string AssetArchitecture();

/** @brief The release asset an addon repository publishes: `<repo>-as<engine>-<system>-<arch>.tar.gz`. */
std::string ReleaseAssetName(const RepoSpec& spec, std::string_view engineVersion, std::string_view system,
                             std::string_view architecture);

/** @brief The download URL of an asset under `base` (https://github.com unless ASC_ADDON_RELEASE_BASE is set). */
std::string ReleaseUrl(std::string_view base, const RepoSpec& spec, std::string_view asset);

/** @brief What `addon install` was asked to do. */
struct InstallRequest
{
    std::string source;              // `user/repo[@tag]`, a folder with addon.json, or a .tar.gz.
    bool build = false;              // Build the source instead of downloading a release.
    std::filesystem::path directory; // Install folder; empty means InstallRoot().
};

/**
 * @brief Installs an addon atomically and prints what it did to stdout and stderr.
 * @return 0 on success, 1 when the install failed (nothing was changed), 2 for a request that makes no sense.
 */
int InstallAddon(const InstallRequest& request);

/** @brief Deletes an installed addon folder; returns 0, or 1 when it is not installed. */
int RemoveAddon(const std::string& name, const std::filesystem::path& directory);
} // namespace runtime
