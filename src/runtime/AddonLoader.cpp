#include "runtime/AddonLoader.h"

#include "runtime/AddonRegistry.h"

#include <algorithm>
#include <angelscript-cli/addon.h>
#include <iostream>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace runtime
{
namespace fs = std::filesystem;

static bool HasLibrarySuffix(std::string_view spec)
{
    for (const std::string_view suffix : {".dll", ".so", ".dylib"})
        if (spec.size() > suffix.size() && spec.ends_with(suffix))
            return true;
    return false;
}

std::optional<fs::path> ResolveAddon(std::string_view spec, std::string& error)
{
    std::error_code code;
    const bool looksLikePath = spec.find_first_of("/\\") != std::string_view::npos || HasLibrarySuffix(spec);
    if (looksLikePath)
    {
        const auto path = fs::absolute(FromUtf8(spec), code);
        if (fs::is_directory(path, code))
        {
            auto folder = path;
            if (!folder.has_filename())
                folder = folder.parent_path();
            const auto library = folder / LibraryFileName(Utf8(folder.filename()));
            if (fs::is_regular_file(library, code))
                return library;
            error = "no addon library " + Utf8(library.filename()) + " in " + Utf8(folder);
            return std::nullopt;
        }
        if (fs::is_regular_file(path, code))
            return path;
        error = "addon not found: " + std::string(spec);
        return std::nullopt;
    }

    if (!IsValidAddonName(spec))
    {
        error = "invalid addon name '" + std::string(spec) + "' (use letters, digits, '_' and '-', or give a path)";
        return std::nullopt;
    }
    const std::string name(spec);
    const auto roots = SearchRoots();
    for (const auto& root : roots)
    {
        const auto library = root / name / LibraryFileName(name);
        if (fs::is_regular_file(library, code))
            return library;
    }
    error = "addon '" + name + "' not found; looked for " + LibraryFileName(name) + " in:";
    for (const auto& root : roots)
        error += "\n  " + Utf8(root / name);
    error += "\nInstall it with: angelscript addon install <user/repo>";
    return std::nullopt;
}

#if defined(_WIN32)
static void* OpenLibrary(const fs::path& path, std::string& error)
{
    void* handle = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!handle)
        error = "Windows error " + std::to_string(GetLastError());
    return handle;
}
static void* FindSymbol(void* handle, const char* name)
{
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle), name));
}
static void CloseLibrary(void* handle)
{
    FreeLibrary(static_cast<HMODULE>(handle));
}
#else
static void* OpenLibrary(const fs::path& path, std::string& error)
{
    void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle)
    {
        const char* reason = dlerror();
        error = reason ? reason : "dlopen failed";
    }
    return handle;
}
static void* FindSymbol(void* handle, const char* name)
{
    return dlsym(handle, name);
}
static void CloseLibrary(void* handle)
{
    dlclose(handle);
}
#endif

static void HostLog(int level, const char* message)
{
    const char* label = level <= 0 ? "error" : level == 1 ? "warning" : "info";
    std::cerr << "addon " << label << ": " << (message ? message : "") << '\n';
}

AddonSet::~AddonSet()
{
    for (auto it = handles.rbegin(); it != handles.rend(); ++it)
        CloseLibrary(*it);
}

bool AddonSet::LoadAll(asIScriptEngine& engine, std::span<const std::string_view> specs)
{
    return std::ranges::all_of(specs, [&](std::string_view spec) { return Load(engine, spec); });
}

bool AddonSet::Load(asIScriptEngine& engine, std::string_view spec)
{
    using GetInfo = const asc_addon_info* (*)();
    using Register = int (*)(asIScriptEngine*, const asc_host_api*);

    std::string error;
    const auto library = ResolveAddon(spec, error);
    if (!library)
    {
        std::cerr << error << '\n';
        return false;
    }
    void* handle = OpenLibrary(*library, error);
    if (!handle)
    {
        std::cerr << "Could not load the addon " << Utf8(*library) << ": " << error << '\n';
        return false;
    }

    const auto getInfo = reinterpret_cast<GetInfo>(FindSymbol(handle, "asc_addon_get_info"));
    const auto registerAddon = reinterpret_cast<Register>(FindSymbol(handle, "asc_addon_register"));
    const asc_addon_info* info = getInfo && registerAddon ? getInfo() : nullptr;
    std::string reject;
    if (!info || !info->name)
        reject = "it does not export asc_addon_get_info and asc_addon_register";
    else if (info->abi != ASC_ADDON_ABI)
        reject =
            "it uses addon ABI " + std::to_string(info->abi) + " and this CLI uses " + std::to_string(ASC_ADDON_ABI);
    else if (info->angelscript_version != ANGELSCRIPT_VERSION)
        reject = "it was built for AngelScript " + std::to_string(info->angelscript_version) + " and this CLI uses " +
                 std::to_string(ANGELSCRIPT_VERSION);
    if (!reject.empty())
    {
        CloseLibrary(handle);
        std::cerr << "Rejected the addon " << Utf8(*library) << ": " << reject << '\n';
        return false;
    }

    handles.push_back(handle);
    directories.push_back(Utf8(library->parent_path()));
    asc_host_api host{};
    host.abi = ASC_ADDON_ABI;
    host.size = sizeof(host);
    host.angelscript_version = ANGELSCRIPT_VERSION;
    host.angelscript_options = asGetLibraryOptions();
    host.active_context = asGetActiveContext;
    host.log = HostLog;
    host.addon_dir = directories.back().c_str();
    const int result = registerAddon(&engine, &host);
    if (result < 0)
    {
        std::cerr << "The addon " << info->name << " failed to register (code " << result << ")\n";
        return false;
    }
    return true;
}
} // namespace runtime
