// cTSUIBridgeRelationshipInfo (src/ui/cTSUIBridgeRelationshipInfo.h).
#include "ui/cTSUIBridgeRelationshipInfo.h"

#include "game/vtable.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSRelationshipTable.h"

#pragma comment(linker, "/alternatename:_cTSUIBridgeRelationshipInfo_Constructor=??0cTSUIBridgeRelationshipInfo@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIBridgeRelationshipInfo_Destructor=??1cTSUIBridgeRelationshipInfo@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIBridgeRelationshipInfo_vftable=??_7cTSUIBridgeRelationshipInfo@@6B@")

namespace {

// Neighbour attributes.
constexpr int32_t kSpeciesAttribute = 0xba;
constexpr int32_t kGhostFlagsAttribute = 0x44;

constexpr int16_t kHouseholdQuery = 1; // of cITSNeighborManager::QueryNeighbor

constexpr int32_t kUnmarkedLifetimeScore = 4; // the score is marked beyond this, either way

} // namespace

cTSUIBridgeRelationshipInfo::cTSUIBridgeRelationshipInfo() {}

cTSUIBridgeRelationshipInfo::~cTSUIBridgeRelationshipInfo() noexcept {}

bool cTSUIBridgeRelationshipInfo::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != 1 && (riid != cITSUIBridgeRelationshipInfo::kIid || !ppv)) return false;
    *ppv = static_cast<cITSUIBridgeRelationshipInfo *>(this);
    AddRef();
    return true;
}

uint32_t cTSUIBridgeRelationshipInfo::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cTSUIBridgeRelationshipInfo::Reset()
{
    mPersonDataId = 0;
    mDailyScore = 0;
    mLifetimeScore = 0;
    mLevel1 = 0;
    mLevel0 = 0;
    mValueRatioA = 0.0f;
    mValueRatioB = 0.0f;
    mFlags = 0;
    mSpecies = kNoSpecies;
    mFlags2 = 0;
    mIsFamily = false;
    mIsInHousehold = false;
    mIsLifetimeScoreMarked = false;
    mIsAcquaintance = true;
    mIsGhost = false;
    mIsGender1 = false;
    return true;
}

bool cTSUIBridgeRelationshipInfo::Load(cITSNeighbor *neighbor, cITSNeighbor *other)
{
    Reset();
    if (!neighbor || !other) return false;
    auto *const table = static_cast<cITSRelationshipTable *>(neighbor->GetRelationshipTable());
    if (!table) return false;
    const uint16_t id = other->GetId();
    const int32_t owner = static_cast<int16_t>(id); // the table's key: the neighbour id, signed
    if (table->GetValueCount(owner) == 0) return true;

    mIsGender1 = other->IsGender1() != 0;
    mSpecies = static_cast<int16_t>(other->GetAttribute(kSpeciesAttribute));
    mPersonDataId = other->GetPersonDataId();
    mDailyScore = table->GetValue(owner, kDailyValue);
    mLifetimeScore = table->GetValue(owner, kLifetimeValue);
    mValueRatioA = 0.0f;
    neighbor->GetValueRatioA(id, &mValueRatioA);
    mValueRatioB = 0.0f;
    neighbor->GetValueRatioB(id, &mValueRatioB);

    auto *const personData = static_cast<cITSObjectSelector *>(other->GetPersonData());
    personData->CopyCatalogName(&mFirstName);
    personData->CopyCatalogDescription(&mDescription);
    other->BuildDisplayName(&mDisplayName);

    mFlags = table->GetValue(owner, kFlagsValue);
    mFlags2 = table->GetValue(owner, kFlags2Value);
    mIsFamily = table->GetValue(owner, kFamilyValue) != 0;
    mIsGhost = (other->GetAttribute(kGhostFlagsAttribute) & 1) != 0;
    mIsAcquaintance = true;
    mIsLifetimeScoreMarked = mLifetimeScore > kUnmarkedLifetimeScore || mLifetimeScore < -kUnmarkedLifetimeScore;
    cITSGlobals *const globals = TSGlobals();
    ifaces::cITSNeighborManager *const neighbors = globals ? globals->GetNeighborManager() : nullptr;
    if (neighbors) {
        mIsInHousehold =
            static_cast<int16_t>(neighbors->QueryNeighbor(other->GetId(), kHouseholdQuery, nullptr)) == 1;
    }
    mLevel1 = neighbor->GetRelationshipLevel(other, 1);
    mLevel0 = neighbor->GetRelationshipLevel(other, 0);
    if (mLevel1 == 0) mLevel0 = 0;
    return true;
}

using Adapters = cTSUIBridgeRelationshipInfoAdapters;
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
uint32_t __fastcall Adapters::Release(Self *self) { return self->Self::Release(); }
cTSUIBridgeRelationshipInfo *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSUIBridgeRelationshipInfo::~cTSUIBridgeRelationshipInfo();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
