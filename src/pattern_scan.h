#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// AOB ("array of bytes") scanner. Game-independent, so it can be reused as is.
//
// A pattern is hex bytes separated by spaces, with ?? for "any byte":
//     "80 3D ?? ?? ?? ?? 00 74"
// Wildcard whatever changes when a game is recompiled (addresses and offsets);
// keep the opcodes, which describe what the code does.

struct PatternByte {
    std::uint8_t value = 0;
    bool wildcard = false;
};

using Pattern = std::vector<PatternByte>;

// Returns nullopt if the text is empty or malformed, or if every byte is a wildcard.
std::optional<Pattern> ParsePattern(std::string_view text);

// Returns the address of each match in [start, start + size), lowest first. Stops
// after maxMatches: to prove a match is unique, 2 is enough.
std::vector<const std::uint8_t*> FindPattern(const std::uint8_t* start, std::size_t size,
                                             const Pattern& pattern, std::size_t maxMatches = 2);
