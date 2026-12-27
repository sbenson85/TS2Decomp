#include "ts/cTSPersistKeyFilters.h"

namespace ts {

bool SmallObjectKeyFilter::IsKeyIncluded(const uint32_t *key)
{
    constexpr uint32_t kStringSet = 0x53545223; // 'STR#'
    return key[0] == kStringSet;
}

bool LongTermObjectKeyFilter::IsKeyIncluded(const uint32_t *key)
{
    constexpr uint32_t kObjectDefinition = 0x4f424a44; // 'OBJD'
    constexpr uint32_t kModelMaterialEntry = 0x4c697e5a;
    constexpr uint32_t kBinSkin = 0xebcf3e27;
    constexpr uint32_t kObjectSelector = 0x5b12bf90; // cTSObjectSelector::kClassId
    // ORIGINAL-BUG (0x1f6b20): this is cITSSlotLoader's interface id. Slot resources have type 0xfba4da52
    // (cTSObjectSelector::kSlotType), so the filter leaves them out.
    constexpr uint32_t kSlotLoaderInterface = 0xfba4da51;
    switch (key[0]) {
    case kObjectDefinition:
    case kModelMaterialEntry:
    case kBinSkin:
    case kObjectSelector:
    case kSlotLoaderInterface:
        return true;
    default:
        return false;
    }
}

bool SimKeyFilter::IsKeyIncluded(const uint32_t *key)
{
    constexpr uint32_t kBehaviour = 0x42484156;          // 'BHAV'
    constexpr uint32_t kBehaviourConstants = 0x42434f4e; // 'BCON'
    constexpr uint32_t kBehaviourTable = 0x54544142;     // 'TTAB'
    return key[0] == kBehaviour || key[0] == kBehaviourConstants || key[0] == kBehaviourTable;
}

bool __fastcall PersistKeyFilterAdapters::SmallObjectIsKeyIncluded(SmallObjectKeyFilter *self, void *,
                                                                   const uint32_t *key)
{
    return self->SmallObjectKeyFilter::IsKeyIncluded(key);
}

bool __fastcall PersistKeyFilterAdapters::LongTermObjectIsKeyIncluded(LongTermObjectKeyFilter *self, void *,
                                                                      const uint32_t *key)
{
    return self->LongTermObjectKeyFilter::IsKeyIncluded(key);
}

bool __fastcall PersistKeyFilterAdapters::SimIsKeyIncluded(SimKeyFilter *self, void *, const uint32_t *key)
{
    return self->SimKeyFilter::IsKeyIncluded(key);
}

} // namespace ts
