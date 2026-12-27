// cTSNeighborhood: ImportFromContainer (the cITSDataContainer face's slot 5, 0x477d70), lane EG.
#include "ts/cTSNeighborhood.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "ifaces/ComFramework.h"
#include "ifaces/NeighborhoodImportSource.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSDataImportExportContext.h"
#include "ifaces/cITSInventory.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighborDataImportExportContext.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cTSBusinessInfo.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"

#include <unordered_map>
#include <vector>

namespace {
constexpr uint32_t kImportSourceInterface = 0x4e9c59c7; // what the container must answer (QueryInterface)
constexpr uint32_t kContainerEntryId = 0x656b8f0c;      // the container's slot 12 must hand out an object under this id
constexpr uint32_t kNeighborhoodInterface = 0x7aa51c46;
constexpr uint32_t kBusinessRecordType = 0x104f6a6e;
constexpr uint32_t kBusinessRecordInterface = 0x104f6a72;
constexpr uint32_t kPersistSystemIdA = 0x056b906e;
constexpr uint32_t kPersistSystemIdB = 0x9af5e924;
constexpr uint32_t kLotInventoryOwnerKind = 1;

// A counted pointer held by a local of the original: released when it goes out of scope.
struct Ref {
    void *object = nullptr;
    Ref() = default;
    Ref(const Ref &) = delete;
    Ref &operator=(const Ref &) = delete;
    ~Ref() noexcept(false) { if (object) As<cIGZUnknown>(object)->Release(); }
};

struct ResourceKey {
    uint32_t type, group, instance, zero;
};
// A business record's two kinds of per-person entries (0x60 and 8 bytes), keyed by a neighbour id.
struct BusinessEntry {
    uint32_t words[0x18];
};
struct BusinessPair {
    uint32_t words[2];
};
static_assert(sizeof(BusinessEntry) == 0x60 && sizeof(BusinessPair) == 8);

// The vectors the source, the records and the persist system fill: blocks of the game's allocator service.
using LotNumberVector = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
using PersonIdVector = std::vector<uint16_t, GZServiceAllocator<uint16_t>>;
using ResourceKeyVector = std::vector<ResourceKey, GZServiceAllocator<ResourceKey>>;

void *PersistSystem() { return CachedServiceGetter<ts2_rva_10faf6c, kPersistSystemIdA, kPersistSystemIdB>(); }
bool GetResource(void *persist, const ResourceKey *key, uint32_t iid, void **out)
{
    return As<ifaces::cITSPersistSystem>(persist)->GetResource(reinterpret_cast<const Key16 *>(key), iid, out, 0, 0) != 0;
}
// The id map of the import source (its slot 31): slot 32 renumbers a family or neighbour id; false when it has no new id.
bool MapId(void *idMap, int32_t id, uint32_t *out)
{
    return As<ifaces::cITSNeighborDataImportExportContext>(idMap)->MapId(static_cast<uint32_t>(id), out);
}

// Moves a business record's entries to their renumbered ids: Fill lists the ids, Get reads an entry, Remove drops it, Put
// makes the entry under the new id. The entries are gathered first (a std::unordered_map, so a renumbering that merges two ids
// keeps the later entry), then written in the map's order.
template <class Entry,
          void (ifaces::cTSBusinessInfo::*Fill)(void *),
          void *(ifaces::cTSBusinessInfo::*Get)(uint32_t),
          void (ifaces::cTSBusinessInfo::*Remove)(uint32_t),
          void *(ifaces::cTSBusinessInfo::*Put)(uint32_t)>
void RenumberEntries(ifaces::cTSBusinessInfo *record, void *idMap)
{
    PersonIdVector ids;
    (record->*Fill)(&ids);
    std::unordered_map<uint32_t, Entry> moved;
    for (uint16_t id : ids) {
        uint32_t mapped = 0;
        if (MapId(idMap, static_cast<int16_t>(id), &mapped)) {
            const Entry *entry = static_cast<const Entry *>((record->*Get)(id));
            moved[mapped] = *entry;
        }
        (record->*Remove)(id);
    }
    for (const auto &[id, entry] : moved) {
        const Entry copy = entry;
        *static_cast<Entry *>((record->*Put)(id)) = copy;
    }
}
} // namespace

bool cTSNeighborhood::Import(ifaces::cITSDataImportExportContext *context)
{
    void *container = context;
    bool imported = false;
    if (!container) return imported;
    Ref source;
    if (!As<cIGZUnknown>(container)->QueryInterface(kImportSourceInterface, &source.object))
        return imported;
    auto *const importSource = As<ifaces::NeighborhoodImportSource>(source.object);
    void *idMap = importSource->GetIdMap();
    Ref entry;
    if (!As<ifaces::cITSDataImportExportContext>(container)->QueryHeld(kContainerEntryId, &entry.object))
        return imported;
    void *persist = PersistSystem();
    const uint32_t sourceGroup = As<ifaces::cITSDataImportExportContext>(source.object)->GetGroup();
    const uint32_t group = GetGroup(); // through the persist face's vtable (slot 6)
    Ref other; // the source neighbourhood, loaded from its group
    const ResourceKey otherKey{cTSNeighborhood::kClassId, sourceGroup, 1, 0};
    if (!GetResource(persist, &otherKey, kNeighborhoodInterface, &other.object)) return imported;
    imported = true;
    std::vector<NeighborDataRef> records; // the renumbered business records, saved at the end
    LotNumberVector lots;
    importSource->GetLotIds(&lots);
    for (uint32_t lot : lots) {
        uint32_t newLotWord = static_cast<uint32_t>(-1);
        if (!importSource->MapLotId(lot, &newLotWord)) continue;
        const int32_t newLot = static_cast<int32_t>(newLotWord);
        // The lot's inventory: the source's tokens are added to this neighbourhood's inventory of the new lot (made when missing).
        ifaces::cITSInventory *sourceInventory = static_cast<cITSNeighborhood *>(other.object)->GetLotInventory(static_cast<int32_t>(lot));
        Ref inventory;
        inventory.object = GetLotInventory(newLot);
        if (inventory.object) As<cIGZUnknown>(inventory.object)->AddRef();
        if (!inventory.object) {
            cIGZCOM *framework = GZCOM();
            framework->GetClassObject(cTSNeighborhood::kHelperClass, cTSNeighborhood::kHelperInterface, &inventory.object);
            mMembers1[static_cast<int16_t>(newLot)].Assign(inventory.object);
            if (inventory.object) {
                As<ifaces::cITSInventory>(inventory.object)->SetOwner(kLotInventoryOwnerKind, static_cast<uint32_t>(newLot));
                As<ifaces::cITSInventory>(inventory.object)->SetOwnerGroup(group);
            }
        }
        auto *target = As<ifaces::cITSInventory>(inventory.object);
        target->ClearTokens(0);
        target->ClearEntries();
        void **token;
        void **tokensEnd;
        sourceInventory->TokensBegin(&token);
        sourceInventory->TokensEnd(&tokensEnd);
        for (; token != tokensEnd; ++token) target->AddToken(*token);
        sourceInventory->EntriesBegin(&token);
        sourceInventory->EntriesEnd(&tokensEnd);
        for (; token != tokensEnd; ++token) target->AddEntry(*token);
        // The lot's owning family gets its new id.
        if (void *lotInfo = GetLot(newLot)) {
            uint32_t family = 0;
            MapId(idMap, static_cast<int32_t>(As<ifaces::cITSLotInfo>(lotInfo)->GetOwnerFamily()), &family);
            As<ifaces::cITSLotInfo>(lotInfo)->SetOwnerFamily(family);
        }
        // The lot's business record: its people renumbered, its key moved to this group and the new lot number.
        const ResourceKey recordKey{kBusinessRecordType, sourceGroup, lot, 0};
        Ref record;
        if (GetResource(persist, &recordKey, kBusinessRecordInterface, &record.object)) {
            auto *const business = As<ifaces::cTSBusinessInfo>(record.object);
            RenumberEntries<BusinessEntry, &ifaces::cTSBusinessInfo::GetRecordIds, &ifaces::cTSBusinessInfo::FindRecord,
                            &ifaces::cTSBusinessInfo::RemoveRecord, &ifaces::cTSBusinessInfo::GetOrAddRecord>(business, idMap);
            RenumberEntries<BusinessPair, &ifaces::cTSBusinessInfo::GetPairIds, &ifaces::cTSBusinessInfo::FindPair,
                            &ifaces::cTSBusinessInfo::RemovePair, &ifaces::cTSBusinessInfo::GetOrAddPair>(business, idMap);
            auto *manager = As<ifaces::cITSPersistSystem>(persist)->GetResourceManager();
            manager->ForgetResource(const_cast<ResourceKey *>(&recordKey));
            ResourceKey newKey{kBusinessRecordType, group, static_cast<uint32_t>(newLot), 0};
            As<ifaces::cIGZPersistResource>(record.object)->SetKey(&newKey);
            records.emplace_back(record.object);
        }
    }
    // This group's old business records go, the imported ones are saved.
    ResourceKeyVector keys;
    auto *const persistSystem = As<ifaces::cITSPersistSystem>(persist);
    persistSystem->ListKeys(&keys, group, kBusinessRecordType);
    for (ResourceKey &key : keys) persistSystem->DeleteResource(&key);
    for (NeighborDataRef &record : records)
        persistSystem->SaveResource(As<ifaces::cIGZPersistResource>(record.Get()), nullptr);
    return imported;
}

// ---- adapters (the RVA hooks; src/hook/tables/cTSNeighborhood.cpp): next to the bodies they inline ----

using Adapters = cTSNeighborhoodAdapters;

bool __fastcall Adapters::Import(cITSDataContainer *face, void *, ifaces::cITSDataImportExportContext *context)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::Import(context);
}
