#include "hook/hooks.h"
#include "world/cSerializableMap.h"

namespace {

using nTSWorld::cGuidMap;
using nTSWorld::cStringPairMap;

using Guid = nTSWorld::cSerializableMapAdapters<cGuidMap>;
using Names = nTSWorld::cSerializableMapAdapters<cStringPairMap>;

const HookSpec kHooks[] = {
    {"AV_cSerializableMap_KK_cGZGUIDLessThan_vf3", 0x81ac60, 32, 0x65ed218d, reinterpret_cast<void *>(&Guid::Destroy)},
    {"AV_cSerializableMap_KK_cGZGUIDLessThan_Write", 0x81d0f0, 32, 0x73b0819c, reinterpret_cast<void *>(&Guid::Write)},
    {"AV_cSerializableMap_KK_cGZGUIDLessThan_Read", 0x81bc20, 32, 0x0132af88, reinterpret_cast<void *>(&Guid::Read)},
    {"AV_cSerializableMap_cRZString_cRZStringLessThanNoCase_vf3", 0x81aca0, 32, 0xe31ba8da, reinterpret_cast<void *>(&Names::Destroy)},
    {"AV_cSerializableMap_cRZString_cRZStringLessThanNoCase_Write", 0x81d190, 32, 0x73b0819c, reinterpret_cast<void *>(&Names::Write)},
    {"AV_cSerializableMap_cRZString_cRZStringLessThanNoCase_Read", 0x81bd90, 32, 0x26e61f03, reinterpret_cast<void *>(&Names::Read)},
    // The shared bodies below are referenced only from the two copies' vtables (0xe05168 / 0xe0518c, 0xe051a8 / 0xe051cc),
    // both copies ours. The string copy's slots reach them with the same layout (the map at +0xc is not touched by these).
    {"cSerializableMap_QueryInterface", 0x81bb90, 32, 0x833523ba, reinterpret_cast<void *>(&Guid::QueryInterface)},
    {"cSerializableMap_Face_QueryInterface", 0x81bbcf, 8, 0x87fdbe55, reinterpret_cast<void *>(&Guid::FaceQueryInterface)},
    {"cSerializableMap_GetGZCLSID", 0x81adb0, 6, 0x11812056, reinterpret_cast<void *>(&Guid::GetGZCLSID)},
};
REGISTER_HOOKS(kHooks);

} // namespace
