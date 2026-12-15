// TWD Ultrawide Fix: stops The Walking Dead: The Telltale Definitive Series from
// forcing a 16:9 picture, by changing one byte of the game's code in memory.

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "config.h"
#include "log.h"
#include "pattern_scan.h"

namespace {

constexpr wchar_t kGameModule[] = L"WDC.exe";

// Start of the game's screen-setup function (WDC.exe+53E120 in the known build):
//
//   +0   80 3D <rel32> 00      cmp   byte ptr [aspect-lock flag], 0
//   +7   F3 0F 10 0D <rel32>   movss xmm1, [target aspect]
//   +15  F3 0F 11 0D <rel32>   movss [aspect copy], xmm1
//   +23  89 0D <rel32>         mov   [width], ecx
//   +29  89 15 <rel32>         mov   [height], edx
//   +35  74 4B                 je    past the pillarbox maths
//
// x64 code names globals by their distance from the next instruction (rel32). Those
// distances change with every recompile, so they are wildcards.
constexpr char kSignature[] =
    "80 3D ?? ?? ?? ?? 00 "
    "F3 0F 10 0D ?? ?? ?? ?? "
    "F3 0F 11 0D ?? ?? ?? ?? "
    "89 0D ?? ?? ?? ?? "
    "89 15 ?? ?? ?? ?? "
    "74";

// The game skips the pillarbox maths only when the flag is 0. Turning je (jump if
// equal) into jmp (always jump) skips it whatever the flag says. Both are two bytes
// long, opcode + distance, so the distance (4B) stays as it is.
constexpr std::size_t kJumpOffset = 35;
constexpr std::uint8_t kJe = 0x74;
constexpr std::uint8_t kJmp = 0xEB;

constexpr std::size_t kWidthInstructionOffset = 23;  // mov [width], ecx
constexpr std::size_t kWidthInstructionSize = 6;

constexpr DWORD kPollIntervalMs = 10;
constexpr ULONGLONG kTimeoutMs = 10'000;

struct CodeRange {
    const std::uint8_t* start = nullptr;
    std::size_t size = 0;
};

// Finds .text through the PE headers, which Windows maps at the module base. Offsets in
// them are RVAs (relative to the base), so this works wherever ASLR loaded the game.
std::optional<CodeRange> FindTextSection(const std::uint8_t* base) {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return std::nullopt;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return std::nullopt;

    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (std::memcmp(section->Name, ".text\0\0", sizeof(section->Name)) == 0) {
            return CodeRange{base + section->VirtualAddress, section->Misc.VirtualSize};
        }
    }
    return std::nullopt;
}

// True if the whole range can be read. SteamStub changes page protections while it
// unpacks, and reading an unreadable page would crash the game.
bool IsReadable(const CodeRange& range) {
    constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                                PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                                PAGE_EXECUTE_WRITECOPY;
    const std::uint8_t* address = range.start;
    const std::uint8_t* const end = range.start + range.size;
    while (address < end) {
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(address, &info, sizeof(info))) return false;
        if (info.State != MEM_COMMIT || !(info.Protect & kReadable) ||
            (info.Protect & PAGE_GUARD)) {
            return false;
        }
        address = static_cast<const std::uint8_t*>(info.BaseAddress) + info.RegionSize;
    }
    return true;
}

// Polls until two scans in a row give the same non-empty result, or time runs out.
// The code is encrypted at first, so early scans may find nothing. The second scan is
// there in case the first one ran while decryption was still under way.
std::vector<const std::uint8_t*> WaitForSignature(const CodeRange& text, const Pattern& pattern) {
    const ULONGLONG start = GetTickCount64();
    std::vector<const std::uint8_t*> previous;
    int scans = 0;

    while (GetTickCount64() - start < kTimeoutMs) {
        std::vector<const std::uint8_t*> matches;
        if (IsReadable(text)) {
            matches = FindPattern(text.start, text.size, pattern);
            ++scans;
        }
        if (!matches.empty() && matches == previous) {
            LogLine("Signature found after %llu ms (%d scans)", GetTickCount64() - start, scans);
            return matches;
        }
        previous = std::move(matches);
        Sleep(kPollIntervalMs);
    }
    LogLine("Gave up after %llu ms (%d scans)", GetTickCount64() - start, scans);
    return {};
}

bool WriteCodeByte(std::uint8_t* address, std::uint8_t value) {
    // Code pages are read + execute only, so writing needs a temporary protection change.
    DWORD oldProtect = 0;
    if (!VirtualProtect(address, 1, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        LogLine("VirtualProtect failed (error %lu)", GetLastError());
        return false;
    }
    // A one-byte write is atomic: the game sees either the old or the new instruction,
    // never half of one, so its threads don't have to be paused.
    *static_cast<volatile std::uint8_t*>(address) = value;

    DWORD ignored = 0;
    if (!VirtualProtect(address, 1, oldProtect, &ignored)) {
        LogLine("Warning: could not restore page protection (error %lu)", GetLastError());
    }
    // Windows requires this after changing code, so no CPU runs a stale cached copy.
    FlushInstructionCache(GetCurrentProcess(), address, 1);
    return *static_cast<volatile std::uint8_t*>(address) == value;
}

// Reads the game's stored width through the mov [width], ecx in the signature. It is 0
// until screen setup has run, so it shows whether the patch landed in time.
std::int32_t ReadGameWidth(const std::uint8_t* match) {
    const std::uint8_t* instruction = match + kWidthInstructionOffset;
    std::int32_t distance = 0;
    std::memcpy(&distance, instruction + 2, sizeof(distance));  // skip the opcode, 89 0D
    const std::uint8_t* global = instruction + kWidthInstructionSize + distance;
    return *reinterpret_cast<const volatile std::int32_t*>(global);
}

void ApplyFix() {
    const auto* base = reinterpret_cast<const std::uint8_t*>(GetModuleHandleW(kGameModule));
    if (!base) {
        LogLine("WDC.exe is not loaded in this process: nothing to do");
        return;
    }
    LogLine("WDC.exe base: 0x%p", static_cast<const void*>(base));

    const auto text = FindTextSection(base);
    if (!text) {
        LogLine("No .text section found: not patching");
        return;
    }
    LogLine(".text: WDC.exe+%llX, %zu bytes",
            static_cast<unsigned long long>(text->start - base), text->size);

    const auto pattern = ParsePattern(kSignature);
    if (!pattern) {
        LogLine("Internal error: invalid signature");
        return;
    }

    const auto matches = WaitForSignature(*text, *pattern);
    if (matches.empty()) {
        LogLine("Signature not found: not patching. The game may have been updated, or "
                "another mod may have changed this code already.");
        return;
    }
    for (const std::uint8_t* match : matches) {
        LogLine("Match at WDC.exe+%llX", static_cast<unsigned long long>(match - base));
    }
    if (matches.size() != 1) {
        LogLine("More than one match, can't tell which is right: not patching");
        return;
    }

    const std::uint8_t* match = matches.front();
    auto* jump = const_cast<std::uint8_t*>(match + kJumpOffset);
    if (*jump != kJe) {
        LogLine("Expected byte 74 but found %02X: not patching", *jump);
        return;
    }
    if (!WriteCodeByte(jump, kJmp)) {
        LogLine("Patch FAILED");
        return;
    }
    LogLine("Patched WDC.exe+%llX: 74 -> EB (je -> jmp)",
            static_cast<unsigned long long>(jump - base));

    const std::int32_t width = ReadGameWidth(match);
    if (width == 0) {
        LogLine("Patched before the first display setup");
    } else {
        LogLine("Display was already set up (width %d): if you see black bars, press "
                "Alt+Enter twice",
                width);
    }
}

// Full path of this .asi without its extension, so the ini and log sit beside it.
std::wstring ModPathWithoutExtension(HMODULE module) {
    std::wstring path(MAX_PATH, L'\0');
    DWORD length = 0;
    // The API truncates long paths instead of reporting the size, so grow until it fits.
    while ((length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()))) ==
           path.size()) {
        path.resize(path.size() * 2);
    }
    path.resize(length);
    const std::size_t dot = path.find_last_of(L'.');
    const std::size_t slash = path.find_last_of(L'\\');
    if (dot != std::wstring::npos && (slash == std::wstring::npos || dot > slash)) {
        path.resize(dot);
    }
    return path;
}

DWORD WINAPI WorkerThread(LPVOID parameter) {
    const std::wstring modPath = ModPathWithoutExtension(static_cast<HMODULE>(parameter));
    LogOpen(modPath + L".log");
    LogLine("TWD Ultrawide Fix v" MOD_VERSION);

    if (LoadConfig(modPath + L".ini").enabled) {
        ApplyFix();
    } else {
        LogLine("Enabled=0 in the ini: not patching");
    }
    LogClose();
    return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    // Windows holds the "loader lock" while DllMain runs. Waiting or scanning here would
    // stall the game and could deadlock it, so all the work happens on our own thread.
    if (reason == DLL_PROCESS_ATTACH) {
        if (HANDLE thread = CreateThread(nullptr, 0, WorkerThread, module, 0, nullptr)) {
            CloseHandle(thread);  // closes our handle only; the thread keeps running
        }
    }
    return TRUE;
}
