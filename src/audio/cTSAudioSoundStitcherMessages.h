#pragma once
// What the players of a band tell the objects they belong to: a message that sets one of an object's attributes. The stitcher
// manager handles it itself (cTSAudioSoundStitcherManager::DoMessage), on the thread the game runs on.
#include <cstdint>

namespace stitcher {

constexpr uint32_t kSetAttributeMessage = 0x8ef23da7; // data 1 to 3: the object's id, the attribute's index, its value

// One of the object's own attributes, which only its scripts read. It is only ever set to 1: when a player's sound begins or
// ends (0x244c9b) and when no player is free for an object's sound (0x243231).
constexpr uint32_t kBandSoundChangedAttribute = 0x19;

// Queues the message that sets kBandSoundChangedAttribute of an object; nothing without a message server.
void NotifyBandObject(uint32_t object);

} // namespace stitcher
