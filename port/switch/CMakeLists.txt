# Nintendo Switch build of Rogue Squadron 64 Recompiled (Switch layer adapted from DK64Recomp-NX by Trinalord777).
# Own root (like the Android port) so the upstream CMakeLists stays untouched. RT64 draws through plume's
# deko3d backend. Build with switch/build.sh.
cmake_minimum_required(VERSION 3.24)
project(rs64recomp_nx LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BUILD_SHARED_LIBS OFF)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Optional LTO and PGO. PGO builds use the instrumented NRO's runtime (pgo_switch.cpp) and the
# stream merge tools in tools/; keep the default build untouched.
option(RS64_LTO "Enable LTO for the hot game, renderer and plume targets" OFF)
option(RS64_HEAVY_DIAG "Heavy diagnostic build: detailed profiling switches and RAM-buffered app logs until 120 s" OFF)
option(RS64_NO_RAM_LOG "Write app logs to the SD card at once (use for crash runs, not for performance runs)" OFF)
option(RS64_RELEASE "Release build: quiet log, no frame profile, no heartbeat log lines (use with PGO + LTO)" OFF)
if(RS64_RELEASE AND RS64_HEAVY_DIAG)
    message(FATAL_ERROR "RS64_RELEASE and RS64_HEAVY_DIAG cannot be used together")
endif()
set(RS64_GIT_COMMIT "unknown" CACHE STRING "Git commit shown in the startup log")
set(RS64_PGO "" CACHE STRING "PGO mode: empty, generate or use")
set_property(CACHE RS64_PGO PROPERTY STRINGS "" generate use)
set(RS64_PGO_DIR "${ROOT}/pgo" CACHE PATH "Directory for PGO profile data")
get_filename_component(RS64_PGO_DIR_ABS "${RS64_PGO_DIR}" ABSOLUTE)
if(RS64_PGO AND NOT RS64_PGO MATCHES "^(generate|use)$")
    message(FATAL_ERROR "RS64_PGO must be empty, generate or use (got: ${RS64_PGO})")
endif()
if(RS64_LTO)
    # -fno-fat-lto-objects archives need the LTO plugin-aware archiver.
    find_program(RS64_GCC_AR NAMES aarch64-none-elf-gcc-ar)
    find_program(RS64_GCC_RANLIB NAMES aarch64-none-elf-gcc-ranlib)
    if(RS64_GCC_AR AND RS64_GCC_RANLIB)
        set(CMAKE_AR "${RS64_GCC_AR}" CACHE FILEPATH "" FORCE)
        set(CMAKE_RANLIB "${RS64_GCC_RANLIB}" CACHE FILEPATH "" FORCE)
    else()
        message(FATAL_ERROR "RS64_LTO needs aarch64-none-elf-gcc-ar and aarch64-none-elf-gcc-ranlib in PATH")
    endif()
endif()

# RT64 as a static library on Switch, with the generated deko3d shader blobs.
set(RT64_STATIC ON CACHE BOOL "" FORCE)
set(RT64_SDL_WINDOW_VULKAN OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_CONTRIB OFF CACHE BOOL "" FORCE)

# Shim headers (sys/mman.h, dlfcn.h, recompui/, recompinput/) take precedence everywhere,
# including inside N64ModernRuntime.
include_directories(BEFORE ${CMAKE_CURRENT_SOURCE_DIR}/shim)
# Shared Switch headers such as rdram_dirty.h are included by N64ModernRuntime and RT64.
include_directories(${CMAKE_CURRENT_SOURCE_DIR})
# Same switches as Thorhax/libultraship's switch.cmake: newlib hides POSIX (posix_memalign,
# fileno) under strict -std=c++20, and has no putc_unlocked.
add_compile_definitions(_GNU_SOURCE=1 FMT_USE_FALLBACK_FILE=1)
# Frame records let crash_switch.c walk the call stack.
add_compile_options(-fno-omit-frame-pointer)
# Source paths in the binary (asserts, logs) relative to the repository: no local paths in a
# released .nro, and the same build from any checkout.
get_filename_component(ROOT_ABS ${ROOT} ABSOLUTE)
add_compile_options(-ffile-prefix-map=${ROOT_ABS}/=)
# fmt's os.cc needs fdopen/fileno, which newlib hides; nothing here uses fmt::file.
set(FMT_OS OFF CACHE BOOL "" FORCE)

add_subdirectory(${ROOT}/lib/N64ModernRuntime ${CMAKE_BINARY_DIR}/N64ModernRuntime)
# Mods: LiveRecomp compiles their code with sljit into a libnx Jit (switch/sljit/sljitConfigPre.h, jit_switch.c).
target_compile_definitions(LiveRecomp PRIVATE SLJIT_HAVE_CONFIG_PRE=1)
target_include_directories(LiveRecomp BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/sljit)

find_package(SDL2 REQUIRED)

# RT64 builds its own plume, re-spirv, zstd and uamlib dependencies. The nested project
# defines the rt64 target; the EXCLUDE_FROM_ALL keeps RT64's host tools out of the build.
add_subdirectory(${ROOT}/lib/rt64 ${CMAKE_BINARY_DIR}/rt64)

# LSFG 2x: Vista's lsfg-deko3d (on-device Lossless.dll conversion + frame generator). Needs
# spirv-cross (GLSL backend, static) and uamlib, which RT64's build already makes.
set(LSFG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/lsfg-deko3d")
set(SPIRV_CROSS_STATIC ON CACHE BOOL "" FORCE)
set(SPIRV_CROSS_CLI OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_GLSL ON CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_MSL OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_CPP OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_REFLECT OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_C_API OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_UTIL OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_WERROR OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_SKIP_INSTALL ON CACHE BOOL "" FORCE)
add_subdirectory(${ROOT}/../tools/shader-tools/spirv-cross-src ${CMAKE_BINARY_DIR}/spirv-cross EXCLUDE_FROM_ALL)
set(LSFG_SPIRV_CROSS_COMMIT "rs64-switch-spirv-cross-1")
set(LSFG_UAM_COMMIT "rs64-switch-uam-1")
configure_file(${LSFG_DIR}/version.hpp.in ${CMAKE_BINARY_DIR}/lsfg/include/lsfg/common/version.hpp @ONLY)
add_library(lsfg-deko3d STATIC
    ${LSFG_DIR}/src/binding.cpp
    ${LSFG_DIR}/src/cache_format.cpp
    ${LSFG_DIR}/src/cache_load.cpp
    ${LSFG_DIR}/src/cache_store.cpp
    ${LSFG_DIR}/src/compile_uam.cpp
    ${LSFG_DIR}/src/dksh.cpp
    ${LSFG_DIR}/src/error.cpp
    ${LSFG_DIR}/src/image_graph.cpp
    ${LSFG_DIR}/src/layout.cpp
    ${LSFG_DIR}/src/pe_resources.cpp
    ${LSFG_DIR}/src/prepare.cpp
    ${LSFG_DIR}/src/schedule.cpp
    ${LSFG_DIR}/src/sha256.cpp
    ${LSFG_DIR}/src/shader_set.cpp
    ${LSFG_DIR}/src/spirv_module.cpp
    ${LSFG_DIR}/src/translate.cpp
    ${LSFG_DIR}/bridge/LSFGFrameGenerator.cpp
    ${LSFG_DIR}/bridge/LSFGShaders.cpp
    ${LSFG_DIR}/bridge/uam_bridge.cpp
)
target_include_directories(lsfg-deko3d
    PUBLIC ${LSFG_DIR}/bridge $ENV{DEVKITPRO}/libnx/include
    PRIVATE ${LSFG_DIR}/include ${CMAKE_BINARY_DIR}/lsfg/include
            ${ROOT}/../repo/lib/uam/source ${ROOT}/../repo/lib/uam/mesa-imported
            ${ROOT}/../repo/lib/uam/generated ${ROOT}/../repo/lib/uam/generated/glsl
            ${ROOT}/../repo/lib/uam/generated/glsl/glcpp)
target_compile_features(lsfg-deko3d PRIVATE cxx_std_20)
target_compile_options(lsfg-deko3d PRIVATE -fexceptions -w)
target_link_libraries(lsfg-deko3d PUBLIC deko3d PRIVATE spirv-cross-glsl spirv-cross-core uamlib)

set(RECOMP_INCLUDES
    ${ROOT}/include
    ${ROOT}/lib/N64ModernRuntime/ultramodern/include
    ${ROOT}/lib/N64ModernRuntime/librecomp/include
    ${ROOT}/lib/N64ModernRuntime/N64Recomp/include
)
# Same flags as upstream for generated code; GCC additionally needs the C diagnostics that
# clang only warns about turned off.
set(RECOMP_C_FLAGS
    -fno-strict-aliasing
    -falign-functions=16
    -Wno-unused-variable
    $<$<COMPILE_LANGUAGE:C>:-Wno-implicit-function-declaration>
    $<$<COMPILE_LANGUAGE:C>:-Wno-int-conversion>
    $<$<COMPILE_LANGUAGE:C>:-Wno-incompatible-pointer-types>
)

file(GLOB FUNC_SOURCES ${ROOT}/RecompiledFuncs/*.c ${ROOT}/RecompiledFuncs/*.cpp)
add_library(RecompiledFuncs STATIC ${FUNC_SOURCES} ${ROOT}/src/game/toml_hooks.c)
target_include_directories(RecompiledFuncs PRIVATE ${RECOMP_INCLUDES} ${ROOT}/src)
target_compile_options(RecompiledFuncs PRIVATE ${RECOMP_C_FLAGS} -include ${ROOT}/include/mem_wu.h)
# GCC: originals weak, patches and src/ overrides strong (see lib/N64ModernRuntime/N64Recomp/include/recomp.h).
target_compile_definitions(RecompiledFuncs PRIVATE RECOMP_FUNC_WEAK main=rs_main)

# patches_bin.c is generated by switch/build.sh from patches/patches.bin.
add_library(PatchesLib OBJECT
    ${ROOT}/RecompiledPatches/patches.c
    ${ROOT}/RecompiledPatches/patches_bin.c
)
target_include_directories(PatchesLib PRIVATE ${RECOMP_INCLUDES})
target_compile_options(PatchesLib PRIVATE ${RECOMP_C_FLAGS} -include ${ROOT}/include/mem_wu.h)

# RSPRecomp output for the boot and MusyX audio ucodes (fixed up by switch/build.sh), compiled as C++.
set(UCODE_SOURCES ${ROOT}/build/factor5_ucode/factor5_boot_recompiled.c ${ROOT}/build/factor5_ucode/musyx_audio_recompiled.c)
set_source_files_properties(${UCODE_SOURCES} PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-Wno-unused-variable;-fpermissive")

# Warm the specialized raster shaders with the same combinations the PC build lists. RT64
# compiles them on worker threads while the game boots.
set(RS64_SHADER_COMBOS_FILE "${ROOT}/tools/d3d11/shader_combos.txt")
file(READ "${RS64_SHADER_COMBOS_FILE}" RS64_SHADER_COMBOS)
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generated/rs64_shader_combos.inl"
    CONTENT "R\"RS64(@RS64_SHADER_COMBOS@)RS64\"\n" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RS64_SHADER_COMBOS_FILE}")

# Assets upstream embeds with file_to_c: generated here as C arrays (default light presets,
# MODS page image model) into the build's generated include folder.
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/generated)
function(rs64_embed_asset INPUT SYMBOL TYPE HEADER)
    file(READ "${INPUT}" _hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
    string(REGEX REPLACE ",$" "" _bytes "${_bytes}")
    set(_c "${CMAKE_BINARY_DIR}/generated/${HEADER}.c")
    set(_h "${CMAKE_BINARY_DIR}/generated/${HEADER}.h")
    file(WRITE "${_c}" "const ${TYPE} ${SYMBOL}[] = { ${_bytes} };\nconst unsigned long ${SYMBOL}_size = sizeof(${SYMBOL});\n")
    file(WRITE "${_h}" "#pragma once\n#include <stddef.h>\n#ifdef __cplusplus\nextern \"C\" {\n#endif\nextern const ${TYPE} ${SYMBOL}[];\nextern const unsigned long ${SYMBOL}_size;\n#ifdef __cplusplus\n}\n#endif\n")
    set(RS64_GENERATED_ASSETS ${RS64_GENERATED_ASSETS} ${_c} PARENT_SCOPE)
endfunction()
rs64_embed_asset(${ROOT}/src/video/default_lights.json rs64_default_lights char default_lights)
rs64_embed_asset(${ROOT}/src/game/menus/mod_image/mod_image_HOB.bps rs64_mod_image_HOB_bps "unsigned char" rs64_mod_image_HOB_bps)
rs64_embed_asset(${ROOT}/src/game/menus/mod_image/mod_image_HMT rs64_mod_image_HMT "unsigned char" rs64_mod_image_HMT)

# The game's own host code from src/: hooks, overlays, patches, audio, mod host API, menus, language
# and lockstep (the input replay and hash checks the hooks consult). The PC frontend (src/main) is
# replaced by the Switch files below; the RT64 renderer context is shared with the PC build.
file(GLOB RS64_GAME_SOURCES
    ${ROOT}/src/game/*.cpp
    ${ROOT}/src/game/menus/*.cpp
    ${ROOT}/src/game/lang/*.cpp
    ${ROOT}/src/game/mod_content/*.cpp
    ${ROOT}/src/host_api/*.cpp
    ${ROOT}/src/lockstep/*.cpp
)
add_executable(rs64recomp
    ${RS64_GAME_SOURCES}
    ${RS64_GENERATED_ASSETS}
    ${ROOT}/src/audio/audio.cpp
    ${ROOT}/src/video/rt64_render_context.cpp
    ${ROOT}/src/video/video_config.cpp
    ${ROOT}/src/video/render_diag.cpp
    ${ROOT}/src/video/hdr_display.cpp
    ${ROOT}/src/input/input_bindings.cpp
    ${ROOT}/src/input/input_host.cpp
    ${ROOT}/src/input/rumble.cpp
    ${ROOT}/src/input/touch_config.cpp
    ${ROOT}/src/input/touch_input.cpp
    ${ROOT}/src/input/touch_menu.cpp
    ${UCODE_SOURCES}
    rs64_stubs.cpp
    switch_menus.cpp
    switch_settings.cpp
    frontend_switch.cpp
    input_switch.cpp
    main_switch.cpp
    pgo_switch.cpp
    ram_log_switch.cpp
    rdram_dirty.cpp
    mman_switch.c
    threads_switch.c
    crash_switch.c
    render_rt64.cpp
    rs64_rt64_compat.cpp
    nx_settings.cpp
    nx_cheats.cpp
    vsync_switch.cpp
    window_switch.c
    jit_switch.c
    perf_switch.cpp
    switch_saltynx.cpp
    lsfg_switch.cpp
)
target_include_directories(rs64recomp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_BINARY_DIR}/generated
    ${RECOMP_INCLUDES}
    ${ROOT}/lib/rt64/src
    ${ROOT}/lib/rt64/src/contrib
    ${ROOT}/lib/rt64/src/contrib/plume
    ${ROOT}/lib/rt64/src/contrib/imgui
    ${ROOT}/lib/rt64/src/contrib/hlslpp/include
    ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/lsfg-deko3d/bridge
    ${ROOT}/lib/N64ModernRuntime/thirdparty/sse2neon
    ${ROOT}/lib/N64ModernRuntime/thirdparty
    ${ROOT}/src
    ${ROOT}/RecompiledFuncs
    ${ROOT}/RecompiledPatches
    $ENV{DEVKITPRO}/portlibs/switch/include
    $ENV{DEVKITPRO}/portlibs/switch/include/SDL2
)
target_compile_definitions(rs64recomp PRIVATE RS64_VERSION_STRING="1.0.5-switch" HLSL_CPU FFX_GCC)
if(RS64_HEAVY_DIAG)
    target_compile_definitions(rs64recomp PRIVATE RS64_HEAVY_DIAG=1)
endif()
# Keep app logs in RAM for every build: no SD-card writes during play. The heartbeat
# flushes after 120 s, and a normal exit always writes the remaining lines.
if(NOT RS64_NO_RAM_LOG)
    target_compile_definitions(rs64recomp PRIVATE RS64_RAM_LOG=1)
    target_link_options(rs64recomp PRIVATE -Wl,--wrap=_write_r)
endif()
target_compile_definitions(rs64recomp PRIVATE RS64_GIT_COMMIT="${RS64_GIT_COMMIT}" RS64_PGO_MODE="${RS64_PGO}")
if(RS64_LTO)
    target_compile_definitions(rs64recomp PRIVATE RS64_LTO_ENABLED=1)
endif()
if(RS64_RELEASE)
    foreach(_rs64_release_target rs64recomp rt64 plume librecomp ultramodern RecompiledFuncs PatchesLib)
        if(TARGET ${_rs64_release_target})
            target_compile_definitions(${_rs64_release_target} PRIVATE RS64_RELEASE=1)
        endif()
    endforeach()
endif()

# LTO/PGO: the same targets are instrumented and optimized so the profile and the optimized
# build have matching function names. Wrapper files define --wrap targets and stay non-LTO.
set(RS64_LTO_COMPILE -flto -fno-fat-lto-objects)
set(RS64_LTO_LINK -flto=4 -flto-partition=balanced -ffp-contract=off -fno-strict-aliasing)
set(RS64_PGO_FLAGS "")
if(RS64_PGO STREQUAL "generate")
    set(RS64_PGO_FLAGS
        -fprofile-generate=${RS64_PGO_DIR_ABS}
        -fprofile-prefix-path=${CMAKE_BINARY_DIR}
        -fno-profile-values
        -fprofile-update=single
        -fprofile-info-section=gcov_info
    )
    target_compile_definitions(rs64recomp PRIVATE RS64_PGO_GENERATE=1)
elseif(RS64_PGO STREQUAL "use")
    file(GLOB_RECURSE RS64_PGO_GCDA "${RS64_PGO_DIR_ABS}/*.gcda")
    if(NOT RS64_PGO_GCDA)
        message(FATAL_ERROR "RS64_PGO=use needs merged .gcda files in ${RS64_PGO_DIR_ABS}")
    endif()
    set(RS64_PGO_FLAGS
        -fprofile-use=${RS64_PGO_DIR_ABS}
        -fprofile-prefix-path=${CMAKE_BINARY_DIR}
        -fprofile-correction
        -fno-profile-values
        -fprofile-partial-training
        -Wno-missing-profile
        -Wno-coverage-mismatch
    )
endif()
foreach(_rs64_opt_target rs64recomp rt64 plume RecompiledFuncs PatchesLib)
    if(TARGET ${_rs64_opt_target})
        if(RS64_LTO)
            target_compile_options(${_rs64_opt_target} PRIVATE ${RS64_LTO_COMPILE})
            # xxHash's default forced unaligned access breaks strict aliasing once LTO inlines it
            # into cache-key code (Renut's nfsmw-nx finding).
            target_compile_definitions(${_rs64_opt_target} PRIVATE XXH_FORCE_MEMORY_ACCESS=0)
        endif()
        if(RS64_PGO_FLAGS)
            target_compile_options(${_rs64_opt_target} PRIVATE ${RS64_PGO_FLAGS})
        endif()
    endif()
endforeach()
if(RS64_LTO)
    target_link_options(rs64recomp PRIVATE ${RS64_LTO_LINK})
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/threads_switch.c
        ${CMAKE_CURRENT_SOURCE_DIR}/ram_log_switch.cpp
        TARGET_DIRECTORY rs64recomp PROPERTIES COMPILE_OPTIONS "-fno-lto")
    set_source_files_properties(
        ${ROOT}/lib/rt64/src/contrib/plume/plume_deko3d.cpp
        ${ROOT}/lib/rt64/src/contrib/plume/plume_deko3d_commands.cpp
        TARGET_DIRECTORY plume PROPERTIES COMPILE_OPTIONS "-fno-lto")
endif()
if(RS64_PGO_FLAGS)
    # The driver must also link the PGO runtime/use flags into the executable.
    target_link_options(rs64recomp PRIVATE ${RS64_PGO_FLAGS})
endif()
# OBJECT objects link like the game's own sources, so the func_map binds to the patch bodies (as on PC).
target_sources(rs64recomp PRIVATE $<TARGET_OBJECTS:PatchesLib>)
target_compile_options(rs64recomp PRIVATE -fno-strict-aliasing -fms-extensions)
# libnx gives std::thread 128 KiB stacks and cannot detach threads: see threads_switch.c.
target_link_options(rs64recomp PRIVATE -Wl,--wrap=pthread_create,--wrap=pthread_detach,--wrap=nvioctlChannel_KickoffPb,--wrap=nvGpuChannelKickoff)
# The recompiled libraries call into each other in both directions; CMake only predefines
# RESCAN for desktop platforms.
set(CMAKE_CXX_LINK_GROUP_USING_RESCAN "LINKER:--start-group" "LINKER:--end-group")
set(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED TRUE)
target_link_libraries(rs64recomp PRIVATE
    "$<LINK_GROUP:RESCAN,RecompiledFuncs,librecomp,ultramodern>"
    rt64
    lsfg-deko3d
    SDL2::SDL2
    nx
)

# As on PC: src/ overrides of runtime and recompiled symbols take the first definition.
target_link_options(rs64recomp PRIVATE -Wl,--allow-multiple-definition)

nx_generate_nacp(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/rs64recomp.nacp
    NAME "Rogue Squadron 64 Recompiled"
    AUTHOR "RS64Recomp team, Switch layer from DK64Recomp-NX"
    VERSION "1.0.5"
)
nx_create_nro(rs64recomp_nro
    TARGET rs64recomp
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/rs64recomp.nro
    ICON ${CMAKE_CURRENT_SOURCE_DIR}/icon.jpg
    NACP ${CMAKE_CURRENT_BINARY_DIR}/rs64recomp.nacp
)
