#pragma once
// The parts of the pirate ship (an object of placement type 0xb6) that the object tool builds on: its decks are floors and
// its stairs modular ones, laid when it is placed and taken away when it is picked up. A part is known by the definition it
// was made from.
#include <cstdint>

namespace pirateship {

// Two parts with a deck between them, or one part that has a deck of its own.
struct Deck {
    uint32_t first;
    uint32_t last;
    bool IsOnePart() const { return first == last; }
};
constexpr Deck kLowerDecks[] = {
    {0x13269e9e, 0xb338fa36}, {0x533e03cf, 0x5338faa5}, {0x3338fa90, 0x3338fa90}, {0x7338fa2a, 0x7338fa2a}};
constexpr Deck kUpperDecks[] = {{0xd3269e74, 0x93269e80}, {0xd3269e84, 0xd338f8fa}};
constexpr Deck kLastUpperDeck = {0x934e15c5, 0xf34e15fb};

// The parts at the two ends of a flight.
struct Flight {
    uint32_t top;
    uint32_t bottom;
};
constexpr Flight kLandingFlight = {0x7338fa2a, 0xd338cfc0};
constexpr Flight kUpperFlight = {0xd338f8fa, 0xf338fa6f};
constexpr Flight kLowerFlight = {0xd3269e95, 0xd3269ed2};

} // namespace pirateship
