#include "gz/cGZPersistResourceKeyFilter.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "hook/hooks.h"
#include "ts/cTSPersistKeyFilters.h"
#include "ts/cTSPersistResourceKeyFilterIgnoreDuplicates.h"

#include <cstdint>
#include <new>

namespace {

// The game's key filters (their vtables the game's) reach our IsKeyIncluded through these: virtual members are hooked
// through qualified calls, never their member pointers.
bool __fastcall ByTypeIsKeyIncluded(cGZPersistResourceKeyFilterByType *self, void *, const uint32_t *key)
{
    return self->cGZPersistResourceKeyFilterByType::IsKeyIncluded(key);
}

bool __fastcall IgnoreDuplicatesIsKeyIncluded(cTSPersistResourceKeyFilterIgnoreDuplicates *self, void *,
                                              const uint32_t *key)
{
    return self->cTSPersistResourceKeyFilterIgnoreDuplicates::IsKeyIncluded(key);
}

cTSPersistResourceKeyFilterIgnoreDuplicates *__fastcall IgnoreDuplicatesConstruct(
    cTSPersistResourceKeyFilterIgnoreDuplicates *self, void *)
{
    return ::new (self) cTSPersistResourceKeyFilterIgnoreDuplicates();
}

const HookSpec kHooks[] = {
    {"cGZPersistResourceKeyFilter_QueryInterface", 0x99b760, 32, 0xce043991,
     reinterpret_cast<void *>(&cGZPersistResourceKeyFilterAdapters::QueryInterface)},
    {"cGZPersistResourceKeyFilter_Destruct", 0x1d2170, 7, 0x62dd6a64,
     reinterpret_cast<void *>(&cGZPersistResourceKeyFilterAdapters::Destruct)},
    {"cGZPersistResourceKeyFilter_DeletingDestruct", 0x1d23e0, 32, 0xa48ddf14,
     reinterpret_cast<void *>(&cGZPersistResourceKeyFilterAdapters::DeletingDestruct)},
    {"cTSPersistSimKeyFilter_IsKeyIncluded", 0x1f6b60, 32, 0x17225c6e,
     reinterpret_cast<void *>(&ts::PersistKeyFilterAdapters::SimIsKeyIncluded)},
    {"cTSPersistLongTermObjectKeyFilter_IsKeyIncluded", 0x1f6b20, 32, 0x444828c1,
     reinterpret_cast<void *>(&ts::PersistKeyFilterAdapters::LongTermObjectIsKeyIncluded)},
    {"cTSPersistSmallObjectKeyFilter_IsKeyIncluded", 0x1f6b90, 16, 0xb9e5029d,
     reinterpret_cast<void *>(&ts::PersistKeyFilterAdapters::SmallObjectIsKeyIncluded)},
    {"cGZPersistResourceKeyFilterByType_IsKeyIncluded", 0x1e1fc0, 15, 0x14d20dbd,
     reinterpret_cast<void *>(&ByTypeIsKeyIncluded)},
    {"cTSPersistResourceKeyFilterIgnoreDuplicates_Construct", 0x1d8b10, 32, 0x13deb7b8,
     reinterpret_cast<void *>(&IgnoreDuplicatesConstruct)},
    {"cTSPersistResourceKeyFilterIgnoreDuplicates_IsKeyIncluded", 0x1e1ff0, 32, 0x5efb30b4,
     reinterpret_cast<void *>(&IgnoreDuplicatesIsKeyIncluded)},
};
REGISTER_HOOKS(kHooks);

} // namespace
