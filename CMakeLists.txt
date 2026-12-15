# Dirt Town VR. The mod is a Windows DLL (it also runs under Proton); the unit tests build on any platform, so pure
# code stays portable.
cmake_minimum_required(VERSION 3.25)

# The version is not kept in the repository: the release workflow computes it from the last release tag and passes it
# here. Local and branch builds are 0.0.0.
set(DTVR_VERSION "0.0.0" CACHE STRING "Release version (X.Y.Z), set by the release workflow")
project(DirtTownVR VERSION ${DTVR_VERSION} LANGUAGES CXX)

option(DTVR_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(DTVR_BUILD_TESTS "Build the unit tests" ON)

set(SRC "${CMAKE_SOURCE_DIR}/src")

# Every target of the project: C++20, the strict warning level, and warnings as errors on request (CI turns it on).
function(dtvr_defaults target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus
                               $<$<BOOL:${DTVR_WARNINGS_AS_ERRORS}>:/WX>)
        target_compile_definitions(${target} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion
                               $<$<BOOL:${DTVR_WARNINGS_AS_ERRORS}>:-Werror>)
    endif()
endfunction()

# Pure code shared by the mod and the tests (src/common): headers only, no platform calls.
add_library(dtvr_common INTERFACE
    "${SRC}/common/log_line.h"
    "${SRC}/common/sdl_version.h")
target_include_directories(dtvr_common INTERFACE "${SRC}")

if(WIN32)
    # The real SDL, which the mod hands the game's SDL calls to: SDL's official Windows build, checked by its hash. It
    # must match the game's SDL (3.4.x, by its function table), not just be newer: with 3.4.22 the game crashed at
    # start-up where it looks up its graphics adapter (2026-12-14), most likely because it reads SDL's internal GPU
    # structures, whose layout can change between patch releases. 3.4.0 is the version Laffer's mod runs with.
    include(FetchContent)
    FetchContent_Declare(sdl3_runtime
        URL "https://github.com/libsdl-org/SDL/releases/download/release-3.4.0/SDL3-3.4.0-win32-x64.zip"
        URL_HASH SHA256=fdb00563e2a17e7125681da0e8b06afcc7e0ef7ab73b7edcd8f2f7bd0ae73d3e
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(sdl3_runtime)

    # The mod (src/mod): DirtTownVR.dll, with SDL3.dll beside it, in build/<config>/mod/.
    add_library(dtvr_mod SHARED
        "${SRC}/mod/dllmain.cpp"
        "${SRC}/mod/sdl_entry.cpp"
        "${SRC}/mod/real_sdl.h"
        "${SRC}/mod/real_sdl.cpp"
        "${SRC}/mod/log.h"
        "${SRC}/mod/log.cpp"
        "${SRC}/mod/module_paths.h"
        "${SRC}/mod/module_paths.cpp")
    set_target_properties(dtvr_mod PROPERTIES
        OUTPUT_NAME "DirtTownVR"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/mod")
    target_compile_definitions(dtvr_mod PRIVATE DTVR_VERSION_TEXT="${PROJECT_VERSION}")
    target_link_libraries(dtvr_mod PRIVATE dtvr_common)
    dtvr_defaults(dtvr_mod)
    add_custom_command(TARGET dtvr_mod POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${sdl3_runtime_SOURCE_DIR}/SDL3.dll"
                "$<TARGET_FILE_DIR:dtvr_mod>")
endif()

# The release layout, the one place it is defined: cmake --install build --config Release --prefix dist/DirtTownVR
# gives the folder that CI uploads and a release zips.
if(WIN32)
    install(FILES "$<TARGET_FILE:dtvr_mod>" "${sdl3_runtime_SOURCE_DIR}/SDL3.dll" DESTINATION mod)
    install(FILES "${sdl3_runtime_SOURCE_DIR}/LICENSE.txt" DESTINATION licenses RENAME SDL3-LICENSE.txt)
endif()
install(FILES README.md LICENSE DESTINATION .)

# Unit tests (tests/): every tests/*.cpp in one executable, run by ctest.
if(DTVR_BUILD_TESTS)
    enable_testing()
    file(GLOB DTVR_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/*.cpp")
    add_executable(dtvr_tests ${DTVR_TEST_SOURCES})
    target_link_libraries(dtvr_tests PRIVATE dtvr_common)
    set_target_properties(dtvr_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    dtvr_defaults(dtvr_tests)
    add_test(NAME dtvr_tests COMMAND dtvr_tests)
endif()
