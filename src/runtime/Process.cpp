#include "runtime/Process.h"

#include <cerrno>
#include <cstring>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace runtime
{
#if defined(_WIN32)
/** Quotes one argument with the rules CommandLineToArgvW and the MSVC runtime read back. */
static std::wstring QuoteArgument(const std::wstring& argument)
{
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos)
        return argument;
    std::wstring quoted = L"\"";
    std::size_t backslashes = 0;
    for (const wchar_t c : argument)
    {
        if (c == L'\\')
        {
            ++backslashes;
            continue;
        }
        if (c == L'"')
            quoted.append(backslashes * 2 + 1, L'\\');
        else
            quoted.append(backslashes, L'\\');
        backslashes = 0;
        quoted += c;
    }
    quoted.append(backslashes * 2, L'\\');
    quoted += L'"';
    return quoted;
}

static std::wstring Widen(const std::string& text)
{
    if (text.empty())
        return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), size);
    return wide;
}

int RunProcess(std::span<const std::string> argv, const std::filesystem::path& workingDirectory, std::string& error)
{
    error.clear();
    if (argv.empty())
    {
        error = "no program to run";
        return -1;
    }
    std::wstring commandLine;
    for (const auto& argument : argv)
    {
        if (!commandLine.empty())
            commandLine += L' ';
        commandLine += QuoteArgument(Widen(argument));
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION info{};
    const wchar_t* directory = workingDirectory.empty() ? nullptr : workingDirectory.c_str();
    if (!CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, TRUE, 0, nullptr, directory, &startup, &info))
    {
        error = "could not start " + argv.front() + " (Windows error " + std::to_string(GetLastError()) + ")";
        return -1;
    }
    WaitForSingleObject(info.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(info.hProcess, &code);
    CloseHandle(info.hThread);
    CloseHandle(info.hProcess);
    return static_cast<int>(code);
}
#else
int RunProcess(std::span<const std::string> argv, const std::filesystem::path& workingDirectory, std::string& error)
{
    error.clear();
    if (argv.empty())
    {
        error = "no program to run";
        return -1;
    }
    std::vector<char*> arguments;
    for (const auto& argument : argv)
        arguments.push_back(const_cast<char*>(argument.c_str()));
    arguments.push_back(nullptr);

    // fork and execvp keep the arguments as a vector (no shell), and let the child enter its working directory first.
    const pid_t child = fork();
    if (child < 0)
    {
        error = std::string("could not fork: ") + std::strerror(errno);
        return -1;
    }
    if (child == 0)
    {
        if (!workingDirectory.empty() && chdir(workingDirectory.c_str()) != 0)
            _exit(126);
        execvp(arguments[0], arguments.data());
        _exit(127);
    }
    int status = 0;
    if (waitpid(child, &status, 0) < 0)
    {
        error = std::string("could not wait: ") + std::strerror(errno);
        return -1;
    }
    if (WIFEXITED(status))
    {
        if (WEXITSTATUS(status) == 127)
            error = "could not start " + argv.front();
        return WEXITSTATUS(status) == 127 ? -1 : WEXITSTATUS(status);
    }
    return 1;
}
#endif
} // namespace runtime
