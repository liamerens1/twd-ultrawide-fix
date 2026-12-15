#include "pattern_scan.h"

#include <algorithm>
#include <cstring>

namespace {

int HexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

}  // namespace

std::optional<Pattern> ParsePattern(std::string_view text) {
    Pattern pattern;
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] == ' ') {
            ++i;
            continue;
        }
        // Each token must be exactly two characters, then a space or the end.
        if (i + 2 > text.size()) return std::nullopt;
        if (i + 2 < text.size() && text[i + 2] != ' ') return std::nullopt;

        if (text[i] == '?' && text[i + 1] == '?') {
            pattern.push_back({0, true});
        } else {
            const int high = HexDigit(text[i]);
            const int low = HexDigit(text[i + 1]);
            if (high < 0 || low < 0) return std::nullopt;
            pattern.push_back({static_cast<std::uint8_t>(high * 16 + low), false});
        }
        i += 2;
    }

    const bool hasFixedByte = std::any_of(pattern.begin(), pattern.end(),
                                          [](const PatternByte& b) { return !b.wildcard; });
    if (!hasFixedByte) return std::nullopt;
    return pattern;
}

std::vector<const std::uint8_t*> FindPattern(const std::uint8_t* start, std::size_t size,
                                             const Pattern& pattern, std::size_t maxMatches) {
    std::vector<const std::uint8_t*> matches;
    if (size < pattern.size() || maxMatches == 0) return matches;

    // Let memchr (heavily optimised) jump between occurrences of the first fixed byte,
    // and compare the whole pattern only there.
    const auto anchorIt = std::find_if(pattern.begin(), pattern.end(),
                                       [](const PatternByte& b) { return !b.wildcard; });
    if (anchorIt == pattern.end()) return matches;
    const std::size_t anchor = static_cast<std::size_t>(anchorIt - pattern.begin());

    const std::uint8_t* cursor = start + anchor;
    // One past the last place the anchor byte can be with the whole pattern still in range.
    const std::uint8_t* const end = start + (size - pattern.size()) + anchor + 1;

    while (cursor < end) {
        const auto* hit = static_cast<const std::uint8_t*>(
            std::memchr(cursor, anchorIt->value, static_cast<std::size_t>(end - cursor)));
        if (!hit) break;

        const std::uint8_t* candidate = hit - anchor;
        bool matched = true;
        for (std::size_t i = anchor; i < pattern.size(); ++i) {
            if (!pattern[i].wildcard && candidate[i] != pattern[i].value) {
                matched = false;
                break;
            }
        }
        if (matched) {
            matches.push_back(candidate);
            if (matches.size() >= maxMatches) break;
        }
        cursor = hit + 1;
    }
    return matches;
}
