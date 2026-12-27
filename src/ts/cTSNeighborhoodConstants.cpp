#include "ts/cTSNeighborhoodConstants.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSConstantsSegment.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSFloatConstants.h"

#include <cstdint>
#include <cstring>
#include <new>

using namespace ts_neighborhood_constants;

cTSConstantsClient::~cTSConstantsClient() = default;

void cTSConstantsClient::Destruct()
{
    this->cTSConstantsClient::~cTSConstantsClient();
}

void *cTSConstantsClient::GetSegment()
{
    return TSGlobals()->GetObjectDefTable()->GetConstantsSegment();
}

uint16_t cTSConstantsClient::GetTableId()
{
    return mTableId;
}

uint8_t cTSConstantsClient::GetFlag()
{
    return mFlag;
}

void cTSConstantsClient::Load() {}

cTSNeighborhoodConstants::~cTSNeighborhoodConstants() = default;

void cTSNeighborhoodConstants::EnsureLoaded()
{
    if (mLoaded == 0) Load();
}

void cTSNeighborhoodConstants::Load()
{
    void *const segment = GetSegment();
    const uint16_t id = GetTableId();
    cTSFloatConstants constants;
    if (segment != nullptr) constants.Load(segment, id);

    // The values at +0x10..+0x18 are whole numbers (a float truncated), the three factors floats.
    mValues[0] = static_cast<int32_t>(constants.GetFloat("money for new family", 20000.0f, true));
    mValues[1] = static_cast<int32_t>(constants.GetFloat("money per sim for college households", 2000.0f, true));
    mValues[2] = static_cast<int32_t>(constants.GetFloat("minimum grade for college admission", 2.0f, true));
    mFloats[0] = constants.GetFloat("ResidentialLotInUniversity_AsRentalPropertyDepositFactor", 0.25f, true);
    mFloats[1] = constants.GetFloat("BusinessRankValue_RankMultiplier", 1.0f, true);
    mFloats[2] = constants.GetFloat("BusinessRankValue_EmployeeWageMultiplier", 1.0f, true);

    // The game globals the neighbourhood code reads (sims, lots and upkeep).
    NewFamilyStartHour() = static_cast<int32_t>(constants.GetFloat("new family start hour", 7.0f, true));
    PerfectFamilyFriendCount() = constants.GetFloat("perfect family friend count", 15.0f, true);
    LotSizeWeight() = constants.GetFloat("weight of lot size in overall score", 3.0f, true);
    LayoutHistoryFillValue() = static_cast<int32_t>(constants.GetFloat("fill value for layout history", 200.0f, true));
    YardScoreMultiplier() = constants.GetFloat("yard score multiplier", 0.33f, true);
    DirtyObjectUpkeepPenalty() = static_cast<int32_t>(constants.GetFloat("upkeep penalty per dirty object", 6.0f, true));
    BrokenObjectUpkeepPenalty() = static_cast<int32_t>(constants.GetFloat("upkeep penalty per broken object", 15.0f, true));

    auto *const singleton = static_cast<ifaces::SimServiceC *>(GetCachedSingletonC());
    singleton->SetPerfectFamilyFriendCount(PerfectFamilyFriendCount());
    singleton->SetDirtyObjectUpkeepPenalty(DirtyObjectUpkeepPenalty());
    singleton->SetBrokenObjectUpkeepPenalty(BrokenObjectUpkeepPenalty());

    if (constants.IsDirty() && segment != nullptr && static_cast<ifaces::cTSConstantsSegment *>(segment)->CanWrite())
        constants.Save(segment, id);
    mLoaded = 1;
}

cTSNeighborhoodConstants *cTSNeighborhoodConstants::DeletingDestructor(uint32_t flags)
{
    this->cTSNeighborhoodConstants::~cTSNeighborhoodConstants();
    if (flags & 1) ::operator delete(this, kObjectSize);
    return this;
}

bool cTSNeighborhoodConstants::GetFloat(uint32_t id, float *out)
{
    EnsureLoaded();
    if (id < 3 || id > 5) return false;
    // Copied as bits (the original moves them through movss, which changes no value).
    std::memcpy(out, &mFloats[id - 3], sizeof(*out));
    return true;
}

bool cTSNeighborhoodConstants::GetValue(uint32_t id, uint32_t *out)
{
    EnsureLoaded();
    if (id > 2) return false;
    std::memcpy(out, &mValues[id], sizeof(*out));
    return true;
}

void __fastcall cTSConstantsClientAdapters::Destruct(cTSConstantsClient *self, void *)
{
    self->cTSConstantsClient::Destruct();
}
void *__fastcall cTSConstantsClientAdapters::GetSegment(cTSConstantsClient *self, void *)
{
    return self->cTSConstantsClient::GetSegment();
}
void __fastcall cTSNeighborhoodConstantsAdapters::Load(cTSNeighborhoodConstants *self, void *)
{
    self->cTSNeighborhoodConstants::Load();
}
cTSNeighborhoodConstants *__fastcall cTSNeighborhoodConstantsAdapters::DeletingDestructor(
    cTSNeighborhoodConstants *self, void *, uint32_t flags)
{
    return self->cTSNeighborhoodConstants::DeletingDestructor(flags);
}
bool __fastcall cTSNeighborhoodConstantsAdapters::GetFloat(cTSNeighborhoodConstants *self, void *, uint32_t id, float *out)
{
    return self->cTSNeighborhoodConstants::GetFloat(id, out);
}
bool __fastcall cTSNeighborhoodConstantsAdapters::GetValue(cTSNeighborhoodConstants *self, void *, uint32_t id, uint32_t *out)
{
    return self->cTSNeighborhoodConstants::GetValue(id, out);
}
