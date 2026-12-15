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

# The mod (src/mod): DirtTownVR.dll, in build/<config>/mod/.
if(WIN32)
    add_library(dtvr_mod SHARED
        "${SRC}/mod/dllmain.cpp")
    set_target_properties(dtvr_mod PROPERTIES
        OUTPUT_NAME "DirtTownVR"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/mod")
    dtvr_defaults(dtvr_mod)
endif()

# The release layout, the one place it is defined: cmake --install build --config Release --prefix dist/DirtTownVR
# gives the folder that CI uploads and a release zips.
if(WIN32)
    install(FILES "$<TARGET_FILE:dtvr_mod>" DESTINATION mod)
endif()
install(FILES README.md LICENSE DESTINATION .)

# Unit tests (tests/): every tests/*.cpp in one executable, run by ctest.
if(DTVR_BUILD_TESTS)
    enable_testing()
    file(GLOB DTVR_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/*.cpp")
    add_executable(dtvr_tests ${DTVR_TEST_SOURCES})
    target_include_directories(dtvr_tests PRIVATE "${SRC}")
    set_target_properties(dtvr_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    dtvr_defaults(dtvr_tests)
    add_test(NAME dtvr_tests COMMAND dtvr_tests)
endif()
