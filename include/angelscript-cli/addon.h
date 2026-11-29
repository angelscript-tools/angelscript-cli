/**
 * @file addon.h
 * @brief The contract between angelscript-cli and a native addon.
 *
 * An addon is a shared library that registers types and functions on the script engine of the CLI.
 * It exports two C functions, `asc_addon_get_info` and `asc_addon_register`, and includes only
 * `angelscript.h` (the interface of the engine is made of virtual methods, so it needs no AngelScript
 * library). Use `ASC_ADDON_INFO(name, version)` to define the first one.
 *
 * ```cpp
 * #include <angelscript-cli/addon.h>
 *
 * ASC_ADDON_INFO("sample", "0.1.0")
 *
 * ASC_ADDON_EXPORT int asc_addon_register(asIScriptEngine* engine, const asc_host_api* host)
 * {
 *     (void)host;
 *     return engine->RegisterGlobalFunction("int sample_add(int, int)", asFUNCTION(add), asCALL_CDECL);
 * }
 * ```
 *
 * The CLI loads the addon only when the ABI number and the AngelScript version it was built against
 * equal the ones of the CLI. Build it with the same compiler family as the CLI (MSVC on Windows, GCC or
 * Clang elsewhere). On Windows the CLI links the C runtime statically, so each module has its own heap:
 * never free memory that the other side allocated.
 */
#ifndef ANGELSCRIPT_CLI_ADDON_H
#define ANGELSCRIPT_CLI_ADDON_H

#include <angelscript.h>
#include <stdint.h>

/** Version of this contract. It changes only when a struct or a function below changes incompatibly. */
#define ASC_ADDON_ABI 1

#ifdef __cplusplus
#define ASC_ADDON_EXTERN extern "C"
#else
#define ASC_ADDON_EXTERN
#endif

#if defined(_WIN32)
#define ASC_ADDON_EXPORT ASC_ADDON_EXTERN __declspec(dllexport)
#else
#define ASC_ADDON_EXPORT ASC_ADDON_EXTERN __attribute__((visibility("default")))
#endif

/** What the CLI offers to an addon while it registers. Read-only; the pointers are valid during asc_addon_register. */
typedef struct asc_host_api
{
    uint32_t abi;            /**< ASC_ADDON_ABI of the CLI. */
    uint32_t size;           /**< sizeof(asc_host_api) of the CLI; a larger value only adds fields at the end. */
    int angelscript_version; /**< ANGELSCRIPT_VERSION the CLI engine was built from. */
    const char* angelscript_options;           /**< asGetLibraryOptions() of the CLI engine. */
    asIScriptContext* (*active_context)(void); /**< The host's asGetActiveContext, for natives called from scripts. */
    void (*log)(int level,
                const char* message); /**< Writes a line to the CLI's stderr; level 0 error, 1 warning, 2 info. */
    const char* addon_dir;            /**< UTF-8 folder the addon library was loaded from. */
} asc_host_api;

/** What an addon says about itself. Static data owned by the addon. */
typedef struct asc_addon_info
{
    uint32_t abi;            /**< ASC_ADDON_ABI the addon was built against. */
    const char* name;        /**< Short lowercase name, the one used with `--addon`. */
    const char* version;     /**< Version of the addon, for messages. */
    int angelscript_version; /**< ANGELSCRIPT_VERSION the addon was built against. */
} asc_addon_info;

/** Defines asc_addon_get_info for an addon with the given name and version (string literals). */
#define ASC_ADDON_INFO(addon_name, addon_version)                                                                      \
    ASC_ADDON_EXPORT const asc_addon_info* asc_addon_get_info(void)                                                    \
    {                                                                                                                  \
        static const asc_addon_info info = {ASC_ADDON_ABI, addon_name, addon_version, ANGELSCRIPT_VERSION};            \
        return &info;                                                                                                  \
    }

#endif
