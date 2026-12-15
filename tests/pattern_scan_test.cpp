#include "pattern_scan.h"

#include <cstdio>

namespace {
int g_failures = 0;

void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}
}  // namespace

int main() {
    Check(!ParsePattern(""), "empty pattern rejected");
    Check(!ParsePattern("?? ??"), "all-wildcard pattern rejected");
    Check(!ParsePattern("8"), "half a byte rejected");
    Check(!ParsePattern("80 3"), "trailing half byte rejected");
    Check(!ParsePattern("803D"), "missing space rejected");
    Check(!ParsePattern("80 GG"), "non-hex rejected");
    Check(!ParsePattern("80 ?1"), "half wildcard rejected");

    const auto parsed = ParsePattern("eB ?? 4b");
    Check(parsed && parsed->size() == 3 && (*parsed)[0].value == 0xEB && (*parsed)[1].wildcard &&
              (*parsed)[2].value == 0x4B,
          "mixed-case hex and wildcard parsed");

    const std::uint8_t data[] = {0x74, 0x01, 0x80, 0x80, 0x3D, 0x99, 0x74, 0x80, 0x3D, 0x11, 0x74};
    const auto find = [&](const char* text, std::size_t max = 10) {
        return FindPattern(data, sizeof(data), *ParsePattern(text), max);
    };

    auto m = find("80 3D ?? 74");
    Check(m.size() == 2 && m[0] == data + 3 && m[1] == data + 7,
          "both matches found, including the one at the very end");
    Check(find("80 3D ?? 74", 1).size() == 1, "maxMatches respected");
    m = find("74 01");
    Check(m.size() == 1 && m[0] == data, "match at the very start");
    m = find("?? 3D 11");
    Check(m.size() == 1 && m[0] == data + 7, "leading wildcard");
    Check(find("11 74 ??").empty(), "never reads past the end");
    Check(find("?? 74 01").empty(), "never reads before the start");
    Check(find("DE AD").empty(), "no match");
    Check(FindPattern(data, 1, *ParsePattern("74 01")).empty(), "range smaller than pattern");

    const std::uint8_t repeats[] = {0xAA, 0xAA, 0xAA};
    Check(FindPattern(repeats, 3, *ParsePattern("AA AA")).size() == 2, "overlapping matches");

    std::printf("%d failure(s)\n", g_failures);
    return g_failures ? 1 : 0;
}
