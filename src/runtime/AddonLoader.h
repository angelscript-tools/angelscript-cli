#pragma once

#include <angelscript.h>
#include <deque>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace runtime
{
/** @brief Finds the shared library of an addon given as a folder or file path, or as a name. */
std::optional<std::filesystem::path> ResolveAddon(std::string_view spec, std::string& error);

/**
 * @brief Owns the addon libraries loaded into the process and unloads them on destruction.
 * @note Declare it before the engine so that it is destroyed after it: the engine may still hold
 *       function pointers into an addon while it shuts down.
 */
class AddonSet
{
  public:
    AddonSet() = default;
    AddonSet(const AddonSet&) = delete;
    AddonSet& operator=(const AddonSet&) = delete;
    ~AddonSet();

    /** @brief Loads each addon, checks it and lets it register on the engine; prints why and returns false on failure.
     */
    bool LoadAll(asIScriptEngine& engine, std::span<const std::string_view> specs);

  private:
    bool Load(asIScriptEngine& engine, std::string_view spec);

    std::vector<void*> handles;
    std::deque<std::string> directories;
};
} // namespace runtime
