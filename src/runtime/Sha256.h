#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>

namespace runtime
{
/** @brief SHA-256 of the bytes, as 64 lowercase hexadecimal digits. */
std::string Sha256Hex(std::span<const std::byte> data);

/** @brief SHA-256 of a file's contents, or std::nullopt when it cannot be read. */
std::optional<std::string> Sha256File(const std::filesystem::path& path);
} // namespace runtime
