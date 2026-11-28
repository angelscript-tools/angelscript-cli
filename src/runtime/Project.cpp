#include "runtime/Project.h"

#include "runtime/AddonRegistry.h"
#include "runtime/MiniJson.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <system_error>

namespace runtime
{
namespace fs = std::filesystem;

bool IsAddonPath(const std::string& value)
{
    if (value.find_first_of("/\\") != std::string::npos)
        return true;
    for (const std::string_view suffix : {".dll", ".so", ".dylib"})
        if (value.size() > suffix.size() && value.ends_with(suffix))
            return true;
    return false;
}

/** Two addon values are the same when they are equal names, or paths that lead to the same place. */
static bool SameAddon(const std::string& known, std::string_view spec)
{
    if (known == spec)
        return true;
    const std::string other(spec);
    if (!IsAddonPath(known) || !IsAddonPath(other))
        return false;
    std::error_code code;
    return fs::weakly_canonical(FromUtf8(known), code) == fs::weakly_canonical(FromUtf8(other), code);
}

std::optional<std::vector<std::string>> CollectAddonSpecs(const fs::path& start, bool ignoreProject,
                                                          std::span<const std::string_view> flagged)
{
    std::vector<std::string> specs;
    if (!ignoreProject)
    {
        std::string error;
        const auto project = FindProject(start, error);
        if (!error.empty())
        {
            std::cerr << error << '\n';
            return std::nullopt;
        }
        if (project)
            specs = project->addons;
    }
    for (const auto spec : flagged)
        if (std::ranges::none_of(specs, [&](const std::string& known) { return SameAddon(known, spec); }))
            specs.emplace_back(spec);
    return specs;
}

std::optional<Project> FindProject(const fs::path& start, std::string& error)
{
    error.clear();
    std::error_code code;
    fs::path folder = fs::absolute(start, code);
    if (code)
        return std::nullopt;
    if (!fs::is_directory(folder, code))
        folder = folder.parent_path();

    for (;; folder = folder.parent_path())
    {
        const auto file = folder / "as.json";
        if (fs::is_regular_file(file, code))
        {
            std::ifstream input(file, std::ios::binary);
            std::ostringstream text;
            text << input.rdbuf();
            std::string parseError;
            const auto root = json::Parse(text.str(), parseError);
            if (!root || root->kind != json::Value::Kind::Object)
            {
                error = Utf8(file) + " is not valid: " + (root ? std::string("it must be an object") : parseError);
                return std::nullopt;
            }
            Project project;
            project.file = file;
            const auto* addons = root->Find("addons");
            if (!addons)
                return project;
            if (addons->kind != json::Value::Kind::Array)
            {
                error = Utf8(file) + ": \"addons\" must be an array of names or paths";
                return std::nullopt;
            }
            for (const auto& item : addons->values)
            {
                if (item.kind != json::Value::Kind::String || item.string.empty())
                {
                    error = Utf8(file) + ": \"addons\" must hold non-empty strings";
                    return std::nullopt;
                }
                project.addons.push_back(IsAddonPath(item.string)
                                             ? Utf8((folder / FromUtf8(item.string)).lexically_normal())
                                             : item.string);
            }
            return project;
        }
        if (!folder.has_parent_path() || folder.parent_path() == folder)
            return std::nullopt;
    }
}
}
