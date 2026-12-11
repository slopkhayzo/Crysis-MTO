#pragma once
// SecuROM's check in the 64-bit CrySystem.dll, skipped as C1-Launcher does. At the end of the system's start-up
// (CSystem::Init; not in the editor or a dedicated server) CrySystem loads b64.dll and calls its chk(1), both names
// built from 2-byte pieces; chk reads a token the Steam release's SecuROM launcher (Bin64\Crysis.exe, which starts
// Crysis64.exe) leaves in the registry. When chk returns anything but 0, or b64.dll or chk is missing, CrySystem turns
// on every floating-point exception (_controlfp(0, _MCW_EM)), and the game dies at its first inexact result, about
// 10 s in (0xC000008F), with or without this mod. With the Steam release's own launchers it failed every time here.
// C1-Launcher (the GOG release's Crysis.exe) and CryMP's client fill those 22 bytes with NOPs; this part does the same
// when CrySystem.dll is loaded, before its start-up runs. That is in time when the ASI loader loads the plugins from its
// own DllMain (version.ini: DontLoadFromDllMain=0, as the archive with the loader has it): CrySystem.dll imports the
// loader, so it is mapped but not yet started when the plugin comes in.
//
// Before writing it checks: the 22 bytes ("call <the check>; test eax,eax; je over; mov edx,8001Fh; xor ecx,ecx;
// call [<import>]") are in CrySystem's code exactly once, between a jump that skips exactly them and the function's
// "mov al,1"; the indirect call's slot is CrySystem's import of _controlfp; and the called function calls LoadLibraryA,
// GetProcAddress and FreeLibrary through CrySystem's imports. The bytes are relative operands only, so relocation never
// touches them (the loader's notification can come before it). If they are NOPs already (C1-Launcher or CryMP patched
// first), there is nothing to do. The 32-bit CrySystem.dll has no such check.
//
// [SecuROMCheck] Mode = off (default: leave the game code alone) | skip   (env OPTIPERF_SECUROM_CHECK; 64-bit only)

#include <cstddef>
#include <cstdint>

namespace optiperf {

void SecuROMCheck_OnModuleLoaded(const wchar_t* baseName, char* base, size_t size);

// What a mapped 64-bit CrySystem.dll holds and, with skip, what was done: for the plugin and its test.
enum class SecuROMCheckState {
    kNotFound,        // no such check (another build, the 32-bit DLL, or changed by another mod)
    kUnexpected,      // found, but something around it differs (*why says what); nothing written
    kPresent,         // found and left in (skip false)
    kSkipped,         // found and filled with NOPs
    kAlreadySkipped,  // NOPs there already
};
// `rva` gets the check's call (+0x470B9 in build 6156) when found; `why` the first difference for kUnexpected.
SecuROMCheckState SecuROMCheck_Apply(char* base, bool skip, uint32_t* rva, const char** why);

}  // namespace optiperf
