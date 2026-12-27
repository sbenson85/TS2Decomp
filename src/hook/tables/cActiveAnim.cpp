#include "hook/hooks.h"
#include "sg/AnimChannels.h"
#include "sg/cActiveAnim.h"

namespace {

using nGZSceneDBAnim::cActiveAnimAdapters;
using nGZSceneDBAnim::cChannelUber;

// The face bodies run after their vtordisp thunks (the image's, `sub ecx, [ecx - 4]; jmp body`); the primary slots 1-4
// and 6-8 are 8-byte tail jumps of this class family alone (no other vtable references them). Every entry but the
// constructor (the compiler's own, named for the linker: src/sg/cActiveAnim.h) is an adapter calling the member qualified.
const HookSpec kHooks[] = {
    {"cActiveAnim_Construct", 0xa288f0, 32, 0x21ad9a92, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnim_Constructor)},
    {"cActiveAnim_Destruct", 0xa289f0, 32, 0xbcfa187c, reinterpret_cast<void *>(&cActiveAnimAdapters::Destruct)},
    {"cActiveAnim_DeletingDestructor", 0xa28ac0, 32, 0x063700e0, reinterpret_cast<void *>(&cActiveAnimAdapters::DeletingDestructor)},
    {"cActiveAnim_FindOwnerIndexFrom", 0xa28cd0, 32, 0x9254899c, reinterpret_cast<void *>(&cActiveAnimAdapters::FindOwnerIndexFrom)},
    {"cActiveAnim_EventKeysPushBack", 0xa28b00, 8, 0x23cdea1d, reinterpret_cast<void *>(&cActiveAnimAdapters::EventKeysPushBack)},
    {"cActiveAnim_EventKeysRemoveAt", 0xa28e00, 8, 0x24a02e04, reinterpret_cast<void *>(&cActiveAnimAdapters::EventKeysRemoveAt)},
    {"cActiveAnim_EventKeysEraseFrom", 0xa28e10, 8, 0x2d16622f, reinterpret_cast<void *>(&cActiveAnimAdapters::EventKeysEraseFrom)},
    {"cActiveAnim_EventKeysClear", 0xa28df0, 8, 0x2a7ba636, reinterpret_cast<void *>(&cActiveAnimAdapters::EventKeysClear)},
    {"cActiveAnim_EventKeysGetAt", 0xa28c50, 8, 0x0ca2969a, reinterpret_cast<void *>(&cActiveAnimAdapters::EventKeysGetAt)},
    {"cActiveAnim_EventKeysFind", 0xa28c60, 8, 0x3e7afa79, reinterpret_cast<void *>(&cActiveAnimAdapters::EventKeysFind)},
    {"cActiveAnim_EventKeysCount", 0xa28cc0, 8, 0x39173e60, reinterpret_cast<void *>(&cActiveAnimAdapters::EventKeysCount)},
    {"cActiveAnim_AddChannel", 0xa28b10, 32, 0xad2ccd30, reinterpret_cast<void *>(&cActiveAnimAdapters::AddChannel)},
    {"cActiveAnim_InsertChannelFront", 0xa28bc0, 32, 0x51fced94, reinterpret_cast<void *>(&cActiveAnimAdapters::InsertChannelFront)},
    {"cActiveAnim_RemoveChannelAt", 0xa28e20, 32, 0x8a9b379b, reinterpret_cast<void *>(&cActiveAnimAdapters::RemoveChannelAt)},
    {"cActiveAnim_ClearChannels", 0xa28ef0, 32, 0xd1d6f792, reinterpret_cast<void *>(&cActiveAnimAdapters::ClearChannels)},
    {"cActiveAnim_IsActive", 0xa28cb0, 15, 0x2ee47166, reinterpret_cast<void *>(&cActiveAnimAdapters::IsActive)},
    {"cActiveAnim_FindChannel", 0xa28c70, 32, 0x11dfedc6, reinterpret_cast<void *>(&cActiveAnimAdapters::FindChannel)},
    {"cActiveAnim_QueryInterface", 0xa28d90, 32, 0x7dec37b7, reinterpret_cast<void *>(&cActiveAnimAdapters::QueryInterface)},
    {"cChannelUber_SetActiveAnim", 0xa26700, 32, 0xba69d168, MemberAddress(&cChannelUber::SetActiveAnim)},
};
REGISTER_HOOKS(kHooks);

} // namespace
