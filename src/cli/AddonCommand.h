#pragma once

#include <span>
#include <string_view>

namespace cli
{
/**
 * @brief Runs `angelscript addon <show|install|remove>`; `plugin` is an alias.
 * @param[in] args The arguments after the word `addon`.
 * @return The process exit code: 0 success, 1 failure, 2 invalid command line.
 */
int RunAddonCommand(std::span<const std::string_view> args);
} // namespace cli
