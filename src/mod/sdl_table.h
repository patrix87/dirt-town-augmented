// sdl_table.h - the game's table of SDL functions.
// SDL's dynamic API sends every SDL call of the game through this table: putting another function in it hooks the call.
// A part of the mod that does so first keeps a copy of the table, to call what was there before.
#pragma once
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>

namespace dtvr {

// Types of other platforms, in the parameters of functions that are never called here.
struct JavaVM;
using XUserHandle = void *;
using XTaskQueueHandle = void *;
using SDL_RequestAndroidPermissionCallback = void *;
using SDL_iOSAnimationCallback = void *;

// Every SDL function, under its own name. The order is the list in SDL's own SDL_dynapi_procs.h, which only ever grows
// at the end.
struct SdlTable {
// NOLINTNEXTLINE(bugprone-macro-parentheses): the arguments are the parts of a declaration, not of an expression
#define SDL_DYNAPI_PROC(result, name, parameters, arguments, returns) result(SDLCALL *name) parameters = nullptr;
#include <SDL_dynapi_procs.h>
#undef SDL_DYNAPI_PROC
};

}  // namespace dtvr
