#include "hook/hooks.h"
#include "ts/cTSUserToolDeckFoundation.h"
#include "world/DeckFoundationHelpers.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolDeckFoundation_Create", 0x693eb7, 32, 0x6c9f339f,
     reinterpret_cast<void *>(&cTSUserToolDeckFoundation::Create)},
    {"RebuildFloor", 0x697ecc, 32, 0x27ed20bc, reinterpret_cast<void *>(&RebuildFloor)},
    {"deckfoundation_DeckElevation", 0x79d2a0, 32, 0x57e90230,
     reinterpret_cast<void *>(&deckfoundation::DeckElevation)},
    {"deckfoundation_CanRemoveStage", 0x79d401, 32, 0x3a02e589,
     reinterpret_cast<void *>(&deckfoundation::CanRemoveStage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
