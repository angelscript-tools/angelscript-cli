#include "cli/Commands.h"

#include "cli/AddonCommand.h"
#include "cli/CommandLine.h"
#include "runtime/AddonLoader.h"
#include "runtime/Engine.h"
#include "runtime/Executor.h"
#include "runtime/Jit.h"
#include "runtime/Project.h"
#include "runtime/Stdlib.h"

#include <angelscript.h>
#ifdef ANGELSCRIPT_CLI_HAS_DUMP_PREDEFINED
#include <angelscript-api-dumper/api_dumper.hpp>
#endif
#include <array>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <vector>

namespace cli
{
static int RunScript(const ScriptOptions& options)
{
    return runtime::Execute({options.path, options.args, options.dapHost, options.dapPort, options.checkOnly,
                             options.noJit, options.aotExport, options.aotLoad, options.addons, options.noProject});
}

static int CheckScript(const ScriptOptions& options)
{
    ScriptOptions check = options;
    check.checkOnly = true;
    return RunScript(check);
}

static int Reserved(const ScriptOptions&)
{
    std::cerr << "planned for a future version\n";
    return 2;
}

static constexpr std::array Commands = {
    Command{"run", RunScript, true},
    Command{"check", CheckScript, true},
    Command{"install", Reserved, false},
    Command{"init", Reserved, false},
};

static void PrintUsage(std::ostream& output)
{
    output << "Usage: angelscript [run | check] [options] <script.as> [args...]\n"
              "  --dap-port <port>  Start a DAP session on a port from 1 to 65535\n"
              "  --dap-host <host>  Set the DAP listen host (default 127.0.0.1)\n"
              "  --check            Compile the script only\n"
              "  --no-jit           Use the interpreter\n"
              "  --aot-export BASE  Write BASE.c and BASE.externs for ahead-of-time compilation, then exit\n"
              "  --aot BASE         Load the library built from that export (BASE.dll, BASE.so or BASE.dylib)\n"
              "  --addon <name|path> Load a native addon (repeatable): a name found in the addons folders,\n"
              "                     or the path of an addon folder or library\n"
              "  --no-project       Ignore the addons listed in the nearest as.json\n"
              "  --version          Print the runtime version\n"
              "  --dump-predefined  Print the API every script sees as an .as.predefined stub\n"
              "                     (with --addon, the API of those addons too; --only-addons prints only theirs)\n"
              "  --help             Print this help\n"
              "\n"
              "Manage addons with: angelscript addon show | install | remove   (`plugin` works the same)\n";
}

static void PrintVersion()
{
    const auto jit = runtime::CreateJitProvider();
    std::cout << "angelscript " ANGELSCRIPT_CLI_VERSION " (AngelScript " ANGELSCRIPT_VERSION_STRING ", jit: "
              << jit->Name() << ")\n";
}

static int DumpPredefined(const ScriptOptions& options)
{
#ifndef ANGELSCRIPT_CLI_HAS_DUMP_PREDEFINED
    static_cast<void>(options);
    std::cerr << "--dump-predefined needs an engine built against AngelScript 2.39.0 or later\n";
    return 2;
#else
    runtime::AddonSet addons; // Declared before the engine: addon libraries must outlive it.
    const auto engine = runtime::CreateEngine();
    if (!engine)
        return 1;
    runtime::ScriptArguments noArguments;
    if (!runtime::RegisterStdlib(*engine, noArguments))
    {
        std::cerr << "Could not register the standard library\n";
        return 1;
    }
    const auto specs = runtime::CollectAddonSpecs(std::filesystem::current_path(), options.noProject, options.addons);
    if (!specs)
        return 2;
    const std::vector<std::string_view> views(specs->begin(), specs->end());
    // Zero counts dump everything; with --only-addons it skips what exists before them.
    as_api_dumper::Baseline baseline;
    if (options.onlyAddons)
        baseline = as_api_dumper::Capture(engine.get());
    if (!addons.LoadAll(*engine, views))
        return 2;
    as_api_dumper::Dump(engine.get(), stdout, baseline);
    return 0;
#endif
}

int Run(std::span<const std::string_view> args)
{
    if (!args.empty() && (args.front() == "addon" || args.front() == "plugin"))
        return RunAddonCommand(args.subspan(1));
    const auto parsed = ParseCommandLine(args, Commands, Commands.front());
    switch (parsed.action)
    {
    case Action::Help:
        PrintUsage(std::cout);
        return 0;
    case Action::Version:
        PrintVersion();
        return 0;
    case Action::DumpPredefined:
        return DumpPredefined(parsed.options);
    case Action::Error:
        std::cerr << parsed.error << '\n';
        PrintUsage(std::cerr);
        return 2;
    case Action::Command:
        return parsed.command->handler(parsed.options);
    }
    return 2;
}
} // namespace cli
