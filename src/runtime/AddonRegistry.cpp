#include "runtime/AddonRegistry.h"

#include "runtime/MiniJson.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace runtime
{
namespace fs = std::filesystem;

std::string Utf8(const fs::path& path)
{
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

fs::path FromUtf8(std::string_view text)
{
    return fs::path(std::u8string(text.begin(), text.end()));
}

std::string EnvironmentValue(const char* name)
{
#if defined(_WIN32)
    char* value = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&value, &size, name) != 0 || !value)
        return {};
    std::string result(value);
    std::free(value);
    return result;
#else
    const char* value = std::getenv(name);
    return value ? value : "";
#endif
}

std::string LibraryFileName(const std::string& name)
{
#if defined(_WIN32)
    return name + ".dll";
#elif defined(__APPLE__)
    return "lib" + name + ".dylib";
#else
    return "lib" + name + ".so";
#endif
}

bool IsValidAddonName(std::string_view name)
{
    return !name.empty() &&
           std::ranges::all_of(name, [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-'; });
}

static fs::path ExecutableDirectory()
{
    std::error_code ignored;
#if defined(_WIN32)
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;)
    {
        const DWORD size = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (size == 0)
            return {};
        if (size < buffer.size())
        {
            buffer.resize(size);
            break;
        }
        buffer.resize(buffer.size() * 2);
    }
    return fs::path(buffer).parent_path();
#elif defined(__APPLE__)
    std::string buffer(4096, '\0');
    auto size = static_cast<std::uint32_t>(buffer.size());
    if (_NSGetExecutablePath(buffer.data(), &size) != 0)
        return {};
    return fs::weakly_canonical(fs::path(buffer.c_str()), ignored).parent_path();
#else
    return fs::read_symlink("/proc/self/exe", ignored).parent_path();
#endif
}

fs::path InstallRoot()
{
    if (const std::string home = EnvironmentValue("ASC_ADDON_HOME"); !home.empty())
        return FromUtf8(home);
#if defined(_WIN32)
    const std::string user = EnvironmentValue("USERPROFILE");
#else
    const std::string user = EnvironmentValue("HOME");
#endif
    return user.empty() ? fs::path() : FromUtf8(user) / ".angelscript" / "addons";
}

std::vector<fs::path> SearchRoots()
{
    std::vector<fs::path> roots;
    if (const std::string list = EnvironmentValue("ASC_ADDON_PATH"); !list.empty())
    {
#if defined(_WIN32)
        constexpr char separator = ';';
#else
        constexpr char separator = ':';
#endif
        std::string_view rest = list; // `list` outlives the loop, so the views stay valid.
        while (!rest.empty())
        {
            const auto cut = rest.find(separator);
            const auto part = rest.substr(0, cut);
            if (!part.empty())
                roots.push_back(FromUtf8(part));
            rest = cut == std::string_view::npos ? std::string_view{} : rest.substr(cut + 1);
        }
    }
    if (const auto exeDir = ExecutableDirectory(); !exeDir.empty())
    {
        roots.push_back(exeDir / "addons");
        roots.push_back(exeDir.parent_path() / "share" / "angelscript-cli" / "addons");
    }
    if (const auto install = InstallRoot(); !install.empty())
        roots.push_back(install);
    return roots;
}

std::optional<AddonManifest> ReadManifest(const fs::path& folder, std::string& error)
{
    std::ifstream input(folder / "addon.json", std::ios::binary);
    if (!input)
    {
        error = "no addon.json in " + Utf8(folder);
        return std::nullopt;
    }
    std::ostringstream text;
    text << input.rdbuf();
    std::string parseError;
    const auto root = json::Parse(text.str(), parseError);
    if (!root || root->kind != json::Value::Kind::Object)
    {
        error = "addon.json is not valid: " + (root ? std::string("it must be an object") : parseError);
        return std::nullopt;
    }
    AddonManifest manifest;
    const auto text_of = [&](std::string_view key, std::string& out)
    {
        const auto* value = root->Find(key);
        if (value && value->kind == json::Value::Kind::String)
            out = value->string;
    };
    text_of("name", manifest.name);
    text_of("version", manifest.version);
    text_of("description", manifest.description);
    text_of("angelscript", manifest.angelscript);
    if (const auto* abi = root->Find("abi"); abi && abi->kind == json::Value::Kind::Number)
        manifest.abi = static_cast<int>(abi->number);
    if (!IsValidAddonName(manifest.name))
    {
        error = "addon.json needs a \"name\" of letters, digits, '_' and '-'";
        return std::nullopt;
    }
    return manifest;
}

std::vector<InstalledAddon> ScanInstalled(const fs::path& extraRoot)
{
    std::vector<InstalledAddon> found;
    std::vector<fs::path> roots = SearchRoots();
    if (!extraRoot.empty())
        roots.insert(roots.begin(), extraRoot);
    std::vector<fs::path> seen;
    std::error_code code;
    for (const auto& root : roots)
    {
        const auto canonical = fs::weakly_canonical(root, code);
        if (std::ranges::find(seen, canonical) != seen.end() || !fs::is_directory(root, code))
            continue;
        seen.push_back(canonical);
        std::vector<fs::path> folders;
        for (const auto& entry : fs::directory_iterator(root, code))
            if (entry.is_directory(code))
                folders.push_back(entry.path());
        std::ranges::sort(folders);
        for (const auto& folder : folders)
        {
            InstalledAddon addon;
            addon.root = root;
            addon.folder = folder;
            addon.name = Utf8(folder.filename());
            addon.library = folder / LibraryFileName(addon.name);
            const bool hasManifest = fs::is_regular_file(folder / "addon.json", code);
            if (!hasManifest && !fs::is_regular_file(addon.library, code))
                continue;
            if (hasManifest)
                addon.manifest = ReadManifest(folder, addon.manifestError);
            for (const auto& entry : fs::directory_iterator(folder, code))
                if (entry.path().string().ends_with(".as.predefined"))
                    addon.stub = entry.path();
            found.push_back(std::move(addon));
        }
    }
    return found;
}
} // namespace runtime
