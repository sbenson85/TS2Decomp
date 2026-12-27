#include "hook/hooks.h"
#include "rz/cRZNameLookup.h"

namespace {

using LookupString = uint32_t (cRZNameLookup::*)(const cRZString *, uint32_t *, cIGZMessageTarget2 *, uint32_t *);
using LookupText = uint32_t (cRZNameLookup::*)(const char *, uint32_t *, cIGZMessageTarget2 *, uint32_t *);

const HookSpec kHooks[] = {
    {"cRZNameLookup_Construct", 0x998f2c, 32, 0x83331462,
     reinterpret_cast<void *>(&cRZNameLookupAdapters::Construct)},
    {"cRZNameLookup_Destruct", 0x998fc0, 32, 0x10d88a88,
     reinterpret_cast<void *>(&cRZNameLookupAdapters::Destruct)},
    {"cRZNameLookup_DeletingDestructor", 0x99902a, 31, 0x6463f8ab,
     reinterpret_cast<void *>(&cRZNameLookupAdapters::DeletingDestructor)},
    {"cRZNameLookup_CancelRequest", 0x9994e7, 32, 0xdbd4e046,
     reinterpret_cast<void *>(&cRZNameLookup::CancelRequest)},
    {"cRZNameLookup_CancelRequests", 0x999556, 32, 0xe9a9e449,
     reinterpret_cast<void *>(&cRZNameLookup::CancelRequests)},
    {"cRZNameLookup_Shutdown", 0x9995a8, 32, 0xf3cbcae1,
     reinterpret_cast<void *>(&cRZNameLookupAdapters::Shutdown)},
    {"cRZNameLookup_Lookup", 0x999103, 32, 0x0c7fa799, MemberAddress<static_cast<LookupString>(&cRZNameLookup::Lookup)>()},
    {"cRZNameLookup_LookupText", 0x99930f, 32, 0x430a0029, MemberAddress<static_cast<LookupText>(&cRZNameLookup::Lookup)>()},
    {"cRZNameLookup_CacheAddress", 0x999049, 32, 0x9713b131, reinterpret_cast<void *>(&cRZNameLookup::CacheAddress)},
    {"cRZNameLookup_FindCachedAddress", 0x999449, 32, 0x164b5a50, reinterpret_cast<void *>(&cRZNameLookup::FindCachedAddress)},
    {"cRZNameLookup_WakeThread", 0x9995cc, 32, 0x2a72b0ca, reinterpret_cast<void *>(&cRZNameLookup::WakeThread)},
    {"cRZNameLookup_RunThread", 0x999678, 32, 0xc388f107, reinterpret_cast<void *>(&cRZNameLookup::RunThread)},
};
REGISTER_HOOKS(kHooks);

} // namespace
