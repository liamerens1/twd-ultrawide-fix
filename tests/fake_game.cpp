// A miniature WDC.exe for testing the real .asi without the game. Like the game under
// SteamStub, it starts with scrambled bytes where the screen-setup function belongs and
// writes the real code there a moment after the mod has loaded. It then runs that code
// and checks whether the pillarbox branch was taken.

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

// Space inside this exe's .text section, since that is where the mod scans.
#pragma section(".text")
__declspec(allocate(".text")) extern const std::uint8_t g_code[256] = {0xCC};

// Stand-ins for the game's globals, described in notes/.
volatile std::uint8_t g_aspectLock = 1;
volatile float g_targetAspect = 16.0f / 9.0f;
volatile float g_aspectCopy = 0.0f;
volatile std::int32_t g_width = 0;
volatile std::int32_t g_height = 0;

namespace {

using ScreenSetup = int (*)(int width, int height);  // 1 = pillarbox maths ran, 0 = skipped

constexpr std::size_t kSecondCopy = 128;
constexpr std::size_t kJumpOffset = 35;

std::uint8_t* Code() {
    return const_cast<std::uint8_t*>(g_code);
}

// Emits the game's instruction sequence, then "return 1" / "return 0" for the two branches.
void WriteFunction(std::uint8_t* at) {
    std::uint8_t* p = at;
    const auto emit = [&](std::initializer_list<std::uint8_t> bytes) {
        for (std::uint8_t b : bytes) *p++ = b;
    };
    // trailing = instruction bytes after the rel32, because it counts from the next instruction
    const auto rel32 = [&](const volatile void* target, int trailing) {
        const auto distance = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(target) - reinterpret_cast<std::intptr_t>(p + 4 + trailing));
        std::memcpy(p, &distance, 4);
        p += 4;
    };
    emit({0x80, 0x3D}); rel32(&g_aspectLock, 1); emit({0x00});
    emit({0xF3, 0x0F, 0x10, 0x0D}); rel32(&g_targetAspect, 0);
    emit({0xF3, 0x0F, 0x11, 0x0D}); rel32(&g_aspectCopy, 0);
    emit({0x89, 0x0D}); rel32(&g_width, 0);
    emit({0x89, 0x15}); rel32(&g_height, 0);
    emit({0x74, 0x06});                          // je +6
    emit({0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3});  // mov eax, 1 / ret
    emit({0x31, 0xC0, 0xC3});                    // xor eax, eax / ret
}

void Decrypt(bool writeFunction, bool duplicate) {
    DWORD old = 0;
    VirtualProtect(Code(), sizeof(g_code), PAGE_EXECUTE_READWRITE, &old);
    if (writeFunction) WriteFunction(Code());
    if (duplicate) WriteFunction(Code() + kSecondCopy);
    VirtualProtect(Code(), sizeof(g_code), old, &old);
    FlushInstructionCache(GetCurrentProcess(), Code(), sizeof(g_code));
}

DWORD Protection() {
    MEMORY_BASIC_INFORMATION info{};
    VirtualQuery(Code(), &info, sizeof(info));
    return info.Protect;
}

std::string ReadAll(const fs::path& path) {
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), {}};
}

int g_failures = 0;

void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) {
        std::printf("usage: WDC.exe <scenario> <path to .asi> <work folder>\n");
        return 2;
    }
    const std::wstring scenario = argv[1];
    const fs::path folder = argv[3];
    const bool missing = scenario == L"missing";
    const bool duplicate = scenario == L"duplicate";
    const bool disabled = scenario == L"disabled";
    const bool late = scenario == L"late";

    fs::remove_all(folder);
    fs::create_directories(folder);
    const fs::path asi = folder / L"TWDUltrawideFix.asi";
    const fs::path log = folder / L"TWDUltrawideFix.log";
    fs::copy_file(argv[2], asi);
    if (scenario != L"no_ini") {
        std::ofstream(folder / L"TWDUltrawideFix.ini")
            << "[General]\nEnabled=" << (disabled ? 0 : 1) << "\n";
    }

    const auto setup = reinterpret_cast<ScreenSetup>(Code());
    const DWORD protectionBefore = Protection();

    if (late) {  // the display is set up before the mod gets to run
        Decrypt(true, false);
        Check(setup(2560, 1080) == 1, "unpatched code takes the pillarbox branch");
    }

    Check(LoadLibraryW(asi.c_str()) != nullptr, ".asi loads");
    if (!late) {
        Sleep(300);
        Decrypt(!missing, duplicate);
    }
    Sleep(missing ? 10'500 : 500);  // "missing" has to outlast the mod's 10 s timeout

    const std::string text = ReadAll(log);
    std::printf("--- log ---\n%s-----------\n", text.c_str());
    const auto logged = [&](const char* s) { return text.find(s) != std::string::npos; };

    Check(Protection() == protectionBefore, "page protection is back to what it was");

    if (missing) {
        Check(logged("Signature not found"), "log says the signature was not found");
        Check(!logged("Patched WDC.exe"), "nothing patched");
    } else if (duplicate || disabled) {
        Check(logged(duplicate ? "More than one match" : "Enabled=0"), "log gives the reason");
        Check(Code()[kJumpOffset] == 0x74, "jump untouched");
        Check(setup(2560, 1080) == 1, "pillarbox branch still taken");
    } else {
        Check(logged("74 -> EB"), "log reports the patch");
        Check(logged(late ? "already set up (width 2560)" : "before the first display setup"),
              "log reports the timing correctly");
        Check(Code()[kJumpOffset] == 0xEB && Code()[kJumpOffset + 1] == 0x06,
              "only the opcode changed");
        Check(setup(3440, 1440) == 0, "pillarbox branch skipped although the flag is 1");
        Check(g_width == 3440 && g_height == 1440, "width and height still stored");
    }
    return g_failures ? 1 : 0;
}
