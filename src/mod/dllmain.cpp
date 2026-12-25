// dllmain.cpp - the entry point of the mod DLL (DirtTownAugmented.dll).
// Windows calls DllMain under the loader lock, so it starts nothing: the mod starts when the game first calls into it.
#include <windows.h>

BOOL WINAPI DllMain(HINSTANCE /*instance*/, DWORD /*reason*/, LPVOID /*reserved*/) {
    return TRUE;
}
