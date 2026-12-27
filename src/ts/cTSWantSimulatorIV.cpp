// Lane IV: cTSWantSimulator's Init (slot 3, 0x4905e0), Shutdown (slot 4, 0x496720) and AddCategoryWant (slot 5, 0x486430).
#include "ts/cTSWantSimulator.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "sg/cTSSGSystemHelpers.h"

#include "app/AppInit.h" // GetOptionMask
#include "gz/cIGZUnknown.h"
#include "ifaces/cGZFramework.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "misc/UtilitiesC.h"   // MessageIdSet
#include "rz/MiscHelpersB.h"   // MessageIdSet
#include "rz/Singleton_20ddfb.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cTSBehaviorTree.h" // RefPtrVector
#include "ts/cITSCheatSystem.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSWantCheats.h"
#include "ts/cTSWantSimulatorTuningLoader.h"
#include "ts/cTSWantTreeManager.h"

#include <new>

namespace {

constexpr uint32_t kWantInstanceSize = 0x3c; // cTSWantInstance (pooled, 0x54e570)

// cTSProductObject's secondary face (+280, vtable 0xe924ec): slot 0 binds the selector, slot 1 returns it.
class cICatalogObjectEntry {
public:
    virtual void SetSelector(ifaces::cITSObjectSelector *selector) = 0; // slot 0 (0xc155d0)
    virtual ifaces::cITSObjectSelector *GetSelector() = 0;             // slot 1 (0x2b6337)
};

// Object-definition fields read by Init's aspiration-level scan.
constexpr uint32_t kAspirationKeyField = 0x2f;
constexpr uint32_t kAspirationEnabledField = 0x27;
constexpr uint32_t kPrimaryQualifyField = 0x45;
constexpr uint32_t kSecondaryQualifyFieldA = 0x28;
constexpr uint32_t kSecondaryQualifyFieldB = 0x5e;
constexpr uint32_t kAspirationLevelField = 0x12;

// Init's cheat commands are handed over uncounted (the registry counts them; nobody frees one the registry never took).
void AddCheatIfEnabled(nGZCommandParser::cICommand *cheat) { nTSSG::RegisterCheatIfTestingEnabled(cheat); }

void AddCheat(nGZCommandParser::cICommand *cheat)
{
    ScopedRef registry{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        As<ifaces::cGZFramework>(framework)->GetSystemService(cITSCheatSystem::kClsid, cITSCheatSystem::kIid,
                                                              &registry.mObject);
    if (registry.mObject) static_cast<cITSCheatSystem *>(registry.mObject)->AddCommand(cheat);
    registry.ReleaseObject();
}

// The aspiration-level scan's object-definition reads (slots 3 / 4 of what an entry's GetSelector then GetDefinition return).
int32_t Field(ifaces::cITSObjectDefinition *data, uint32_t id) { return data->GetField(id); }
bool Field(ifaces::cITSObjectDefinition *data, uint32_t id, int32_t *out) { return data->TryGetField(id, out); }

} // namespace

// 0x54e500 (22 B, __thiscall): zeroes kind, value and extra; leaves padding untouched.
__declspec(noinline) WantInstanceParam *WantInstanceParam::Construct()
{
    kind = 0;
    extra = 0;
    value = 0;
    return this;
}

// 0x4905e0 (slot 3): once. The option mask; a new want tree manager (definitions and trees) initialised; the tuning;
// the four cheats; the highest level of every object-definition entry per aspiration key; the message ids registered.
uint32_t cTSWantSimulator::Init()
{
    if (mInitialized) return 1; // the original leaves fs:[0]'s word in eax here; nothing reads it
    mInitialized = 1;
    mOptionMask = int32_t(appinit::GetOptionMask());
    {
        void *const manager = static_cast<cITSWantTreeManager *>(cTSWantTreeManager::Create());
        void *const old = mDefinitions.object;
        if (manager != old) {
            if (manager) static_cast<cIGZUnknown *>(manager)->AddRef();
            mDefinitions.object = manager;
            if (old) static_cast<cIGZUnknown *>(old)->Release();
        }
    }
    static_cast<cITSWantTreeManager *>(mDefinitions.object)->Init(); // no null test
    cTSWantSimulatorTuningLoader::LoadTuning(this);
    AddCheatIfEnabled(new cAspirationCheat);
    AddCheatIfEnabled(new cDumpWants);
    AddCheat(new cAspirationPointsCheat);
    AddCheat(new cAspirationLevelCheat);
    if (cITSGlobals *const globals = TSGlobals()) {
        if (auto *const table = reinterpret_cast<cITSCatalog *>(globals->GetCatalog())) {
            const int32_t count = int32_t(table->GetObjectCount());
            for (int32_t i = 0; i < count; ++i) {
                auto *const entry = static_cast<cICatalogObjectEntry *>(table->GetObjectAt(uint32_t(i)));
                if (!entry) continue;
                ifaces::cITSObjectSelector *const selector = entry->GetSelector();
                if (!selector) continue;
                auto *const data = static_cast<ifaces::cITSObjectDefinition *>(selector->GetDefinition());
                if (!data) continue;
                const int32_t key = Field(data, kAspirationKeyField);
                if (!key || !Field(data, kAspirationEnabledField)) continue;
                int32_t a = 0, b = 0, c = 0;
                const bool qualifies = (Field(data, kPrimaryQualifyField, &a) && a > 0) ||
                                       (Field(data, kSecondaryQualifyFieldA, &b) &&
                                        Field(data, kSecondaryQualifyFieldB, &c) && b > 0 && c > 0);
                if (!qualifies) continue;
                const int32_t level = Field(data, kAspirationLevelField);
                int32_t &highest = mMap84[key];
                if (highest < level) highest = level;
            }
        }
    }
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return uint32_t(uintptr_t(*reinterpret_cast<void *const *>(&mMessageIds))); // what the walk leaves in eax: the set's head
}

namespace {
// A counted member dropped as the original does: cleared first, then released. Returns Release's result.
uint32_t Drop(WantRef &ref)
{
    void *const old = ref.object;
    if (!old) return 0;
    ref.object = nullptr;
    return static_cast<cIGZUnknown *>(old)->Release();
}
} // namespace

// 0x496720 (slot 4): Init undone. The message ids unregistered, every per-sim table emptied, the tree manager shut down
// and dropped, the memory stores deleted, the category wants, level tables and the 0x7c map emptied, the counted members
// dropped. The original tail-calls the last Release (+0x20), so its result is that Release's when +0x20 was set.
uint32_t cTSWantSimulator::Shutdown()
{
    if (!mInitialized) return 0;
    mInitialized = 0;
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mLifetimeWants.clear();
    reinterpret_cast<RefPtrVector *>(&mDefaultWants)->Clear();
    mMap48.clear();
    mWants.clear();
    mFears.clear();
    mMap50.clear();
    mMap58.clear();
    if (mDefinitions.object) {
        static_cast<cITSWantTreeManager *>(mDefinitions.object)->Shutdown();
        Drop(mDefinitions);
    }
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
    mCategoryWants.clear();
    mLevelTables.clear();
    mMap7c.clear();
    Drop(mWantDefRecordObject);
    Drop(mWantObject);
    Drop(mInfluenceCurve);
    return Drop(mInverseInfluenceCurve);
}

// 0x486430 (slot 5): a want of `guid` (any sim, its parameter's kind the definition's object type) appended to the
// category's list, when the guid has a definition.
uint32_t cTSWantSimulator::AddCategoryWant(uint32_t category, uint32_t guid)
{
    cITSWantDefinition *const definition = GetWantDefinition(guid); // slot 23, through the vtable
    if (!definition) return 0;
    WantInstanceParam param;
    param.Construct();
    param.kind = definition->GetObjectType();
    void *want = nullptr;
    if (void *block = cTSWantInstanceAdapters::Allocate(kWantInstanceSize))
        want = cTSWantInstanceAdapters::ConstructParams(block, nullptr, -1, guid, &param, nullptr, nullptr);
    WantRefList &list = mCategoryWants[int32_t(category)];
    if (want) static_cast<cIGZUnknown *>(want)->AddRef();
    reinterpret_cast<ServiceRefVector *>(&list)->PushBack(want);
    if (want) static_cast<cIGZUnknown *>(want)->Release();
    return 0;
}
