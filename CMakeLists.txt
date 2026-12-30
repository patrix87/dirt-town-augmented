# Dirt Town Augmented. The mod is a Windows DLL (it also runs under Proton); the unit tests build on any platform, so
# pure code stays portable.
cmake_minimum_required(VERSION 3.25)

# The version is not kept in the repository: the release workflow computes it from the last release tag and passes it
# here. Local and branch builds are 0.0.0.
set(DTVR_VERSION "0.0.0" CACHE STRING "Release version (X.Y.Z), set by the release workflow")
project(DirtTownAugmented VERSION ${DTVR_VERSION} LANGUAGES CXX)

# The product's name as players see it, the one place to change it: the launcher's exe ("Dirt Town Augmented.exe") and
# window, its report, the log, the name the VR software is given, and the installer. The mod's own files are named
# without spaces (DirtTownAugmented.dll, .ini, .log, -frames.csv, -report.txt), in the code and the tools where they are
# read. The code's dtvr and DTVR_ prefixes are from the name before 1.0.0, Dirt Town VR, and seen by no player.
set(DTVR_PRODUCT_NAME "Dirt Town Augmented")

# What the launcher and the log say the version is. A local build is 0.0.0, so it says where it comes from: the last
# release and the commits since, as "0.2.0+25, local build". Read when CMake configures.
set(DTVR_VERSION_SHOWN "${PROJECT_VERSION}")
# The released version alone, for the README's pictures of the launcher; without Git, a local build's own 0.0.0.
set(DTVR_LAST_RELEASE "${PROJECT_VERSION}")
if(DTVR_VERSION STREQUAL "0.0.0")
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(COMMAND "${GIT_EXECUTABLE}" describe --tags --long --match "v*"
                        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE DTVR_DESCRIBED
                        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(DTVR_DESCRIBED MATCHES "^v([0-9]+\\.[0-9]+\\.[0-9]+)-([0-9]+)-g")
            set(DTVR_VERSION_SHOWN "${CMAKE_MATCH_1}+${CMAKE_MATCH_2}, local build")
            set(DTVR_LAST_RELEASE "${CMAKE_MATCH_1}")
        endif()
    endif()
endif()
# Who the program is to Windows, by the installer's script, where it never changes: the launcher finds by it whether it
# was installed, or unzipped by the player.
file(STRINGS "${CMAKE_SOURCE_DIR}/installer/setup.iss" DTVR_INSTALLER_ID REGEX "^AppId=")
if(NOT DTVR_INSTALLER_ID MATCHES "^AppId={({[0-9A-F-]+})$")
    message(FATAL_ERROR "No AppId in installer/setup.iss")
endif()
set(DTVR_INSTALLER_ID "${CMAKE_MATCH_1}")
# In a header, not a compiler definition: the assembler is given the definitions too, and its command line cannot take
# spaces in one.
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generated/dtvr_version.h"
     CONTENT "// dtvr_version.h - the product's name, the version the launcher and the log show, and the installer's AppId, written by CMake.\n#pragma once\n#define DTVR_PRODUCT_NAME \"${DTVR_PRODUCT_NAME}\"\n#define DTVR_VERSION_TEXT \"${DTVR_VERSION_SHOWN}\"\n#define DTVR_INSTALLER_ID \"${DTVR_INSTALLER_ID}\"\n#define DTVR_LAST_RELEASE \"${DTVR_LAST_RELEASE}\"\n")

# The same for the Windows installer (installer/setup.iss, built by tools/build_installer.py), with the version, who
# publishes it and where it lives.
set(DTVR_PUBLISHER "patrix87")
set(DTVR_HOMEPAGE "https://github.com/patrix87/dirt-town-augmented")
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generated/dtvr_product.iss"
     CONTENT "; dtvr_product.iss - the product as the installer names it, written by CMake.\n#define ProductName \"${DTVR_PRODUCT_NAME}\"\n#define ProductVersion \"${PROJECT_VERSION}\"\n#define Publisher \"${DTVR_PUBLISHER}\"\n#define ProductUrl \"${DTVR_HOMEPAGE}\"\n")

# The launcher's English, lang/en.txt, built in so that every text has words even without the file. Read again when
# it changes. MSVC takes up to 16 KB in one raw string: one for each group of lines, which the compiler joins.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/lang/en.txt")
file(READ "${CMAKE_SOURCE_DIR}/lang/en.txt" DTVR_ENGLISH)
string(REPLACE "\n\n" "\n\n)dtvr_text\"\nR\"dtvr_text(" DTVR_ENGLISH "${DTVR_ENGLISH}")
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generated/dtvr_english.h"
     CONTENT "// dtvr_english.h - lang/en.txt, written by CMake.\n#pragma once\n#include <string_view>\nconstexpr std::string_view kEnglishTexts = R\"dtvr_text(@DTVR_ENGLISH@)dtvr_text\";\n"
     @ONLY)

option(DTVR_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(DTVR_BUILD_TESTS "Build the unit tests" ON)
# OFF for the Nexus Mods version, whose launcher must not go online: it is then built without the updater, and says
# where the version that has it is.
option(DTVR_UPDATER "The launcher looks for a newer version on GitHub and can install it" ON)

set(SRC "${CMAKE_SOURCE_DIR}/src")

# Every target of the project: C++20, the strict warning level, and warnings as errors on request (CI turns it on).
function(dtvr_defaults target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8;/Zc:__cplusplus>"
                               "$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<BOOL:${DTVR_WARNINGS_AS_ERRORS}>>:/WX>")
        target_compile_definitions(${target} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion
                               $<$<BOOL:${DTVR_WARNINGS_AS_ERRORS}>:-Werror>)
    endif()
endfunction()

# Windows' details of a file of ours, in its Properties: what it is and who makes it, from the names set above and the
# copyright line of LICENSE. type: VFT_APP or VFT_DLL.
file(STRINGS "${CMAKE_SOURCE_DIR}/LICENSE" DTVR_COPYRIGHT REGEX "^Copyright ")
function(dtvr_version_details target DETAILS_TYPE DETAILS_FILE DETAILS_DESCRIPTION)
    configure_file("${SRC}/version.rc.in" "${CMAKE_BINARY_DIR}/generated/${target}_version.rc" @ONLY)
    target_sources(${target} PRIVATE "${CMAKE_BINARY_DIR}/generated/${target}_version.rc")
endfunction()

# Pure code shared by the mod and the tests (src/common): headers only, no platform calls.
add_library(dtvr_common INTERFACE
    "${SRC}/common/advanced_settings.h"
    "${SRC}/common/advice_words.h"
    "${SRC}/common/aim_ray.h"
    "${SRC}/common/aim_spot.h"
    "${SRC}/common/button_words.h"
    "${SRC}/common/chase_math.h"
    "${SRC}/common/controller_button.h"
    "${SRC}/common/even_turn.h"
    "${SRC}/common/direction_words.h"
    "${SRC}/common/display_period.h"
    "${SRC}/common/eye_angles.h"
    "${SRC}/common/eye_view.h"
    "${SRC}/common/machine_values.h"
    "${SRC}/common/menu_input.h"
    "${SRC}/common/keys.h"
    "${SRC}/common/mod_input.h"
    "${SRC}/common/frame_pace.h"
    "${SRC}/common/frame_times.h"
    "${SRC}/common/geometry.h"
    "${SRC}/common/graphics_loss.h"
    "${SRC}/common/graphics_parts.h"
    "${SRC}/common/log_line.h"
    "${SRC}/common/live_settings.h"
    "${SRC}/common/pad_capture.h"
    "${SRC}/common/panel.h"
    "${SRC}/common/play_mode.h"
    "${SRC}/common/performance_advice.h"
    "${SRC}/common/performance_stats.h"
    "${SRC}/common/play_record.h"
    "${SRC}/common/steady_clock.h"
    "${SRC}/common/steady_feet.h"
    "${SRC}/common/shadow_fit.h"
    "${SRC}/common/slider_steps.h"
    "${SRC}/common/soft_ride.h"
    "${SRC}/common/soft_turn.h"
    "${SRC}/common/ride_fall.h"
    "${SRC}/common/steamvr_settings.h"
    "${SRC}/common/sdl_version.h"
    "${SRC}/common/settings.h"
    "${SRC}/common/text_file.h"
    "${SRC}/common/texts.h"
    "${SRC}/common/walk_way.h"
    "${SRC}/common/turn_evenness.h"
    "${SRC}/common/upscalers.h"
    "${SRC}/common/utf8.h"
    "${SRC}/common/work_history.h")
target_include_directories(dtvr_common INTERFACE "${SRC}")

# The maths of the stereo view (src/stereo): portable, so the tests run it on Linux too.
add_library(dtvr_stereo_math STATIC
    "${SRC}/stereo/game_camera.h"
    "${SRC}/stereo/game_camera.cpp"
    "${SRC}/stereo/eye_camera.h"
    "${SRC}/stereo/eye_camera.cpp"
    "${SRC}/stereo/outline_choices.h"
    "${SRC}/stereo/outline_choices.cpp"
    "${SRC}/stereo/outline_tags.h"
    "${SRC}/stereo/outline_tags.cpp"
    "${SRC}/stereo/outline_shaders.h"
    "${SRC}/stereo/outline_shaders.cpp"
    "${SRC}/stereo/steady_camera.h"
    "${SRC}/stereo/steady_camera.cpp"
    "${SRC}/stereo/walk_view.h"
    "${SRC}/stereo/walk_view.cpp"
    "${SRC}/stereo/chase_view.h"
    "${SRC}/stereo/chase_view.cpp"
    "${SRC}/stereo/cab_entry.h"
    "${SRC}/stereo/cab_entry.cpp"
    "${SRC}/stereo/figure_finder.h"
    "${SRC}/stereo/figure_finder.cpp"
    "${SRC}/stereo/seat_view.h"
    "${SRC}/stereo/seat_view.cpp"
    "${SRC}/stereo/look_input.h"
    "${SRC}/stereo/look_input.cpp"
    "${SRC}/stereo/foot_look.h"
    "${SRC}/stereo/foot_look.cpp"
    "${SRC}/stereo/mirror_crop.h"
    "${SRC}/stereo/mirror_crop.cpp"
    "${SRC}/stereo/look_around.h"
    "${SRC}/stereo/look_around.cpp"
    "${SRC}/stereo/hidden_mesh.h"
    "${SRC}/stereo/hidden_mesh.cpp"
    "${SRC}/stereo/shadow_probe.h"
    "${SRC}/stereo/shadow_probe.cpp"
    "${SRC}/stereo/eye_motion.h"
    "${SRC}/stereo/eye_motion.cpp"
    "${SRC}/stereo/enlarging.h"
    "${SRC}/stereo/enlarging.cpp"
    "${SRC}/stereo/taa_maths.h"
    "${SRC}/stereo/mirror_seat.h"
    "${SRC}/stereo/mirror_cone.h"
    "${SRC}/stereo/mirror_cone.cpp"
    "${SRC}/stereo/mirror_fit.h"
    "${SRC}/stereo/mirror_fit.cpp"
    "${SRC}/stereo/mirror_rota.h"
    "${SRC}/stereo/mirror_rota.cpp"
    "${SRC}/stereo/mirror_turn.h"
    "${SRC}/stereo/mirror_turn.cpp"
    "${SRC}/stereo/mirror_pass.h"
    "${SRC}/stereo/mirror_pass.cpp"
    "${SRC}/stereo/eye_passes.h"
    "${SRC}/stereo/eye_passes.cpp"
    "${SRC}/stereo/pass_recorder.h"
    "${SRC}/stereo/pass_recorder.cpp"
)
target_link_libraries(dtvr_stereo_math PUBLIC dtvr_common)
dtvr_defaults(dtvr_stereo_math)

# Where the interface is in the headset, and the cursor's picture (src/ui): portable too.
add_library(dtvr_ui_layout STATIC
    "${SRC}/ui/cursor_image.h"
    "${SRC}/ui/cursor_image.cpp"
    "${SRC}/ui/panel_layout.h"
    "${SRC}/ui/panel_layout.cpp")
target_link_libraries(dtvr_ui_layout PUBLIC dtvr_common)
dtvr_defaults(dtvr_ui_layout)

# Finding the functions the game reads its settings with, and where its world keeps the player (src/gamedata): the
# search is portable, the hooks and reading are not. So is the asking of the game's function for the chain (aim_work.h).
add_library(dtvr_gamedata_search STATIC
    "${SRC}/gamedata/aim_work.h"
    "${SRC}/gamedata/aim_work.cpp"
    "${SRC}/gamedata/code_search.h"
    "${SRC}/gamedata/code_search.cpp"
    "${SRC}/gamedata/named_reader.h"
    "${SRC}/gamedata/named_reader.cpp"
    "${SRC}/gamedata/nearby_actions.h"
    "${SRC}/gamedata/nearby_actions.cpp"
    "${SRC}/gamedata/player_places.h"
    "${SRC}/gamedata/player_places.cpp"
    "${SRC}/gamedata/sound_places.h"
    "${SRC}/gamedata/sound_places.cpp"
    "${SRC}/gamedata/view_controls.h"
    "${SRC}/gamedata/view_controls.cpp"
    "${SRC}/gamedata/view_record.h"
    "${SRC}/gamedata/view_record.cpp")
target_link_libraries(dtvr_gamedata_search PUBLIC dtvr_common)
dtvr_defaults(dtvr_gamedata_search)

# Where Steam is, and SteamVR's settings (src/steam), for the launcher and the mod.
if(WIN32)
    add_library(dtvr_steam STATIC
        "${SRC}/steam/steam_folder.h"
        "${SRC}/steam/steam_folder.cpp")
    target_link_libraries(dtvr_steam PUBLIC dtvr_common PRIVATE advapi32)
    dtvr_defaults(dtvr_steam)
endif()

# The launcher's logic (src/launcher): finding the game and planning its start. Portable, so the tests run it on Linux
# too; the registry and process start are Windows code.
add_library(dtvr_launcher_core STATIC
    "${SRC}/launcher/key_values.h"
    "${SRC}/launcher/key_values.cpp"
    "${SRC}/launcher/steam_library.h"
    "${SRC}/launcher/steam_library.cpp"
    "${SRC}/launcher/game_start.h"
    "${SRC}/launcher/game_start.cpp"
    "${SRC}/launcher/launcher_status.h"
    "${SRC}/launcher/launcher_status.cpp"
    "${SRC}/launcher/vr_runtime.h"
    "${SRC}/launcher/vr_runtime.cpp"
    "${SRC}/launcher/report.h"
    "${SRC}/launcher/report.cpp"
    "${SRC}/launcher/game_options.h"
    "${SRC}/launcher/game_options.cpp"
    "${SRC}/launcher/release_check.h"
    "${SRC}/launcher/release_check.cpp"
    "${SRC}/launcher/release_notes.h"
    "${SRC}/launcher/release_notes.cpp"
    "${SRC}/launcher/json.h"
    "${SRC}/launcher/json.cpp"
    "${SRC}/launcher/web_address.h"
    "${SRC}/launcher/web_address.cpp"
    "${SRC}/launcher/install_place.h"
    "${SRC}/launcher/language_files.h"
    "${SRC}/launcher/language_files.cpp")
if(WIN32)
    target_sources(dtvr_launcher_core PRIVATE
        "${SRC}/launcher/windows_steam.h"
        "${SRC}/launcher/windows_steam.cpp"
        "${SRC}/launcher/windows_system.h"
        "${SRC}/launcher/windows_system.cpp")
    target_link_libraries(dtvr_launcher_core PRIVATE dtvr_steam advapi32 dxgi)
endif()
target_link_libraries(dtvr_launcher_core PUBLIC dtvr_common)
target_include_directories(dtvr_launcher_core PRIVATE "${CMAKE_BINARY_DIR}/generated")
dtvr_defaults(dtvr_launcher_core)

if(WIN32)
    # SDL's official Windows build, checked by its hash. The mod hands the game's SDL calls to it, and the launcher's
    # window uses it. It is the release the game's own SDL is built from, 3.4.16 (found by its strings):
    # another one numbers some controllers' axes otherwise, so the game's saved bindings point at other axes (3.4.0),
    # or crashes the game at start-up where it looks up its graphics adapter (3.4.22, 2026-12-14).
    include(FetchContent)
    FetchContent_Declare(sdl3
        URL "https://github.com/libsdl-org/SDL/releases/download/release-3.4.16/SDL3-devel-3.4.16-VC.zip"
        URL_HASH SHA256=1a784cb2a5c64d56fe7a62090fe9d242d9865f235e4ea9678f1a6ba4e693e7de
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    # Dear ImGui draws what is in the launcher's window.
    FetchContent_Declare(imgui
        URL "https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.zip"
        URL_HASH SHA256=46995be2b3185c6132491673635945b0b18b22a4d28f31ef0e6f331ac165a267
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    # The order of the functions in the game's SDL table, from the same SDL release (not in its Windows package).
    FetchContent_Declare(sdl3_dynapi
        URL "https://raw.githubusercontent.com/libsdl-org/SDL/release-3.4.16/src/dynapi/SDL_dynapi_procs.h"
        URL_HASH SHA256=365cca5f0da871d9d88446383cd64c1e070daf408e38e14325d6b9db128bb69e
        DOWNLOAD_NO_EXTRACT TRUE)
    # The OpenXR loader, linked into the mod: a DLL beside the mod would not be found by the game's process.
    FetchContent_Declare(openxr
        URL "https://github.com/KhronosGroup/OpenXR-SDK/archive/refs/tags/release-1.1.65.zip"
        URL_HASH SHA256=6271009b5295563eaf290a09e7deefe1a31d04357154e36e4e8ee067be263b45
        SOURCE_SUBDIR none  # added below, to keep its install rules out of the release
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    # MinHook hooks the game's renderer. Built here from its sources, not with its own CMake project.
    FetchContent_Declare(minhook
        URL "https://github.com/TsudaKageyu/minhook/archive/refs/tags/v1.3.4.zip"
        URL_HASH SHA256=172708123daa0c98d20d3a980b16a50be14af243dc95dee6f79c24193ad010e4
        SOURCE_SUBDIR none
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(sdl3 sdl3_dynapi imgui openxr minhook)
    # SMAA's reference implementation (MIT licence), each file checked by its hash: the two tables are built into the
    # mod, and SMAA.hlsl is what the shaders of src/stereo/edge_smoothing.hlsl are compiled with, by hand
    # (src/stereo/edge_smoothing_shaders.cpp says how). The repository's last commit, of 2013; the whole of it is
    # 15 MB of demos.
    set(SMAA_URL "https://raw.githubusercontent.com/iryoku/smaa/71c806a838bdd7d517df19192a20f0c61b3ca29d")
    set(SMAA_DIR "${CMAKE_BINARY_DIR}/smaa")
    file(DOWNLOAD "${SMAA_URL}/Textures/AreaTex.h" "${SMAA_DIR}/AreaTex.h"
         EXPECTED_HASH SHA256=1933bf43ce86ba71f7ed5f0fa94b148610c634dc3395b9bc67a817d51ee73af2)
    file(DOWNLOAD "${SMAA_URL}/Textures/SearchTex.h" "${SMAA_DIR}/SearchTex.h"
         EXPECTED_HASH SHA256=1fac315ab5f87b60083c9b8387af17f056204d3d1bf21500f2acc5b3e8c1a37a)
    file(DOWNLOAD "${SMAA_URL}/SMAA.hlsl" "${SMAA_DIR}/SMAA.hlsl"
         EXPECTED_HASH SHA256=4db53d92ef0b45661f8450303589ffabce93c352cae4282a6f32dd2b80efbeb9)
    file(DOWNLOAD "${SMAA_URL}/LICENSE.txt" "${SMAA_DIR}/LICENSE.txt"
         EXPECTED_HASH SHA256=2b848b67ba50ac40b53e11cf1ccdaee2a190ca83b4652cba695a5f1ce81f52ae)
    # NVIDIA's DLSS SDK (the NVIDIA RTX SDKs licence, which lets its parts be distributed with an application), each
    # file checked by its hash, from the commit of its release 310.9.16: the headers and the library the mod calls
    # NGX with (the one for the C runtime as a DLL, as the mod is built), and nvngx_dlss.dll, which goes beside the
    # mod. The whole of the repository is 1.5 GB.
    set(DLSS_URL "https://raw.githubusercontent.com/NVIDIA/DLSS/9981c6350dc58c0ce21f024fd65e31e851c31689")
    set(DLSS_DIR "${CMAKE_BINARY_DIR}/dlss")
    file(DOWNLOAD "${DLSS_URL}/include/nvsdk_ngx.h" "${DLSS_DIR}/include/nvsdk_ngx.h"
         EXPECTED_HASH SHA256=dc38e7467cf415379c9d12ae1b6e4a494c453ed92720fb53e92aecb523e7b848)
    file(DOWNLOAD "${DLSS_URL}/include/nvsdk_ngx_defs.h" "${DLSS_DIR}/include/nvsdk_ngx_defs.h"
         EXPECTED_HASH SHA256=ea23f33497cd274860d1c25a97644fce807dcb0037c594547203343103fad03e)
    file(DOWNLOAD "${DLSS_URL}/include/nvsdk_ngx_params.h" "${DLSS_DIR}/include/nvsdk_ngx_params.h"
         EXPECTED_HASH SHA256=943bc8cc5cdae03b6303016fbad3183636f2335ae27a2d18776798c3b4efabbc)
    file(DOWNLOAD "${DLSS_URL}/include/nvsdk_ngx_helpers_d3d.h" "${DLSS_DIR}/include/nvsdk_ngx_helpers_d3d.h"
         EXPECTED_HASH SHA256=ec75224f36ed6580baaf250fa83620405ad81a1d98c2c436654a0c9cf6a6b8ba)
    file(DOWNLOAD "${DLSS_URL}/lib/Windows_x86_64/x64/nvsdk_ngx_d.lib" "${DLSS_DIR}/nvsdk_ngx_d.lib"
         EXPECTED_HASH SHA256=bc43df9ec032004fde681d3e3afd01cde239e03a0125b822e88674c84287f99c)
    file(DOWNLOAD "${DLSS_URL}/lib/Windows_x86_64/rel/nvngx_dlss.dll" "${DLSS_DIR}/nvngx_dlss.dll"
         EXPECTED_HASH SHA256=d00b5b0ab29c3ca101b70c3a5ecb3a01b7ef33766a3383a28a18623083e6123e)
    file(DOWNLOAD "${DLSS_URL}/LICENSE.txt" "${DLSS_DIR}/LICENSE.txt"
         EXPECTED_HASH SHA256=d4216e39ebef5f9b50a6712ebb37beeb5379862a67733a9999c651f21592aaf0)
    set(DLSS_DLL "${DLSS_DIR}/nvngx_dlss.dll")
    add_library(ngx STATIC IMPORTED)
    set_target_properties(ngx PROPERTIES IMPORTED_LOCATION "${DLSS_DIR}/nvsdk_ngx_d.lib")
    target_include_directories(ngx SYSTEM INTERFACE "${DLSS_DIR}/include")
    # AMD's FSR SDK 2.4.0 (MIT: its docs/license.md lists every file, the signed DLLs too), each file checked by its
    # hash, from the commit of tag v2.4.0: the headers the mod calls the FSR API with, in the SDK's own folders as they
    # include each other so, the loader the mod loads at run time only when FSR is chosen, and the upscaler with FSR
    # 4.1.2, 3.1.6 and 2.3.4, which the loader finds beside itself. The upscaler is 57.7 MB.
    set(FSR_URL "https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/7539ae8b6568ad29ed78a753404351daf3b5cca7/Kits/FidelityFX")
    set(FSR_DIR "${CMAKE_BINARY_DIR}/fsr")
    file(DOWNLOAD "${FSR_URL}/api/include/ffx_api.h" "${FSR_DIR}/api/include/ffx_api.h"
         EXPECTED_HASH SHA256=4d9dcf243ef5efbf03340a02f16b51a22053243a22e8a9a0b3ce91c26982b4bf)
    file(DOWNLOAD "${FSR_URL}/api/include/ffx_api_types.h" "${FSR_DIR}/api/include/ffx_api_types.h"
         EXPECTED_HASH SHA256=53f07c113a9ba493f297656e4481b6539aed0afc9f3cc8da682aa477d270c46c)
    file(DOWNLOAD "${FSR_URL}/api/include/ffx_api_loader.h" "${FSR_DIR}/api/include/ffx_api_loader.h"
         EXPECTED_HASH SHA256=18d1901dbbc881e8131b91c65ad44bb3b4a1de6c31435d5b75236f16727ba80e)
    file(DOWNLOAD "${FSR_URL}/api/include/dx12/ffx_api_dx12.h" "${FSR_DIR}/api/include/dx12/ffx_api_dx12.h"
         EXPECTED_HASH SHA256=c9afbc3c4c673723e9e5369a666f0ff54560543b5a93537f8ff453bf1c3bf530)
    file(DOWNLOAD "${FSR_URL}/upscalers/include/ffx_upscale.h" "${FSR_DIR}/upscalers/include/ffx_upscale.h"
         EXPECTED_HASH SHA256=13091e7fe5fd9c82b1fb7c044b9f08f664d9653f599d2ea500738709236fca4d)
    file(DOWNLOAD "${FSR_URL}/signedbin/amd_fidelityfx_loader_dx12.dll" "${FSR_DIR}/amd_fidelityfx_loader_dx12.dll"
         EXPECTED_HASH SHA256=e2191d3c0828be45eb8affd4e3ec0378f2293adc345b772a7170edcf3b021ecb)
    file(DOWNLOAD "${FSR_URL}/signedbin/amd_fidelityfx_upscaler_dx12.dll" "${FSR_DIR}/amd_fidelityfx_upscaler_dx12.dll"
         EXPECTED_HASH SHA256=aad4fccccb29084a655f9a4f9f613bd22c8c03fb4a0f8840148cc6543b4ccace)
    file(DOWNLOAD "${FSR_URL}/docs/license.md" "${FSR_DIR}/LICENSE.md"
         EXPECTED_HASH SHA256=32357259b965d6a8001e9e508ba60eda6034027c5923a7d226ffbaff813c2bfb)
    set(FSR_DLLS "${FSR_DIR}/amd_fidelityfx_loader_dx12.dll" "${FSR_DIR}/amd_fidelityfx_upscaler_dx12.dll")
    add_library(ffx_api INTERFACE)
    target_include_directories(ffx_api SYSTEM INTERFACE "${FSR_DIR}")
    enable_language(C ASM_MASM)
    # MinHook moves the first instructions of a function, at least 5 bytes, to make room for its jump. It also decodes the
    # instruction after them, which it leaves alone, and gives up when that is an AVX one, which it does not know. The
    # game has many. The check is limited to the instructions that are moved; dirttown-vr-mod does the same.
    set(MINHOOK_CHECK "if (hs.flags & F_ERROR)")
    file(READ "${minhook_SOURCE_DIR}/src/trampoline.c" MINHOOK_TRAMPOLINE)
    string(FIND "${MINHOOK_TRAMPOLINE}" "${MINHOOK_CHECK}" MINHOOK_CHECK_AT)
    if(MINHOOK_CHECK_AT EQUAL -1)
        message(FATAL_ERROR "MinHook's trampoline.c has changed: look at the AVX check again")
    endif()
    string(REPLACE "${MINHOOK_CHECK}" "if ((hs.flags & F_ERROR) && (oldPos < sizeof(JMP_REL) || pOldInst < jmpDest))"
           MINHOOK_TRAMPOLINE "${MINHOOK_TRAMPOLINE}")
    file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/minhook/trampoline.c" CONTENT "${MINHOOK_TRAMPOLINE}" @ONLY)
    add_library(minhook STATIC
        "${minhook_SOURCE_DIR}/src/buffer.c"
        "${minhook_SOURCE_DIR}/src/hook.c"
        "${CMAKE_BINARY_DIR}/minhook/trampoline.c"
        "${minhook_SOURCE_DIR}/src/hde/hde64.c")
    target_include_directories(minhook SYSTEM PUBLIC "${minhook_SOURCE_DIR}/include" PRIVATE "${minhook_SOURCE_DIR}/src")
    set(DYNAMIC_LOADER OFF CACHE BOOL "" FORCE)
    add_subdirectory("${openxr_SOURCE_DIR}" "${openxr_BINARY_DIR}" EXCLUDE_FROM_ALL)
    set(SDL3_DLL "${sdl3_SOURCE_DIR}/lib/x64/SDL3.dll")

    add_library(sdl3_dll SHARED IMPORTED)
    set_target_properties(sdl3_dll PROPERTIES
        IMPORTED_LOCATION "${SDL3_DLL}"
        IMPORTED_IMPLIB "${sdl3_SOURCE_DIR}/lib/x64/SDL3.lib"
        INTERFACE_INCLUDE_DIRECTORIES "${sdl3_SOURCE_DIR}/include")

    # Not our code: built without our warning level, and its headers count as system headers. Its core needs no SDL,
    # for the mod, which never links SDL (it calls the game's); its backends do, for the launcher and the tests.
    add_library(imgui_core STATIC
        "${imgui_SOURCE_DIR}/imgui.cpp"
        "${imgui_SOURCE_DIR}/imgui_draw.cpp"
        "${imgui_SOURCE_DIR}/imgui_tables.cpp"
        "${imgui_SOURCE_DIR}/imgui_widgets.cpp")
    target_include_directories(imgui_core SYSTEM PUBLIC "${imgui_SOURCE_DIR}")
    add_library(imgui STATIC
        "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_sdlgpu3.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
    target_link_libraries(imgui PUBLIC imgui_core sdl3_dll)

    # The settings' tabs (src/settings_ui), drawn by the launcher and by the mod's in-game menu: Dear ImGui's core only.
    add_library(dtvr_settings_ui STATIC
        "${SRC}/settings_ui/style.h"
        "${SRC}/settings_ui/style.cpp"
        "${SRC}/settings_ui/settings_tabs.h"
        "${SRC}/settings_ui/settings_tabs.cpp"
        "${SRC}/settings_ui/key_capture.h"
        "${SRC}/settings_ui/key_capture.cpp"
        "${SRC}/settings_ui/key_labels.h")
    target_link_libraries(dtvr_settings_ui PUBLIC dtvr_common imgui_core)
    dtvr_defaults(dtvr_settings_ui)

    # The joysticks' buttons (src/joysticks), for the mod and the launcher: SDL's headers only, as each brings the
    # functions of SDL to call.
    add_library(dtvr_joysticks STATIC
        "${SRC}/joysticks/joystick_reader.h"
        "${SRC}/joysticks/joystick_reader.cpp")
    target_include_directories(dtvr_joysticks SYSTEM PUBLIC "${sdl3_SOURCE_DIR}/include")
    target_link_libraries(dtvr_joysticks PUBLIC dtvr_common)
    dtvr_defaults(dtvr_joysticks)

    # The mod (src/mod): DirtTownAugmented.dll, with SDL3.dll beside it, in build/<config>/mod/.
    add_library(dtvr_mod SHARED
        "${SRC}/mod/dllmain.cpp"
        "${SRC}/mod/sdl_entry.cpp"
        "${SRC}/mod/real_sdl.h"
        "${SRC}/mod/real_sdl.cpp"
        "${SRC}/mod/hotkey.h"
        "${SRC}/mod/controllers.h"
        "${SRC}/mod/controllers.cpp"
        "${SRC}/mod/pad_buttons.h"
        "${SRC}/mod/pad_buttons.cpp"
        "${SRC}/mod/log.h"
        "${SRC}/mod/log.cpp"
        "${SRC}/mod/module_paths.h"
        "${SRC}/mod/module_paths.cpp"
        "${SRC}/mod/sdl_table.h"
        "${SRC}/mod/sdl_hooks.h"
        "${SRC}/mod/sdl_hooks.cpp"
        "${SRC}/mod/record_hooks.h"
        "${SRC}/mod/record_hooks.cpp"
        "${SRC}/mod/game_gpu.h"
        "${SRC}/mod/game_gpu.cpp"
        "${SRC}/mod/graphics_loss.h"
        "${SRC}/mod/graphics_loss.cpp"
        "${SRC}/mod/missing_texture.h"
        "${SRC}/mod/missing_texture.cpp"
        "${SRC}/mod/hook_clock.h"
        "${SRC}/mod/hook_clock.cpp"
        "${SRC}/mod/game_clock.h"
        "${SRC}/mod/game_clock.cpp"
        "${SRC}/mod/frame_limiter.h"
        "${SRC}/mod/frame_limiter.cpp"
        "${SRC}/mod/monitor_rate.h"
        "${SRC}/mod/monitor_rate.cpp"
        "${SRC}/mod/input_hiding.h"
        "${SRC}/mod/input_hiding.cpp"
        "${SRC}/mod/mod_texts.h"
        "${SRC}/mod/mod_texts.cpp"
        "${SRC}/gamedata/reader_hook.h"
        "${SRC}/gamedata/reader_hook.cpp"
        "${SRC}/gamedata/player_machine.h"
        "${SRC}/gamedata/player_machine.cpp"
        "${SRC}/gamedata/caller_frame.h"
        "${SRC}/gamedata/caller_frame.cpp"
        "${SRC}/gamedata/play_screen.h"
        "${SRC}/gamedata/play_screen.cpp"
        "${SRC}/gamedata/mirror_hook.h"
        "${SRC}/gamedata/mirror_hook.cpp"
        "${SRC}/gamedata/mirror_draw_hook.h"
        "${SRC}/gamedata/mirror_draw_hook.cpp"
        "${SRC}/gamedata/bucket_follow.h"
        "${SRC}/gamedata/bucket_follow.cpp"
        "${SRC}/gamedata/driver_seat.h"
        "${SRC}/gamedata/aim_hook.h"
        "${SRC}/gamedata/aim_hook.cpp"
        "${SRC}/gamedata/aim_spot_hook.h"
        "${SRC}/gamedata/aim_spot_hook.cpp"
        "${SRC}/gamedata/shadow_hook.h"
        "${SRC}/gamedata/shadow_hook.cpp"
        "${SRC}/gamedata/head_listener.h"
        "${SRC}/gamedata/sound_hook.h"
        "${SRC}/gamedata/sound_hook.cpp"
        "${SRC}/gamedata/change_view_hook.h"
        "${SRC}/gamedata/change_view_hook.cpp"
        "${SRC}/gamedata/look_behind.h"
        "${SRC}/gamedata/look_behind_hook.h"
        "${SRC}/gamedata/look_behind_hook.cpp"
        "${SRC}/gamedata/nearby_hook.h"
        "${SRC}/gamedata/nearby_hook.cpp"
        "${SRC}/gamedata/step_hook.h"
        "${SRC}/gamedata/step_hook.cpp"
        "${SRC}/stereo/shadow_atlas.h"
        "${SRC}/stereo/shadow_atlas.cpp"
        "${SRC}/gamedata/walk_hook.h"
        "${SRC}/gamedata/walk_hook.cpp"
        "${SRC}/stereo/eye_mover.h"
        "${SRC}/stereo/eye_mover.cpp"
        "${SRC}/stereo/mirror_pictures.h"
        "${SRC}/stereo/mirror_pictures.cpp"
        "${SRC}/stereo/mirror_keeper.h"
        "${SRC}/stereo/mirror_keeper.cpp"
        "${SRC}/stereo/figure_memory.h"
        "${SRC}/stereo/figure_memory.cpp"
        "${SRC}/gamedata/driver_seat.cpp"
        "${SRC}/xr/openxr_d3d12.h"
        "${SRC}/xr/openxr_check.h"
        "${SRC}/xr/openxr_check.cpp"
        "${SRC}/xr/connection_state.h"
        "${SRC}/xr/connection_words.h"
        "${SRC}/xr/headset_finder.h"
        "${SRC}/xr/headset_finder.cpp"
        "${SRC}/xr/headset_link.h"
        "${SRC}/xr/headset_link.cpp"
        "${SRC}/xr/headset.h"
        "${SRC}/xr/headset.cpp"
        "${SRC}/xr/headset_frame.cpp"
        "${SRC}/xr/headset_mask.cpp"
        "${SRC}/xr/frame_thread.h"
        "${SRC}/xr/frame_thread.cpp"
        "${SRC}/xr/graphics_marks.h"
        "${SRC}/xr/graphics_marks.cpp"
        "${SRC}/xr/image_copier.h"
        "${SRC}/xr/queue_commands.h"
        "${SRC}/xr/queue_commands.cpp"
        "${SRC}/xr/image_copier.cpp"
        "${SRC}/xr/swapchain.h"
        "${SRC}/xr/swapchain.cpp"
        "${SRC}/ui/interface_mirror.h"
        "${SRC}/ui/interface_mirror.cpp"
        "${SRC}/ui/interface_hooks.h"
        "${SRC}/ui/interface_hooks.cpp"
        "${SRC}/ui/message_image.h"
        "${SRC}/ui/message_image.cpp"
        "${SRC}/ui/key_message.h"
        "${SRC}/ui/key_message.cpp"
        "${SRC}/ui/window_message.h"
        "${SRC}/ui/window_message.cpp"
        "${SRC}/ui/window_message_shaders.h"
        "${SRC}/ui/window_message_shaders.cpp"
        "${SRC}/ui/panel_picture.h"
        "${SRC}/ui/panel_picture.cpp"
        "${SRC}/advice/play_watch.h"
        "${SRC}/advice/play_watch.cpp"
        "${SRC}/menu/menu.h"
        "${SRC}/menu/menu.cpp"
        "${SRC}/menu/menu_drawing.h"
        "${SRC}/menu/menu_drawing.cpp"
        "${SRC}/menu/menu_input.h"
        "${SRC}/menu/menu_input.cpp"
        "${SRC}/menu/menu_shaders.h"
        "${SRC}/menu/menu_shaders.cpp"
        "${SRC}/menu/performance_view.h"
        "${SRC}/menu/performance_view.cpp"
        "${SRC}/menu/performance_window.h"
        "${SRC}/menu/performance_window.cpp"
        "${SRC}/stereo/stereo_view.h"
        "${SRC}/stereo/stereo_view.cpp"
        "${SRC}/stereo/run_census.h"
        "${SRC}/stereo/run_census.cpp"
        "${SRC}/stereo/stereo_connection.cpp"
        "${SRC}/stereo/stereo_pair.cpp"
        "${SRC}/stereo/stereo_streamer.cpp"
        "${SRC}/stereo/sized_images.h"
        "${SRC}/stereo/sized_images.cpp"
        "${SRC}/stereo/eye_textures.h"
        "${SRC}/stereo/stereo_turns.cpp"
        "${SRC}/stereo/pass_replay.h"
        "${SRC}/stereo/pass_replay.cpp"
        "${SRC}/stereo/eye_twins.h"
        "${SRC}/stereo/eye_twins.cpp"
        "${SRC}/stereo/mirror_twins.h"
        "${SRC}/stereo/mirror_twins.cpp"
        "${SRC}/stereo/image_redirect.h"
        "${SRC}/stereo/image_redirect.cpp"
        "${SRC}/stereo/hidden_area.h"
        "${SRC}/stereo/hidden_area.cpp"
        "${SRC}/stereo/hidden_area_shaders.h"
        "${SRC}/stereo/hidden_area_shaders.cpp"
        "${SRC}/stereo/edge_smoothing.h"
        "${SRC}/stereo/edge_smoothing.cpp"
        "${SRC}/stereo/edge_smoothing_shaders.h"
        "${SRC}/stereo/edge_smoothing_shaders.cpp"
        "${SRC}/stereo/frame_smoothing.h"
        "${SRC}/stereo/frame_smoothing.cpp"
        "${SRC}/stereo/motion_pass.h"
        "${SRC}/stereo/motion_pass.cpp"
        "${SRC}/stereo/motion_pass_shaders.h"
        "${SRC}/stereo/motion_pass_shaders.cpp"
        "${SRC}/stereo/upscale_picture.h"
        "${SRC}/stereo/dlss.h"
        "${SRC}/stereo/dlss.cpp"
        "${SRC}/stereo/fsr.h"
        "${SRC}/stereo/fsr.cpp"
        "${SRC}/stereo/taa.h"
        "${SRC}/stereo/taa.cpp"
        "${SRC}/stereo/taa_shaders.h"
        "${SRC}/stereo/taa_shaders.cpp"
        "${SRC}/stereo/render_hook.h"
        "${SRC}/stereo/render_hook.cpp"
        "${SRC}/stereo/renderer_finder.h"
        "${SRC}/stereo/renderer_finder.cpp"
        "${SRC}/stereo/resize_finder.h"
        "${SRC}/stereo/resize_finder.cpp"
        "${SRC}/stereo/picture_maker.h"
        "${SRC}/stereo/picture_maker.cpp"
        "${SRC}/stereo/game_code.h"
        "${SRC}/stereo/game_code.cpp"
        "${SRC}/stereo/call_inspector.h"
        "${SRC}/stereo/call_inspector.cpp"
        "${SRC}/stereo/call_thunks.asm")
    set_target_properties(dtvr_mod PROPERTIES
        OUTPUT_NAME "DirtTownAugmented"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/mod")
    target_include_directories(dtvr_mod PRIVATE "${CMAKE_BINARY_DIR}/generated")
    # SDL's headers only: the mod calls SDL through the game's table and the real SDL it loads, never links it.
    target_include_directories(dtvr_mod SYSTEM PRIVATE "${sdl3_SOURCE_DIR}/include" "${sdl3_dynapi_SOURCE_DIR}"
                               "${SMAA_DIR}")
    target_link_libraries(dtvr_mod PRIVATE dtvr_common dtvr_stereo_math dtvr_ui_layout dtvr_gamedata_search
                          dtvr_settings_ui dtvr_joysticks dtvr_steam openxr_loader minhook ngx ffx_api d3d12 dxgi)
    dtvr_defaults(dtvr_mod)
    dtvr_version_details(dtvr_mod VFT_DLL "DirtTownAugmented.dll" "${DTVR_PRODUCT_NAME} mod for Dirt Town")
    add_custom_command(TARGET dtvr_mod POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SDL3_DLL}" "${DLSS_DLL}" ${FSR_DLLS} "$<TARGET_FILE_DIR:dtvr_mod>")

    # What the launcher's window shows, apart from the window, so the preview can draw it too.
    add_library(dtvr_launcher_view STATIC
        "${SRC}/launcher/launcher_view.h"
        "${SRC}/launcher/launcher_view.cpp"
        "${SRC}/launcher/panel_window.h"
        "${SRC}/launcher/panel_window.cpp"
        "${SRC}/launcher/update_panel.h"
        "${SRC}/launcher/update_panel.cpp"
        "${SRC}/launcher/installer_panel.h"
        "${SRC}/launcher/installer_panel.cpp")
    target_link_libraries(dtvr_launcher_view PUBLIC dtvr_launcher_core dtvr_settings_ui imgui)
    target_include_directories(dtvr_launcher_view PRIVATE "${CMAKE_BINARY_DIR}/generated")
    dtvr_defaults(dtvr_launcher_view)

    # The two makers of the updater (src/launcher/updater.h): one that looks for a newer version on GitHub and installs
    # it, and the Nexus Mods version's, which never goes online. The launcher is linked with one of them; both are
    # built, so that every build checks both, and the tests use the first.
    add_library(dtvr_updater STATIC
        "${SRC}/launcher/updater.h"
        "${SRC}/launcher/github_updater.cpp"
        "${SRC}/launcher/update_download.h"
        "${SRC}/launcher/update_download.cpp"
        "${SRC}/launcher/update_file.h"
        "${SRC}/launcher/update_file.cpp"
        "${SRC}/launcher/windows_web.h"
        "${SRC}/launcher/windows_web.cpp")
    target_link_libraries(dtvr_updater PUBLIC dtvr_launcher_view PRIVATE bcrypt winhttp)
    target_include_directories(dtvr_updater PRIVATE "${CMAKE_BINARY_DIR}/generated")
    dtvr_defaults(dtvr_updater)
    add_library(dtvr_installer_link STATIC
        "${SRC}/launcher/updater.h"
        "${SRC}/launcher/installer_link.cpp")
    target_link_libraries(dtvr_installer_link PUBLIC dtvr_launcher_view)
    dtvr_defaults(dtvr_installer_link)

    # The launcher: "<product name>.exe", with its own SDL3.dll beside it and the mod in mod/, in build/<config>/.
    add_executable(dtvr_launcher WIN32
        "${SRC}/launcher/main.cpp"
        "${SRC}/launcher/launcher_window.h"
        "${SRC}/launcher/launcher_window.cpp"
        "${SRC}/launcher/launcher.rc")
    set_target_properties(dtvr_launcher PROPERTIES
        OUTPUT_NAME "${DTVR_PRODUCT_NAME}"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
    target_include_directories(dtvr_launcher PRIVATE "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(dtvr_launcher PRIVATE dtvr_launcher_view dtvr_joysticks dtvr_steam
                          $<IF:$<BOOL:${DTVR_UPDATER}>,dtvr_updater,dtvr_installer_link>)
    dtvr_defaults(dtvr_launcher)
    dtvr_version_details(dtvr_launcher VFT_APP "${DTVR_PRODUCT_NAME}.exe" "${DTVR_PRODUCT_NAME} launcher")
    add_dependencies(dtvr_launcher dtvr_mod)
    add_custom_command(TARGET dtvr_launcher POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SDL3_DLL}" "$<TARGET_FILE_DIR:dtvr_launcher>")

    # The language files beside the mod, at every build: a changed translation needs nothing else rebuilt.
    add_custom_target(dtvr_languages ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/lang" "$<TARGET_FILE_DIR:dtvr_mod>/lang")
endif()

# The release layout, the one place it is defined: cmake --install build --config Release --prefix
# dist/dirt-town-augmented gives the folder that CI uploads and a release zips.
if(WIN32)
    install(FILES "$<TARGET_FILE:dtvr_launcher>" "${SDL3_DLL}" DESTINATION .)
    install(FILES "$<TARGET_FILE:dtvr_mod>" "${SDL3_DLL}" "${DLSS_DLL}" ${FSR_DLLS} DESTINATION mod)
    install(DIRECTORY lang/ DESTINATION mod/lang)
    install(FILES "${sdl3_SOURCE_DIR}/LICENSE.txt" DESTINATION licenses RENAME SDL3-LICENSE.txt)
    install(FILES "${imgui_SOURCE_DIR}/LICENSE.txt" DESTINATION licenses RENAME DearImGui-LICENSE.txt)
    install(FILES "${openxr_SOURCE_DIR}/LICENSE" DESTINATION licenses RENAME OpenXR-LICENSE.txt)
    install(FILES "${minhook_SOURCE_DIR}/LICENSE.txt" DESTINATION licenses RENAME MinHook-LICENSE.txt)
    install(FILES "${SMAA_DIR}/LICENSE.txt" DESTINATION licenses RENAME SMAA-LICENSE.txt)
    install(FILES "${DLSS_DIR}/LICENSE.txt" DESTINATION licenses RENAME NVIDIA-DLSS-LICENSE.txt)
    install(FILES "${FSR_DIR}/LICENSE.md" DESTINATION licenses RENAME AMD-FSR-LICENSE.txt)
    # The notices NVIDIA asks to pass on with nvngx_dlss.dll, from its guide to DLSS.
    install(FILES docs/dlss-third-party-notices.txt DESTINATION licenses
            RENAME NVIDIA-DLSS-third-party-notices.txt)
endif()
install(FILES README.md LICENSE DESTINATION .)

# Unit tests (tests/): every tests/*.cpp in one executable, run by ctest.
if(DTVR_BUILD_TESTS)
    enable_testing()
    file(GLOB DTVR_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/*.cpp")
    add_executable(dtvr_tests ${DTVR_TEST_SOURCES})
    target_link_libraries(dtvr_tests PRIVATE dtvr_common dtvr_launcher_core dtvr_stereo_math dtvr_ui_layout
                          dtvr_gamedata_search)
    if(WIN32)
        target_sources(dtvr_tests PRIVATE "${CMAKE_SOURCE_DIR}/tests/windows/hook_test.cpp"
                       "${CMAKE_SOURCE_DIR}/tests/windows/caller_frame_test.cpp"
                       "${CMAKE_SOURCE_DIR}/tests/windows/game_code_test.cpp"
                       "${CMAKE_SOURCE_DIR}/tests/windows/adapters_test.cpp"
                       "${CMAKE_SOURCE_DIR}/tests/windows/update_file_test.cpp"
                       "${CMAKE_SOURCE_DIR}/tests/windows/slider_test.cpp"
                       "${CMAKE_SOURCE_DIR}/tests/windows/frame_thread_test.cpp"
                       "${CMAKE_SOURCE_DIR}/tests/windows/joystick_reader_test.cpp"
                       "${CMAKE_SOURCE_DIR}/tests/windows/graphics_loss_thread_test.cpp"
                       "${SRC}/mod/graphics_loss.h" "${SRC}/mod/graphics_loss.cpp" "${SRC}/mod/log.h" "${SRC}/mod/log.cpp"
                       "${SRC}/gamedata/caller_frame.h" "${SRC}/gamedata/caller_frame.cpp"
                       "${SRC}/stereo/game_code.h" "${SRC}/stereo/game_code.cpp"
                       "${SRC}/xr/frame_thread.h" "${SRC}/xr/frame_thread.cpp")
        target_link_libraries(dtvr_tests PRIVATE minhook dtvr_updater dtvr_settings_ui dtvr_joysticks OpenXR::headers d3d12 dxgi)
        target_include_directories(dtvr_tests PRIVATE "${CMAKE_SOURCE_DIR}/tests")
    endif()
    set_target_properties(dtvr_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    dtvr_defaults(dtvr_tests)
    add_test(NAME dtvr_tests COMMAND dtvr_tests)

    # Draws the launcher's view into PNG files, without a window.
    if(WIN32)
        add_executable(dtvr_launcher_preview "${CMAKE_SOURCE_DIR}/tests/launcher_preview/launcher_preview.cpp"
                       "${SRC}/menu/performance_window.h" "${SRC}/menu/performance_window.cpp")
        set_target_properties(dtvr_launcher_preview PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
        target_link_libraries(dtvr_launcher_preview PRIVATE dtvr_launcher_view)
        target_include_directories(dtvr_launcher_preview PRIVATE "${CMAKE_BINARY_DIR}/generated")
        dtvr_defaults(dtvr_launcher_preview)
        add_custom_command(TARGET dtvr_launcher_preview POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SDL3_DLL}" "$<TARGET_FILE_DIR:dtvr_launcher_preview>")
        add_test(NAME dtvr_launcher_preview COMMAND dtvr_launcher_preview "${CMAKE_SOURCE_DIR}/lang"
                 WORKING_DIRECTORY "$<TARGET_FILE_DIR:dtvr_launcher_preview>")

        # A stand-in for the game that loads the mod as the game does: once without an OpenXR runtime (flat), once
        # with a fake headset (vr), once with it and smoothed edges (smooth), once with it and the mod's own smoothing
        # over frames (taa), once with it and NVIDIA's DLAA (dlaa), once with it and NVIDIA's DLSS (dlss), once flat
        # with the mod's TAA (flattaa), once with the fake headset and AMD's FSR Native AA (fsr), once flat with the
        # mod's settings menu opened, used and closed (menu), once the same with the fake headset (vrmenu), and with
        # the performance view, flat (perf) and with the fake headset (vrperf), and with the fake headset in real time
        # and the Steady Game Clock (vrclock) or the headset waited for at the end of each frame (vrwait), and with the
        # Frame Rate Limit, flat (flatcap) and with the fake headset while it is off (vrcap), and with a headset that
        # comes while the game runs (late), that drops out and comes back (lost), launched flat and switched to VR and
        # back (switch), and whose eyes are turned outwards (canted, cantedrun), and with mirrors to look into
        # (mirrorpair, mirrorrun). None needs a headset nor starts SteamVR.
        add_library(dtvr_fake_headset SHARED "${CMAKE_SOURCE_DIR}/tests/fake_headset/fake_headset.cpp")
        set_target_properties(dtvr_fake_headset PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
        target_include_directories(dtvr_fake_headset PRIVATE "${CMAKE_SOURCE_DIR}/tests")
        target_link_libraries(dtvr_fake_headset PRIVATE OpenXR::headers)
        dtvr_defaults(dtvr_fake_headset)
        file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/tests/fake_headset_$<CONFIG>.json" CONTENT
             "{\"file_format_version\": \"1.0.0\", \"runtime\": {\"library_path\": \"$<TARGET_FILE:dtvr_fake_headset>\"}}\n")

        add_executable(dtvr_fake_game "${CMAKE_SOURCE_DIR}/tests/fake_game/fake_game.cpp"
                       "${SRC}/mod/game_gpu.h" "${SRC}/mod/game_gpu.cpp")
        set_target_properties(dtvr_fake_game PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
        target_include_directories(dtvr_fake_game PRIVATE "${CMAKE_SOURCE_DIR}/tests")
        target_link_libraries(dtvr_fake_game PRIVATE dtvr_stereo_math dtvr_ui_layout imgui sdl3_dll d3d12 dxgi)
        dtvr_defaults(dtvr_fake_game)
        # The fake game loads its own copy of the mod, in tests/<config>/mod: the mod writes its log and reads its
        # settings beside its DLL, so the tests run with the default settings and leave the log of the player's last
        # game in <config>/mod alone. A custom target copies at every build, also when only the mod changed.
        set(DTVR_FAKE_GAME_MOD "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/mod")
        add_custom_target(dtvr_fake_game_mod
            COMMAND ${CMAKE_COMMAND} -E make_directory "${DTVR_FAKE_GAME_MOD}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:dtvr_mod>" "${SDL3_DLL}" "${DLSS_DLL}"
                    ${FSR_DLLS} "${DTVR_FAKE_GAME_MOD}")
        add_dependencies(dtvr_fake_game_mod dtvr_mod)
        # The preview copies SDL3.dll to where the fake game finds it.
        add_dependencies(dtvr_fake_game dtvr_fake_game_mod dtvr_fake_headset dtvr_launcher_preview)
        set(DTVR_RUNTIME_flat "${CMAKE_BINARY_DIR}/no_runtime.json")
        set(DTVR_RUNTIME_vr "${CMAKE_BINARY_DIR}/tests/fake_headset_$<CONFIG>.json")
        # With the mod's setting to smooth edges.
        set(DTVR_RUNTIME_smooth "${DTVR_RUNTIME_vr}")
        # With the mod's setting for its own smoothing over frames, which runs on every graphics card.
        set(DTVR_RUNTIME_taa "${DTVR_RUNTIME_vr}")
        # With the mod's setting for NVIDIA's DLAA, and for its DLSS: skipped where DLSS cannot run, as on CI.
        set(DTVR_RUNTIME_dlaa "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_dlss "${DTVR_RUNTIME_vr}")
        # Flat, with the mod's TAA on the flat picture.
        set(DTVR_RUNTIME_flattaa "${DTVR_RUNTIME_flat}")
        # With the setting for AMD's FSR Native AA: FSR 3.1 on most graphics cards; skipped where it cannot run.
        set(DTVR_RUNTIME_fsr "${DTVR_RUNTIME_vr}")
        # Flat, with the mod's settings menu opened, used and closed by keys sent to the game's window.
        set(DTVR_RUNTIME_menu "${DTVR_RUNTIME_flat}")
        # The same with the fake headset: the menu on a panel of its own.
        set(DTVR_RUNTIME_vrmenu "${DTVR_RUNTIME_vr}")
        # Flat, with the performance view shown, then hidden by its key; and the same with the fake headset.
        set(DTVR_RUNTIME_perf "${DTVR_RUNTIME_flat}")
        set(DTVR_RUNTIME_vrperf "${DTVR_RUNTIME_vr}")
        # With the fake headset at 90 Hz in real time, and the game's clock in its rhythm (Steady Game Clock).
        set(DTVR_RUNTIME_vrclock "${DTVR_RUNTIME_vr}")
        # The same, with the headset waited for at the end of each frame.
        set(DTVR_RUNTIME_vrwait "${DTVR_RUNTIME_vr}")
        # With the fake headset at 90 Hz in real time: how long the frames worked, kept in a file for the advice.
        set(DTVR_RUNTIME_vradvice "${DTVR_RUNTIME_vr}")
        # With the fake headset, the eyes told apart by a pole's parallax: each from its own place (pair), then both
        # from one camera (samecam) and from one run of the renderer (onerun), which must show what the pair run did.
        set(DTVR_RUNTIME_pair "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_samecam "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_onerun "${DTVR_RUNTIME_vr}")
        # Flat, with the Frame Rate Limit; and with the fake headset, limited while it is off.
        set(DTVR_RUNTIME_flatcap "${DTVR_RUNTIME_flat}")
        set(DTVR_RUNTIME_vrcap "${DTVR_RUNTIME_vr}")
        # With a headset that is not there at the start, of a plain runtime; with one that drops out, and a runtime that
        # closes; launched flat, to VR and back by the key; and with eyes turned outwards, each from its own place, then
        # both from one run of the renderer.
        set(DTVR_RUNTIME_late "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_lost "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_switch "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_canted "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_cantedrun "${DTVR_RUNTIME_vr}")
        # With two mirrors in sight: each eye from its own place, then both from one run of the renderer.
        set(DTVR_RUNTIME_mirrorpair "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_mirrorrun "${DTVR_RUNTIME_vr}")
        # The pair run with the Streamer View on the monitor, then with both eyes from one run of the renderer.
        set(DTVR_RUNTIME_streamer "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_streamerrun "${DTVR_RUNTIME_vr}")
        # The two with that view's edges smoothed: with SMAA, and over frames.
        set(DTVR_RUNTIME_streamersmaa "${DTVR_RUNTIME_vr}")
        set(DTVR_RUNTIME_streamertaa "${DTVR_RUNTIME_vr}")
        # With the fake headset, and pictures the game makes of its modded machines.
        set(DTVR_RUNTIME_vrpictures "${DTVR_RUNTIME_vr}")
        # With the fake headset, and the graphics card taken away while it plays.
        set(DTVR_RUNTIME_gpulost "${DTVR_RUNTIME_vr}")
        foreach(mode IN ITEMS flat vr smooth taa dlaa dlss flattaa fsr menu vrmenu perf vrperf vrclock vrwait
                vradvice pair samecam onerun flatcap vrcap late lost switch canted cantedrun
                mirrorpair mirrorrun streamer streamerrun streamersmaa streamertaa vrpictures gpulost)
            # In the folder of the launcher's pictures: there it writes fake_game_<mode>.png, what the left eye saw.
            add_test(NAME dtvr_fake_game_${mode}
                     COMMAND dtvr_fake_game ${mode} "${DTVR_FAKE_GAME_MOD}/DirtTownAugmented.log"
                     WORKING_DIRECTORY "$<TARGET_FILE_DIR:dtvr_launcher_preview>")
            set_tests_properties(dtvr_fake_game_${mode} PROPERTIES
                SKIP_RETURN_CODE 77
                RESOURCE_LOCK mod_log
                TIMEOUT 60
                ENVIRONMENT "SDL3_DYNAMIC_API=${DTVR_FAKE_GAME_MOD}/DirtTownAugmented.dll;XR_RUNTIME_JSON=${DTVR_RUNTIME_${mode}}")
            # CI runs these in a step of their own (.github/workflows/build.yml).
            if(DTVR_RUNTIME_${mode} STREQUAL DTVR_RUNTIME_vr)
                set_tests_properties(dtvr_fake_game_${mode} PROPERTIES LABELS fake_headset)
            endif()
        endforeach()
        # The pair run's pictures are what the other ways of drawing the eyes are compared with.
        set_tests_properties(dtvr_fake_game_pair PROPERTIES FIXTURES_SETUP pair_pictures)
        set_tests_properties(dtvr_fake_game_samecam dtvr_fake_game_onerun dtvr_fake_game_streamer
                             dtvr_fake_game_streamerrun dtvr_fake_game_streamersmaa dtvr_fake_game_streamertaa
                             PROPERTIES FIXTURES_REQUIRED pair_pictures)
        set_tests_properties(dtvr_fake_game_canted PROPERTIES FIXTURES_SETUP canted_pictures)
        set_tests_properties(dtvr_fake_game_cantedrun PROPERTIES FIXTURES_REQUIRED canted_pictures)
        set_tests_properties(dtvr_fake_game_mirrorpair PROPERTIES FIXTURES_SETUP mirror_pictures)
        set_tests_properties(dtvr_fake_game_mirrorrun PROPERTIES FIXTURES_REQUIRED mirror_pictures)
    endif()
endif()
