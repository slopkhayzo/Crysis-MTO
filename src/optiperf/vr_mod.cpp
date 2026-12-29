// fholger's Crysis VR mod, found by its game DLL's export: see vr_mod.h.

#include "vr_mod.h"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <cwchar>
#include <iterator>
#include <string>

#include "config.h"

namespace optiperf {

bool VrMod_Present(wchar_t* where, size_t n) {
    if (where && n) where[0] = 0;
    const std::wstring mode = ConfigString(L"VRMod", L"Mode", L"OPTIPERF_VR_MOD", L"auto");
    if (_wcsicmp(mode.c_str(), L"ignore") == 0) return false;
    // (the export rather than the file's name: the launcher could load it from elsewhere, or under another name)
    HMODULE modules[1024];
    DWORD bytes = 0;
    // (K32EnumProcessModules, in kernel32: PSAPI_VERSION 2)
    if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof modules, &bytes)) return false;
    const DWORD count = (std::min)(DWORD(bytes / sizeof(HMODULE)), DWORD(std::size(modules)));
    for (DWORD i = 0; i < count; ++i) {
        if (!GetProcAddress(modules[i], "CryVRInitD3DHooks")) continue;
        if (where && n && !GetModuleFileNameW(modules[i], where, DWORD(n))) where[0] = 0;
        return true;
    }
    return false;
}

}  // namespace optiperf
