// A minimal addon for the tests: it registers `int sample_add(int a, int b)`.
// Built a second time with SAMPLE_BAD_ABI, it declares an ABI number the CLI does not know.
#include <angelscript-cli/addon.h>

#ifdef SAMPLE_BAD_ABI
ASC_ADDON_EXPORT const asc_addon_info* asc_addon_get_info(void)
{
    static const asc_addon_info info = {ASC_ADDON_ABI + 1, "badabi", "0.0.0", ANGELSCRIPT_VERSION};
    return &info;
}
#else
ASC_ADDON_INFO("sample", "0.1.0")
#endif

static int Add(int a, int b)
{
    return a + b;
}

ASC_ADDON_EXPORT int asc_addon_register(asIScriptEngine* engine, const asc_host_api* host)
{
    if (!host || host->abi != ASC_ADDON_ABI || host->angelscript_version != ANGELSCRIPT_VERSION)
        return asERROR;
    return engine->RegisterGlobalFunction("int sample_add(int a, int b)", asFUNCTION(Add), asCALL_CDECL);
}
