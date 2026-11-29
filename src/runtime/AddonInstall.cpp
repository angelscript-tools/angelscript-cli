#include "runtime/AddonInstall.h"

#include "runtime/AddonRegistry.h"
#include "runtime/Process.h"
#include "runtime/Sha256.h"

#include <algorithm>
#include <angelscript-cli/addon.h>
#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <system_error>

namespace runtime
{
namespace fs = std::filesystem;

static bool AllOf(std::string_view text, std::string_view extra)
{
    return !text.empty() &&
           std::ranges::all_of(
               text, [&](unsigned char c)
               { return std::isalnum(c) || extra.find(static_cast<char>(c)) != std::string_view::npos; });
}

std::optional<RepoSpec> ParseRepoSpec(std::string_view text)
{
    RepoSpec spec;
    if (const auto at = text.find('@'); at != std::string_view::npos)
    {
        spec.tag = std::string(text.substr(at + 1));
        text = text.substr(0, at);
        if (!AllOf(spec.tag, "._+-"))
            return std::nullopt;
    }
    const auto slash = text.find('/');
    if (slash == std::string_view::npos || text.find('/', slash + 1) != std::string_view::npos)
        return std::nullopt;
    const auto user = text.substr(0, slash);
    const auto repo = text.substr(slash + 1);
    if (!AllOf(user, "-") || !AllOf(repo, "._-") || repo.front() == '.')
        return std::nullopt;
    spec.user = std::string(user);
    spec.repo = std::string(repo);
    return spec;
}

std::string AssetSystem()
{
#if defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    return "macos";
#else
    return "linux";
#endif
}

std::string AssetArchitecture()
{
#if defined(_M_X64) || defined(__x86_64__)
    return "x64";
#elif defined(_M_IX86) || defined(__i386__)
    return "x86";
#elif defined(_M_ARM64) || defined(__aarch64__)
    return "arm64";
#else
    return "unknown";
#endif
}

std::string ReleaseAssetName(const RepoSpec& spec, std::string_view engineVersion, std::string_view system,
                             std::string_view architecture)
{
    return spec.repo + "-as" + std::string(engineVersion) + "-" + std::string(system) + "-" +
           std::string(architecture) + ".tar.gz";
}

std::string ReleaseUrl(std::string_view base, const RepoSpec& spec, std::string_view asset)
{
    while (base.ends_with('/'))
        base.remove_suffix(1);
    std::string url = std::string(base) + "/" + spec.user + "/" + spec.repo + "/releases/";
    url += spec.tag.empty() ? "latest/download/" : "download/" + spec.tag + "/";
    return url + std::string(asset);
}

/** Removes a folder tree when it goes out of scope. */
class TempFolder
{
  public:
    explicit TempFolder(fs::path path) : path(std::move(path))
    {
    }
    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;
    ~TempFolder()
    {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
    const fs::path& Path() const
    {
        return path;
    }

  private:
    fs::path path;
};

static std::string RandomSuffix()
{
    std::random_device device;
    static constexpr char Digits[] = "0123456789abcdef";
    std::string suffix;
    for (int i = 0; i < 8; ++i)
        suffix += Digits[device() % 16];
    return suffix;
}

static bool Run(std::span<const std::string> argv, const fs::path& directory)
{
    std::string error;
    const int code = RunProcess(argv, directory, error);
    if (code == 0)
        return true;
    std::cerr << (error.empty() ? argv.front() + " failed with exit code " + std::to_string(code) : error) << '\n';
    return false;
}

static std::optional<fs::path> FindAddonFolder(const fs::path& directory)
{
    std::error_code code;
    if (fs::is_regular_file(directory / "addon.json", code))
        return directory;
    std::optional<fs::path> found;
    for (const auto& entry : fs::directory_iterator(directory, code))
    {
        if (!entry.is_directory(code) || !fs::is_regular_file(entry.path() / "addon.json", code))
            continue;
        if (found)
            return std::nullopt; // More than one addon folder: ambiguous.
        found = entry.path();
    }
    return found;
}

/** Checks a staged folder against this CLI; prints why and returns std::nullopt when it must not be installed. */
static std::optional<AddonManifest> Validate(const fs::path& folder)
{
    std::string error;
    const auto manifest = ReadManifest(folder, error);
    if (!manifest)
    {
        std::cerr << "Not an addon: " << error << '\n';
        return std::nullopt;
    }
    std::error_code code;
    if (!fs::is_regular_file(folder / LibraryFileName(manifest->name), code))
    {
        std::cerr << "The addon '" << manifest->name << "' has no " << LibraryFileName(manifest->name) << "\n";
        return std::nullopt;
    }
    if (manifest->abi != ASC_ADDON_ABI)
    {
        std::cerr << "The addon '" << manifest->name << "' uses addon ABI " << manifest->abi << " and this CLI uses "
                  << ASC_ADDON_ABI << "\n";
        return std::nullopt;
    }
    if (!manifest->angelscript.empty() && manifest->angelscript != ANGELSCRIPT_VERSION_STRING)
    {
        std::cerr << "The addon '" << manifest->name << "' was built for AngelScript " << manifest->angelscript
                  << " and this CLI uses " << ANGELSCRIPT_VERSION_STRING << "\n";
        return std::nullopt;
    }
    return manifest;
}

static bool Extract(const fs::path& archive, const fs::path& destination)
{
    std::error_code code;
    fs::create_directories(destination, code);
    // Relative archive name with its folder as the working directory: GNU tar reads "C:\x" as a remote host.
    const std::vector<std::string> argv = {"tar", "-xzf", Utf8(archive.filename()), "-C", Utf8(destination)};
    return Run(argv, archive.parent_path());
}

static std::optional<std::string> ReadFirstToken(const fs::path& file)
{
    std::ifstream input(file);
    std::string token;
    if (!(input >> token))
        return std::nullopt;
    return token;
}

/** Downloads the release asset of the spec into `folder` and verifies it; returns the archive path. */
static std::optional<fs::path> Download(const RepoSpec& spec, const fs::path& folder)
{
    const std::string base = EnvironmentValue("ASC_ADDON_RELEASE_BASE").empty()
                                 ? std::string("https://github.com")
                                 : EnvironmentValue("ASC_ADDON_RELEASE_BASE");
    const std::string asset = ReleaseAssetName(spec, ANGELSCRIPT_VERSION_STRING, AssetSystem(), AssetArchitecture());
    const std::string url = ReleaseUrl(base, spec, asset);
    std::cout << "Downloading " << url << "\n";
    const std::vector<std::string> fetch = {"curl",         "--fail",   "--location", "--silent",
                                            "--show-error", "--output", asset,        url};
    std::string error;
    const int code = RunProcess(fetch, folder, error);
    if (code != 0)
    {
        std::cerr << (error.empty() ? "No release asset " + asset + " (curl exit code " + std::to_string(code) + ")"
                                    : error)
                  << "\nThe release may have no build for AngelScript " << ANGELSCRIPT_VERSION_STRING << " on "
                  << AssetSystem() << "-" << AssetArchitecture() << ". To compile it here, add --build.\n";
        return std::nullopt;
    }
    const std::vector<std::string> fetchSum = {"curl",         "--fail",   "--location",      "--silent",
                                               "--show-error", "--output", asset + ".sha256", url + ".sha256"};
    if (RunProcess(fetchSum, folder, error) == 0)
    {
        const auto expected = ReadFirstToken(folder / (asset + ".sha256"));
        const auto actual = Sha256File(folder / asset);
        if (!expected || !actual || *expected != *actual)
        {
            std::cerr << "The SHA-256 of " << asset << " does not match its .sha256 file; not installing it.\n";
            return std::nullopt;
        }
        std::cout << "SHA-256 verified.\n";
    }
    else
        std::cerr << "Warning: the release has no " << asset << ".sha256, so the download is not verified.\n";
    return folder / asset;
}

/** Builds a source tree (a folder, or a clone of the spec) and returns the folder it produced. */
static std::optional<fs::path> Build(const std::string& source, const std::optional<RepoSpec>& spec,
                                     const fs::path& work)
{
    fs::path sourceDir = FromUtf8(source);
    if (spec)
    {
        const std::string base = EnvironmentValue("ASC_ADDON_RELEASE_BASE").empty()
                                     ? std::string("https://github.com")
                                     : EnvironmentValue("ASC_ADDON_RELEASE_BASE");
        std::vector<std::string> clone = {"git", "clone", "--recurse-submodules"};
        if (!spec->tag.empty())
            clone.insert(clone.end(), {"--depth", "1", "--shallow-submodules", "--branch", spec->tag});
        clone.push_back(base + "/" + spec->user + "/" + spec->repo + ".git");
        clone.push_back("src");
        if (!Run(clone, work))
            return std::nullopt;
        sourceDir = work / "src";
    }
    else
        sourceDir = fs::absolute(sourceDir);

    const std::vector<std::string> configure = {"cmake", "-S",    Utf8(sourceDir),
                                                "-B",    "build", "-DCMAKE_BUILD_TYPE=Release"};
    const std::vector<std::string> build = {"cmake", "--build", "build", "--config", "Release"};
    if (!Run(configure, work) || !Run(build, work))
        return std::nullopt;
    const auto folder = FindAddonFolder(work / "build" / "addon");
    if (!folder)
        std::cerr << "The build produced no addon folder (expected build/addon/<name>/addon.json).\n";
    return folder;
}

int InstallAddon(const InstallRequest& request)
{
    const fs::path root = request.directory.empty() ? InstallRoot() : request.directory;
    if (root.empty())
    {
        std::cerr << "No install folder: set ASC_ADDON_HOME or HOME, or pass --dir.\n";
        return 2;
    }
    std::error_code code;
    const fs::path source = FromUtf8(request.source);
    const bool local = fs::exists(source, code);
    const auto spec = local ? std::nullopt : ParseRepoSpec(request.source);
    if (!local && !spec)
    {
        std::cerr << "'" << request.source
                  << "' is not a folder, an archive or a GitHub repository (user/repo[@tag]).\n";
        return 2;
    }
    if (local && request.build && !fs::is_directory(source, code))
    {
        std::cerr << "--build needs a source folder or user/repo.\n";
        return 2;
    }

    fs::create_directories(root, code);
    if (code)
    {
        std::cerr << "Could not create " << Utf8(root) << ": " << code.message() << '\n';
        return 1;
    }
    TempFolder work(root / (".install-" + RandomSuffix()));
    fs::create_directories(work.Path(), code);

    std::optional<fs::path> staged;
    if (request.build)
        staged = Build(request.source, spec, work.Path());
    else if (local && fs::is_directory(source, code))
    {
        fs::copy(source, work.Path() / "pkg", fs::copy_options::recursive, code);
        staged = code ? std::nullopt : FindAddonFolder(work.Path() / "pkg");
        if (!staged)
            std::cerr << "No addon.json in " << request.source << "\n";
    }
    else
    {
        std::optional<fs::path> archive;
        if (local)
        {
            archive = work.Path() / "archive.tar.gz";
            fs::copy_file(source, *archive, code);
            if (code)
                archive.reset();
        }
        else
            archive = Download(*spec, work.Path());
        if (archive && Extract(*archive, work.Path() / "extract"))
        {
            staged = FindAddonFolder(work.Path() / "extract");
            if (!staged)
                std::cerr << "The archive holds no single folder with an addon.json.\n";
        }
    }
    if (!staged)
        return 1;

    const auto manifest = Validate(*staged);
    if (!manifest)
        return 1;

    const fs::path target = root / manifest->name;
    const fs::path old = root / (".old-" + RandomSuffix());
    const bool replacing = fs::exists(target, code);
    if (replacing)
    {
        fs::rename(target, old, code);
        if (code)
        {
            std::cerr << "Could not replace " << Utf8(target) << ": " << code.message() << '\n';
            return 1;
        }
    }
    fs::rename(*staged, target, code);
    if (code)
    {
        std::cerr << "Could not install into " << Utf8(target) << ": " << code.message() << '\n';
        if (replacing)
            fs::rename(old, target, code);
        return 1;
    }
    if (replacing)
        fs::remove_all(old, code);
    std::cout << "Installed " << manifest->name << ' ' << manifest->version << " in " << Utf8(target) << '\n'
              << "Use it with: angelscript --addon " << manifest->name << " script.as\n";
    return 0;
}

int RemoveAddon(const std::string& name, const fs::path& directory)
{
    const fs::path root = directory.empty() ? InstallRoot() : directory;
    if (!IsValidAddonName(name))
    {
        std::cerr << "'" << name << "' is not an addon name.\n";
        return 1;
    }
    std::error_code code;
    const fs::path folder = root / name;
    if (!fs::is_regular_file(folder / "addon.json", code) && !fs::is_regular_file(folder / LibraryFileName(name), code))
    {
        std::cerr << "The addon '" << name << "' is not installed in " << Utf8(root) << "\n";
        return 1;
    }
    fs::remove_all(folder, code);
    if (code)
    {
        std::cerr << "Could not remove " << Utf8(folder) << ": " << code.message() << '\n';
        return 1;
    }
    std::cout << "Removed " << name << " from " << Utf8(root) << '\n';
    return 0;
}
} // namespace runtime
