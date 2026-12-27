// cTSWantSimulator, lane GG: the message handler (cIGZMessageTarget2 slot 3), the data container's Import (cITSDataContainer
// slot 5) and the small helpers they reach (WantMemoryStore::AdvanceToTick / CollectMemories, FindWantObject). Kept in
// its own file so lane GF's slot 52 and lane GA's class file stay separate.
#include "ts/cTSWantSimulator.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cITSDataImportExportContext.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSWantInstance.h"
#include "ifaces/cITSWantSimulator.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cGZAllocatorService.h"
#include "simantics/ServiceRefVector.h"

#include <new>

namespace wantsim_gg {

// Message ids the simulator registers for (the constructor's set).
constexpr uint32_t kMsgObjectDeleted = 0x82; // an object went away: drop +0x94 when it is that object
constexpr uint32_t kMsgSimDeleted = 0x9d;    // 0x9d / 0x9e: a sim left the neighbourhood (DeleteSim)
constexpr uint32_t kMsgSimRemoved = 0x9e;
constexpr uint32_t kMsgLotLoaded = 0xb3;     // the tick restarts; +0x90 / +0x94 are looked up again
constexpr uint32_t kMsgFlush = 0xb4;         // run every queued update (slot 55)
constexpr uint32_t kMsgLotUnloaded = 0xb5;   // everything per sim is dropped

constexpr uint32_t kSimMessageIid = 0x65297976;   // the message's typed face (QueryInterface on the message)
constexpr uint32_t kSimMappingIid = 0xdb5c0c2;    // the import context's sim-id mapping (QueryInterface on the context)
constexpr uint32_t kWantObjectGuid = 0x6d9e58f0;  // FindWantObject: the object kept at +0x94
constexpr uint32_t kWantDefRecordGuid = 0x8d92dd2e; // message 0xb3: the definition record whose object is kept in mWantDefRecordObject

// A counted interface pointer released on scope exit (Release is slot 2 of every counted interface).
class Held {
public:
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held() noexcept(false)
    {
        if (mObject) As<::cIGZUnknown>(mObject)->Release();
    }
    void *Get() const { return mObject; }
    void **Out() { return &mObject; }

private:
    void *mObject = nullptr;
};

// A counted member assigned as the original's smart pointer does: the new one counted, then the old one released.
void AssignCounted(void *&slot, void *value)
{
    void *const old = slot;
    if (value == old) return;
    if (value) As<::cIGZUnknown>(value)->AddRef();
    slot = value;
    if (old) As<::cIGZUnknown>(old)->Release();
}

// Drops a counted member: cleared first, then released.
void DropCounted(void *&slot)
{
    if (void *old = slot) {
        slot = nullptr;
        As<::cIGZUnknown>(old)->Release();
    }
}

// cITSNeighborDataImportExportContext (kSimMappingIid): slots 30 (CopyAll) and 32 (MapId).
class cISimIdMapping : public padslots::PadAfter<::cIGZUnknown, 27> {
public:
    virtual void CopyIds(ServiceBlockVector *ids) = 0;                 // slot 30
    virtual void UnidentifiedSlot31() = 0;                             // slot 31
    virtual bool MapId(uint32_t id, uint32_t *out) = 0;                // slot 32
};

// Slots 30/31 of cITSWantInstance take a full 32-bit dword in the original callers here (tested by ts_want_simulator_gg).
class cIWantInstanceWordSim : public padslots::PadAfter<::cIGZUnknown, 27> {
public:
    virtual void SetParamSimIdWord(uint32_t simId) = 0; // slot 30
    virtual void SetSimIdWord(uint32_t simId) = 0;      // slot 31
};

// cITSObjectSelector of the object that holds the want check trees (kWantDefRecordGuid; DoMessage 0x487dd0): slots 18
// (GetBehavior) and 27 (GetMaster).
class cIWantDefRecord : public padslots::PadAfter<::cIGZUnknown, 15> {
public:
    virtual void *GetObject() = 0;         // slot 18
    virtual void UnidentifiedSlot19() = 0; // slot 19
    virtual void UnidentifiedSlot20() = 0; // slot 20
    virtual void UnidentifiedSlot21() = 0; // slot 21
    virtual void UnidentifiedSlot22() = 0; // slot 22
    virtual void UnidentifiedSlot23() = 0; // slot 23
    virtual void UnidentifiedSlot24() = 0; // slot 24
    virtual void UnidentifiedSlot25() = 0; // slot 25
    virtual void UnidentifiedSlot26() = 0; // slot 26
    virtual void *GetMaster() = 0;    // slot 27
};

// cITSSimulator slots 14 (GetTickFlags) and 26 (IsPaused).
class cISimulatorClock : public padslots::PadAfter<::cIGZUnknown, 11> {
public:
    virtual uint8_t GetTickFlags() = 0; // slot 14
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual void UnidentifiedSlot17() = 0;
    virtual void UnidentifiedSlot18() = 0;
    virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0;
    virtual void UnidentifiedSlot21() = 0;
    virtual void UnidentifiedSlot22() = 0;
    virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0;
    virtual void UnidentifiedSlot25() = 0;
    virtual bool IsPaused() = 0; // slot 26
};

// A want's two sim references (its parameter's sim, slot 15 / 30, and its own sim, slot 11 / 31) moved through the
// import mapping; an id of 0 or one the mapping does not know stays. The new ids are passed on as whole dwords.
void RemapSims(void *want, cISimIdMapping *mapping)
{
    if (!want || !mapping) return;
    auto *const wantFace = As<ifaces::cITSWantInstance>(want);
    auto *const wantWord = As<cIWantInstanceWordSim>(want);
    const int16_t paramSim = wantFace->GetParamSimId();
    uint32_t mapped = 0;
    if (paramSim != 0 && mapping->MapId(uint32_t(int32_t(paramSim)), &mapped))
        wantWord->SetParamSimIdWord(mapped);
    const int16_t ownSim = wantFace->GetSimId();
    mapped = 0;
    if (ownSim != 0 && mapping->MapId(uint32_t(int32_t(ownSim)), &mapped))
        wantWord->SetSimIdWord(mapped);
}

} // namespace wantsim_gg

using namespace wantsim_gg;

// ---- WantMemoryStore (lane GG) ----

// 0x551320: the id counter moves on by the ticks since the last call (never back), and the tick is recorded.
int32_t WantMemoryStore::AdvanceToTick()
{
    const uint32_t now = TSGlobals()->GetWantFearService()->GetTick();
    const int32_t elapsed = int32_t(now - lastTick);
    lastTick = now;
    nextId += elapsed > 0 ? elapsed : 0;
    return nextId;
}

// 0x550d80: appends counted copies of the store's memories to `out`, guid by guid: all of them, or (all false) those
// not flagged for removal (slot 28).
void WantMemoryStore::CollectMemories(MemoryList *out, bool all)
{
    for (auto &entry : byGuid) {
        MemoryList &list = entry.second;
        for (MemoryNode *node = list.head->next; node != list.head; node = node->next) {
            ifaces::cITSWantInstance *memory = node->memory;
            if (all) {
                out->Append(memory);
            } else if (!memory->IsFlag10Set()) {
                memory->AddRef();
                out->Append(memory);
                memory->Release();
            }
        }
    }
}

// ---- cTSWantSimulator (lane GG) ----

// 0x48df40: the object of guid kWantObjectGuid, looked up in the object table when +0x94 is empty; when there is none,
// the game state controller's slot 19 is called.
void *cTSWantSimulator::FindWantObject()
{
    cITSGlobals *globals = TSGlobals();
    if (!mWantObject.object) {
        ifaces::GscObjectTable *table = globals->GetObjectTable();
        void *found = table->FindObjectWithGuid(kWantObjectGuid);
        AssignCounted(mWantObject.object, found);
        if (!mWantObject.object) globals->GetGameStateController()->IsBuildModeOnly();
    }
    return mWantObject.object;
}

// 0x487dd0 (cIGZMessageTarget2 slot 3): the sim and lot messages. True for every message with the typed face.
bool cTSWantSimulator::DoMessage(void *message)
{
    if (!message) return false;
    Held typed;
    if (!As<::cIGZUnknown>(message)->QueryInterface(kSimMessageIid, typed.Out())) return false;
    auto *const m = static_cast<ifaces::cIGZMessage2Standard *>(typed.Get());
    switch (m->GetType()) {
    case kMsgObjectDeleted:
        if (m->HasData1()) {
            const uint16_t id = static_cast<uint16_t>(m->GetData1());
            if (mWantObject.object && As<ifaces::cTSObject>(mWantObject.object)->GetObjectId() == id)
                DropCounted(mWantObject.object);
        }
        break;
    case kMsgSimDeleted:
    case kMsgSimRemoved:
        if (m->HasData1()) DeleteSim(static_cast<int16_t>(m->GetData1()));
        break;
    case kMsgLotLoaded: {
        mTick = 0;
        for (auto &entry : mMemoryStores) entry.second->AdvanceToTick();
        ifaces::GscObjectDefTable *defs = TSGlobals()->GetObjectDefTable();
        if (auto *record = static_cast<cIWantDefRecord *>(defs->FindRecord(kWantDefRecordGuid))) {
            if (record->GetMaster()) record = static_cast<cIWantDefRecord *>(record->GetMaster());
            AssignCounted(mWantDefRecordObject.object, record->GetObject());
        }
        FindWantObject();
        break;
    }
    case kMsgFlush:
        FlushUpdates();
        break;
    case kMsgLotUnloaded:
        DropCounted(mWantDefRecordObject.object);
        DropCounted(mWantObject.object);
        mLifetimeWants.clear();
        mMap48.clear();
        mWants.clear();
        mFears.clear();
        mMap50.clear();
        mMap58.clear();
        for (auto &entry : mMemoryStores) {
            WantMemoryStore *const store = entry.second;
            if (mCurrentStore == store) mCurrentStore = nullptr;
            // ORIGINAL-BUG (unreachable: the table never holds null): Clear runs before the null test.
            store->Clear();
            if (store) {
                store->Destruct();
                ::operator delete(store, sizeof(WantMemoryStore));
            }
        }
        mMemoryStores.clear();
        break;
    default:
        break;
    }
    return true;
}

// 0x492fd0 (cITSDataContainer slot 5): an imported household's sims get their records read under the context's group
// and every sim reference in their memories, wants, fears and lifetime want moved through the context's id mapping.
// True once the context has the mapping and a segment.
bool cTSWantSimulator::Import(ifaces::cITSDataImportExportContext *context)
{
    bool result = false;
    Held mappingHeld;
    if (context && context->QueryInterface(kSimMappingIid, mappingHeld.Out())) {
        Held segment;
        if (context->QueryHeld(kSegmentIid, segment.Out())) {
            result = true;
            auto *const mapping = static_cast<cISimIdMapping *>(mappingHeld.Get());
            ServiceBlockVector ids{};
            mapping->CopyIds(&ids);
            for (const uint32_t *it = static_cast<const uint32_t *>(ids.mFirst); it != ids.mLast; ++it) {
                const uint32_t oldId = *it;
                uint32_t simWord = 0;
                if (!mapping->MapId(oldId, &simWord)) continue;
                WantResourceKey key{kMemoriesRecordType, context->GetGroup(), oldId, 0};
                const int16_t simId = int16_t(simWord);
                if (!ReadSimRecord(simId, &key)) continue;
                if (WantMemoryStore *store = GetMemoryStore(simId)) {
                    MemoryList memories;
                    store->CollectMemories(&memories, true);
                    for (MemoryNode *node = memories.head->next; node != memories.head; node = node->next)
                        RemapSims(node->memory, mapping);
                }
                const WantRefList &wants = mWants[simId];
                for (void **want = wants.mFirst; want != wants.mLast; ++want) RemapSims(*want, mapping);
                const WantRefList &fears = mFears[simId];
                for (void **fear = fears.mFirst; fear != fears.mLast; ++fear) RemapSims(*fear, mapping);
                RemapSims(mLifetimeWants[simId].object, mapping);
            }
            ids.FreeBlock();
        }
    }
    return result;
}

// ---- the tick and the memory ids (lane GG) ----

// 0x5516a0: the ids restart at `id`, counted from the current tick.
void WantMemoryStore::RestartIds(int32_t id)
{
    const uint32_t now = TSGlobals()->GetWantFearService()->GetTick();
    nextId = id;
    lastTick = now;
}

// 0x551350
void WantMemoryStore::AddToIds(int32_t amount) { nextId += amount; }

// 0x494a00: the tick goes back to 0 with every store caught up to it (and, when asked, to the old tick first).
void cTSWantSimulator::RestartTick(bool advanceFirst)
{
    if (advanceFirst)
        for (auto &entry : mMemoryStores) entry.second->AdvanceToTick();
    mTick = 0;
    for (auto &entry : mMemoryStores) entry.second->AdvanceToTick();
}

namespace wantsim_gg {
constexpr int32_t kMaxTick = 0x3fffffff; // past it the tick restarts (RestartTick)
constexpr int32_t kTicksPerUpdate = 2;
constexpr uint32_t kUpdateBudgetMs = 5;  // RunUpdate's time per Update
constexpr uint8_t kClockRunning = 2;     // the clock's slot 14 flag that lets the tick move
} // namespace wantsim_gg

// 0x491e00 (slot 38): moves the tick on while the game clock runs, then gives RunUpdate 5 ms. Byte 0x111 guards
// against re-entry.
void cTSWantSimulator::Update()
{
    if (mUpdating) return;
    mUpdating = 1;
    cITSGlobals *app = TSGlobals();
    // ORIGINAL-BUG (unreachable: TSGlobals makes the object when there is none): no app leaves the guard set.
    if (!app) return;
    if (auto *clock = static_cast<cISimulatorClock *>(app->GetSimulator())) {
        if (!clock->IsPaused() && (clock->GetTickFlags() & kClockRunning)) {
            mTick += kTicksPerUpdate;
            if (int32_t(mTick) > kMaxTick) RestartTick(true);
        }
    }
    RunUpdate(kUpdateBudgetMs, 0);
    mUpdating = 0;
}

// 0x496660 (slot 47): the sim's memory ids restart at `nextId`. A sim with no live person and no store is restored first.
void cTSWantSimulator::SetMemoryIds(uint32_t simWord, int32_t nextId)
{
    const int16_t simId = int16_t(simWord);
    const WantSimContext context(simId);
    if (!context.person && mMemoryStores.find(simId) == mMemoryStores.end()) RestoreSimWants(simWord);
    GetMemoryStore(simId)->RestartIds(nextId);
}

// 0x490520 (slot 48): the same, adding `amount` to the sim's next memory id.
void cTSWantSimulator::AddMemoryIds(uint32_t simWord, int32_t amount)
{
    const int16_t simId = int16_t(simWord);
    const WantSimContext context(simId);
    if (!context.person && mMemoryStores.find(simId) == mMemoryStores.end()) RestoreSimWants(simWord);
    GetMemoryStore(simId)->AddToIds(amount);
}

// ---- adapters (lane GG) ----

using GGAdapters = cTSWantSimulatorAdapters;

void *__fastcall GGAdapters::FindWantObject(cTSWantSimulator *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSWantSimulator::FindWantObject();
}
