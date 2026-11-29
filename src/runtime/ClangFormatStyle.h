#pragma once

#include <angelscript-api-dumper/api_dumper.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace runtime
{
/** @brief Reads supported `.clang-format` keys, using dumper defaults for the rest. */
as_api_dumper::DumpOptions ParseClangFormat(std::string_view text);

/** @brief Loads an explicit UTF-8 file or folder path, or searches from the current directory when path is empty. */
std::optional<as_api_dumper::DumpOptions> LoadClangFormat(std::string_view path, std::string& error);
} // namespace runtime
