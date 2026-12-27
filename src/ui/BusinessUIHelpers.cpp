// What the windows of a Sim's own business ask of businesses, employees and customers (src/ui/BusinessUIHelpers.h).
#include "ui/BusinessUIHelpers.h"

#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/SimTuning.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "simantics/BconTable.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/NeighborQueries.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/NeighborLookup.h"
#include "ui/UIQueries.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"

#include <algorithm>
#include <cmath>

namespace business_ui {
namespace {

// The tuning floats of a business's worth.
constexpr uint32_t kValuePerRank = 4;
constexpr uint32_t kValuePerWage = 5;

constexpr uint32_t kPriceLevelConstants = 0x158;

// Attributes of a neighbour, and person data of the person on the lot.
constexpr uint32_t kJobLevel = 0x39;
constexpr uint32_t kJobGuidLow = 0x59;
constexpr uint32_t kJobGuidHigh = 0x5a;
constexpr uint32_t kEmployer = 0xc3; // the number of the lot whose business the Sim works for
constexpr uint32_t kWage = 0xc4;

// A career's texts: a title and a description for each level, and then all of them again for women.
constexpr uint16_t kCareerTextTable = 0x93;
constexpr uint32_t kCareerConstants = 0x1019;
constexpr int32_t kCareerLevelCount = 0;

constexpr char kFairWageTree[] = "CT - Business - Get Fair Wage";

constexpr uint32_t kYesNoButtons = 3;

cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

uint32_t JobGuid(uint16_t high, uint16_t low) { return static_cast<uint32_t>(high) << 16 | low; }

uint32_t JobGuidOf(cITSNeighbor &neighbor)
{
    return JobGuid(neighbor.GetAttribute(kJobGuidHigh), neighbor.GetAttribute(kJobGuidLow));
}

// The tree's answer for a Sim, run on `object`; 0 when it does not run.
int32_t RunFairWageTree(cTSObject &object, uint16_t simId)
{
    uint16_t args[4] = {simId, 0, 0, 0};
    auto *const trees = As<ifaces::TreeOwner>(object.GetTreeOwner());
    if (!object.RunTreeByName(trees, object.GetObjectId(), kFairWageTree, args, 0, 0, 0)) return 0;
    return object.GetArgument(0);
}

bool IsOnLot(cITSNeighbor *neighbor)
{
    ifaces::cITSPerson *const person = PersonOfNeighbor(neighbor);
    return person && As<cTSObject>(person->GetSimObject())->IsAvailable();
}

} // namespace

// ---- the business ----------------------------------------------------------------------------------------------------

int32_t __cdecl ComputeBusinessValue(cITSBusinessInfo *business)
{
    if (!business) return 0;
    auto *const tuning = As<ifaces::SimServiceC>(GetCachedSingletonC())->GetTuning();
    float perRank = 1.0f;
    float perWage = 1.0f;
    tuning->GetFloat(kValuePerRank, &perRank);
    tuning->GetFloat(kValuePerWage, &perWage);

    const float rankValue = static_cast<float>(business->GetSummary()->mRank) * perRank;
    BusinessPersonIdVector employees;
    business->GetPairIds(&employees);
    float wages = 0.0f;
    for (const int16_t id : employees) {
        if (const BusinessPair *const employee = business->FindPair(id)) wages += static_cast<float>(employee->mFairWage);
    }
    return std::max(0, static_cast<int32_t>(wages * perWage + rankValue));
}

double __cdecl PriceLevelFactor(uint32_t level)
{
    if (!ts2_rva_10db010) {
        ts2_rva_10db010 = true;
        cRZAutoRefCount<cITSBehaviorConstants> constants;
        ResourceKey key{kResourceTypeBcon, kResourceGroupDefault, kPriceLevelConstants, 0};
        if (As<ifaces::SimServiceC>(GetCachedSingletonC())
                ->GetResource(&key, cITSBehaviorConstants::kIid, constants.AsPPVoid())) {
            for (uint32_t i = 0; i < kPriceLevels; ++i)
                ts2_rva_10dafd8[i] = constants->GetConstant(static_cast<int32_t>(i)) * 0.01 + 1.0;
        }
    }
    return level >= 1 && level <= kPriceLevels ? ts2_rva_10dafd8[level - 1] : 0.0;
}

int32_t __cdecl MarkupOfPriceLevel(uint32_t lotNumber, uint32_t level)
{
    const double wholesale = WholesaleFactor();
    float multiplier = 1.0f;
    cRZAutoRefCount<cITSBusinessInfo> business;
    const bool found = GetLotBusinessInfo(business.AsOut(), lotNumber);
    if (found && business)
        multiplier = business->GetSummaryMutable()->mWholesaleMultiplier;
    const double profit = PriceLevelFactor(level) * wholesale - multiplier;
    // DEVIATION(domain): the original rounds by adding 1.5 * 2^23 (0x54d19e), which is off for results from 2^22 on; no
    // price level gets there.
    return static_cast<int32_t>(std::lrint(static_cast<float>(profit / wholesale * 100.0)));
}

// ---- the people ------------------------------------------------------------------------------------------------------

bool __cdecl GetJobTitle(cITSNeighbor *neighbor, cIGZString *title)
{
    if (!neighbor) return false;
    if (auto *const person = As<cITSPerson>(PersonOfNeighbor(neighbor))) {
        const char *const text = person->GetLinkedText1();
        if (!text) return false;
        title->FromChar(text);
        return true;
    }

    const auto level = static_cast<int16_t>(neighbor->GetAttribute(kJobLevel));
    if (level == 0) return false;
    const uint32_t guid = JobGuidOf(*neighbor);
    if (guid == 0) return false;
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    if (!objects) return false;
    auto *const career = As<cTSObject>(objects->FindObjectWithGuid(guid));
    if (!career) return false;
    cITSObjectSelector *const definition = career->GetObjectInfo();
    if (!definition) return false;

    int32_t entry = level * 2;
    if (neighbor->IsGender1()) {
        cRZAutoRefCount<cITSBehaviorConstants> constants;
        if (career->GetTreeOwner()->GetConstants(kCareerConstants, cITSBehaviorConstants::kIid, constants.AsPPVoid()))
            entry += constants->GetConstant(kCareerLevelCount) * 2;
    }
    *title = *vacation_ui::TableText(kCareerTextTable, static_cast<uint16_t>(entry), definition->GetGroup()).AsInterface();
    return true;
}

int32_t __cdecl FairWageOfPerson(ifaces::cITSPerson *person)
{
    if (!person) return 0;
    auto *const sim = As<cTSObject>(person->GetSimObject());
    return RunFairWageTree(*sim, person->GetSimRow());
}

int32_t __cdecl FairWageOfNeighbor(cITSNeighbor *neighbor)
{
    if (ifaces::cITSPerson *const person = PersonOfNeighbor(neighbor)) return FairWageOfPerson(person);
    if (!neighbor) return 0;
    auto *const global = As<cTSObject>(FindGlobalSimulationObject());
    return global ? RunFairWageTree(*global, neighbor->GetId2()) : 0;
}

int32_t __cdecl WageOfNeighbor(cITSNeighbor *neighbor)
{
    if (ifaces::cITSPerson *const person = PersonOfNeighbor(neighbor)) return person->GetPersonData(kWage, 1);
    return neighbor ? neighbor->GetAttribute(kWage) : 0;
}

bool __cdecl HasJob(cITSNeighbor *neighbor)
{
    ifaces::cITSPerson *const person = PersonOfNeighbor(neighbor);
    if (!person && !neighbor) return false;
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    if (!objects) return false;
    const uint32_t guid = person ? JobGuid(person->GetPersonData(kJobGuidHigh, 1), person->GetPersonData(kJobGuidLow, 1))
                                 : JobGuidOf(*neighbor);
    if (guid != 0 && objects->FindObjectWithGuid(guid)) return true;
    return (person ? person->GetPersonData(kEmployer, 1) : neighbor->GetAttribute(kEmployer)) != 0;
}

bool __stdcall IsShownBefore(int16_t neighborId, int16_t otherId)
{
    cITSNeighbor *const neighbor = NeighborById(neighborId);
    cITSNeighbor *const other = NeighborById(otherId);
    // ORIGINAL-BUG: two that are alike come before each other, which is no order; the sort then turns some of them round.
    if (!neighbor || !other) return true;
    return IsOnLot(neighbor) || !IsOnLot(other);
}

// ---- the lot and its camera ------------------------------------------------------------------------------------------

int32_t __cdecl CurrentLotNumber()
{
    auto *const state = As<cITSGameStateController>(GetGameStateController());
    return state ? state->GetCurrentLotNumber() : 0;
}

void __cdecl GoToNeighbor(int32_t neighborId)
{
    if (ifaces::cITSPerson *const person = PersonOfNeighbor(NeighborById(neighborId))) MainToolbar()->FollowPerson(person);
}

void __cdecl ToggleFollowNeighbor(int32_t neighborId)
{
    ifaces::cITSPerson *const person = PersonOfNeighbor(NeighborById(neighborId));
    if (!person) return;
    cITSMainToolbar *const toolbar = MainToolbar();
    const uint32_t guid = As<cTSObject>(person->GetSimObject())->GetObjectInfo()->GetGUID();
    toolbar->SetFollowedPerson(person, guid != toolbar->GetFollowedObject());
}

uint32_t __cdecl AskYesOrNo(const cIGZString *text)
{
    cITSMainToolbar *const toolbar = MainToolbar();
    if (!toolbar) return 0;
    return toolbar->ShowDialog(text, toolbar->GetGameTitle()->AsInterface(), kYesNoButtons, 0, nullptr);
}

} // namespace business_ui
