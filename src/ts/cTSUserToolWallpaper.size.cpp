// The wallpaper tool (src/ts/cTSUserToolWallpaper.h). Built for size, as the original is.
#include "ts/cTSUserToolWallpaper.h"

#include "compgeom/CompGeom.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cIGZVariant.h"
#include "ts/BuildToolParts.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolFloorPatternLaying.h" // SameName
#include "ts/cTSUserToolUndoManager.h"
#include "ts/cTSUserToolUndoableWallpaper.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldCatalog.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallSection.h"

#include <map>

using floorlaying::SameName;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWallEdge;
using nTSWorld::cIWallGraph;
using nTSWorld::cIWallSection;
using nTSWorld::LayerVertex;
using nTSWorld::WorldName;
using worldstructure::WallSegment;

namespace {

constexpr uint32_t kFenceWallId = 0x12d;

// cIPartitionManager::GraphForKind
constexpr int32_t kWallGraph = 7;
constexpr int32_t kFenceGraph = 10;

constexpr const char *kNoPattern = "blank";

cIPartitionManager *Partitions() { return worldsvc::GetWorldDB()->GetPartitions(); }

uint32_t WallIdOf(cIPartitionManager *partitions, const WallSegment *wall, bool isFence)
{
    return isFence ? kFenceWallId : partitions->GetWallId(wall);
}

WorldName PatternOf(cIPartitionManager *partitions, const WallSegment *wall, bool isFence)
{
    return isFence ? partitions->GetFenceRecord(wall) : partitions->GetWallRecord(wall);
}

bool IsSamePlace(const LayerVertex &a, const LayerVertex &b)
{
    return a.level == b.level && nGZCompGeom::NearlyEqual(a.x, b.x) && nGZCompGeom::NearlyEqual(a.y, b.y);
}

LayerVertex PlaceOf(nTSWorld::cIWallVertex *vertex) { return *reinterpret_cast<const LayerVertex *>(vertex->Position()); }

WallSegment SegmentOf(cIWallEdge *edge) { return {PlaceOf(edge->Vertex()), PlaceOf(edge->DestVertex())}; }

} // namespace

// 0x692bd1
cTSUserToolWallpaper::cTSUserToolWallpaper() : mPattern{}, mHasWall(false), mIsPushing(false), mIsFence(false)
{
    cTSUserToolWallpaper::SetButtonMask(1);
}

// 0x692c30
cTSUserToolWallpaper::~cTSUserToolWallpaper() noexcept = default;

// 0x693071
cIGZUnknown *__cdecl cTSUserToolWallpaper::Create() { return new cTSUserToolWallpaper; }

// 0x6930ac
bool cTSUserToolWallpaper::Init(uint32_t a1)
{
    cTSUserToolBuyBuild::Init(a1);
    void *pattern = nullptr;
    reinterpret_cast<cIGZVariant *>(a1)->GetValVoidPtr(&pattern);
    mPattern.text = static_cast<const char *>(pattern);
    if (!mRecord) RenewRecord();
    return true;
}

// 0x69326b
bool cTSUserToolWallpaper::Shutdown()
{
    if (mRecord) {
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    return true;
}

// 0x693287
void cTSUserToolWallpaper::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case kCommandCoverWall: mMode = kCoverWall; break;
    case kCommandStripWall: mMode = kStripWall; break;
    case kCommandCoverRun: mMode = kCoverRun; break;
    case kCommandStripRun: mMode = kStripRun; break;
    }
    if (!mHasWall) return;
    mRecord->Commit();
    Lay();
}

// 0x69332c
void cTSUserToolWallpaper::UnidentifiedSlot12()
{
    if (mRecord && !mIsPushing) static_cast<cTSUserToolUndoableWallpaper *>(mRecord.Get())->RereadPatternsBefore();
}

// 0x6930a6
uint32_t cTSUserToolWallpaper::UnidentifiedSlot15() { return kClassId; }

// 0x692cac
void cTSUserToolWallpaper::OnActivateTool() { mSceneGraphWin->SetHoverPickIncludesWalls(true); }

// 0x693049
void cTSUserToolWallpaper::OnDeactivateTool()
{
    mSceneGraphWin->SetHoverPickIncludesWalls(false);
    TakeBack();
}

// 0x692c8e
void cTSUserToolWallpaper::UnidentifiedSlot50() { TakeBack(); }

void cTSUserToolWallpaper::TakeBack()
{
    if (mRecord) mRecord->Commit();
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
}

void cTSUserToolWallpaper::RenewRecord()
{
    void **const place = mRecord.AsPPVoid();
    cITSUserToolUndoable *made = nullptr;
    mUndoManager->CreateUndoable(cTSUserToolUndoableWallpaper::kClassId, &made);
    *place = static_cast<cTSUserToolUndoable *>(made);
}

int32_t cTSUserToolWallpaper::ChangeCount() const
{
    return static_cast<int32_t>(static_cast<const cTSUserToolUndoableWallpaper *>(mRecord.Get())->mChanges.size());
}

// ---- the mouse ----

// 0x693104
void cTSUserToolWallpaper::OnButtonEvent(uint32_t, const int32_t *pos)
{
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
    if (!mButtonDown) mRecord->Commit();

    uint32_t wallId = 0;
    mHasWall = PickWall(pos[0], pos[1], &mWall, &wallId);
    if (mAptSubLotToolsDisabled && mHasWall) {
        worldmath::TileQuadrant side;
        worldrect::SegmentToQuadrants(&side, &mWall.from.x);
        mHasWall = worldlot::TileRoomIsListed(&side, &mDisabledObjectIds);
    }
    if (mHasWall) mIsFence = wallId == kFenceWallId;
}

// 0x69324e
void cTSUserToolWallpaper::OnEventMove(const int32_t *)
{
    if (mHasWall && !mUnidentified4C) Lay();
}

// 0x693191
void cTSUserToolWallpaper::OnEventUp(const int32_t *pos)
{
    cTSUserToolBuyBuild::OnEventUp(pos);
    if (!mHasWall || !mRecord) return;
    if (ChangeCount() > 0) {
        if (UserToolBuyBuildHelpers::CanAfford(mRecord->GetTotalCost())) {
            mIsPushing = true;
            PushUndoable(mRecord.Get());
            mIsPushing = false;
            RenewRecord();
        } else {
            ShowErrorTooltip(false);
            mRecord->Commit();
        }
    }
    buildtools::PlaySoundKey(ts2_rva_10de634);
}

// ---- its steps ----

// 0x6932db
void cTSUserToolWallpaper::Lay()
{
    if (mMode == kCoverRun || mMode == kStripRun) LayRun(&mWall);
    else LayWall(&mWall);
    toolindicators::ShowCost(this, mRecord->GetTotalCost());
    toolindicators::ShowLength(this, static_cast<float>(ChangeCount()));
}

// 0x692cb7
void cTSUserToolWallpaper::LayWall(const WallSegment *wall)
{
    if (mMode == kStripWall) wallpaperlaying::StripWall(wall, mRecord.Get(), mIsFence, 0);
    else if (wallpaperlaying::CoverWall(&mPattern, wall, mRecord.Get(), mIsFence, 0)) OnLaid(wall);
}

// 0x692e80
void cTSUserToolWallpaper::LayRun(const WallSegment *wall)
{
    if (mMode == kStripRun) wallpaperlaying::StripRun(wall, mRecord.Get(), mIsFence, 0);
    else if (wallpaperlaying::CoverRun(&mPattern, wall, mRecord.Get(), mIsFence, 0)) OnLaid(wall);
}

void cTSUserToolWallpaper::OnLaid(const WallSegment *wall)
{
    if (IsSamePlace(mLastWall.from, wall->from) && IsSamePlace(mLastWall.to, wall->to)) return;
    buildtools::PlaySoundKey(ts2_rva_10de630);
    mLastWall = *wall;
}

namespace wallpaperlaying {

// 0x79c5de
WorldName *__cdecl DefaultPattern(WorldName *out, const WallSegment *wall, bool isFence)
{
    out->text = kNoPattern;
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    const uint32_t id = isFence ? kFenceWallId : Partitions()->GetWallId(wall);
    auto *product = static_cast<cITSProductWall *>(catalog->FindWallByKey(id));
    if (!product) product = static_cast<cITSProductHalfWall *>(catalog->FindHalfWallByKey(id));
    if (product) {
        if (const char *const name = product->GetDefaultPatternName()) out->text = name;
    }
    return out;
}

// 0x79c6ba
bool __cdecl CoverWall(const WorldName *pattern, const WallSegment *wall, cTSUserToolUndoable *record, bool isFence,
                       uint32_t)
{
    cIPartitionManager *const partitions = Partitions();
    const uint32_t id = WallIdOf(partitions, wall, isFence);
    const bool takesPattern = worldcatalog::IsKind0Or3(&id) && worldcatalog::UnidentifiedQueryA(&id);
    if (!takesPattern && !isFence) return false;
    if (SameName(*pattern, PatternOf(partitions, wall, isFence))) return false;
    static_cast<cTSUserToolUndoableWallpaper *>(record)->SetPattern(wall, pattern, isFence);
    return true;
}

// 0x79c76b
bool __cdecl CoverRun(const WorldName *pattern, const WallSegment *wall, cTSUserToolUndoable *record, bool isFence,
                      uint32_t unused)
{
    cIPartitionManager *const partitions = Partitions();
    const WorldName before = PatternOf(partitions, wall, isFence);
    cIWallGraph *const graph = partitions->GraphForKind(isFence ? kFenceGraph : kWallGraph);
    cIWallSection *const section = graph ? graph->FindWall(&wall->from.x) : nullptr;
    cIWallEdge *start = section ? section->EdgeAtC(0) : nullptr;
    if (!start) return false;
    // The edge that runs as the segment does has the side to cover.
    if (!IsSamePlace(PlaceOf(start->Vertex()), wall->from)) start = start->SymC();

    bool changed = false;
    // Covers the edge's side when it has the pattern the run is known by; the record leaves the world as it is, so the
    // sides done already still have it.
    const auto cover = [&](cIWallEdge *edge) {
        const WallSegment side = SegmentOf(edge);
        if (!SameName(PatternOf(partitions, &side, isFence), before)) return false;
        changed |= CoverWall(pattern, &side, record, isFence, unused);
        return true;
    };
    cIWallEdge *edge = start;
    do {
        if (!cover(edge)) break;
        edge = edge->RotOnextInvRotC();
    } while (edge != start);
    for (edge = start->SymOnextC(); edge != start; edge = edge->SymOnextC()) {
        if (!cover(edge)) break;
    }
    return changed;
}

// 0x79c660
bool __cdecl StripWall(const WallSegment *wall, cTSUserToolUndoable *record, bool isFence, uint32_t unused)
{
    WorldName pattern;
    return CoverWall(DefaultPattern(&pattern, wall, isFence), wall, record, isFence, unused);
}

// 0x79c68d
bool __cdecl StripRun(const WallSegment *wall, cTSUserToolUndoable *record, bool isFence, uint32_t unused)
{
    WorldName pattern;
    return CoverRun(DefaultPattern(&pattern, wall, isFence), wall, record, isFence, unused);
}

} // namespace wallpaperlaying
