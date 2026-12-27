#include "hook/hooks.h"
#include "ts/ObjectSaveTypeTable.h"

namespace {

// Lane MB (F4e): GUIDTranslation::Resolve. Lane 261217p: ReadFrom and WriteTo. Lane 261219aq: the five own virtual
// slots (QueryInterface, Release, Write, Read, GetGZCLSID — original code at 0xc375ae still builds objects with vtable
// 0xdcc87c, so these are hooked via non-virtual adapters) plus GUIDPair::Write and GUIDPair::Read.
const HookSpec kHooks[] = {
    {"GUIDTranslation_Resolve", 0xc0b617, 32, 0x494c135e, MemberAddress(&GUIDTranslation::Resolve)},
    {"GUIDTranslation_ReadFrom", 0xc0b669, 31, 0xef06c9a3, MemberAddress(&GUIDTranslation::ReadFrom)},
    {"GUIDTranslation_WriteTo", 0xc0b7e4, 29, 0xcb95992a, MemberAddress(&GUIDTranslation::WriteTo)},
    {"GUIDTranslation_QueryInterface", 0xc0b688, 32, 0xa6bb8608, &GUIDTranslationAdapters::QueryInterface},
    {"GUIDTranslation_Release", 0xc0b7bd, 32, 0xb5e5c758, &GUIDTranslationAdapters::Release},
    {"GUIDTranslation_Write", 0xc0b82e, 32, 0xdbbebb53, &GUIDTranslationAdapters::Write},
    {"GUIDTranslation_Read", 0xc0b6ed, 32, 0x7797de50, &GUIDTranslationAdapters::Read},
    {"GUIDTranslation_GetGZCLSID", 0xc0b663, 6, 0xc99e0eb4, &GUIDTranslationAdapters::GetGZCLSID},
    {"GUIDPair_Write", 0xc0b801, 32, 0x022be372, MemberAddress(&GUIDPair::Write)},
    {"GUIDPair_Read", 0xc0b6c0, 32, 0xb514bf6f, MemberAddress(&GUIDPair::Read)},
};
REGISTER_HOOKS(kHooks);

} // namespace
