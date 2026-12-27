#include "hook/hooks.h"
#include "sg/cMaterialNameParts.h"
#include "sg/cSeasonManager.h"

namespace {

using A = nTSSG::cSeasonManagerAdapters;
using P = nTSSG::cMaterialNameParts;

// The constructor and the COM factory (its only caller): every season manager the game makes is ours, so its slots
// and destructor are in effect through callers (db/status/cSeasonManager.jsonl).
const HookSpec kHooks[] = {
    {"nTSSG_cSeasonManager_Construct", 0x3358e0, 32, 0x2de5f235, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cSeasonManager_Create", 0x3362c0, 32, 0x6e6c7f1a, reinterpret_cast<void *>(&A::Create)},
    // The season bit test: slot 8 0x336360 (still the image's) calls it as well as our slot 7.
    {"nTSSG_cSeasonManager_TestSeason", 0x336330, 32, 0x077d88c4, reinterpret_cast<void *>(&A::TestSeason)},
    // The material name parts (src/sg/cMaterialNameParts.h): slot 8's local, also built by 0x261c30 and 0x7cb6eb.
    {"nTSSG_cMaterialNameParts_ConstructFromString", 0x3ac2a0, 32, 0x75e91f25,
     MemberAddress(static_cast<P *(P::*)(const cIGZString *)>(&P::Construct))},
    {"nTSSG_cMaterialNameParts_ConstructFromText", 0x3ac300, 32, 0x75e91f25,
     MemberAddress(static_cast<P *(P::*)(const char *)>(&P::Construct))},
    {"nTSSG_cMaterialNameParts_Clear", 0x3ac360, 32, 0xd240bb44, MemberAddress(&P::Clear)},
    {"nTSSG_cMaterialNameParts_StripLods", 0x3ac3c0, 23, 0xa193d5bd, MemberAddress(&P::StripLods)},
    {"nTSSG_cMaterialNameParts_Join", 0x3ac3e0, 32, 0x10ace54e, MemberAddress(&P::Join)},
    {"nTSSG_cMaterialNameParts_Part", 0x3ac4c0, 12, 0x8d3c91de, MemberAddress(&P::Part)},
    {"nTSSG_cMaterialNameParts_IsValid", 0x3ac4d0, 18, 0xf6a5869b, MemberAddress(&P::IsValid)},
    {"nTSSG_cMaterialNameParts_Parse", 0x3ac540, 32, 0xd4e3f51d, MemberAddress(&P::Parse)},
    {"nTSSG_cMaterialNameParts_SetPart", 0x3ac840, 32, 0x7a369099, MemberAddress(&P::SetPart)},
    {"nTSSG_cMaterialNameParts_AppendSuffix", 0x3ac900, 32, 0x7166bb52, MemberAddress(&P::AppendSuffix)},
};
REGISTER_HOOKS(kHooks);

} // namespace
