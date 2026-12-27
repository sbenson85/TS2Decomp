#include "world/cLotEdgeHelper.h"

#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "world/ObjectPlacement.h"

#include <cmath>

namespace nTSWorld {

// 0x81e800
cLotEdgeHelper::cLotEdgeHelper(cIWorldDB *world, int32_t lotId)
{
    mWorld.Assign(world);
    mLevelHeight = mWorld->GetLevelHeight();
    mMinLevel = mWorld->GetMinLevel();
    mMaxLevel = mWorld->GetMaxLevel();
    mMinX = static_cast<int32_t>(mWorld->GetMinXF());
    mMaxX = static_cast<int32_t>(mWorld->GetMaxXF());
    mMinY = static_cast<int32_t>(mWorld->GetMinYF());
    mMaxY = static_cast<int32_t>(mWorld->GetMaxYF());
    mLot.Assign(static_cast<cITSLotInfo *>(TSGlobals()->GetNeighborhood()->GetLot(lotId)));
    if (!mLot) return;
    // ORIGINAL-BUG: the lot's base lot info is used unchecked (0x81e800); every lot has one.
    auto *const base = As<cITSBaseLotInfo>(mLot->GetBaseLotInfo());
    mRotation = base->GetRotation();
    switch (mRotation) {
    case 0:
        mEdge = mMinX, mAcrossStart = mMaxX, mAlongFrom = mMinY, mAlongTo = mMaxY;
        mAcrossIsX = true, mAcrossStep = 1, mAlongStep = 1;
        break;
    case 1:
        mEdge = mMaxY, mAcrossStart = mMinY, mAlongFrom = mMinX, mAlongTo = mMaxX;
        mAcrossIsX = false, mAcrossStep = -1, mAlongStep = 1;
        break;
    case 2:
        mEdge = mMaxX, mAcrossStart = mMinX, mAlongFrom = mMaxY, mAlongTo = mMinY;
        mAcrossIsX = true, mAcrossStep = -1, mAlongStep = -1;
        break;
    case 3:
        mEdge = mMinY, mAcrossStart = mMaxY, mAlongFrom = mMaxX, mAlongTo = mMinX;
        mAcrossIsX = false, mAcrossStep = 1, mAlongStep = -1;
        break;
    default: break;
    }
}

cLotEdgeHelper::~cLotEdgeHelper() = default;

namespace {

// Where the cell (x, y) of a width x height array lands in its quarter-turned copy, `newWidth` wide: the last row and
// column of the copy are never a destination, so a cell moves to (height - y - 2) or (width - x - 2). 1 and 3 turn it a
// quarter either way, 2 a half. (The original's switch also has a case 0; the function leaves before it for a rotation
// of 0. The constructor stores the base lot's rotation as it is and the switch has no case above 3; ours turns those as 3,
// and the test runs rotations 0-3 only, the game's lots having no other.)
int32_t TurnedIndex(uint32_t rotation, int32_t newWidth, int32_t width, int32_t height, int32_t x, int32_t y)
{
    switch (rotation) {
    case 1: return newWidth * (width - x - 2) + y;
    case 2: return newWidth * (height - y - 2) + (width - x - 2);
    default: return newWidth * x + (height - y - 2);
    }
}

// An array of `newWidth` x `newHeight` made from `array` turned, put back in it (resized to that size).
template <class T> void Turn(c2DArray<T> &array, uint32_t rotation, uint32_t newWidth, uint32_t newHeight)
{
    c2DArray<T> turned;
    turned.Resize(newWidth, newHeight);
    const int32_t width = static_cast<int32_t>(array.mWidth), height = static_cast<int32_t>(array.mHeight);
    for (int32_t x = 0; x < width - 1; ++x)
        for (int32_t y = 0; y < height - 1; ++y)
            turned.mData[TurnedIndex(rotation, static_cast<int32_t>(turned.mWidth), width, height, x, y)] =
                array.mData[array.mWidth * y + x];
    array.Resize(newWidth, newHeight);
    for (uint32_t x = 0; x < newWidth; ++x)
        for (uint32_t y = 0; y < newHeight; ++y) array.mData[array.mWidth * y + x] = turned.mData[turned.mWidth * y + x];
}

} // namespace

// 0x81f670
void cLotEdgeHelper::RotatePaint(c2DArray<tVertPaintInfo> *paint, std::vector<cWorldTerrain::PaintLayer> *layers)
{
    if (mRotation == 0) return;
    const bool halfTurn = mRotation == 2;
    const uint32_t newWidth = halfTurn ? paint->mWidth : paint->mHeight;
    const uint32_t newHeight = halfTurn ? paint->mHeight : paint->mWidth;
    for (cWorldTerrain::PaintLayer &layer : *layers) Turn(layer.mWeights, mRotation, newWidth, newHeight);
    Turn(*paint, mRotation, newWidth, newHeight);
}

namespace {

float SnapToLevelHeight(float value, float step)
{
    return std::nearbyint(value / step) * step;
}

} // namespace

// 0x81ea20
void cLotEdgeHelper::PlaceEdgeObjects()
{
    ifaces::GscObjectTable *const objectTable = TSGlobals()->GetObjectTable();
    auto *const base = As<cITSBaseLotInfo>(mLot->GetBaseLotInfo());
    int32_t facing = 0;
    switch (base->GetRotation()) {
    case 0: facing = 2; break;
    case 1: facing = 0; break;
    case 2: facing = 6; break;
    case 3: facing = 4; break;
    default: break;
    }

    void *const firstDef = TSGlobals()->GetObjectDefTable()->FindRecord(0xf32f8109u);
    const int32_t firstAcross = mAcrossStart - mAcrossStep * 13;
    const int32_t firstCount = (mAlongTo - mAlongFrom) * mAlongStep;
    if (firstCount > 0) {
        const float acrossF = static_cast<float>(static_cast<uint32_t>(firstAcross));
        for (int32_t i = 0; i < (mAlongTo - mAlongFrom) * mAlongStep; ++i) {
            const int16_t id = objectTable->CreateObject(firstDef, 0, 0, 0);
            ifaces::cTSObject *const obj = objectTable->GetObjectById(static_cast<int32_t>(id));
            const int32_t along = mAlongStep * i + mAlongFrom;
            const float alongF = static_cast<float>(static_cast<uint32_t>(along));
            float pos[3] = {0.0f, 0.0f, 0.0f};
            if (mAcrossIsX) {
                pos[0] = static_cast<float>(mAcrossStep) * 0.5f + acrossF;
                pos[1] = static_cast<float>(mAlongStep) * 0.5f + alongF;
            } else {
                pos[0] = static_cast<float>(mAlongStep) * 0.5f + alongF;
                pos[1] = static_cast<float>(mAcrossStep) * 0.5f + acrossF;
            }
            if (ObjectPlacement::Validate(obj, pos, &facing, 0.0f, 0.0f, 0, 0)) {
                obj->BeginPlacementChange();
                obj->SetPosition(pos, 0, 1);
                obj->SetFacing(&facing, 1);
                obj->EndPlacementChange();
            }
        }
    }

    void *const secondDef = TSGlobals()->GetObjectDefTable()->FindRecord(0x53351608u);
    const int32_t secondAcross = mAcrossStart - mAcrossStep * 2;
    facing = (facing + 4) % 8;
    const int32_t secondCount = (mAlongTo - mAlongFrom) * mAlongStep;
    if (secondCount >= 2) {
        const float acrossF = static_cast<float>(static_cast<uint32_t>(secondAcross));
        for (int32_t i = 2; i <= (mAlongTo - mAlongFrom) * mAlongStep; i += 10) {
            const int16_t id = objectTable->CreateObject(secondDef, 0, 0, 0);
            ifaces::cTSObject *const obj = objectTable->GetObjectById(static_cast<int32_t>(id));
            const int32_t along = mAlongTo - mAlongStep * i;
            const float alongF = static_cast<float>(static_cast<uint32_t>(along));
            float pos[3] = {0.0f, 0.0f, 0.0f};
            if (mAcrossIsX) {
                pos[0] = static_cast<float>(mAcrossStep) * 0.5f + acrossF;
                pos[1] = static_cast<float>(mAlongStep) * 0.5f + alongF;
            } else {
                pos[0] = static_cast<float>(mAlongStep) * 0.5f + alongF;
                pos[1] = static_cast<float>(mAcrossStep) * 0.5f + acrossF;
            }
            obj->BeginPlacementChange();
            obj->SetPosition(pos, 0, 1);
            obj->SetFacing(&facing, 1);
            obj->EndPlacementChange();
        }
    }
}

// 0x81fa90
void cLotEdgeHelper::SetVertexHeight(const WorldTile *tile, float height)
{
    if (tile->x != mMinX && tile->x != mMaxX && tile->y != mMinY && tile->y != mMaxY)
        height = SnapToLevelHeight(height, mLevelHeight);
    mWorld->SetFloorElevation(height, tile);
    mVertices.push_back(LotEdgeVertex{tile->x, tile->y});
}

// 0x81fb40
void __cdecl cLotEdgeHelper::LotCellToNeighborhood(cITSLotInfo *lot, int32_t cellX, int32_t cellY, int32_t *outXY)
{
    const uint8_t rot = lot->GetRelativeRotation();
    auto *const base = As<cITSBaseLotInfo>(lot->GetBaseLotInfo());
    int32_t width = 0, depth = 0;
    base->GetSize(&width, &depth);
    int32_t originX = 0, originY = 0;
    lot->GetOrigin(&originX, &originY);
    switch (rot) {
    case 0:
        outXY[0] = originX + cellX;
        outXY[1] = originY + cellY;
        break;
    case 1:
        outXY[0] = originX + cellY;
        outXY[1] = originY + width - cellX;
        break;
    case 2:
        outXY[0] = originX + width - cellX;
        outXY[1] = originY + depth - cellY;
        break;
    case 3:
        outXY[0] = originX + depth - cellY;
        outXY[1] = originY + cellX;
        break;
    default: break;
    }
}

// 0x81ee30
void cLotEdgeHelper::BuildEdgeTerrain()
{
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    cITSNHoodTerrain *const nhoodTerrain = globals->GetNeighborhoodTerrain();
    neighborhood->GetTerrainCellSize(); // asked, unused
    int32_t originX = 0, originY = 0;
    mLot->GetOrigin(&originX, &originY); // asked, unused
    int32_t width = 0, depth = 0;
    As<cITSBaseLotInfo>(mLot->GetBaseLotInfo())->GetSize(&width, &depth); // asked, unused
    const float lotElevation = mLot->GetElevation();
    mWorld->GetWallHeight(); // asked, unused
    mWorld->GetTileSize();   // asked, unused

    mVertices.clear();
    const float deepHeight = static_cast<float>((static_cast<double>(nhoodTerrain->GetWaterLevel()) - lotElevation) - 3.0);
    const float waterHeight = static_cast<float>(static_cast<double>(nhoodTerrain->GetWaterLevel()) - lotElevation);

    for (int32_t i = 1; i < (mAlongTo - mAlongFrom) * mAlongStep; ++i) {
        const int32_t along = mAlongStep * i + mAlongFrom;
        int32_t across = mAcrossStart - mAcrossStep;
        for (int32_t step = 0; step < 20; ++step) {
            WorldTile tile{mAcrossIsX ? across : along, mAcrossIsX ? along : across, 0, 0, {}};
            float height = deepHeight;
            if (step >= 8) {
                height = step < 12 ? (waterHeight - (1.0f - static_cast<float>(step - 8) / 3.0f) * 1.36f) : waterHeight;
            }
            SetVertexHeight(&tile, height);
            across -= mAcrossStep;
        }
    }

    if (As<cITSBaseLotInfo>(mLot->GetBaseLotInfo())->HasFlags(0x100u)) {
        auto stitchSpan = [&](const WorldTile &p0, const WorldTile &p1, auto makePoint) {
            int32_t n0[2] = {}, n1[2] = {};
            LotCellToNeighborhood(mLot.Get(), p0.x / 10, p0.y / 10, n0);
            LotCellToNeighborhood(mLot.Get(), p1.x / 10, p1.y / 10, n1);
            const float h0 = static_cast<float>(static_cast<double>(nhoodTerrain->GetHeightAt(n0[0], n0[1])) - lotElevation);
            const float h1 = static_cast<float>(static_cast<double>(nhoodTerrain->GetHeightAt(n1[0], n1[1])) - lotElevation);
            if (mWorld->GetElevation(&p0) != h0 || mWorld->GetElevation(&p1) != h1) {
                SetVertexHeight(&p0, h0);
                const float delta = h1 - h0;
                for (int32_t k = 1; k < 10; ++k) {
                    const WorldTile mid = makePoint(k);
                    SetVertexHeight(&mid, (static_cast<float>(k) / 10.0f) * delta + h0);
                }
            }
        };

        for (int32_t across = mAcrossStart; across != mEdge; across -= mAcrossStep * 10) {
            const int32_t nextAcross = across - mAcrossStep * 10;
            const WorldTile top0{mAcrossIsX ? across : mAlongTo, mAcrossIsX ? mAlongTo : across, 0, 0, {}};
            const WorldTile top1{mAcrossIsX ? nextAcross : mAlongTo, mAcrossIsX ? mAlongTo : nextAcross, 0, 0, {}};
            stitchSpan(top0, top1, [&](int32_t k) {
                const int32_t cur = across - mAcrossStep * k;
                return WorldTile{mAcrossIsX ? cur : mAlongTo, mAcrossIsX ? mAlongTo : cur, 0, 0, {}};
            });

            const WorldTile bot0{mAcrossIsX ? across : mAlongFrom, mAcrossIsX ? mAlongFrom : across, 0, 0, {}};
            const WorldTile bot1{mAcrossIsX ? nextAcross : mAlongFrom, mAcrossIsX ? mAlongFrom : nextAcross, 0, 0, {}};
            stitchSpan(bot0, bot1, [&](int32_t k) {
                const int32_t cur = across - mAcrossStep * k;
                return WorldTile{mAcrossIsX ? cur : mAlongFrom, mAcrossIsX ? mAlongFrom : cur, 0, 0, {}};
            });
        }

        for (int32_t along = mAlongFrom; along != mAlongTo; along += mAlongStep * 10) {
            const int32_t nextAlong = along + mAlongStep * 10;
            const WorldTile p0{mAcrossIsX ? mAcrossStart : along, mAcrossIsX ? along : mAcrossStart, 0, 0, {}};
            const WorldTile p1{mAcrossIsX ? mAcrossStart : nextAlong, mAcrossIsX ? nextAlong : mAcrossStart, 0, 0, {}};
            stitchSpan(p0, p1, [&](int32_t k) {
                const int32_t cur = along + mAlongStep * k;
                return WorldTile{mAcrossIsX ? mAcrossStart : cur, mAcrossIsX ? cur : mAcrossStart, 0, 0, {}};
            });
        }
    }

    if (!mVertices.empty()) {
        TerrainList<TerrainHeightChange> changes;
        mWorld->GetTerrain()->UpdateWater(mVertices, true, changes);
    }
}

} // namespace nTSWorld
