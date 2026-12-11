// SecuROM's check in the 64-bit CrySystem.dll, skipped as C1-Launcher does: see securom_check.h.

#include "securom_check.h"

#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

#include "config.h"
#include "log.h"
#include "scan.h"

namespace optiperf {
namespace {

#ifdef _WIN64
// test al,al; jne +16h (over the check) | call <the check>; test eax,eax; je +0Dh; mov edx,8001Fh (_MCW_EM);
// xor ecx,ecx; call [rip+rel32] (_controlfp) | mov al,1 (CSystem::Init's result)
constexpr const char* kPattern = "84 C0 75 16 E8 ?? ?? ?? ?? 85 C0 74 0D BA 1F 00 08 00 33 C9 FF 15 ?? ?? ?? ?? B0 01";
// the same with the 22 bytes filled with NOPs (C1-Launcher's and CryMP's client's fill)
constexpr const char* kSkippedPattern =
    "84 C0 75 16 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 90 B0 01";
constexpr size_t kAt = 4;            // the check's call, in the pattern
constexpr size_t kLength = 0x16;     // from it to the end of the call to _controlfp: what the jump before skips
constexpr size_t kImportCall = 16;   // the call through _controlfp's import (FF 15 rel32), from kAt
constexpr size_t kCheckExtent = 0x140;  // where the check's own import calls are looked for (0x11C bytes long in 6156)

// The name of the function the module's import slot at `slot` is for, from the import directory's names (so before
// the imports are bound too), or null.
const char* ImportName(char* base, const char* slot) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!d.VirtualAddress) return nullptr;
    for (auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + d.VirtualAddress); imp->Name; ++imp) {
        if (!imp->OriginalFirstThunk) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imp->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (reinterpret_cast<const char*>(&slots->u1.Function) != slot) continue;
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) return nullptr;
            return reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name;
        }
    }
    return nullptr;
}

// The slot a "call [rip+rel32]" (FF 15) at `at` calls through.
const char* CallSlot(const char* at) { return at + 6 + int32_t(ReadU32(at + 2)); }

// Whether the function at `fn` calls LoadLibraryA, GetProcAddress and FreeLibrary through the module's imports in its
// first kCheckExtent bytes: b64.dll loaded, chk looked up, the DLL let go.
bool LoadsALibrary(char* base, char* fn) {
    if (!IsInCode(base, fn, kCheckExtent)) return false;
    bool load = false, lookup = false, release = false;
    for (size_t i = 0; i + 6 <= kCheckExtent; ++i) {
        if (uint8_t(fn[i]) != 0xFF || uint8_t(fn[i + 1]) != 0x15) continue;
        const char* const name = ImportName(base, CallSlot(fn + i));
        if (!name) continue;
        load = load || std::strcmp(name, "LoadLibraryA") == 0;
        lookup = lookup || std::strcmp(name, "GetProcAddress") == 0;
        release = release || std::strcmp(name, "FreeLibrary") == 0;
    }
    return load && lookup && release;
}
#endif

}  // namespace

SecuROMCheckState SecuROMCheck_Apply(char* base, bool skip, uint32_t* rva, const char** why) {
    if (rva) *rva = 0;
    if (why) *why = nullptr;
#ifdef _WIN64
    const std::vector<char*> found = FindInCode(base, ParsePattern(kPattern), 2);
    if (found.empty()) {
        const std::vector<char*> done = FindInCode(base, ParsePattern(kSkippedPattern), 2);
        if (done.size() != 1) return SecuROMCheckState::kNotFound;
        if (rva) *rva = uint32_t(done[0] + kAt - base);
        return SecuROMCheckState::kAlreadySkipped;
    }
    auto unexpected = [why](const char* what) {
        if (why) *why = what;
        return SecuROMCheckState::kUnexpected;
    };
    char* const at = found[0] + kAt;
    if (rva) *rva = uint32_t(at - base);
    if (found.size() > 1) return unexpected("its code is there twice");
    const char* const name = ImportName(base, CallSlot(at + kImportCall));
    if (!name || std::strcmp(name, "_controlfp") != 0) return unexpected("the call after it isn't to _controlfp");
    if (!LoadsALibrary(base, RelTarget(at))) return unexpected("the function it calls doesn't load a DLL");
    if (!skip) return SecuROMCheckState::kPresent;
    DWORD old;
    if (!VirtualProtect(at, kLength, PAGE_EXECUTE_READWRITE, &old)) return unexpected("its code can't be written");
    std::memset(at, 0x90, kLength);
    VirtualProtect(at, kLength, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, kLength);
    return SecuROMCheckState::kSkipped;
#else
    (void)base;
    (void)skip;
    return SecuROMCheckState::kNotFound;
#endif
}

void SecuROMCheck_OnModuleLoaded(const wchar_t* baseName, char* base, size_t) {
#ifdef _WIN64
    static bool seen = false;  // (the loader's notifications and the plugin's start come one at a time)
    if (_wcsicmp(baseName, L"CrySystem.dll") != 0 || seen) return;
    seen = true;
    const std::wstring v = ConfigString(L"SecuROMCheck", L"Mode", L"OPTIPERF_SECUROM_CHECK", L"off");
    const bool skip = _wcsicmp(v.c_str(), L"skip") == 0 || _wcsicmp(v.c_str(), L"on") == 0;
    uint32_t rva = 0;
    const char* why = nullptr;
    switch (SecuROMCheck_Apply(base, skip, &rva, &why)) {
        case SecuROMCheckState::kSkipped:
            Log("CrySystem.dll: SecuROM's check skipped (+0x%X, its 22 bytes made NOPs, as C1-Launcher does): when it "
                "fails, it turns on the floating-point exceptions and the game crashes",
                rva);
            break;
        case SecuROMCheckState::kAlreadySkipped:
            Log("CrySystem.dll: SecuROM's check already skipped (+0x%X: NOPs, from C1-Launcher, CryMP's client or another "
                "patch)",
                rva);
            break;
        case SecuROMCheckState::kPresent:
            Log("CrySystem.dll: SecuROM's check left in (+0x%X, [SecuROMCheck] Mode=off): if it fails (the Steam release's "
                "own launchers), the game crashes about 10 s in; C1-Launcher and CryMP's client skip it themselves",
                rva);
            break;
        case SecuROMCheckState::kUnexpected:
            Log("CrySystem.dll: SecuROM's check not skipped (+0x%X): %s", rva, why);
            break;
        case SecuROMCheckState::kNotFound:
            if (skip) Log("CrySystem.dll: SecuROM's check not found: nothing to skip");
            break;
    }
#else
    (void)baseName;
    (void)base;
#endif
}

}  // namespace optiperf
