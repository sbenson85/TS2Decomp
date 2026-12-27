// cTSPerson, slice 10a (lane 261221ad): the autonomy bias regions a person's inventory tokens stand for (0x5224d0), read
// back by cITSPerson slot 78 GetInteractionFactor (src/ts/cTSPersonSlice11.cpp).
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"

#include "game/owned.h"
#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cstdint>

TS2_OWNED_STATIC(uint32_t, 1014408); // feature bits; bit 2 gates the autonomy bias (as in cTSPersonSlice11.cpp)

namespace {

constexpr uint32_t kAutonomyBiasFeatureBit = 4;

// The tokens that make a region: how this person feels about another Sim (named by neighbour id) and how strongly.
constexpr uint32_t kFuriousToken = 0xcf505ab0;    // properties: Sim, (not read here), strength
constexpr uint32_t kGroupToken = 0xef5079e1;      // properties: strength, Sim
constexpr uint32_t kAttractionToken = 0x2f4d6811; // properties: strength, Sim

constexpr uint32_t kFuriousRegionFlag = 1; // AutonomyBiasRegion::mFlags bit 0
constexpr float kMinInnerRadius = 1.0f;
constexpr float kPercent = 100.0f;

int16_t PropertyCount(cITSInventoryToken *token) { return static_cast<int16_t>(token->GetPropertyCount()); }

// How far a region reaches: full strength up to `falloffStart` tiles (one at least), nothing past `falloffEnd`.
void SetReach(AutonomyBiasRegion *region, float falloffStart, float falloffEnd)
{
    region->mInnerRadius = std::max(kMinInnerRadius, falloffStart);
    region->mOuterRadius = std::max(falloffStart, falloffEnd);
}

// Puts the region where the Sim with this neighbour id stands. False when the Sim is not on the lot or not available.
bool PlaceAtSim(AutonomyBiasRegion *region, int16_t simRow, ifaces::cITSNeighborManager *neighbors,
                ifaces::GscObjectTable *objects)
{
    ifaces::cITSNeighbor *const neighbor = neighbors->GetNeighbor(simRow, true);
    if (!neighbor) return false;
    auto *const person =
        static_cast<ifaces::cITSPerson *>(objects->FindObjectByHandle(neighbor->GetPersonDataId()));
    if (!person || !person->GetSimObject()->IsAvailable()) return false;

    nTSWorld::WorldPoint position;
    person->GetSimObject()->GetDefinitionKey(&position);
    region->mX = position.x;
    region->mY = position.y;
    region->mLevel = position.level;
    region->mRoomId = static_cast<int16_t>(person->GetSimObject()->GetOwnerId());
    return true;
}

} // namespace

// 0x5224d0
void cTSPerson::RebuildAutonomyBiasRegions(cITSInventory *inventory)
{
    std::vector<AutonomyBiasRegion> &regions = mITS.mAutonomyBiasRegions;
    regions.clear();
    if (ts2_rva_10dac4c != 0 || (ts2_rva_1014408 & kAutonomyBiasFeatureBit) == 0) return;
    if (!IsAvailable() || !inventory) return;

    ifaces::cITSNeighborManager *const neighbors = mContext->GetNeighborManager();
    ifaces::GscObjectTable *const objects = mContext->GetObjectTable();
    const auto isFuriousAt = [this](int16_t simRow) { return mITS.mFuriousSimRows.count(simRow) != 0; };
    const auto isSelf = [this](int16_t simRow) {
        return simRow == static_cast<int16_t>(As<ifaces::cITSPerson>(&mITS)->GetSimRow());
    };

    for (cITSInventory::Iterator it = inventory->TokensBegin(); it != inventory->TokensEnd(); ++it) {
        cITSInventoryToken *const token = it->Get();
        AutonomyBiasRegion region{};
        if (token->GetGuid() == kFuriousToken) {
            if (PropertyCount(token) < 3) continue;
            const int16_t simRow = *token->PropertyAt(0);
            const int32_t strength = *token->PropertyAt(2);
            if (!PlaceAtSim(&region, simRow, neighbors, objects)) continue;
            region.mWeight = static_cast<float>(-strength) * ts2_rva_1014568 / kPercent;
            SetReach(&region, ts2_rva_101453c, ts2_rva_1014540);
            region.mFlags = kFuriousRegionFlag;
        } else if (token->GetGuid() == kGroupToken) {
            if (PropertyCount(token) < 2) continue;
            const int32_t strength = *token->PropertyAt(0);
            const int16_t simRow = *token->PropertyAt(1);
            if (isSelf(simRow) || simRow != mITS.mGroupLeaderSimRow || isFuriousAt(simRow)) continue;
            if (!PlaceAtSim(&region, simRow, neighbors, objects)) continue;
            region.mWeight = static_cast<float>(strength) * ts2_rva_101456c / kPercent;
            SetReach(&region, ts2_rva_1014544, ts2_rva_1014548);
        } else if (token->GetGuid() == kAttractionToken) {
            if (PropertyCount(token) < 2) continue;
            const int32_t strength = *token->PropertyAt(0);
            const int16_t simRow = *token->PropertyAt(1);
            if (isSelf(simRow) || isFuriousAt(simRow)) continue;
            if (!PlaceAtSim(&region, simRow, neighbors, objects)) continue;
            region.mWeight = static_cast<float>(strength) * ts2_rva_1014570 / kPercent;
            SetReach(&region, ts2_rva_101454c, ts2_rva_1014550);
        } else {
            continue;
        }
        regions.push_back(region);
    }
}
