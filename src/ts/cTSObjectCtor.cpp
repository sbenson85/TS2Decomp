// cTSObject constructor (0x52c4b0) and embedded cEdithObject subobject constructor (0x578b50).
// Field map and layout: src/ts/cTSObject.h.
#include "ts/cTSObject.h"

#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "simantics/ObjectTreeSim.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSStringSet.h"

#include <cstdint>
#include <cstring>
#include <new>

namespace {

constexpr uint32_t kPersistSystemServiceId = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;
constexpr uint32_t kSemiGlobalAttrStringTableId = 0x100;

constexpr uint32_t kDefFieldDefaultRoomWeight = 0x2d;
constexpr uint32_t kDefFieldOwnerAttrCount = 0x3a;
constexpr uint32_t kDefFieldObjectArrayCount = 0x3b;

constexpr int16_t kMinOwnerTable1Count = 8;
constexpr int32_t kMaxObjectArrays = 0x100;
constexpr uint32_t kInitialObjectArrayCapacity = 0x10;
constexpr int32_t kInitialObjectArrayCursor = -1;

constexpr uint16_t kDefaultChannelValue = 0xff;
constexpr uint16_t kNoRoutingOwner = 0xffff;

cITSPersistSystem *CachedPersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistSystemServiceId, kPersistSystemIid>();
}

} // namespace

// ---- 0x578b50: cEdithObject subobject constructor ----

cEdithObject *__fastcall cTSObject::ConstructTreeSim(cEdithObject *self, void * /*edx*/)
{
    return ::new (self) cTSObjectTreeSim();
}

// ---- 0x52c4b0: cTSObject constructor ----

cTSObject::cTSObject(cITSObjectSelector *selector, ObjectRegistry *registry)
    : cEdithObject(),
      mPlacementNesting(0),
      mInitialized(0),
      mStringSet(nullptr),
      mUnidentified194(0),
      mObjectArrays(),
      mObjectArrayCursors(),
      mInventoryCursor(nullptr),
      mObjectRegistry(registry),
      mAttachment(nullptr),
      mObjectId(0),
      mPosition{0, 0},
      mLevel(1),
      mAppliedOwnerId(-1),
      mDataWord56Snapshot(0),
      mCastsShadow(0),
      mBaseFootprint{nullptr, nullptr, nullptr, 1.0f, 1.0f, -1.0f, -1.0f},
      mFootprint{nullptr, nullptr, nullptr, 1.0f, 1.0f, -1.0f, -1.0f},
      mStandingHeight(0.0f),
      mPortalPointOffset(0.0f),
      mHeightOffset(0.0f),
      mExtentBottom(0.0f),
      mExtentTop(0.0f),
      mStateFlags(0),
      mSecondaryFlags(0),
      mDefinition(nullptr),
      mUnidentified23C(nullptr),
      mSelector(nullptr),
      mInteractionTable(nullptr),
      mSlots{},
      mRoutingSlots{},
      mModelSlots{},
      mTempsSaved(0),
      mObjectGroupId(0xffffffffu),
      mMaterialOverrides(),
      mWalkPending(1),
      mPlacementDirty(0),
      mRefreshingPlacement(0),
      mBaseFootprintBuilt(0),
      mOwnerData(0xffffffffu),
      mAppliedOwnerData(0xffffffffu),
      mResetPending(0),
      mLightingOverride(0),
      mLightingOverrideValue(0),
      mCompanionObjectId(0),
      mPlacementUpdated(1),
      mNamedEntries(),
      mNamedPairs(),
      mRoutingOwnerPair{kNoRoutingOwner, kNoRoutingOwner},
      mDataTables(nullptr),
      mAlarms(),
      mEffects(),
      mUnidentified2E8(0)
{
    selector->AddRef();
    mSelector = selector;

    auto *const relationships = new cTSRelationshipTable();
    relationships->AddRef();
    mAttachment = relationships;

    mSelector->AddLoadRef();

    ifaces::cITSObjectDefinition *const def = mSelector->GetDefinition();
    def->AddRef();
    mDefinition = def;

    mDataWord7Snapshot = static_cast<uint16_t>(mDefinition->GetWordField(kDefFieldDefaultRoomWeight));

    mOwnerTable1Count = static_cast<int16_t>(mDefinition->GetField(kDefFieldOwnerAttrCount));
    if (mOwnerTable1Count < kMinOwnerTable1Count) {
        mOwnerTable1Count = kMinOwnerTable1Count;
    }
    mOwnerTable1 = new uint16_t[static_cast<size_t>(mOwnerTable1Count)];

    mOwnerTable2Count = 0;
    if (selector->GetFileRef()) {
        const uint32_t key[4] = {
            cTSStringSet::kTypeSTR,
            selector->GetFileRef()->GetGroup(),
            kSemiGlobalAttrStringTableId,
            0,
        };
        cRZAutoRefCount<cITSStringSet> strings;
        if (static_cast<uint8_t>(
                CachedPersistSystem()->GetResource(key, cITSStringSet::kIid, strings.AsPPVoid(), 0, 0)) != 0) {
            mOwnerTable2Count = static_cast<int16_t>(strings->GetStringCount(0));
        }
    }
    mOwnerTable2 = new uint16_t[static_cast<size_t>(static_cast<int32_t>(mOwnerTable2Count))];

    int32_t arrayCount = mDefinition->GetField(kDefFieldObjectArrayCount);
    if (arrayCount > kMaxObjectArrays) {
        arrayCount = kMaxObjectArrays;
    }
    mObjectArrays.resize(static_cast<size_t>(arrayCount));
    const uint32_t initialCapacity = kInitialObjectArrayCapacity;
    for (int32_t i = 0; i < arrayCount; ++i) {
        ReallocateWordArrayExact(&mObjectArrays[static_cast<size_t>(i)], nullptr, &initialCapacity);
    }
    mObjectArrayCursors.resize(static_cast<size_t>(arrayCount));
    const int32_t initialCursor = kInitialObjectArrayCursor;
    FillWordRange(mObjectArrayCursors.data(), mObjectArrayCursors.data() + mObjectArrayCursors.size(), &initialCursor);

    std::memset(mData, 0, sizeof(mData));
    for (int32_t i = 0; i < mOwnerTable1Count; ++i) {
        mOwnerTable1[i] = 0;
    }
    for (int32_t i = 0; i < mOwnerTable2Count; ++i) {
        mOwnerTable2[i] = 0;
    }
    std::memset(mTemps, 0, sizeof(mTemps));
    std::memset(mInventoryEntry, 0, sizeof(mInventoryEntry));

    mData[0x39] = kDefaultChannelValue;
    mData[0x48] = kDefaultChannelValue;
    mData[0x49] = kDefaultChannelValue;
    mData[0x4a] = kDefaultChannelValue;
    mData[0x4b] = kDefaultChannelValue;
    mData[0x4f] = static_cast<uint16_t>(mOwnerTable2Count);

    GZCOM()->GetClassObject(cTSStringSet::kClassId, cITSStringSet::kIid, &mStringSet);
    GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, &mInventoryCursor);

    mSimulator = static_cast<ifaces::cTSSimulator *>(TSGlobals()->GetSimulator());
}

cTSObject *__fastcall cTSObject::Construct(cTSObject *self, void * /*edx*/, cITSObjectSelector *selector,
                                           ObjectRegistry *registry)
{
    return ::new (self) cTSObject(selector, registry);
}
