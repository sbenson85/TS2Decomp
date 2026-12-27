#include "hook/hooks.h"
#include "ui/cTSUIPhoneBookEntryNeighbor.h"

namespace {

using A = cTSUIPhoneBookEntryNeighborAdapters;

// cTSUIPhoneBookEntryNeighbor whole (real class with compiler-emitted vtables). Folded/inherited slots (face +8 slots
// 3..9, 13..19, 25, 27) are overridden cleanly on our vtable and never hooked here.
const HookSpec kHooks[] = {
    {"cTSUIPhoneBookEntryNeighbor_Construct", 0x7c0c6a, 32, 0xb1c32424, reinterpret_cast<void *>(&A::Construct)},
    {"cTSUIPhoneBookEntryNeighbor_Destruct", 0x7c0e82, 32, 0x04c6224e, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSUIPhoneBookEntryNeighbor_vf3", 0x7c1052, 32, 0x7a637a9d, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"cTSUIPhoneBookEntryNeighbor_QueryInterface", 0x7c174f, 32, 0x1ad228d3, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_10", 0x7c16f3, 7, 0x1f8d0157, reinterpret_cast<void *>(&A::GetFlag8D)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_11", 0x7c16fa, 7, 0x582d7b87, reinterpret_cast<void *>(&A::GetFlag8E)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_12", 0x7c16ec, 7, 0x654d5237, reinterpret_cast<void *>(&A::GetFlag8F)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_20", 0x7c181c, 8, 0x92aa7c1f, reinterpret_cast<void *>(&A::SetExtraText)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_21", 0x7c1bd0, 13, 0x5188bbcb, reinterpret_cast<void *>(&A::SetFlag8C)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_22", 0x7c1bc3, 13, 0xf7ffb07f, reinterpret_cast<void *>(&A::SetFlag8D)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_23", 0x7c1bdd, 13, 0xc617aae2, reinterpret_cast<void *>(&A::SetFlag8E)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_24", 0x7c1bb6, 13, 0x6060a156, reinterpret_cast<void *>(&A::SetFlag8F)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_26", 0x7c180f, 13, 0xfcbbeac3, reinterpret_cast<void *>(&A::SetSortValue)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_28", 0x7c10f0, 32, 0xfcc2cb5e,
     reinterpret_cast<void *>(&A::CompareByRelationship)},
    {"cTSUIPhoneBookEntryNeighbor_vf8_29", 0x7c10ad, 32, 0x4ff9bd24,
     reinterpret_cast<void *>(&A::CompareBySortValue)},
};
REGISTER_HOOKS(kHooks);

} // namespace
