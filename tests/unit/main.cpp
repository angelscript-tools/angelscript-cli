#include "cli/CommandLine.h"
#include "runtime/AddonInstall.h"
#include "runtime/AddonRegistry.h"
#include "runtime/Jit.h"
#include "runtime/MiniJson.h"
#include "runtime/Project.h"
#include "runtime/Sha256.h"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <random>
#include <span>
#include <string>
#include <string_view>

#define CHECK(expr)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(expr))                                                                                                   \
        {                                                                                                              \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK(" #expr ") failed\n";                                 \
            std::exit(EXIT_FAILURE);                                                                                   \
        }                                                                                                              \
    } while (false)

static int StubCommand(const cli::ScriptOptions&)
{
    return 0;
}

static constexpr std::array Commands = {
    cli::Command{"run", StubCommand, true},
    cli::Command{"check", StubCommand, true},
    cli::Command{"install", StubCommand, false},
    cli::Command{"init", StubCommand, false},
};

static cli::CommandLine Parse(std::span<const std::string_view> args)
{
    return cli::ParseCommandLine(args, Commands, Commands.front());
}

static void TestScriptArguments()
{
    const auto scriptOnly = Parse(std::to_array<std::string_view>({"hello.as"}));
    CHECK(scriptOnly.action == cli::Action::Command);
    CHECK(scriptOnly.command == &Commands[0]);
    CHECK(scriptOnly.options.path == "hello.as");
    CHECK(scriptOnly.options.args.empty());
    CHECK(scriptOnly.options.dapHost == "127.0.0.1");
    CHECK(!scriptOnly.options.dapPort);

    constexpr std::string_view args[] = {"--no-jit", "hello.as", "--help", "", "two words", "--dap-port"};
    const auto scriptWithArgs = Parse(args);
    CHECK(scriptWithArgs.action == cli::Action::Command);
    CHECK(scriptWithArgs.options.path == "hello.as");
    CHECK(scriptWithArgs.options.noJit);
    CHECK(!scriptWithArgs.options.dapPort);
    CHECK(scriptWithArgs.options.args.size() == 4);
    CHECK(scriptWithArgs.options.args.data() == args + 2);
}

static void TestOptions()
{
    const auto dap =
        Parse(std::to_array<std::string_view>({"--dap-port", "9002", "--dap-host", "localhost", "debug.as"}));
    CHECK(dap.action == cli::Action::Command);
    CHECK(dap.options.dapPort == 9002);
    CHECK(dap.options.dapHost == "localhost");
    CHECK(dap.options.path == "debug.as");

    for (const std::string_view port : {"0", "-1", "65536", "9002abc", "99999999999999999999"})
        CHECK(Parse(std::to_array<std::string_view>({"--dap-port", port, "debug.as"})).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"--dap-port", "1", "debug.as"})).options.dapPort == 1);
    CHECK(Parse(std::to_array<std::string_view>({"--dap-port", "65535", "debug.as"})).options.dapPort == 65535);

    const auto aot = Parse(std::to_array<std::string_view>({"--aot", "libs/game", "game.as"}));
    CHECK(aot.action == cli::Action::Command);
    CHECK(aot.options.aotLoad == "libs/game");
    CHECK(aot.options.path == "game.as");
    CHECK(Parse(std::to_array<std::string_view>({"--aot-export", "out/game", "game.as"})).options.aotExport ==
          "out/game");
    CHECK(Parse(std::to_array<std::string_view>({"--aot"})).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"--aot-export", "--check", "game.as"})).action == cli::Action::Error);

    const auto addons =
        Parse(std::to_array<std::string_view>({"--addon", "raylib", "--addon", "libs/x", "game.as", "--addon"}));
    CHECK(addons.action == cli::Action::Command);
    CHECK(addons.options.addons.size() == 2);
    CHECK(addons.options.addons[0] == "raylib");
    CHECK(addons.options.addons[1] == "libs/x");
    CHECK(addons.options.path == "game.as");
    CHECK(addons.options.args.size() == 1);
    CHECK(Parse(std::to_array<std::string_view>({"--addon"})).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"--addon", "--check", "game.as"})).action == cli::Action::Error);

    const auto dump = Parse(std::to_array<std::string_view>({"--dump-predefined", "--addon", "raylib"}));
    CHECK(dump.action == cli::Action::DumpPredefined);
    CHECK(dump.options.addons.size() == 1);
    CHECK(Parse(std::to_array<std::string_view>({"--addon", "raylib", "--dump-predefined"})).options.addons.size() ==
          1);
    CHECK(Parse(std::to_array<std::string_view>({"--dump-predefined"})).action == cli::Action::DumpPredefined);
    CHECK(Parse(std::to_array<std::string_view>({"--dump-predefined", "--help"})).action == cli::Action::Help);

    CHECK(Parse({}).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"--dap-port"})).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"--dap-port", "--check", "debug.as"})).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"--dap-host"})).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"--unknown", "hello.as"})).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"--check", "hello.as"})).options.checkOnly);
    CHECK(Parse(std::to_array<std::string_view>({"--help"})).action == cli::Action::Help);
    CHECK(Parse(std::to_array<std::string_view>({"--version"})).action == cli::Action::Version);
}

static void TestSubcommands()
{
    const auto run = Parse(std::to_array<std::string_view>({"run", "--no-jit", "hello.as"}));
    CHECK(run.action == cli::Action::Command);
    CHECK(run.command == &Commands[0]);
    CHECK(run.options.noJit);
    CHECK(run.options.path == "hello.as");

    const auto check = Parse(std::to_array<std::string_view>({"check", "run"}));
    CHECK(check.action == cli::Action::Command);
    CHECK(check.command == &Commands[1]);
    CHECK(check.options.path == "run");
    CHECK(Parse(std::to_array<std::string_view>({"check"})).action == cli::Action::Error);
    CHECK(Parse(std::to_array<std::string_view>({"./run"})).options.path == "./run");

    for (const auto& command : Commands)
    {
        if (command.takesScript)
            continue;
        const auto reserved = Parse(std::to_array<std::string_view>({command.name}));
        CHECK(reserved.action == cli::Action::Command);
        CHECK(reserved.command == &command);
        CHECK(reserved.options.path.empty());
    }
}

static void TestJitPolicy()
{
    using runtime::Architecture;
    for (const auto arch : {Architecture::X86, Architecture::X64, Architecture::Arm64, Architecture::Other})
        for (const bool provider : {false, true})
            for (const bool noJit : {false, true})
                for (const bool dap : {false, true})
                {
                    const auto decision = runtime::Decide({provider, arch, noJit, dap});
                    CHECK(decision.enabled == (provider && arch != Architecture::Other && !noJit && !dap));
                    CHECK(!decision.reason.empty());
                }
}

/** @brief Runs the command-line parsing and JIT policy assertions. */
static std::string Text(std::string_view text)
{
    return std::string(text);
}

static std::string Hash(std::string_view text)
{
    return runtime::Sha256Hex(std::as_bytes(std::span(text.data(), text.size())));
}

static void TestSha256()
{
    CHECK(Hash("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(Hash("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Hash("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(Hash(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

    // A file is hashed the same as its bytes, across the block and buffer boundaries.
    std::mt19937 random(7);
    const auto folder = std::filesystem::temp_directory_path() / ("asc-unit-" + std::to_string(random()));
    std::filesystem::create_directories(folder);
    for (const std::size_t size : {0u, 1u, 55u, 56u, 63u, 64u, 65u, 65535u, 65536u, 65537u, 200000u})
    {
        std::string bytes(size, '\0');
        for (auto& byte : bytes)
            byte = static_cast<char>(random());
        std::ofstream(folder / "data.bin", std::ios::binary) << bytes;
        CHECK(runtime::Sha256File(folder / "data.bin") == Hash(bytes));
    }
    CHECK(!runtime::Sha256File(folder / "missing.bin"));
    std::filesystem::remove_all(folder);
}

static void TestJson()
{
    std::string error;
    const auto value = runtime::json::Parse(
        R"({"name":"raylib","abi":1,"ok":true,"none":null,"list":["a",2.5,[]],"nested":{"x":-3e2}})", error);
    CHECK(value && error.empty());
    CHECK(value->Find("name")->string == "raylib");
    CHECK(value->Find("abi")->number == 1);
    CHECK(value->Find("ok")->boolean);
    CHECK(value->Find("none")->kind == runtime::json::Value::Kind::Null);
    CHECK(value->Find("list")->values.size() == 3);
    CHECK(value->Find("nested")->Find("x")->number == -300);
    CHECK(value->Find("missing") == nullptr);

    const auto text = runtime::json::Parse(R"("a\"b\\c\/d\n\u00e9\ud83d\ude00")", error);
    CHECK(text && text->string == Text("a\"b\\c/d\n\xC3\xA9\xF0\x9F\x98\x80"));
    CHECK(runtime::json::Parse("\xEF\xBB\xBF{}", error));

    for (const char* bad : {"", "{", "[1,]", "{\"a\":1,}", "01", "1.", "-", "tru", "\"abc", "\"\\x\"", "{} {}",
                            "{'a':1}", "[1 2]", "{\"a\" 1}", "\"\\ud800\"", "\"tab\there\"", "// c\n{}"})
    {
        std::string failure;
        CHECK(!runtime::json::Parse(bad, failure));
        CHECK(!failure.empty());
    }

    // Nesting is limited, and the limit is exact.
    const auto nested = [](int depth)
    { return std::string(static_cast<std::size_t>(depth), '[') + std::string(static_cast<std::size_t>(depth), ']'); };
    CHECK(runtime::json::Parse(nested(65), error));
    CHECK(!runtime::json::Parse(nested(66), error));
}

static void TestRepoSpec()
{
    const auto plain = runtime::ParseRepoSpec("someone/angelscript-sample");
    CHECK(plain && plain->user == "someone" && plain->repo == "angelscript-sample" && plain->tag.empty());
    const auto tagged = runtime::ParseRepoSpec("a-b/c.d_e@v1.2.3-rc+1");
    CHECK(tagged && tagged->user == "a-b" && tagged->repo == "c.d_e" && tagged->tag == "v1.2.3-rc+1");
    for (const char* bad : {"", "a", "a/b/c", "/b", "a/", "C:\\x", "C:/x/y", "a/b@", "@v1", ".x/..", "a/.b", "a b/c",
                            "a/b c", "https://github.com/a/b", "a/b@v1/2"})
        CHECK(!runtime::ParseRepoSpec(bad));

    std::mt19937 random(11);
    const auto word = [&](std::string_view alphabet)
    {
        std::string result;
        for (std::size_t i = 0, n = 1 + random() % 12; i < n; ++i)
            result += alphabet[random() % alphabet.size()];
        return result;
    };
    for (int i = 0; i < 200; ++i)
    {
        const std::string user = word("abcXYZ019-"), repo = "r" + word("abc019._-"), tag = word("v0123456789._+-");
        const auto parsed = runtime::ParseRepoSpec(user + "/" + repo + "@" + tag);
        CHECK(parsed && parsed->user == user && parsed->repo == repo && parsed->tag == tag);
    }

    const runtime::RepoSpec latest{"u", "angelscript-raylib", ""};
    const runtime::RepoSpec tag{"u", "angelscript-raylib", "v0.1.0"};
    const auto asset = runtime::ReleaseAssetName(latest, "2.39.0", "windows", "x64");
    CHECK(asset == "angelscript-raylib-as2.39.0-windows-x64.tar.gz");
    CHECK(runtime::ReleaseUrl("https://github.com/", latest, asset) ==
          "https://github.com/u/angelscript-raylib/releases/latest/download/" + asset);
    CHECK(runtime::ReleaseUrl("file:///x", tag, asset) ==
          "file:///x/u/angelscript-raylib/releases/download/v0.1.0/" + asset);
    CHECK(!runtime::AssetSystem().empty() && !runtime::AssetArchitecture().empty());
}

static void TestProject()
{
    std::mt19937 random(13);
    const auto root = std::filesystem::temp_directory_path() / ("asc-unit-project-" + std::to_string(random()));
    std::filesystem::remove_all(root);
    for (int round = 0; round < 20; ++round)
    {
        // A chain of folders; as.json sits at a random level and the script at the bottom.
        const int depth = 1 + static_cast<int>(random() % 6);
        auto folder = root / ("round" + std::to_string(round));
        std::vector<std::filesystem::path> chain{folder};
        for (int level = 0; level < depth; ++level)
            chain.push_back(chain.back() / ("d" + std::to_string(level)));
        std::filesystem::create_directories(chain.back());
        const auto level = random() % chain.size();
        std::ofstream(chain[level] / "as.json")
            << R"({"name":"p","addons":["raylib","tools/x","lib/y.dll"],"other":1})";
        if (level > 0)
            std::ofstream(chain[0] / "as.json") << R"({"addons":["farther"]})"; // Must lose to the nearer file.

        std::string error;
        const auto project = runtime::FindProject(chain.back() / "script.as", error);
        CHECK(project && error.empty());
        CHECK(project->file == chain[level] / "as.json" ||
              project->file == (chain[level] / "as.json").lexically_normal());
        CHECK(project->addons.size() == 3 && project->addons[0] == "raylib");
        CHECK(project->addons[1] == runtime::Utf8((chain[level] / "tools" / "x").lexically_normal()));
        CHECK(project->addons[2] == runtime::Utf8((chain[level] / "lib" / "y.dll").lexically_normal()));
    }

    // No file, and invalid files.
    const auto empty = root / "none";
    std::filesystem::create_directories(empty);
    std::string error;
    const auto found = runtime::FindProject(empty, error);
    CHECK(error.empty());
    CHECK(!found || found->file.parent_path() != empty); // A parent of the temp folder may have one; ours has none.
    const auto broken = root / "broken";
    std::filesystem::create_directories(broken);
    for (const char* text : {"{", "[]", R"({"addons":"raylib"})", R"({"addons":[1]})", R"({"addons":[""]})"})
    {
        std::ofstream(broken / "as.json") << text;
        std::string failure;
        CHECK(!runtime::FindProject(broken, failure));
        CHECK(!failure.empty());
    }

    // Flags are added after the project's addons, each once.
    std::ofstream(broken / "as.json") << R"({"addons":["a","b"]})";
    const std::vector<std::string_view> flags = {"b", "c"};
    const auto merged = runtime::CollectAddonSpecs(broken, false, flags);
    CHECK(merged && *merged == std::vector<std::string>({"a", "b", "c"}));
    // A path that leads to the same place is not loaded twice, however it is spelled.
    std::ofstream(broken / "as.json") << R"({"addons":["libs/x"]})";
    const std::string respelled = runtime::Utf8(broken / "." / "libs" / ".." / "libs" / "x");
    const std::vector<std::string_view> samePath = {respelled};
    const auto deduped = runtime::CollectAddonSpecs(broken, false, samePath);
    CHECK(deduped && deduped->size() == 1);
    std::ofstream(broken / "as.json") << R"({"addons":["a","b"]})";
    const auto flagsOnly = runtime::CollectAddonSpecs(broken, true, flags);
    CHECK(flagsOnly && *flagsOnly == std::vector<std::string>({"b", "c"}));
    std::filesystem::remove_all(root);
}

int main()
{
    TestScriptArguments();
    TestOptions();
    TestSubcommands();
    TestJitPolicy();
    TestSha256();
    TestJson();
    TestRepoSpec();
    TestProject();
}
