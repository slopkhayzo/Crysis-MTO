// The SecuROM check's skip (securom_check.cpp) on the game's own 64-bit CrySystem.dll, mapped without running it
// (DONT_RESOLVE_DLL_REFERENCES), as the plugin finds it in the game:
//   1. without skip: found where C1-Launcher fills it (+0x470B9 in build 6156), not a byte changed;
//   2. with skip: the check's 22 bytes are NOPs, and nothing else in the code changed;
//   3. a second pass finds them skipped already (as after C1-Launcher or CryMP's client), and writes nothing;
//   4. one byte changed (the exception mask passed to _controlfp): not found, nothing written;
//   5. Crysis Warhead's 64-bit CrySystem.dll, if it is installed: no such check, nothing written.
// The 32-bit build has nothing to test: the check is only in the 64-bit DLL.
//
// usage: securom_check_test.exe ["<Crysis>\Bin64"] ["<Crysis Warhead>\Bin64"]

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "../optiperf/securom_check.h"

namespace {

int failures = 0;

#ifdef _WIN64
using optiperf::SecuROMCheckState;

constexpr uint32_t kC1LauncherRva = 0x470B9;  // MemoryPatch::CrySystem::RemoveSecuROM's offset (build 6156)
constexpr uint32_t kLength = 0x16;
constexpr uint32_t kMaskByte = 10;  // the 1F of "mov edx, 8001Fh" (_MCW_EM), from the check's call

const char* Name(SecuROMCheckState s) {
    switch (s) {
        case SecuROMCheckState::kNotFound: return "not found";
        case SecuROMCheckState::kUnexpected: return "unexpected";
        case SecuROMCheckState::kPresent: return "present";
        case SecuROMCheckState::kSkipped: return "skipped";
        case SecuROMCheckState::kAlreadySkipped: return "already skipped";
    }
    return "?";
}

// The module's executable sections, each as (RVA, bytes)
struct Section {
    uint32_t rva;
    std::vector<char> bytes;
};
std::vector<Section> Code(char* base) {
    std::vector<Section> out;
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s) {
        if (!(s->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const size_t size = s->Misc.VirtualSize ? s->Misc.VirtualSize : s->SizeOfRawData;
        out.push_back({s->VirtualAddress, std::vector<char>(base + s->VirtualAddress, base + s->VirtualAddress + size)});
    }
    return out;
}

// The RVAs where the module's code differs from `before`
std::vector<uint32_t> Changed(char* base, const std::vector<Section>& before) {
    std::vector<uint32_t> out;
    for (const Section& s : before)
        for (size_t i = 0; i < s.bytes.size(); ++i)
            if (base[s.rva + i] != s.bytes[i]) out.push_back(uint32_t(s.rva + i));
    return out;
}

struct Mapped {
    HMODULE module = nullptr;
    explicit Mapped(const std::wstring& path) : module(LoadLibraryExW(path.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES)) {}
    ~Mapped() {
        if (module) FreeLibrary(module);
    }
    char* base() const { return reinterpret_cast<char*>(module); }
};

void Check(bool ok, const char* what) {
    printf("  %s: %s\n", ok ? "ok" : "FAILED", what);
    if (!ok) ++failures;
}

void Crysis(const std::wstring& dll) {
    printf("%ls\n", dll.c_str());
    {
        Mapped m(dll);
        if (!m.module) {
            printf("  cannot map it (error %lu)\n", GetLastError());
            ++failures;
            return;
        }
        const std::vector<Section> before = Code(m.base());
        uint32_t rva = 0;
        const char* why = nullptr;
        SecuROMCheckState s = optiperf::SecuROMCheck_Apply(m.base(), false, &rva, &why);
        printf("  without skip: %s at +0x%X%s%s\n", Name(s), rva, why ? ": " : "", why ? why : "");
        Check(s == SecuROMCheckState::kPresent, "found");
        Check(rva == kC1LauncherRva, "where C1-Launcher fills it (+0x470B9)");
        Check(Changed(m.base(), before).empty(), "nothing written");

        s = optiperf::SecuROMCheck_Apply(m.base(), true, &rva, &why);
        printf("  with skip: %s at +0x%X%s%s\n", Name(s), rva, why ? ": " : "", why ? why : "");
        Check(s == SecuROMCheckState::kSkipped, "skipped");
        const std::vector<uint32_t> changed = Changed(m.base(), before);
        bool onlyTheCheck = true, nops = true;
        for (uint32_t at : changed) onlyTheCheck = onlyTheCheck && at >= rva && at < rva + kLength;
        for (uint32_t i = 0; i < kLength; ++i) nops = nops && uint8_t(m.base()[rva + i]) == 0x90;
        printf("  %zu bytes changed\n", changed.size());
        Check(nops, "its 22 bytes are NOPs");
        Check(onlyTheCheck, "nothing else changed");

        const std::vector<Section> skipped = Code(m.base());
        s = optiperf::SecuROMCheck_Apply(m.base(), true, &rva, &why);
        printf("  again: %s at +0x%X\n", Name(s), rva);
        Check(s == SecuROMCheckState::kAlreadySkipped && rva == kC1LauncherRva, "already skipped");
        Check(Changed(m.base(), skipped).empty(), "nothing written");
    }
    {
        Mapped m(dll);  // (afresh: the first mapping is gone)
        if (!m.module) {
            printf("  cannot map it again (error %lu)\n", GetLastError());
            ++failures;
            return;
        }
        char* const mask = m.base() + kC1LauncherRva + kMaskByte;
        DWORD old;
        VirtualProtect(mask, 1, PAGE_EXECUTE_READWRITE, &old);
        Check(uint8_t(*mask) == 0x1F, "the fresh mapping has the original bytes");
        *mask = 0x1E;  // (one exception left masked)
        VirtualProtect(mask, 1, old, &old);
        const std::vector<Section> before = Code(m.base());
        uint32_t rva = 0;
        const char* why = nullptr;
        const SecuROMCheckState s = optiperf::SecuROMCheck_Apply(m.base(), true, &rva, &why);
        printf("  one byte changed, with skip: %s\n", Name(s));
        Check(s == SecuROMCheckState::kNotFound, "not found");
        Check(Changed(m.base(), before).empty(), "nothing written");
    }
}

void Warhead(const std::wstring& dll) {
    printf("%ls\n", dll.c_str());
    if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES) {
        printf("  not installed: skipped\n");
        return;
    }
    Mapped m(dll);
    if (!m.module) {
        printf("  cannot map it (error %lu)\n", GetLastError());
        ++failures;
        return;
    }
    const std::vector<Section> before = Code(m.base());
    uint32_t rva = 0;
    const char* why = nullptr;
    const SecuROMCheckState s = optiperf::SecuROMCheck_Apply(m.base(), true, &rva, &why);
    printf("  with skip: %s\n", Name(s));
    Check(s == SecuROMCheckState::kNotFound, "no such check");
    Check(Changed(m.base(), before).empty(), "nothing written");
}
#endif

}  // namespace

int wmain(int argc, wchar_t** argv) {
#ifdef _WIN64
    const std::wstring crysis = argc > 1 ? argv[1] : L"D:\\Program Files\\Games\\GOG\\Crysis\\Bin64";
    const std::wstring warhead =
        argc > 2 ? argv[2] : L"D:\\Program Files\\Games\\Steam\\steamapps\\common\\Crysis Warhead\\Bin64";
    Crysis(crysis + L"\\CrySystem.dll");  // (one at a time: both DLLs are called CrySystem.dll)
    Warhead(warhead + L"\\CrySystem.dll");
#else
    (void)argc;
    (void)argv;
    printf("32-bit: nothing to test (the check is only in the 64-bit CrySystem.dll)\n");
#endif
    printf(failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
