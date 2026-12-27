#include "hook/hooks.h"
#include "world/DeckFoundationHelpers.h"

namespace {

const HookSpec kHooks[] = {
    {"deckfoundation_BuildDeck", 0x79f4b8, 32, 0xf86b2ad6, reinterpret_cast<void *>(&deckfoundation::BuildDeck)},
    {"deckfoundation_RemoveDeck", 0x79f674, 32, 0x10dc4176, reinterpret_cast<void *>(&deckfoundation::RemoveDeck)},
    {"deckfoundation_IsDeckWall", 0x79e801, 32, 0x428c5a5a, reinterpret_cast<void *>(&deckfoundation::IsDeckWall)},
    {"deckfoundation_IsOutsideArea", 0x79edb6, 32, 0x4a705ac3, reinterpret_cast<void *>(&deckfoundation::IsOutsideArea)},
    {"cTSUserToolUndoableFloorElevation_AdjustCorner", 0x6b83c8, 32, 0xbe4f85b2,
     reinterpret_cast<void *>(&deckfoundation::Adapters::AdjustCorner)},
};
REGISTER_HOOKS(kHooks);

} // namespace
