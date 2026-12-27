// The tool that shows and hides floors (src/ts/cTSUserToolFloorVisibility.h). Built for size, as the original is.
#include "ts/cTSUserToolFloorVisibility.h"

#include "ts/UndoRecords.h"
#include "world/WorldTileMath.h"

using nTSWorld::WorldCell;
using nTSWorld::WorldTile;

namespace {

constexpr int8_t kWholeTile = 0xf;

WorldCell TileAt(const GroundCursorPos *position)
{
    WorldCell tile;
    worldmath::PositionToTile(&tile.x, &position->x);
    return tile;
}

} // namespace

// 0x699a55
cTSUserToolFloorVisibility::cTSUserToolFloorVisibility() : mMode(kShowFloor), mTile{} {}

// 0x699a91
cTSUserToolFloorVisibility::~cTSUserToolFloorVisibility() noexcept = default;

// 0x699b49
cIGZUnknown *__cdecl cTSUserToolFloorVisibility::Create() { return new cTSUserToolFloorVisibility; }

// 0x699b81
bool cTSUserToolFloorVisibility::Init(uint32_t a1)
{
    cTSUserToolGroundBased::Init(a1);
    if (!mRecord) undorecords::Renew(mRecord, mUndoManager);
    return true;
}

// 0x685938 (folded)
bool cTSUserToolFloorVisibility::Shutdown()
{
    if (mRecord) {
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    return true;
}

// 0x699b7b
uint32_t cTSUserToolFloorVisibility::UnidentifiedSlot15() { return kClassId; }

// 0x699ccc
void cTSUserToolFloorVisibility::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case kCommandShow:
    case kCommandUnidentifiedShow:
        mMode = kShowFloor;
        break;
    case kCommandHide:
    case kCommandUnidentifiedHide:
        mMode = kHideFloor;
        break;
    }
}

// 0x699b33
void cTSUserToolFloorVisibility::OnDeactivateTool()
{
    cTSUserToolGroundBased::OnDeactivateTool();
    if (mRecord) mRecord->Commit();
}

// 0x699c1b
void cTSUserToolFloorVisibility::UnidentifiedSlot55(GroundCursorPos *pos)
{
    const WorldCell tile = TileAt(pos);
    if (tile.x == mTile.x && tile.y == mTile.y && tile.level == mTile.level) return;
    mTile = tile;
    PreviewTile();
}

// 0x699bc1
void cTSUserToolFloorVisibility::UnidentifiedSlot56(GroundCursorPos *pos)
{
    if (!mRecord) undorecords::Renew(mRecord, mUndoManager);
    mTile = TileAt(pos);
}

// 0x699c65
void cTSUserToolFloorVisibility::UnidentifiedSlot57(void *pos)
{
    if (mRecord) {
        PushUndoable(mRecord.Get());
        undorecords::Renew(mRecord, mUndoManager);
    }
    mTile = TileAt(static_cast<const GroundCursorPos *>(pos));
}

// 0x699c13
void cTSUserToolFloorVisibility::UnidentifiedSlot58(GroundCursorPos *pos) { UnidentifiedSlot55(pos); }

// 0x699cf5
void cTSUserToolFloorVisibility::PreviewTile()
{
    mRecord->Commit();
    ApplyToTile(&mTile);
}

// 0x699af8
void cTSUserToolFloorVisibility::ApplyToTile(const WorldCell *tile)
{
    const WorldTile wholeTile{tile->x, tile->y, tile->level, kWholeTile};
    mRecord->SetVisibility(&wholeTile, mMode == kShowFloor);
}
