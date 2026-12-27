// The tool that levels the floor (src/ts/cTSUserToolFloorLevel.h). Built for size, as the original is.
#include "ts/cTSUserToolFloorLevel.h"

#include "sg/SgSystemService.h"
#include "sg/cFloor.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrain.h"
#include "simantics/SimGeometry.h"
#include "ts/BuildToolParts.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"

#include <algorithm>

using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;
using worlditer::TileCoord;
using Tile = cTSUserToolFloorLevel::Tile;

namespace {

constexpr int8_t kWholeTile = 0xf;

constexpr const char *kCursorEffect = "levelToolActive";
constexpr const char *kPostEffect = "AnchorPost";
constexpr const char *kMayLevelFloor = "tileShaderMayLevel";
constexpr const char *kMayNotLevelFloor = "tileShaderMayNotLevel";

nTSSG::cITSSGSystem *SceneSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }
nTSSG::cIFloorManager *FloorManager() { return static_cast<nTSSG::cIFloorManager *>(SceneSystem()->GetFloorManager()); }

WorldTile WholeTile(const Tile &tile) { return {tile.x, tile.y, tile.level, kWholeTile}; }

bool IsSameTile(const Tile &a, const Tile &b) { return a.x == b.x && a.y == b.y && a.level == b.level; }

Tile TileAt(const GroundCursorPos *pos)
{
    Tile tile;
    worldmath::PositionToTile(&tile.x, &pos->x);
    return tile;
}

GroundCursorPos CentreOf(const Tile &tile)
{
    GroundCursorPos centre;
    simgeom::TileCentre(&centre.x, &tile.x);
    return centre;
}

// The tile is drawn with the floor pattern; on the ground the grass goes with it.
void ShowPattern(const Tile &tile, const char *pattern)
{
    const WorldTile whole = WholeTile(tile);
    const auto rotation = static_cast<uint16_t>(worldsvc::GetWorldDB()->GetFloorRotation(&whole));
    FloorManager()->GetFloor(tile.level)->SetFloor(pattern, &whole, rotation, true);
    if (tile.level == 0) static_cast<nTSSG::cITerrain *>(SceneSystem()->GetTerrain())->ClearTileTriangles(&whole);
}

} // namespace

// 0x68e340
cTSUserToolFloorLevel::cTSUserToolFloorLevel()
    : mPostEffect(nullptr), mStart{-1, -1, -1}, mCurrent{-1, -1, -1}, mPricePerLevel(0)
{
}

// 0x68e394
cTSUserToolFloorLevel::~cTSUserToolFloorLevel() noexcept
{
    if (!mPostEffect) return;
    if (mPostEffect->IsEffectRunning()) mPostEffect->StopEffect(0);
    mPostEffect->Release();
}

// 0x68e530
cIGZUnknown *__cdecl cTSUserToolFloorLevel::Create() { return new cTSUserToolFloorLevel; }

// 0x68e565
uint32_t cTSUserToolFloorLevel::UnidentifiedSlot15() { return kClassId; }

bool cTSUserToolFloorLevel::IsInWorld(const Tile &tile) const
{
    const WorldTile whole = WholeTile(tile);
    return mWorldDB->IsInside(&whole);
}

// 0x68e58e
bool cTSUserToolFloorLevel::Init(uint32_t a1)
{
    cTSUserToolFloorElevation::Init(a1);
    if (IsUndoCostSuppressed())
        mPricePerLevel = 0;
    else
        buildtools::TakeLevellingPrice(&mPricePerLevel);
    ReplaceCursorEffect(kCursorEffect);
    ReplaceEffect(kPostEffect, &mPostEffect);
    HideEffects();
    return true;
}

// 0x68e4d8
void cTSUserToolFloorLevel::OnDeactivateTool()
{
    cTSUserToolFloorElevation::OnDeactivateTool();
    if (nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB()) {
        const WorldTile start = WholeTile(mStart);
        const WorldTile current = WholeTile(mCurrent);
        if (world->IsInside(&start) && world->IsInside(&current)) RestoreTiles(mStart, mCurrent);
    }
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
}

// 0x68e8dc
void cTSUserToolFloorLevel::UnidentifiedSlot55(GroundCursorPos *pos)
{
    const Tile tile = TileAt(pos);
    if (IsSameTile(tile, mCurrent)) return;
    if (IsInWorld(mCurrent)) RestoreTiles(mCurrent, mCurrent);
    ShowPattern(tile, kMayLevelFloor);
    mCurrent = tile;
}

// 0x68e714
void cTSUserToolFloorLevel::UnidentifiedSlot56(GroundCursorPos *pos)
{
    if (!mCursorOnLot) {
        mStart = {-1, -1, 0};
        return;
    }
    mStart = TileAt(pos);
    PlaceEffects(pos);
    ShowEffects();
    if (IsInWorld(mCurrent)) RestoreTiles(mCurrent, mCurrent);
    ShowPattern(mStart, kMayLevelFloor);
    mCurrent = mStart;
    buildtools::PlaySoundKey(ts2_rva_10de624);
}

// 0x68e94d
void cTSUserToolFloorLevel::UnidentifiedSlot57(void *pos)
{
    if (IsInWorld(mStart)) {
        const Tile end = TileAt(static_cast<const GroundCursorPos *>(pos));
        toolindicators::HideCost(this);
        toolindicators::HideDimensions(this);
        if (UserToolBuyBuildHelpers::CanAfford(CostOf(mStart, end))) {
            LevelTiles(mStart, end);
            buildtools::PlaySoundKey(ts2_rva_10de628);
        } else {
            ShowErrorTooltip(false);
        }
        RestoreTiles(mStart, end);
        HideEffects();
        mCurrent = {-1, -1, -1};
    }
    cTSUserToolFloorElevation::UnidentifiedSlot57(pos);
}

// 0x68e7d9
void cTSUserToolFloorLevel::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (!IsInWorld(mStart)) return;
    const Tile tile = TileAt(pos);
    if (!IsSameTile(tile, mCurrent)) {
        PlaceEffects(pos);
        RestoreTiles(mStart, mCurrent);
        if (tile.level == mStart.level) {
            PreviewTiles(mStart, tile);
            toolindicators::ShowCost(this, CostOf(mStart, tile));
            mCurrent = tile;
        }
    }
    const int32_t beyondX = mStart.x < tile.x ? tile.x + 1 : tile.x - 1;
    const int32_t beyondY = mStart.y < tile.y ? tile.y + 1 : tile.y - 1;
    toolindicators::ShowRectangle(this, beyondX, beyondY, mStart.x, mStart.y, false);
}

// 0x68e8ae
void cTSUserToolFloorLevel::UnidentifiedSlot60()
{
    cTSUserToolFloorElevation::UnidentifiedSlot60();
    if (IsInWorld(mCurrent)) RestoreTiles(mCurrent, mCurrent);
}

// 0x68e6c5
bool cTSUserToolFloorLevel::CanLevelTile(const Tile &tile, SnapState *report)
{
    bool canLevel = true;
    for (int32_t direction = 1; direction < 9; direction += 2) {
        WorldTile corner = WholeTile(tile);
        worldmath::CornerTile(&corner.x, &tile.x, direction);
        if (!AllowsElevation(&corner, mElevation, report)) canLevel = false;
    }
    return canLevel;
}

// 0x68edaa
int32_t cTSUserToolFloorLevel::CostOfCorner(const WorldTile &corner)
{
    return buildtools::CostOfHeight(mElevation - mWorldDB->GetElevation(&corner), mWorldDB->GetLevelHeight(), mPricePerLevel);
}

// 0x68e417
int32_t cTSUserToolFloorLevel::CostOf(const Tile &from, const Tile &to)
{
    int32_t cost = 0;
    buildtools::ForEachCorner(from, to, [&](const WorldTile &corner) {
        if (AllowsElevation(&corner, mElevation, nullptr)) cost += CostOfCorner(corner);
    });
    return cost;
}

// 0x68e615
void cTSUserToolFloorLevel::LevelTiles(const Tile &from, const Tile &to)
{
    buildtools::ForEachCorner(from, to, [&](const WorldTile &corner) {
        ChangeCorner(&corner, mElevation, CostOfCorner(corner), nullptr);
    });
}

// 0x68ebc0
void cTSUserToolFloorLevel::PreviewTiles(const Tile &from, const Tile &to)
{
    const TileCoord first{std::min(from.x, to.x), std::min(from.y, to.y), to.level};
    const TileCoord last{std::max(from.x, to.x), std::max(from.y, to.y), to.level};
    SnapState report;
    worlditer::TileBoxIterator tiles;
    for (tiles.Construct(&first, &last); !tiles.Done(); tiles.Next()) {
        const Tile tile{tiles.cur.x, tiles.cur.y, tiles.cur.level};
        ShowPattern(tile, CanLevelTile(tile, &report) ? kMayLevelFloor : kMayNotLevelFloor);
    }
}

// 0x68ea1d
void cTSUserToolFloorLevel::RestoreTiles(const Tile &from, const Tile &to)
{
    const TileCoord first{std::min(from.x, to.x), std::min(from.y, to.y), std::min(from.level, to.level)};
    const TileCoord last{std::max(from.x, to.x), std::max(from.y, to.y), std::max(from.level, to.level)};
    nTSSG::cIFloorManager *const floors = FloorManager();
    worlditer::TileBoxIterator tiles;
    for (tiles.ConstructQuadrants(&first, &last); !tiles.Done(); tiles.NextQuadrant()) {
        const WorldTile quadrant{tiles.cur.x, tiles.cur.y, tiles.cur.level, static_cast<int8_t>(tiles.extra)};
        floors->RefreshTile(&quadrant, nullptr);
    }
}

// 0x68ecd4
void cTSUserToolFloorLevel::PlaceEffects(const GroundCursorPos *pos)
{
    constexpr float kHalfTile = 0.5f;
    GroundCursorPos post = CentreOf(mStart);
    GroundCursorPos cursor = CentreOf(TileAt(pos));
    const float awayX = pos->x <= post.x ? kHalfTile : -kHalfTile;
    const float awayY = pos->y <= post.y ? kHalfTile : -kHalfTile;
    post.x += awayX;
    post.y += awayY;
    cursor.x -= awayX;
    cursor.y -= awayY;

    fx::Vector3 onGround;
    worldmath::WithGroundHeight(&onGround.x, &post.x);
    SetEffectPosition(&onGround, mPostEffect);
    PlaceCursorEffect(&cursor);
    mElevation = onGround.z;
}

// 0x68eb0a
void cTSUserToolFloorLevel::ShowEffects()
{
    if (mPostEffect) {
        mPostEffect->SetHidden(false);
        mPostEffect->SetSuspended(false);
    }
    ShowCursorEffect();
}

// 0x68e56b
void cTSUserToolFloorLevel::HideEffects()
{
    if (mPostEffect) {
        mPostEffect->SetHidden(true);
        mPostEffect->SetSuspended(true);
    }
    HideCursorEffect();
}
