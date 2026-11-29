add_executable(angelscript-cli-unit
    unit/main.cpp
    ../src/cli/CommandLine.cpp
    ../src/runtime/AddonInstall.cpp
    ../src/runtime/AddonRegistry.cpp
    ../src/runtime/Jit.cpp
    ../src/runtime/MiniJson.cpp
    ../src/runtime/Process.cpp
    ../src/runtime/Project.cpp
    ../src/runtime/Sha256.cpp
)
if(ANGELSCRIPT_CLI_HAS_DUMP_PREDEFINED)
    target_sources(angelscript-cli-unit PRIVATE ../src/runtime/ClangFormatStyle.cpp)
    target_compile_definitions(angelscript-cli-unit PRIVATE ANGELSCRIPT_CLI_HAS_DUMP_PREDEFINED=1)
endif()
configure_cli_target(angelscript-cli-unit)
target_include_directories(angelscript-cli-unit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_include_directories(angelscript-cli-unit SYSTEM PRIVATE "${ANGELSCRIPT_SDK}/angelscript/include")
target_include_directories(angelscript-cli-unit SYSTEM PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../external/angelscript-api-dumper/include")
add_test(NAME cli-unit COMMAND angelscript-cli-unit)

# Two copies of a tiny addon, each in its own folder as `--addon <folder>` and `--addon <name>` expect:
# `sample` is valid and `badabi` declares an ABI number the CLI does not know.
foreach(sample_addon IN ITEMS sample badabi)
    add_library(asc-test-addon-${sample_addon} SHARED addons/sample/sample.cpp)
    configure_cli_target(asc-test-addon-${sample_addon})
    target_include_directories(asc-test-addon-${sample_addon} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
    target_include_directories(asc-test-addon-${sample_addon} SYSTEM PRIVATE "${ANGELSCRIPT_SDK}/angelscript/include")
    set(sample_addon_dir "$<1:${CMAKE_BINARY_DIR}/test-addons/${sample_addon}>")
    set_target_properties(asc-test-addon-${sample_addon} PROPERTIES
        OUTPUT_NAME ${sample_addon}
        RUNTIME_OUTPUT_DIRECTORY "${sample_addon_dir}"
        LIBRARY_OUTPUT_DIRECTORY "${sample_addon_dir}")
    # `badabi` declares ABI 2, in its manifest as in its library.
    set(sample_abi 1)
    if(sample_addon STREQUAL "badabi")
        set(sample_abi 2)
    endif()
    configure_file(addons/sample/addon.json.in "${CMAKE_BINARY_DIR}/test-addons/${sample_addon}/addon.json" @ONLY)
endforeach()
target_compile_definitions(asc-test-addon-badabi PRIVATE SAMPLE_BAD_ABI=1)

set(cli_core_cases hello args stdlib int-main void-main compile-error exception jit-hot check-ok check-fail include
    no-entry usage install init version help net-echo net-refused net-closed dump-predefined dump-format
    addon addon-name addon-dump addon-abi addon-missing addon-unknown addon-only-addons)
# `addon install` downloads with curl and unpacks with tar; the test serves a local file:// release tree.
find_program(ANGELSCRIPT_CLI_CURL NAMES curl)
find_program(ANGELSCRIPT_CLI_TAR NAMES tar)
if(ANGELSCRIPT_CLI_CURL AND ANGELSCRIPT_CLI_TAR)
    list(APPEND cli_core_cases addon-manage)
endif()
# The names a release asset carries for this build.
if(WIN32)
    set(cli_asset_system windows)
elseif(APPLE)
    set(cli_asset_system macos)
else()
    set(cli_asset_system linux)
endif()
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|ARM64|aarch64)$")
    set(cli_asset_arch arm64)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(cli_asset_arch x64)
else()
    set(cli_asset_arch x86)
endif()
# These cases use add-ons whose API changed after 2.32 (filesystem, datetime), so older engines skip them,
# and so do portable builds of releases whose add-ons have no generic calling convention.
set(cli_addon_cases filesystem datetime examples)
set(cli_cases ${cli_core_cases})
if(ANGELSCRIPT_ENGINE_NUMBER GREATER_EQUAL 23300 AND NOT cli_skipped_addons)
    list(APPEND cli_cases ${cli_addon_cases})
endif()
set(cli_expected_jit unavailable)
if(ANGELSCRIPT_CLI_JIT STREQUAL "angelsea")
    set(cli_expected_jit angelsea)
endif()
set(cli_check_dump_snapshot OFF)
if(requested_sdk STREQUAL bundled_sdk AND ANGELSCRIPT_ENGINE_VERSION STREQUAL "2.39.0")
    set(cli_check_dump_snapshot ON)
endif()
foreach(integration_case IN LISTS cli_cases)
    add_test(NAME "cli-${integration_case}"
        COMMAND "${CMAKE_COMMAND}" "-DCLI=$<TARGET_FILE:angelscript-cli>" "-DCASE=${integration_case}"
                "-DVERSION=${PROJECT_VERSION}"
                "-DENGINE_VERSION=${ANGELSCRIPT_ENGINE_VERSION}"
                "-DENGINE_NUMBER=${ANGELSCRIPT_ENGINE_NUMBER}"
                "-DCHECK_DUMP_SNAPSHOT=${cli_check_dump_snapshot}"
                "-DEXPECTED_JIT=${cli_expected_jit}"
                "-DADDONS=${CMAKE_BINARY_DIR}/test-addons"
                "-DWORK=${CMAKE_BINARY_DIR}/addon-test-${integration_case}"
                "-DASSET_SYSTEM=${cli_asset_system}" "-DASSET_ARCH=${cli_asset_arch}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/integration.cmake")
endforeach()

find_program(ANGELSCRIPT_CLI_NODE NAMES node nodejs)
if(ANGELSCRIPT_CLI_NODE AND ANGELSCRIPT_CLI_HAS_DAP)
    add_test(NAME cli-dap
        COMMAND "${ANGELSCRIPT_CLI_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/dap/handshake.mjs"
                "$<TARGET_FILE:angelscript-cli>")
    set_tests_properties(cli-dap PROPERTIES TIMEOUT 40)
endif()
