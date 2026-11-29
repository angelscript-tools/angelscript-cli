#pragma once

#include <filesystem>
#include <span>
#include <string>

namespace runtime
{
/**
 * @brief Runs a program with an argument vector (never through a shell) and waits for it.
 * @param[in] argv The program, found on PATH, then its arguments.
 * @param[in] workingDirectory Where it runs; empty keeps the current one.
 * @param[out] error Why it could not start; empty when it ran.
 * @return Its exit code, or -1 when it could not be started.
 * @note Its standard output and error are the ones of this process.
 */
int RunProcess(std::span<const std::string> argv, const std::filesystem::path& workingDirectory, std::string& error);
} // namespace runtime
