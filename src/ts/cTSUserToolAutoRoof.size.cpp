// The auto roof tool (src/ts/cTSUserToolAutoRoof.h). Built for size, as the original is.
#include "ts/cTSUserToolAutoRoof.h"

#include "game/owned.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters2.h" // GetCachedSingletonB, GetCachedSingletonC
#include "rz/cIGZVariant.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "ui/RoofTypes.h"
#include "ui/cTSMainToolbar.h"
#include "world/RoofGeometryHelpers.h"
#include "world/RoofHelpers.h"
#include "world/SnapState.h"
#include "world/WorldService.h"
#include "world/cWorldRoof.h"

TS2_OWNED_STATIC(int32_t, 10dd12c); // .bss: 0, the tooltip's style

using nTSWorld::cIWorldRoof;

namespace {

constexpr uint32_t kTooExpensiveText = 0x16; // of the strings the simulation system has

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cIWorldRoof *Roofs() { return static_cast<cIWorldRoof *>(worldsvc::GetWorldDB()->GetRoofs()); }

template <class Record> cRZAutoRefCount<Record> NewRecord(cITSUserToolUndoManager *manager)
{
    cRZAutoRefCount<Record> record;
    undorecords::Renew(record, manager);
    return record;
}

// The roofs with the walls that go and come with them.
struct RoofRecords {
    explicit RoofRecords(cITSUserToolUndoManager *manager)
        : roofs(NewRecord<cTSUserToolUndoableRoof>(manager)),
          removedWalls(NewRecord<cTSUserToolUndoableWall>(manager)),
          builtWalls(NewRecord<cTSUserToolUndoableWall>(manager))
    {
    }

    void MakeOne()
    {
        UserToolBuyBuildHelpers::AddPreChild(roofs.Get(), removedWalls.Get());
        UserToolBuyBuildHelpers::AddPostChild(roofs.Get(), builtWalls.Get());
    }
    void Shutdown()
    {
        roofs->Shutdown();
        removedWalls->Shutdown();
        builtWalls->Shutdown();
    }

    cRZAutoRefCount<cTSUserToolUndoableRoof> roofs;
    cRZAutoRefCount<cTSUserToolUndoableWall> removedWalls;
    cRZAutoRefCount<cTSUserToolUndoableWall> builtWalls;
};

bool RemoveRoofs(const std::vector<int32_t> &ids, RoofRecords &records, bool announced)
{
    const std::vector<int32_t> none;
    ObjectPlacement::SnapState report; // the tool does not say why
    return roofplacement::RemoveRoofs(&ids, &none, records.roofs.Get(), records.removedWalls.Get(),
                                      records.builtWalls.Get(), &report, announced);
}

} // namespace

// 0x6ab20c
cTSUserToolAutoRoof::cTSUserToolAutoRoof() = default;

// 0x6ab22b
cTSUserToolAutoRoof::~cTSUserToolAutoRoof() noexcept = default;

// 0x6ab701
cIGZUnknown *__cdecl cTSUserToolAutoRoof::Create() { return new cTSUserToolAutoRoof; }

// 0x6ab739
bool cTSUserToolAutoRoof::Init(uint32_t a1)
{
    cTSUserToolBuyBuild::Init(a1);
    if (!a1) return true;
    const uint32_t action = *reinterpret_cast<cIGZVariant *>(a1)->AsUint32Ref();
    const auto kind = static_cast<int32_t>(action >> 1);
    mPreviousView = Toolbar()->View();
    Toolbar()->SetView(kRoofView);
    if (action == kNoAction) return true;
    if (kind != 0) {
        PlaceRoofs(kind, (action & 1) != 0);
    } else {
        RemoveAllRoofs();
    }
    return true;
}

// 0x6aba62: the base's is not called, so that the scene window is kept until the destructor lets go of it.
bool cTSUserToolAutoRoof::Shutdown()
{
    if (Toolbar()->View() == kRoofView && mPreviousView != kRoofView) Toolbar()->SetView(mPreviousView);
    return true;
}

// 0x6ab733
uint32_t cTSUserToolAutoRoof::UnidentifiedSlot15() { return kClassId; }

// 0x6aba0d
void cTSUserToolAutoRoof::ShowTooExpensive()
{
    cRZAutoRefCount<cIGZString> text;
    auto *const system = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (system && system->GetSkillName(kTooExpensiveText, text.AsOut())) ShowTooltipAtCenter(text.Get(), ts2_rva_10dd12c);
}

std::vector<int32_t> cTSUserToolAutoRoof::RemovableRoofs()
{
    cIWorldRoof *const roofs = Roofs();
    nTSWorld::RoofIds all;
    roofs->GetAllRoofIds(&all);
    std::vector<int32_t> removable;
    for (const int32_t id : all) {
        if (!IsApartmentRoofType(roofs->GetRoof(id)->mUnidentified2c)) removable.push_back(id);
    }
    return removable;
}

// 0x6ab255
void cTSUserToolAutoRoof::PlaceRoofs(int32_t kind, bool keepsOldRoofs)
{
    const auto roofs = NewRecord<cTSUserToolUndoableRoof>(mUndoManager);
    // No wall is ever put on this one: it stands for the old roofs' removal.
    const auto removal = NewRecord<cTSUserToolUndoableWall>(mUndoManager);
    const auto builtWalls = NewRecord<cTSUserToolUndoableWall>(mUndoManager);
    RoofRecords old(mUndoManager);
    const auto floors = NewRecord<cTSUserToolUndoableFloorPattern>(mUndoManager);

    const auto levels = static_cast<uint32_t>(worldsvc::GetWorldDB()->GetMaxLevel());
    const bool isOldRemoved = !keepsOldRoofs && RemoveRoofs(RemovableRoofs(), old, true);
    if (isOldRemoved) {
        old.MakeOne();
        UserToolBuyBuildHelpers::AddPreChild(removal.Get(), old.roofs.Get());
    } else {
        old.Shutdown();
    }

    for (uint32_t level = 1; level <= levels; ++level) {
        roofgeometry::PlaceAutoRoof(static_cast<int32_t>(level), kind, roofs.Get(), removal.Get(), builtWalls.Get(),
                                    floors.Get());
    }
    const auto pushIfAffordable = [this](cTSUserToolUndoable *record) {
        if (UserToolBuyBuildHelpers::CanAfford(record->GetTotalCost())) {
            PushUndoable(record);
            return true;
        }
        ShowTooExpensive();
        record->Commit();
        record->Shutdown();
        return false;
    };
    const bool hasFloors = !floors->mChanges.empty();
    if (!hasFloors) floors->Shutdown();

    if (!roofs->mRoofs.empty()) {
        UserToolBuyBuildHelpers::AddPreChild(roofs.Get(), removal.Get());
        UserToolBuyBuildHelpers::AddPostChild(roofs.Get(), builtWalls.Get());
        if (hasFloors) UserToolBuyBuildHelpers::AddPostChild(roofs.Get(), floors.Get());
        if (pushIfAffordable(roofs.Get())) Roofs()->PostRefresh();
        return;
    }
    roofs->Shutdown();
    builtWalls->Shutdown();
    if (!isOldRemoved) removal->Shutdown();
    if (hasFloors) {
        if (isOldRemoved) UserToolBuyBuildHelpers::AddPreChild(floors.Get(), removal.Get());
        pushIfAffordable(floors.Get());
    } else if (isOldRemoved) {
        PushUndoable(removal.Get());
    }
}

// 0x6ab7b3
void cTSUserToolAutoRoof::RemoveAllRoofs()
{
    RoofRecords records(mUndoManager);
    const bool isRemoved = RemoveRoofs(RemovableRoofs(), records, false);
    if (!isRemoved || records.roofs->mRoofs.empty()) {
        records.Shutdown();
        return;
    }
    records.MakeOne();
    PushUndoable(records.roofs.Get());
    Roofs()->PostRefresh();
}
