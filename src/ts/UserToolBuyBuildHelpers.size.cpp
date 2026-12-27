// The buy and build tools' shared helpers (src/ts/UserToolBuyBuildHelpers.h). Built for size, as the original is.
#include "ts/UserToolBuyBuildHelpers.h"

#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "ifaces/TokenObjectInfo.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "simantics/SnapReport.h"
#include "ts/ObjectParts.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h" // the error sound's key
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"
#include "world/cWorldPool.h"

#include <algorithm>

using Object = ifaces::cTSObject;
using ObjectPlacement::SnapState;
using ObjectPlacement::Vec3;

namespace {

constexpr uint32_t kPlacementTypeAttribute = 0x3b;
constexpr uint32_t kToolShortcutTable = 0x6a9362f6;
constexpr int32_t kLowestBasement = -1;
constexpr uint32_t kPlaySoundEvent = 1;

// The placement types of an apartment building's own objects.
constexpr int32_t kFixtureTypes[] = {0x1a, 0x16, 0x51, 0x6b, 0x76, 9, 0x13, 0x68, 0x93, 0xa7, 0xca, 0xcb};
constexpr int32_t kSubLotFixtureType = 0x58;
// Objects of other types that are the building's too.
constexpr uint32_t kFixtureGuids[] = {0xb4c1cfc0, 0xd4fd644a, 0xb582692a};
constexpr uint32_t kSubLotFixtureGuids[] = {0x9231472b, 0x6cb01bd4, 0x8c91bb94, 0xefbf0da5};

// Where the tooltip of an error at `position` goes: at the water's surface over a pool, on the ground over a basement.
void RaiseToVisibleHeight(nTSWorld::cIWorldDB *world, Vec3 *position)
{
    nTSWorld::WorldPoint point;
    worldheights::WithLevelOfGround(&point, &position->x);
    if (!world->IsInWorldPoint(&point)) return;

    nTSWorld::WorldTile tile;
    worldmath::PositionToTileQuadrant(reinterpret_cast<worldmath::TileQuadrant *>(&tile), &point.x);
    const uint32_t foundation = world->GetDeckFoundation(&tile);
    if (worldcatalog::IsDeckFoundation(&foundation)) {
        position->z += static_cast<nTSWorld::cIWorldPool *>(world->GetPools())->DepthAt(&point.x);
    } else if (point.level < 0) {
        ++point.level;
        worldmath::WithGroundHeight(&position->x, &point.x);
    }
}

} // namespace

// 0x78d690
void UserToolBuyBuildHelpers::EnableToolShortcuts(cTSUserToolBase *self, bool on)
{
    if (self->mSceneGraphWin) self->mSceneGraphWin->SetAcceleratorTable(on ? kToolShortcutTable : 0);
}

// 0x78e54e
bool UserToolBuyBuildHelpers::HasPlacementType(Object *object, int32_t type)
{
    return object && static_cast<int16_t>(object->GetAttribute(kPlacementTypeAttribute)) == type;
}

// 0x78e695
uint32_t UserToolBuyBuildHelpers::ObjectGuid(Object *object)
{
    if (!object->ForwardsPrimitives()) return object->GetObjectInfo()->GetDataId();
    const objectparts::PartRef lead = objectparts::LeadPart(object);
    return lead->GetMainObject()->GetObjectInfo()->GetDataId();
}

// 0x78e3d4
bool UserToolBuyBuildHelpers::IsApartmentFixture(Object *object, bool subLot, bool)
{
    const auto hasType = [object](int32_t type) { return HasPlacementType(object, type); };
    const auto hasGuid = [object](uint32_t guid) { return ObjectGuid(object) == guid; };
    if (std::any_of(std::begin(kFixtureTypes), std::end(kFixtureTypes), hasType)) return true;
    if (subLot && hasType(kSubLotFixtureType)) return true;
    if (std::any_of(std::begin(kFixtureGuids), std::end(kFixtureGuids), hasGuid)) return true;
    return subLot && std::any_of(std::begin(kSubLotFixtureGuids), std::end(kSubLotFixtureGuids), hasGuid);
}

// 0x78e121
bool UserToolBuyBuildHelpers::CanAfford(int32_t cost)
{
    return cost <= 0 || cost <= static_cast<cITSSimulator *>(TSGlobals()->GetSimulator())->GetFamilyFunds();
}

// 0x78ea2b
bool UserToolBuyBuildHelpers::EnsureLevel(cTSUserToolBuyBuild *self, int32_t level)
{
    const int32_t minLevel = self->mWorldDB->GetMinLevel();
    const int32_t maxLevel = self->mWorldDB->GetMaxLevel();
    const int32_t newMin = std::min(level, minLevel);
    const int32_t newMax = std::max(std::min(std::max(level, maxLevel), worldlot::MinGradeOrDefault()), maxLevel);

    if (newMin == minLevel && newMax == maxLevel) return false;
    if (newMin < minLevel && newMin < kLowestBasement) return false;
    if (newMax > maxLevel && newMax > worldlot::MinGradeOrDefault()) return false;
    self->mWorldDB->SetLevels(newMin, newMax);
    return true;
}

// 0x78e94f
void UserToolBuyBuildHelpers::ShowSnapErrors(cTSUserToolBuyBuild *self, const SnapState *state, uint32_t)
{
    if (state->Reports().empty()) return;
    ShownPositions shown;
    const ObjectPlacement::SnapErrorReport worst = *state->Reports().begin();
    ShowSnapError(self, &worst, &shown);
    if (cIGZSndSys *const sound = GetCachedSoundSystem()) sound->PostEvent(kPlaySoundEvent, ts2_rva_10de540, 0, 0, 0);
}

// 0x78e817
void UserToolBuyBuildHelpers::ShowSnapError(cTSUserToolBuyBuild *self, const ObjectPlacement::SnapErrorReport *report,
                                            ShownPositions *shown)
{
    Vec3 position = report->Position();
    if (!shown->insert(position).second) return;

    // The message lookup is written over its own view of a report (simantics/SnapReport.h).
    auto *const lookup = reinterpret_cast<::SnapErrorReport *>(const_cast<ObjectPlacement::SnapErrorReport *>(report));
    cRZAutoRefCount<cIGZUnknown> message;
    if (!lookup->LookupMessage(message.AsPPVoid())) return;
    RaiseToVisibleHeight(self->mWorldDB, &position);
    if (!message) return;
    auto *const text = reinterpret_cast<const cIGZString *>(message.Get());
    self->ShowTooltipAt(text, &position.x, ts2_rva_10dec68, 0, nullptr, 0);
}

// 0x78edc0
void UserToolBuyBuildHelpers::AddPostChild(cTSUserToolUndoable *self, cITSUserToolUndoable *child)
{
    self->mPostChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(child));
}

// 0x78ee25
void UserToolBuyBuildHelpers::AddPreChild(cTSUserToolUndoable *self, cITSUserToolUndoable *child)
{
    self->mPreChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(child));
}

// 0x78ed5b
void UserToolBuyBuildHelpers::AddMidChild(cTSUserToolUndoable *self, cITSUserToolUndoable *child)
{
    self->mMidChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(child));
}

// ---- hook entry points ----

using Helpers = UserToolBuyBuildHelpers;
using Adapters = UserToolBuyBuildHelpersAdapters;

void __fastcall Adapters::EnableToolShortcuts(cTSUserToolBase *self, void *, bool on)
{
    Helpers::EnableToolShortcuts(self, on);
}
bool __fastcall Adapters::HasPlacementType(void *, void *, Object *object, int32_t type)
{
    return Helpers::HasPlacementType(object, type);
}
uint32_t __fastcall Adapters::ObjectGuid(void *, void *, Object *object) { return Helpers::ObjectGuid(object); }
bool __fastcall Adapters::IsApartmentFixture(void *, void *, Object *object, bool subLot, bool baseLot)
{
    return Helpers::IsApartmentFixture(object, subLot, baseLot);
}
bool __fastcall Adapters::CanAfford(void *, void *, int32_t cost) { return Helpers::CanAfford(cost); }
bool __fastcall Adapters::EnsureLevel(cTSUserToolBuyBuild *self, void *, int32_t level)
{
    return Helpers::EnsureLevel(self, level);
}
void __fastcall Adapters::ShowSnapErrors(cTSUserToolBuyBuild *self, void *, const SnapState *state, uint32_t flag)
{
    Helpers::ShowSnapErrors(self, state, flag);
}
void __fastcall Adapters::ShowSnapError(cTSUserToolBuyBuild *self, void *, const ObjectPlacement::SnapErrorReport *report,
                                        Helpers::ShownPositions *shown)
{
    Helpers::ShowSnapError(self, report, shown);
}
void __fastcall Adapters::AddPostChild(cTSUserToolUndoable *self, void *, cITSUserToolUndoable *child)
{
    Helpers::AddPostChild(self, child);
}
void __fastcall Adapters::AddPreChild(cTSUserToolUndoable *self, void *, cITSUserToolUndoable *child)
{
    Helpers::AddPreChild(self, child);
}
void __fastcall Adapters::AddMidChild(cTSUserToolUndoable *self, void *, cITSUserToolUndoable *child)
{
    Helpers::AddMidChild(self, child);
}
