#include "runtime/ClangFormatStyle.h"

#include "runtime/AddonRegistry.h"

#include <charconv>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace runtime
{
namespace fs = std::filesystem;

static constexpr std::string_view Whitespace = " \t\r\n";

static std::string_view Trim(std::string_view text)
{
    const auto first = text.find_first_not_of(Whitespace);
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(Whitespace) - first + 1);
}

static std::string_view TrimScalar(std::string_view text)
{
    text = Trim(text);
    if (text.size() >= 2 && (text.front() == '\'' || text.front() == '"') && text.front() == text.back())
        text = text.substr(1, text.size() - 2);
    return text;
}

static std::string_view StripComment(std::string_view line)
{
    char quote = '\0';
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const char ch = line[i];
        if (quote != '\0')
        {
            if (quote == '"' && ch == '\\' && i + 1 < line.size())
                ++i;
            else if (ch == quote)
                quote = '\0';
        }
        else if (ch == '\'' || ch == '"')
            quote = ch;
        else if (ch == '#' && (i == 0 || Whitespace.find(line[i - 1]) != std::string_view::npos))
            return line.substr(0, i);
    }
    return line;
}

static std::optional<unsigned> ParseUnsigned(std::string_view text)
{
    unsigned result = 0;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        return std::nullopt;
    return result;
}

static std::optional<as_api_dumper::Alignment> ParseAlignment(std::string_view value)
{
    using as_api_dumper::Alignment;
    if (value == "Left")
        return Alignment::Left;
    if (value == "Right")
        return Alignment::Right;
    if (value == "Middle")
        return Alignment::Middle;
    return std::nullopt;
}

struct StyleSettings
{
    as_api_dumper::DumpOptions options;
    std::optional<unsigned> indentWidth;
    std::optional<unsigned> tabWidth;
    bool referenceFollowsPointer = false;
};

static std::string_view ParseSection(std::string_view& text, StyleSettings& style)
{
    std::string_view language;
    auto topLevelIndent = std::string_view::npos;

    while (!text.empty())
    {
        const auto newline = text.find('\n');
        const auto line = StripComment(text.substr(0, newline));
        text.remove_prefix(newline == std::string_view::npos ? text.size() : newline + 1);
        if (line.starts_with("---") && Trim(line.substr(3)).empty())
            break;
        const auto indent = line.find_first_not_of(Whitespace);
        if (indent == std::string_view::npos)
            continue;
        if (topLevelIndent == std::string_view::npos)
            topLevelIndent = indent;
        if (indent != topLevelIndent)
            continue;

        const auto colon = line.find(':');
        if (colon == std::string_view::npos)
            continue;
        const auto key = TrimScalar(line.substr(0, colon));
        const auto value = TrimScalar(line.substr(colon + 1));
        if (value.empty())
            continue;

        if (key == "Language")
            language = value;
        else if (key == "UseTab")
            style.options.useTab = value != "Never";
        else if (key == "IndentWidth" || key == "TabWidth")
        {
            if (const auto width = ParseUnsigned(value))
                (key == "IndentWidth" ? style.indentWidth : style.tabWidth) = *width;
        }
        else if (key == "BreakBeforeBraces")
        {
            if (value == "Allman" || value == "Attach")
                style.options.braceOnNewLine = value == "Allman";
        }
        else if (key == "MaxEmptyLinesToKeep")
        {
            if (const auto count = ParseUnsigned(value))
                style.options.trailingBlankLine = *count != 0;
        }
        else if (key == "PointerAlignment")
        {
            if (const auto alignment = ParseAlignment(value))
                style.options.pointerAlignment = *alignment;
        }
        else if (key == "ReferenceAlignment")
        {
            if (value == "Pointer")
                style.referenceFollowsPointer = true;
            else if (const auto alignment = ParseAlignment(value))
            {
                style.options.referenceAlignment = *alignment;
                style.referenceFollowsPointer = false;
            }
        }
    }

    return language;
}

as_api_dumper::DumpOptions ParseClangFormat(std::string_view text)
{
    if (text.starts_with("\xEF\xBB\xBF"))
        text.remove_prefix(3);

    StyleSettings global;
    std::optional<StyleSettings> cpp;
    std::optional<StyleSettings> angelScript;
    while (!text.empty())
    {
        auto style = global;
        const auto language = ParseSection(text, style);
        if (language.empty())
            global = style;
        else if (language == "Cpp" || language == "cpp")
            cpp = style;
        else if (language == "AngelScript" || language == "angelscript")
            angelScript = style;
    }

    const auto selected = angelScript.value_or(cpp.value_or(global));
    auto options = selected.options;
    options.indentWidth = selected.indentWidth.value_or(selected.tabWidth.value_or(options.indentWidth));
    if (selected.referenceFollowsPointer)
        options.referenceAlignment = options.pointerAlignment;
    return options;
}

static fs::path FindClangFormat(std::string& error)
{
    std::error_code code;
    auto directory = fs::current_path(code);
    if (code)
    {
        error = "could not get the current directory: " + code.message();
        return {};
    }

    for (;; directory = directory.parent_path())
    {
        const auto file = directory / ".clang-format";
        if (fs::is_regular_file(file, code))
            return file;
        if (code && code != std::errc::no_such_file_or_directory)
        {
            error = "could not access style file " + Utf8(file) + ": " + code.message();
            return {};
        }
        if (directory == directory.parent_path())
            break;
    }

    error = "no .clang-format found";
    return {};
}

std::optional<as_api_dumper::DumpOptions> LoadClangFormat(std::string_view path, std::string& error)
{
    error.clear();
    auto file = path.empty() ? FindClangFormat(error) : FromUtf8(path);
    if (file.empty())
        return std::nullopt;

    std::error_code code;
    if (fs::is_directory(file, code))
        file /= ".clang-format";
    if (fs::is_regular_file(file, code))
    {
        std::ifstream input(file, std::ios::binary);
        if (input)
        {
            std::string text;
            for (std::string line; std::getline(input, line);)
            {
                text += line;
                text += '\n';
            }
            if (input.eof() && !input.bad())
                return ParseClangFormat(text);
        }
    }

    error = "could not read style file " + Utf8(file);
    return std::nullopt;
}
} // namespace runtime
