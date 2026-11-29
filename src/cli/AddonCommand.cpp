#include "cli/AddonCommand.h"

#include "runtime/AddonInstall.h"
#include "runtime/AddonRegistry.h"

#include <algorithm>
#include <angelscript-cli/addon.h>
#include <iomanip>
#include <iostream>
#include <string>
#include <system_error>

namespace cli
{
namespace fs = std::filesystem;

static void PrintUsage(std::ostream& output)
{
    output << "Usage: angelscript addon <command>   (`plugin` works the same)\n"
              "  show [name]                    List the addon folders and the installed addons\n"
              "  install [options] <source>     Install an addon\n"
              "  remove [--dir <folder>] <name> Delete an installed addon\n"
              "\n"
              "install sources:\n"
              "  user/repo[@tag]                The release of a GitHub repository (the latest unless @tag)\n"
              "  <folder>                       A folder that holds addon.json\n"
              "  <file>.tar.gz                  An addon archive\n"
              "install options:\n"
              "  --build                        Compile the source with cmake instead of downloading a release\n"
              "  --dir <folder>                 Install there (default: $ASC_ADDON_HOME, else ~/.angelscript/addons)\n";
}

/** Whether an installed addon works with this CLI, as the short text `show` prints. */
static std::string Status(const runtime::InstalledAddon& addon)
{
    if (!addon.manifest)
        return addon.manifestError.empty() ? "no addon.json" : "invalid addon.json";
    if (addon.manifest->abi != ASC_ADDON_ABI)
        return "needs ABI " + std::to_string(addon.manifest->abi);
    if (!addon.manifest->angelscript.empty() && addon.manifest->angelscript != ANGELSCRIPT_VERSION_STRING)
        return "needs AngelScript " + addon.manifest->angelscript;
    std::error_code code;
    if (!fs::is_regular_file(addon.library, code))
        return "library missing";
    return "ok";
}

static bool SameFolder(const fs::path& a, const fs::path& b)
{
    std::error_code code;
    return !a.empty() && !b.empty() && fs::weakly_canonical(a, code) == fs::weakly_canonical(b, code);
}

static int Show(std::span<const std::string_view> args)
{
    if (args.size() > 1)
    {
        PrintUsage(std::cerr);
        return 2;
    }
    const auto installed = runtime::ScanInstalled();
    if (!args.empty())
    {
        const std::string name(args.front());
        const auto match = std::ranges::find(installed, name, &runtime::InstalledAddon::name);
        if (match == installed.end())
        {
            std::cerr << "The addon '" << name << "' is not installed. See: angelscript addon show\n";
            return 1;
        }
        std::cout << "name:        " << match->name << '\n';
        if (match->manifest)
        {
            std::cout << "version:     " << match->manifest->version << '\n';
            if (!match->manifest->description.empty())
                std::cout << "description: " << match->manifest->description << '\n';
            std::cout << "AngelScript: "
                      << (match->manifest->angelscript.empty() ? "not stated" : match->manifest->angelscript) << '\n'
                      << "ABI:         " << match->manifest->abi << '\n';
        }
        std::cout << "status:      " << Status(*match) << '\n'
                  << "folder:      " << runtime::Utf8(match->folder) << '\n'
                  << "library:     " << runtime::Utf8(match->library) << '\n'
                  << "stub:        " << (match->stub.empty() ? "none" : runtime::Utf8(match->stub)) << '\n';
        return 0;
    }

    const auto install = runtime::InstallRoot();
    std::cout << "This CLI: AngelScript " << ANGELSCRIPT_VERSION_STRING << ", addon ABI " << ASC_ADDON_ABI << "\n\n"
              << "Addon folders (searched in this order, set ASC_ADDON_PATH to add more):\n";
    std::error_code code;
    for (const auto& root : runtime::SearchRoots())
        std::cout << "  " << runtime::Utf8(root) << (fs::is_directory(root, code) ? "" : "  [missing]")
                  << (SameFolder(root, install) ? "  (addon install writes here)" : "") << '\n';

    std::cout << "\nInstalled addons:\n";
    if (installed.empty())
    {
        std::cout << "  none. Install one with: angelscript addon install <user/repo>\n";
        return 0;
    }
    std::cout << "  " << std::left << std::setw(14) << "NAME" << std::setw(10) << "VERSION" << std::setw(13)
              << "ANGELSCRIPT" << std::setw(5) << "ABI" << std::setw(24) << "STATUS" << "FOLDER\n";
    for (const auto& addon : installed)
    {
        const std::string version = addon.manifest ? addon.manifest->version : "-";
        const std::string engine =
            addon.manifest && !addon.manifest->angelscript.empty() ? addon.manifest->angelscript : "-";
        const std::string abi = addon.manifest ? std::to_string(addon.manifest->abi) : "-";
        std::cout << "  " << std::left << std::setw(14) << addon.name << std::setw(10) << version << std::setw(13)
                  << engine << std::setw(5) << abi << std::setw(24) << Status(addon) << runtime::Utf8(addon.folder)
                  << '\n';
    }
    return 0;
}

static int Install(std::span<const std::string_view> args)
{
    runtime::InstallRequest request;
    while (!args.empty())
    {
        const auto arg = args.front();
        args = args.subspan(1);
        if (arg == "--build")
            request.build = true;
        else if (arg == "--dir")
        {
            if (args.empty() || args.front().empty() || args.front().starts_with("--"))
            {
                std::cerr << "--dir requires a folder\n";
                return 2;
            }
            request.directory = runtime::FromUtf8(args.front());
            args = args.subspan(1);
        }
        else if (arg.starts_with("--"))
        {
            std::cerr << "Unknown option " << arg << '\n';
            return 2;
        }
        else if (!request.source.empty())
        {
            std::cerr << "Install one addon at a time\n";
            return 2;
        }
        else
            request.source = std::string(arg);
    }
    if (request.source.empty())
    {
        std::cerr << "Expected a source: user/repo[@tag], a folder or a .tar.gz\n";
        PrintUsage(std::cerr);
        return 2;
    }
    return runtime::InstallAddon(request);
}

static int Remove(std::span<const std::string_view> args)
{
    fs::path directory;
    std::string name;
    while (!args.empty())
    {
        const auto arg = args.front();
        args = args.subspan(1);
        if (arg == "--dir")
        {
            if (args.empty() || args.front().empty() || args.front().starts_with("--"))
            {
                std::cerr << "--dir requires a folder\n";
                return 2;
            }
            directory = runtime::FromUtf8(args.front());
            args = args.subspan(1);
        }
        else if (arg.starts_with("--") || !name.empty())
        {
            std::cerr << "Unexpected argument " << arg << '\n';
            return 2;
        }
        else
            name = std::string(arg);
    }
    if (name.empty())
    {
        std::cerr << "Expected the name of an installed addon\n";
        return 2;
    }
    return runtime::RemoveAddon(name, directory);
}

int RunAddonCommand(std::span<const std::string_view> args)
{
    if (args.empty() || args.front() == "--help" || args.front() == "help")
    {
        PrintUsage(args.empty() ? std::cerr : std::cout);
        return args.empty() ? 2 : 0;
    }
    const auto command = args.front();
    const auto rest = args.subspan(1);
    if (command == "show" || command == "list")
        return Show(rest);
    if (command == "install")
        return Install(rest);
    if (command == "remove" || command == "uninstall")
        return Remove(rest);
    std::cerr << "Unknown addon command " << command << '\n';
    PrintUsage(std::cerr);
    return 2;
}
} // namespace cli
