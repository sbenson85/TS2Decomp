// cTSNHoodTerrain: the queries of the +8 face over the paint layers, the vertex flags and the static terrain-type table
// (lane FO; DD's "lane 2" table). All /O2.
#include "ts/cTSNHoodTerrain.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cITSNHoodTerrain.h"
#include "rz/RZTextParse.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNeighborhood.h"
#include "world/CurvePoints.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <string>

namespace {
float &MaxBeachAltitude() { return ts2_rva_10131a8; }
uint8_t &MaxBeachWidthInCells() { return ts2_rva_10131ac; }
uint8_t &MaxRoadProximityValue() { return ts2_rva_10131ad; }
float &HeightRangeForTemp() { return ts2_rva_10131b0; }
float &WaterDepthThresholdForPaint() { return ts2_rva_10131b4; }
uint8_t &TypesLoaded() { return ts2_rva_10daad4; }
uint8_t &MaxTypeId() { return ts2_rva_10daad5; }
float &CliffCosMax() { return ts2_rva_10daad8; }
float &CliffCosMin() { return ts2_rva_10daadc; }
float &CliffInvRange() { return ts2_rva_10daae0; }
cTSNHoodTerrainTypeVector &TerrainTypes() { return ts2_rva_10daae8; }

constexpr uint32_t kMessageTypeChanged = 0xac3a02d9;
constexpr uint32_t kMessageFlagSet = 0x2bfb06fa;
constexpr uint32_t kMessageFlagCleared = 0x0bfb0707;
constexpr uint32_t kMessageRectEdited = 0x0fb96150;
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kTerrainIniOptionId = 0x4c4f2aeb;
constexpr uint32_t kLotFlagNoFlatten = 0x80;
constexpr uint8_t kOccupantMaskRoad = 2;
constexpr uint8_t kOccupantMaskAll = 0xf;
constexpr uint8_t kWeightTotal = 250;
constexpr float kPiApprox = 3.14f;

// The eight neighbours SlopeRect walks (0xdcc02c / 0xdcc04c): odd directions are the diagonals.
constexpr int32_t kNeighbourDx[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr int32_t kNeighbourDy[8] = {0, -1, -1, -1, 0, 1, 1, 1};

static_assert(sizeof(std::vector<bool>) == 16, "std::vector<bool> layout matches original");

struct IniPathNode {
    IniPathNode *mNext;
    IniPathNode *mPrev;
    GZString mText;
};
static_assert(sizeof(IniPathNode) == 0x20, "std::list<std::string> node layout");

bool ReadIniTunable(cRZIniFile &ini, const char *key, cRZString &out)
{
    cRZString keyStr(key);
    cRZString sectionStr("NHoodTerrainTunables");
    return ini.cRZIniFile::GetString(*sectionStr.AsInterface(), *keyStr.AsInterface(), out.AsInterface());
}

int32_t RoundDown(float value)
{
    return static_cast<int32_t>(std::floor(value));
}

// Adds each layer type of one vertex's paint (up to the first empty layer) that `out` does not hold yet.
void AddLayerTypes(const cTSNHoodTerrainVertexPaint &paint, TerrainTypeIdVector *out)
{
    for (int layer = 0; layer < 3; ++layer) {
        const uint8_t type = paint.mLayers[layer].mType;
        if (type == 0) return;
        if (std::find(out->begin(), out->end(), type) == out->end()) out->push_back(type);
    }
}
} // namespace

// The paint-info entry with this id, or null.
cTSNHoodTerrainPaintInfo *cTSNHoodTerrain::FindType(uint8_t type)
{
    auto &infos = NHoodPaintInfos();
    const auto found = infos.find(type);
    return found != infos.end() ? &found->second : nullptr;
}

// 0x4af650 (slot 12, ret 0xc): the lowest and highest height over a vertex rectangle {x0, y0, x1, y1} (inclusive), through
// the vtable's GetHeightAt. A rectangle reaching outside the vertex grid, or upside down in y, leaves the extremes at
// +/- FLT_MAX.
void cTSNHoodTerrain::GetHeightRange(const uint32_t *rect, float *minHeight, float *maxHeight)
{
    cTSNHoodTerrain *terrain = this;
    *minHeight = FLT_MAX;
    *maxHeight = -FLT_MAX;
    if (rect[0] >= terrain->mVertsX || rect[1] >= terrain->mVertsY || rect[2] >= terrain->mVertsX || rect[3] >= terrain->mVertsY ||
        rect[1] > rect[3])
        return;
    for (uint32_t y = rect[1]; y <= rect[3]; ++y) {
        for (uint32_t x = rect[0]; x <= rect[2]; ++x) {
            const float height = GetHeightAt(x, y);
            if (*minHeight > height) *minHeight = height;
            if (height > *maxHeight) *maxHeight = height;
        }
    }
}

// 0x4b29c0 (slot 18, ret 4): recomputes every normal when asked to, or when they are not valid.
void cTSNHoodTerrain::UpdateNormals(bool force)
{
    if (!force && mNormalsValid) return;
    const uint32_t rect[4] = {0, 0, mWidth, mHeight};
    RecomputeNormals(rect);
}

// 0x4b24b0 (slot 21, ret 4): the current type when its name matches (case-insensitive), otherwise the first entry of the
// type list whose name does, announced. False when no entry matches (the type is kept).
bool cTSNHoodTerrain::SetTerrainType(cIGZString *name)
{
    if (mTerrainType && mTerrainType->mName.AsInterface()->IsEqual(*name, false)) return true;
    for (cTSNHoodTerrainTypeEntry &entry : TerrainTypes()) {
        if (name->IsEqual(*entry.mName.AsInterface(), false)) {
            mTerrainType = &entry;
            cTSNHoodTerrain::PostTerrainMessage(kMessageTypeChanged, 0, 0, 0);
            return true;
        }
    }
    return false;
}

// 0x4b25a0 (slot 23, ret 0xc): sets or clears a vertex's flag bit {x, y, layer} (layer 0: bit 1, otherwise bit 2); a change
// is announced, sent at once or posted. No bounds check.
void cTSNHoodTerrain::SetVertexFlag(const uint32_t *vertex, bool set, bool sendNow)
{
    nTSWorld::c2DArray<uint8_t> *flags = this->mVertexFlags;
    const uint8_t bit = (vertex[2] != 0) + 1;
    uint8_t &cell = flags->mData.data()[flags->mWidth * vertex[1] + vertex[0]];
    if (((bit & cell) != 0) == set) return;
    cell = set ? cell | bit : cell & ~bit;
    const uint32_t type = set ? kMessageFlagSet : kMessageFlagCleared;
    if (sendNow)
        cTSNHoodTerrain::SendTerrainMessage(type, vertex[0], vertex[1], vertex[2]);
    else
        cTSNHoodTerrain::PostTerrainMessage(type, vertex[0], vertex[1], vertex[2]);
}

// 0x4af870 (slot 25, ret 0xc): the distinct layer types of one vertex. No bounds check.
void cTSNHoodTerrain::GetVertexTerrainTypes(uint32_t x, uint32_t y, TerrainTypeIdVector *out)
{
    out->clear();
    cTSNHoodTerrain *terrain = this;
    AddLayerTypes(terrain->mPaint.data()[terrain->mVertsX * y + x], out);
}

// 0x4af8f0 (slot 26, ret 8): the distinct layer types over a vertex rectangle {x0, y0, x1, y1} (inclusive; rows compared
// signed, columns unsigned). No bounds check.
void cTSNHoodTerrain::GetRectTerrainTypes(const uint32_t *rect, TerrainTypeIdVector *out)
{
    out->clear();
    cTSNHoodTerrain *terrain = this;
    for (int32_t y = int32_t(rect[1]); y <= int32_t(rect[3]); ++y) {
        const uint32_t row = terrain->mVertsX * uint32_t(y);
        for (uint32_t index = rect[0] + row; index <= rect[2] + row; ++index) AddLayerTypes(terrain->mPaint.data()[index], out);
    }
}

// 0x4af7b0 (slot 27, ret 0xc): the weight's low byte of a type's layer at a vertex; 0 outside the grid or without that layer.
// The type is compared as a whole dword (movzx of the layer's byte, cmp with the argument): 0x101 matches no layer.
uint8_t cTSNHoodTerrain::GetVertexTypeWeight(uint32_t type, uint32_t x, uint32_t y)
{
    cTSNHoodTerrain *terrain = this;
    if (x >= terrain->mVertsX || y >= terrain->mVertsY) return 0;
    const cTSNHoodTerrainVertexPaint &paint = terrain->mPaint.data()[terrain->mVertsX * y + x];
    for (int layer = 0; layer < 3; ++layer) {
        const cTSNHoodTerrainPaintLayer &entry = paint.mLayers[layer];
        if (entry.mType == 0) break;
        if (entry.mType == type) return static_cast<uint8_t>(entry.mWeight);
    }
    return 0;
}

// 0x4af760 (slot 29, ret 4): the type's weight map data, null for an unknown type.
uint8_t *cTSNHoodTerrain::GetTypeWeightMap(uint8_t type)
{
    cTSNHoodTerrainPaintInfo *info = cTSNHoodTerrain::FindType(type);
    return info ? info->mWeightMap.mData.data() : nullptr;
}

// 0x4af580 (slot 30, ret 4): every type id, in the table's list order.
void cTSNHoodTerrain::GetTerrainTypeIds(TerrainTypeIdVector *out)
{
    out->clear();
    for (const auto &[id, info] : NHoodPaintInfos()) {
        (void)info;
        out->push_back(id);
    }
}

// 0x4af810 (slot 31, ret 8): the type's name copied out; false for an unknown type.
bool cTSNHoodTerrain::GetTypeName(uint8_t type, cIGZString *out)
{
    cTSNHoodTerrainPaintInfo *info = cTSNHoodTerrain::FindType(type);
    if (!info) return false;
    out->Copy(*info->mName.AsInterface());
    return true;
}

// 0x4af5f0 (slot 32, ret 8): the type's second name assigned out; false for an unknown type.
bool cTSNHoodTerrain::GetTypeAltName(uint8_t type, cIGZString *out)
{
    cTSNHoodTerrainPaintInfo *info = cTSNHoodTerrain::FindType(type);
    if (!info) return false;
    *out = *info->mAltName.AsInterface();
    return true;
}

// 0x4b04a0 (slot 33, ret 4): the type's flag byte; 0 for an unknown type.
uint8_t cTSNHoodTerrain::GetTypeFlag(uint8_t type)
{
    cTSNHoodTerrainPaintInfo *info = cTSNHoodTerrain::FindType(type);
    return info ? info->mFlag : 0;
}

// ---- edits and derived maps ----

// 0x4b1fb0 (slot 9, ret 4): keeps every `step`-th height of each row and column and fills the vertices between with a straight
// line (or the same height when both ends are equal), through the vtable's GetHeightAt / SetHeightAt (no notification). Rows
// first (every step-th row), then every column. The step counts as unsigned.
void cTSNHoodTerrain::ResampleGrid(int32_t step)
{
    cTSNHoodTerrain *terrain = this;
    cTSNHoodTerrain *self = this;
    const uint32_t stride = static_cast<uint32_t>(step);
    uint32_t y = 0;
    do {
        float previous = self->GetHeightAt(0, y);
        uint32_t x = 0;
        if (terrain->mWidth > x) {
            do {
                const uint32_t next = x + stride;
                const float height = self->GetHeightAt(next, y);
                uint32_t between = x + 1;
                if (height == previous) {
                    for (; between < next; ++between) self->SetHeightAt(between, y, previous, 0);
                } else {
                    const float slope = (height - previous) / static_cast<float>(stride);
                    for (; between < next; ++between) {
                        previous += slope;
                        self->SetHeightAt(between, y, previous, 0);
                    }
                }
                previous = height;
                x = next;
            } while (x < terrain->mWidth);
        }
        y += stride;
    } while (y <= terrain->mHeight);

    uint32_t column = 0;
    do {
        float previous = self->GetHeightAt(column, 0);
        if (terrain->mHeight > 0) {
            uint32_t start = 1;
            do {
                const uint32_t end = start - 1 + stride;
                const float height = self->GetHeightAt(column, end);
                if (height == previous) {
                    for (uint32_t row = start; row < end; ++row) self->SetHeightAt(column, row, previous, 0);
                } else {
                    const float slope = (height - previous) / static_cast<float>(stride);
                    for (uint32_t row = start; row < end; ++row) {
                        previous += slope;
                        self->SetHeightAt(column, row, previous, 0);
                    }
                }
                previous = height;
                start += stride;
            } while (start - 1 < terrain->mHeight);
        }
        ++column;
    } while (column <= terrain->mWidth);
}

// 0x4af9e0 (slot 11, ret 8): the height at a world position, on the triangle of its cell (split along the diagonal) through
// the vtable's GetHeightAt; 0 outside the world. The cell is clamped to the last one.
float cTSNHoodTerrain::GetInterpolatedHeight(float x, float z)
{
    cTSNHoodTerrain *self = this;
    if (!self->IsInWorld(x, z)) return 0.0f;
    cTSNHoodTerrain *terrain = this;
    const float cellsX = terrain->mInvCellSize * x;
    const float cellsZ = terrain->mInvCellSize * z;
    uint32_t cellX = static_cast<uint32_t>(RoundDown(cellsX));
    uint32_t cellZ = static_cast<uint32_t>(RoundDown(cellsZ));
    if (cellX >= terrain->mWidth) cellX = terrain->mWidth - 1;
    if (cellZ >= terrain->mHeight) cellZ = terrain->mHeight - 1;
    const float localX = x - static_cast<float>(cellX) * terrain->mCellSize;
    const float localZ = z - static_cast<float>(cellZ) * terrain->mCellSize;
    const float corner00 = self->GetHeightAt(cellX, cellZ);
    const float corner11 = self->GetHeightAt(cellX + 1, cellZ + 1);
    if (localZ >= localX) {
        const float corner01 = self->GetHeightAt(cellX, cellZ + 1);
        return ((corner11 - corner01) * localX + (corner01 - corner00) * localZ) * terrain->mInvCellSize + corner00;
    }
    const float corner10 = self->GetHeightAt(cellX + 1, cellZ);
    return ((corner11 - corner10) * localZ + (corner10 - corner00) * localX) * terrain->mInvCellSize + corner00;
}

// 0x4b2a00 (slot 19, ret 0): every normal, the shore map (0 under water, otherwise the distance spread from the water by
// SpreadDistance), the lot-distance and paint passes, then each vertex's layer weights normalised to sum 250 and copied into
// the type's weight map. The shore map is indexed [x][y].
void cTSNHoodTerrain::RebuildDerivedMaps()
{
    cTSNHoodTerrain *terrain = this;
    const uint32_t rect[4] = {0, 0, terrain->mWidth, terrain->mHeight};
    terrain->RecomputeNormals(rect);
    cTSNHoodTerrain *self = this;
    uint8_t nearest = 0xff;
    const uint8_t farDist = static_cast<uint8_t>(MaxBeachWidthInCells() + 2);
    for (uint32_t y = 0; y < terrain->mVertsY; ++y) {
        for (uint32_t x = 0; x < terrain->mVertsX; ++x) {
            const float depth = self->GetWaterDepthAt(x, y);
            uint8_t &cell = terrain->mShoreRows.data()[x].data()[y];
            if (depth > 0.0f) {
                cell = 0;
                nearest = 0;
            } else {
                cell = farDist;
            }
        }
    }
    if (nearest < farDist) SpreadDistance(&terrain->mShoreRows, nearest, static_cast<uint8_t>(farDist - nearest - 1));
    terrain->ComputeLotDistance();
    terrain->ComputePaintWeights();
    for (uint32_t y = 0; y < terrain->mVertsY; ++y) {
        for (uint32_t x = 0; x < terrain->mVertsX; ++x) {
            cTSNHoodTerrainPaintLayer *layers = terrain->mPaint.data()[terrain->mVertsX * y + x].mLayers;
            uint32_t total = 0;
            for (int i = 0; i < 3 && layers[i].mType != 0; ++i) total += layers[i].mWeight;
            for (int i = 0; i < 3 && layers[i].mType != 0; ++i)
                layers[i].mWeight = static_cast<uint16_t>(layers[i].mWeight * uint32_t(kWeightTotal) / total);
            for (int i = 0; i < 3; ++i) {
                const uint8_t type = layers[i].mType;
                if (type == 0) break;
                const uint8_t weight = static_cast<uint8_t>(layers[i].mWeight);
                if (cTSNHoodTerrainPaintInfo *info = cTSNHoodTerrain::FindType(type))
                    info->mWeightMap.mData.data()[info->mWeightMap.mWidth * y + x] = weight;
            }
        }
    }
}

// 0x4b02a0 (slot 36, ret 4): copies a lot's height block into the neighbourhood: the lot's base lot info fills the samples
// (GetHeights) and gives the block's size (GetSize, read here as the last x and y); the lot gives the destination corner
// (GetOrigin), its rotation 0-3 relative to the neighbourhood (GetRelativeRotation; any other value keeps the previous
// position) and its elevation, added to each sample. Each vertex goes through the vtable's SetHeightAt, announced. Nothing
// without a lot or when the samples' count is not the block's.
void cTSNHoodTerrain::ImportHeights(cITSLotInfo *lot)
{
    if (!lot) return;
    cITSBaseLotInfo *const heights = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    TerrainHeightVector samples;
    if (!heights->GetHeights(&samples)) return;
    int32_t sizeX, sizeY;
    heights->GetSize(&sizeX, &sizeY);
    const uint32_t lastX = sizeX, lastY = sizeY;
    if (samples.size() != (lastX + 1) * (lastY + 1)) return;
    int32_t cornerX, cornerY;
    lot->GetOrigin(&cornerX, &cornerY);
    const uint32_t rotation = lot->GetRelativeRotation();
    uint32_t index = 0;
    const float base = lot->GetElevation();
    cTSNHoodTerrain *self = this;
    uint32_t dx = 0, dy = 0;
    for (uint32_t j = 0; j <= lastY; ++j) {
        for (uint32_t i = 0; i <= lastX; ++i) {
            const float height = base + samples.data()[index];
            switch (rotation) {
            case 0: dx = i; dy = j; break;
            case 1: dx = j; dy = lastX - i; break;
            case 2: dx = lastX - i; dy = lastY - j; break;
            case 3: dx = lastY - j; dy = i; break;
            default: break;
            }
            self->SetHeightAt(cornerX + dx, cornerY + dy, height, 1);
            ++index;
        }
    }
}

// 0x4b0620 (slot 41, ret 8): raises every vertex of the rectangle (inclusive) by `delta` through the vtable, announced; then
// the rectangle is invalidated (primary slot 6) and the terrain-changed and rect-edited messages are posted.
void cTSNHoodTerrain::RaiseRect(const uint32_t *rect, float delta)
{
    cTSNHoodTerrain *self = this;
    const uint32_t right = rect[2], top = rect[1], bottom = rect[3];
    for (uint32_t x = rect[0]; x <= right; ++x)
        for (uint32_t y = top; y <= bottom; ++y) self->SetHeightAt(x, y, self->GetHeightAt(x, y) + delta, 1);
    InvalidateRect(rect);
    cTSNHoodTerrain::PostTerrainMessage(kMessageTypeChanged, 0, 0, 0);
    cTSNHoodTerrain::PostTerrainMessage(kMessageRectEdited, 0, 0, 0);
}

// 0x4b0150 (slot 42, ret 8): the same with one height for every vertex.
void cTSNHoodTerrain::SetRectHeight(const uint32_t *rect, float height)
{
    cTSNHoodTerrain *self = this;
    const uint32_t right = rect[2], top = rect[1], bottom = rect[3];
    for (uint32_t x = rect[0]; x <= right; ++x)
        for (uint32_t y = top; y <= bottom; ++y) self->SetHeightAt(x, y, height, 1);
    InvalidateRect(rect);
    cTSNHoodTerrain::PostTerrainMessage(kMessageTypeChanged, 0, 0, 0);
    cTSNHoodTerrain::PostTerrainMessage(kMessageRectEdited, 0, 0, 0);
}

// 0x4b2c00 (primary slot 6, ret 4): for each vertex of the rectangle grown by one to the left and top (unsigned: a rectangle
// at 0 starts past the end and posts nothing), both flag layers posted as set and as cleared.
void cTSNHoodTerrain::InvalidateRect(const uint32_t *rect)
{
    const uint32_t right = rect[2], top = rect[1], bottom = rect[3];
    for (uint32_t x = rect[0] - 1; x <= right; ++x) {
        for (uint32_t y = top - 1; y <= bottom; ++y) {
            PostTerrainMessage(kMessageFlagSet, x, y, 0);
            PostTerrainMessage(kMessageFlagSet, x, y, 1);
            PostTerrainMessage(kMessageFlagCleared, x, y, 0);
            PostTerrainMessage(kMessageFlagCleared, x, y, 1);
        }
    }
}

// 0x4af2e0 (slot 28, ret 0xc): the `count` types with the largest total weight over a vertex rectangle (inclusive), heaviest
// first, without those whose total is not positive. The ranking inserts each type id 1..max in turn into a list of `count`
// slots that starts as `count` copies of type 0's total (always 0: no layer of type 0 is ever added).
void cTSNHoodTerrain::GetRectTypeWeights(const uint32_t *rect, TerrainTypeIdVector *out, uint32_t count)
{
    out->clear();
    cTSNHoodTerrain *terrain = this;
    const uint32_t typeCount = MaxTypeId() + 1u;
    std::vector<float> totals(typeCount, 0.0f);
    for (uint32_t y = rect[1]; y <= rect[3]; ++y) {
        for (uint32_t x = rect[0]; x <= rect[2]; ++x) {
            const cTSNHoodTerrainPaintLayer *layers = terrain->mPaint.data()[terrain->mVertsX * y + x].mLayers;
            for (int i = 0; i < 3; ++i) {
                const uint8_t type = layers[i].mType;
                if (type == 0) break;
                if (type < typeCount) totals[type] += static_cast<float>(layers[i].mWeight);
            }
        }
    }
    TerrainTypeIdVector topTypes;
    std::vector<float> topWeights;
    if (count != 0) {
        topTypes.resize(count, 0);
        topWeights.resize(count, totals[0]);
    }
    // ORIGINAL-BUG: 0x4af476 uses a uint8_t loop counter (`type < typeCount`), which wraps endlessly when MaxTypeId() == 255.
    for (uint8_t type = 1; type < typeCount; ++type) {
        float weight = totals[type];
        uint8_t carried = type;
        for (uint32_t j = 0; j < count; ++j) {
            const float held = topWeights[j];
            if (weight > held) {
                const uint8_t heldType = topTypes[j];
                topTypes[j] = carried;
                topWeights[j] = weight;
                weight = held;
                carried = heldType;
            }
        }
    }
    for (uint32_t j = 0; j < count; ++j) {
        const uint8_t type = topTypes[j];
        if (0.0f >= totals[type]) break;
        out->push_back(type);
    }
}

// 0x4b2700 (slot 35, ret 0x14): `passes` rounds of slope limiting over a vertex rectangle (inclusive, signed): wherever a vertex
// stands higher above a neighbour (8 directions, inside the rectangle) than tan(angle) * 10 (times 1.414 diagonally), the excess
// times `strength` moves from it to the neighbour, through the vtable's SetHeightAt, announced. Vertices MarkLocked
// marks (with `lockLots`) keep their height.
void cTSNHoodTerrain::SlopeRect(const int32_t *rect, float angleDegrees, int32_t passes, float strength, uint32_t lockLots)
{
    cTSNHoodTerrain *terrain = this;
    std::vector<bool> locked;
    MarkLocked(rect, &locked, (lockLots & 0xffu) != 0);
    const float straight = static_cast<float>(std::tan(static_cast<double>(angleDegrees * kPiApprox / 180.0f))) * 10.0f;
    const float diagonal = straight * 1.414f;
    const int32_t width = rect[2] - rect[0] + 1;
    cTSNHoodTerrain *self = this;
    if (passes <= 0) return;
    do {
        uint32_t bit = 0;
        for (int32_t y = rect[1]; y <= rect[3]; ++y) {
            for (int32_t x = rect[0]; x <= rect[2]; ++x) {
                nTSWorld::c2DArray<float> *heights = terrain->mHeights;
                float here = heights->mData.data()[heights->mWidth * y + x];
                const bool lockedHere = locked[bit];
                for (uint32_t direction = 0; direction < 8; ++direction) {
                    const int32_t nx = kNeighbourDx[direction] + x;
                    const int32_t ny = kNeighbourDy[direction] + y;
                    if (nx < rect[0] || ny < rect[1] || nx > rect[2] || ny > rect[3]) continue;
                    heights = terrain->mHeights;
                    const float there = heights->mData.data()[heights->mWidth * ny + nx];
                    const float excess = here - there - ((direction & 1) ? diagonal : straight);
                    if (excess > 0.0f) {
                        const float moved = excess * strength;
                        if (!lockedHere) {
                            here = here - moved;
                            self->SetHeightAt(x, y, here, 1);
                        }
                        const uint32_t index = (ny - rect[1]) * width - rect[0] + nx;
                        if (!locked[index]) self->SetHeightAt(nx, ny, moved + there, 1);
                    }
                }
                ++bit;
            }
        }
    } while (--passes != 0);
}

// 0x4aecc0 (message face slot 3, ret 4): a lot placed or changed (0xaf / 0xb1, a standard message) flattens the terrain under
// that lot (data 1). True when handled.
bool cTSNHoodTerrain::DoMessage(void *message)
{
    if (!message) return false;
    struct Standard {
        void *object = nullptr;
        ~Standard() noexcept(false)
        {
            if (object) As<ifaces::cIGZMessage2Standard>(object)->Release();
        }
    } standard;
    bool handled;
    if (!As<cIGZUnknown>(message)->QueryInterface(kMessage2StandardIid, &standard.object)) {
        handled = false;
    } else {
        const uint32_t type = As<ifaces::cIGZMessage2Standard>(standard.object)->GetType();
        if (type == 0xaf || type == 0xb1) {
            FlattenUnderLot(static_cast<int32_t>(As<ifaces::cIGZMessage2Standard>(standard.object)->GetData1()));
            handled = true;
        } else {
            handled = false;
        }
    }
    return handled;
}

// ---- derived-map, lot, and terrain-type helpers (WL-NTb) ----

// 0x4ade70 (ret 4, 1,433 B): recomputes vertex normals over `rect` = {x0, y0, x1, y1} (inclusive, signed).
// Sweeps cell rows using mFaceRowA / mFaceRowB as alternating 2*mWidth face-normal buffers (two triangles per cell) and
// averages the up to 6 incident triangle normals at each vertex, falling back to (1, 1, 1) normalised when the sum is zero.
// ORIGINAL-BUG: 0x4adeec..0x4adef8 clamps the outer row loop upper bound to mHeight - 1, so vertex row y == mHeight is
// never written even when rect[3] >= mHeight (e.g. UpdateNormals / RebuildDerivedMaps pass {0, 0, mWidth, mHeight}).
void cTSNHoodTerrain::RecomputeNormals(const uint32_t *rect)
{
    const float cellSize = mCellSize;
    const int32_t cellX0 = static_cast<int32_t>(rect[0] - 1) >= 0 ? static_cast<int32_t>(rect[0] - 1) : 0;
    int32_t y = static_cast<int32_t>(rect[1] - 1) >= 0 ? static_cast<int32_t>(rect[1] - 1) : 0;
    const uint32_t cellX1 = rect[2] >= mWidth ? (mWidth - 1) : rect[2];
    const uint32_t cellY1 = rect[3] >= mHeight ? (mHeight - 1) : rect[3];
    cTSNHoodTerrainVec3 *curRow = mFaceRowB.data();
    cTSNHoodTerrainVec3 *prevRow = mFaceRowA.data();
    const float nz = cellSize * cellSize;
    for (; y <= static_cast<int32_t>(cellY1); ++y) {
        for (int32_t x = cellX0; x <= static_cast<int32_t>(cellX1); ++x) {
            const float *const heights = mHeights->mData.data();
            const uint32_t w = mHeights->mWidth;
            const uint32_t row0 = w * static_cast<uint32_t>(y) + static_cast<uint32_t>(x);
            const uint32_t row1 = w * static_cast<uint32_t>(y + 1) + static_cast<uint32_t>(x);
            const float h00 = heights[row0];
            const float h10 = heights[row0 + 1];
            const float h01 = heights[row1];
            const float h11 = heights[row1 + 1];
            const float d11 = (h11 - h00) * cellSize;
            const float d01 = (h01 - h00) * cellSize;
            {
                const float fx = d01 - d11;
                const float fy = -d01;
                const float invLen = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(fx * fx + fy * fy + nz * nz)));
                curRow[2 * x] = cTSNHoodTerrainVec3(fx * invLen, fy * invLen, nz * invLen);
            }
            {
                const float d10 = (h10 - h00) * cellSize;
                const float fx = -d10;
                const float fy = d10 - d11;
                const float invLen = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(fx * fx + fy * fy + nz * nz)));
                curRow[2 * x + 1] = cTSNHoodTerrainVec3(fx * invLen, fy * invLen, nz * invLen);
            }
        }
        if (y >= static_cast<int32_t>(rect[1])) {
            for (int32_t x = static_cast<int32_t>(rect[0]); x <= static_cast<int32_t>(rect[2]); ++x) {
                float sx = 0.0f, sy = 0.0f, sz = 0.0f;
                if (x > 0) {
                    if (static_cast<uint32_t>(y) < mHeight) {
                        const cTSNHoodTerrainVec3 &f = curRow[2 * x - 1];
                        sx = f.x;
                        sy = f.y;
                        sz = f.z;
                    }
                    if (y > 0) {
                        const cTSNHoodTerrainVec3 &f1 = prevRow[2 * x - 1];
                        const cTSNHoodTerrainVec3 &f0 = prevRow[2 * x - 2];
                        sx = sx + f1.x + f0.x;
                        sy = sy + f1.y + f0.y;
                        sz = sz + f1.z + f0.z;
                    }
                }
                if (static_cast<uint32_t>(x) < mWidth) {
                    if (static_cast<uint32_t>(y) < mHeight) {
                        const cTSNHoodTerrainVec3 &f0 = curRow[2 * x];
                        const cTSNHoodTerrainVec3 &f1 = curRow[2 * x + 1];
                        sx = sx + f0.x + f1.x;
                        sy = sy + f0.y + f1.y;
                        sz = sz + f0.z + f1.z;
                    }
                    if (y > 0) {
                        const cTSNHoodTerrainVec3 &f0 = prevRow[2 * x];
                        sx += f0.x;
                        sy += f0.y;
                        sz += f0.z;
                    }
                }
                const float len = static_cast<float>(std::sqrt(static_cast<double>(sy * sy + sx * sx + sz * sz)));
                if (len == 0.0f) {
                    sx = 1.0f;
                    sy = 1.0f;
                    sz = 1.0f;
                }
                const float invLen = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(sy * sy + sx * sx + sz * sz)));
                mNormals[mVertsX * static_cast<uint32_t>(y) + static_cast<uint32_t>(x)] =
                    cTSNHoodTerrainVec3(sx * invLen, sy * invLen, sz * invLen);
            }
        }
        std::swap(curRow, prevRow);
    }
    mNormalsValid = 1;
}

// 0x4aefe0 (cdecl, 316 B): breadth-first Manhattan distance spread over a 2D byte grid starting from cells equal to
// `startVal`, propagating up to `steps` rounds (4-connected clamped cardinal neighbours). Returns the last level reached
// (or 0 when the grid is empty).
uint8_t __cdecl cTSNHoodTerrain::SpreadDistance(std::vector<std::vector<uint8_t>> *grid, uint8_t startVal, uint8_t steps)
{
    const int32_t rows = static_cast<int32_t>(grid->size());
    if (rows <= 0) return 0;
    const int32_t cols = static_cast<int32_t>((*grid)[0].size());
    if (cols <= 0) return 0;
    const uint8_t limit = static_cast<uint8_t>(startVal + steps);
    uint8_t cur = startVal;
    while (cur < limit) {
        const uint8_t next = static_cast<uint8_t>(cur + 1);
        bool changed = false;
        for (int32_t r = 0; r < rows; ++r) {
            for (int32_t c = 0; c < cols; ++c) {
                if ((*grid)[r][c] == cur) {
                    const int32_t rUp = r > 0 ? r - 1 : 0;
                    if (next < (*grid)[rUp][c]) {
                        (*grid)[rUp][c] = next;
                        changed = true;
                    }
                    const int32_t rDown = r + 1 < rows ? r + 1 : rows - 1;
                    if (next < (*grid)[rDown][c]) {
                        (*grid)[rDown][c] = next;
                        changed = true;
                    }
                    const int32_t cLeft = c > 0 ? c - 1 : 0;
                    if (next < (*grid)[r][cLeft]) {
                        (*grid)[r][cLeft] = next;
                        changed = true;
                    }
                    const int32_t cRight = c + 1 < cols ? c + 1 : cols - 1;
                    if (next < (*grid)[r][cRight]) {
                        (*grid)[r][cRight] = next;
                        changed = true;
                    }
                }
            }
        }
        if (!changed) return cur;
        cur = next;
    }
    return limit;
}

// 0x4ae410 (432 B): computes each vertex's proximity to roads in mLotRows (indexed [x][y], like mShoreRows): 0 on cells
// overlapping a road occupant (typeMask 2), spread up to gMaxRoadProximityValue via SpreadDistance, then quantised into
// 0..15 for the paint map table's column index.
void cTSNHoodTerrain::ComputeLotDistance()
{
    auto *const occ = static_cast<cITSNHoodOccupantManager *>(As<cITSGlobals>(TSGlobals())->GetOccupantManager());
    if (!occ) return;
    uint8_t nearest = 0xff;
    const uint8_t maxDist = MaxRoadProximityValue();
    for (uint32_t y = 0; y < mVertsY; ++y) {
        for (uint32_t x = 0; x < mVertsX; ++x) {
            bool hasRoad = false;
            if (x < mWidth && y < mHeight) {
                const int32_t cellRect[4] = {static_cast<int32_t>(x), static_cast<int32_t>(y),
                                             static_cast<int32_t>(x + 1), static_cast<int32_t>(y + 1)};
                hasRoad = occ->FindOccupantsInRect(cellRect, kOccupantMaskRoad, nullptr);
            }
            if (hasRoad) {
                mLotRows[x][y] = 0;
                nearest = 0;
            } else {
                mLotRows[x][y] = maxDist;
            }
        }
    }
    if (nearest < maxDist) SpreadDistance(&mLotRows, nearest, static_cast<uint8_t>(maxDist - nearest - 1));
    const float scale = 16.0f / static_cast<float>(MaxRoadProximityValue());
    for (uint32_t y = 0; y < mVertsY; ++y) {
        for (uint32_t x = 0; x < mVertsX; ++x) {
            uint8_t val = static_cast<uint8_t>(RoundDown(static_cast<float>(mLotRows[x][y]) * scale));
            if (val > 0xf) val = 0xf;
            mLotRows[x][y] = val;
        }
    }
}

// 0x4ae5c0 (ret 0xc, 445 B): populates `locked` with one bit per vertex in `rect` (row-major). When `lockLots` is true,
// locks any vertex whose clamped 3x3 neighbourhood overlaps any occupant (typeMask 0xf) or any lot.
void cTSNHoodTerrain::MarkLocked(const int32_t *rect, std::vector<bool> *locked, bool lockLots)
{
    const uint32_t count = static_cast<uint32_t>((rect[3] - rect[1] + 1) * (rect[2] - rect[0] + 1));
    locked->clear();
    locked->resize(count, false);
    if (!lockLots) return;
    cITSGlobals *const globals = As<cITSGlobals>(TSGlobals());
    auto *const occ = static_cast<cITSNHoodOccupantManager *>(globals->GetOccupantManager());
    cITSNeighborhood *const hood = globals->GetNeighborhood();
    if (!occ || !hood) return;
    uint32_t bit = 0;
    for (int32_t y = rect[1]; y <= rect[3]; ++y) {
        for (int32_t x = rect[0]; x <= rect[2]; ++x) {
            int32_t query[4];
            query[0] = (x - 1 < 0) ? 0 : (static_cast<uint32_t>(x - 1) >= mVertsX ? static_cast<int32_t>(mVertsX - 1) : x - 1);
            query[1] = (y - 1 < 0) ? 0 : (static_cast<uint32_t>(y - 1) >= mVertsY ? static_cast<int32_t>(mVertsY - 1) : y - 1);
            query[2] = (x + 1 < 0) ? 0 : (static_cast<uint32_t>(x + 1) >= mVertsX ? static_cast<int32_t>(mVertsX - 1) : x + 1);
            query[3] = (y + 1 < 0) ? 0 : (static_cast<uint32_t>(y + 1) >= mVertsY ? static_cast<int32_t>(mVertsY - 1) : y + 1);
            if (occ->FindOccupantsInRect(query, kOccupantMaskAll, nullptr) || hood->FindLotOverlapping(query) != nullptr)
                (*locked)[bit] = true;
            ++bit;
        }
    }
}

// 0x4ad370 (ret 0x10, 209 B): records `weight` (scaled to 1..256) for `type` in vertex (x, y)'s 3-layer paint list,
// keeping the maximum weight for an existing type, filling the first empty slot, or evicting the smallest weight when full.
void cTSNHoodTerrain::AddPaintWeight(int32_t x, int32_t y, uint8_t type, float weight)
{
    cTSNHoodTerrainPaintLayer *const layers = mPaint[mVertsX * static_cast<uint32_t>(y) + static_cast<uint32_t>(x)].mLayers;
    const uint16_t scaled = static_cast<uint16_t>(static_cast<int32_t>(weight * 255.0f + 1.0f));
    for (int i = 0; i < 3; ++i) {
        if (layers[i].mType == 0) {
            layers[i].mWeight = scaled;
            layers[i].mType = type;
            return;
        }
        if (layers[i].mType == type) {
            if (scaled > layers[i].mWeight) layers[i].mWeight = scaled;
            return;
        }
    }
    uint32_t minIdx = 0;
    uint16_t minWeight = layers[0].mWeight;
    if (layers[1].mWeight < minWeight) {
        minWeight = layers[1].mWeight;
        minIdx = 1;
    }
    if (layers[2].mWeight < minWeight) {
        minWeight = layers[2].mWeight;
        minIdx = 2;
    }
    if (minWeight < scaled) {
        layers[minIdx].mType = type;
        layers[minIdx].mWeight = scaled;
    }
}

// 0x4ae7f0 (1,211 B): computes per-vertex terrain paint weights from slope (cliff), shore proximity/altitude (beach), or
// the active terrain type's 32x16 altitude/road-proximity paint map, splatting each non-cliff type over its falloff radius.
void cTSNHoodTerrain::ComputePaintWeights()
{
    const float beachMaxHeight = mWaterLevel + MaxBeachAltitude();
    const float altScale = 31.0f / HeightRangeForTemp();
    const float waterDepthThreshold = WaterDepthThresholdForPaint();
    const float cliffCosMin = CliffCosMin();
    const float cliffCosMax = CliffCosMax();
    const float cliffInvRange = CliffInvRange();
    const uint8_t maxBeachWidth = MaxBeachWidthInCells();
    // ORIGINAL-BUG: 0x4ae80f dereferences mTerrainType without a null check (reachable if no terrain INI was loaded).
    const cTSNHoodTerrainTypeEntry *const typeEntry = mTerrainType;
    for (uint32_t y = 0; y < mVertsY; ++y) {
        for (uint32_t x = 0; x < mVertsX; ++x) {
            const float height = GetHeightAt(static_cast<int32_t>(x), static_cast<int32_t>(y));
            const float depth = GetWaterDepthAt(x, y);
            if (depth > waterDepthThreshold) continue;
            bool isSplat = true;
            bool checkWaterDepth = true;
            uint32_t paintId = 0;
            float cliffWeight = 0.0f;
            const float nz = std::fabs(mNormals[mVertsX * y + x].z);
            if (nz < cliffCosMin) {
                cliffWeight = (nz > cliffCosMax) ? (cliffCosMin - nz) * cliffInvRange : 1.0f;
                isSplat = false;
                paintId = typeEntry->mCliffPaintId;
            } else if (mShoreRows[x][y] <= maxBeachWidth && height <= beachMaxHeight) {
                paintId = typeEntry->mBeachPaintId;
                AddPaintWeight(static_cast<int32_t>(x), static_cast<int32_t>(y), static_cast<uint8_t>(paintId), 1.0f);
                checkWaterDepth = false;
            } else {
                int32_t altRow = 31 - RoundDown((height - mWaterLevel) * altScale);
                if (altRow < 0)
                    altRow = 0;
                else if (altRow > 31)
                    altRow = 31;
                paintId = typeEntry->mPaintMap[altRow][mLotRows[x][y]];
            }
            const uint8_t paintByte = static_cast<uint8_t>(paintId);
            cTSNHoodTerrainPaintInfo *const info = FindType(paintByte);
            if (!info) continue;
            if (!isSplat) {
                const float w = cliffWeight * info->mWeightMultiplier;
                if (w > 0.0f) AddPaintWeight(static_cast<int32_t>(x), static_cast<int32_t>(y), paintByte, w);
            } else {
                const int32_t radius = info->mRadiusCells;
                const float maxDist = info->mMaxDistance;
                int32_t x0 = static_cast<int32_t>(x) - radius;
                if (x0 < 0) x0 = 0;
                int32_t x1 = static_cast<int32_t>(x) + radius;
                if (static_cast<uint32_t>(x1) > mVertsX - 1) x1 = static_cast<int32_t>(mVertsX - 1);
                int32_t y0 = static_cast<int32_t>(y) - radius;
                if (y0 < 0) y0 = 0;
                int32_t y1 = static_cast<int32_t>(y) + radius;
                if (static_cast<uint32_t>(y1) > mVertsY - 1) y1 = static_cast<int32_t>(mVertsY - 1);
                for (int32_t sy = y0; sy <= y1; ++sy) {
                    for (int32_t sx = x0; sx <= x1; ++sx) {
                        const float sDepth = GetWaterDepthAt(static_cast<uint32_t>(sx), static_cast<uint32_t>(sy));
                        if (checkWaterDepth && sDepth > waterDepthThreshold) continue;
                        const float sHeight = GetHeightAt(sx, sy);
                        if (sHeight > beachMaxHeight || mShoreRows[sx][sy] > maxBeachWidth || sDepth > 0.0f) {
                            const int32_t dx = sx - static_cast<int32_t>(x);
                            const int32_t dy = sy - static_cast<int32_t>(y);
                            const float dist = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)) *
                                                                  static_cast<double>(mCellSize));
                            if (dist < maxDist) {
                                const float w = info->mFalloffCurve.Evaluate(dist) * info->mWeightMultiplier;
                                if (w > 0.0f) AddPaintWeight(sx, sy, paintByte, w);
                            }
                        }
                    }
                }
            }
        }
    }
}

// 0x4aee30 (ret 4, EH, 432 B): flattens vertices under `lotId` to the lot's elevation (unless its base lot has flag 0x80),
// skipping any vertex whose 3x3 neighbourhood overlaps a road occupant (typeMask 2) or any lot record whose pointer bits
// differ from `lotId` (see ORIGINAL-BUG below).
void cTSNHoodTerrain::FlattenUnderLot(int32_t lotId)
{
    cITSGlobals *const globals = As<cITSGlobals>(TSGlobals());
    cITSNeighborhood *const hood = globals->GetNeighborhood();
    auto *const lot = static_cast<cITSLotInfo *>(hood->GetLot(lotId));
    if (!lot) return;
    // ORIGINAL-BUG: 0x4aee7e..0x4aee8d dereferences lot->GetBaseLotInfo() without a null check.
    auto *const base = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    if (base->HasFlags(kLotFlagNoFlatten)) return;
    auto *const occ = static_cast<cITSNHoodOccupantManager *>(globals->GetOccupantManager());
    if (!occ) return;
    int32_t bounds[4];
    lot->GetBounds(bounds);
    if (static_cast<uint32_t>(bounds[0]) >= mVertsX || static_cast<uint32_t>(bounds[1]) >= mVertsY ||
        static_cast<uint32_t>(bounds[2]) >= mVertsX || static_cast<uint32_t>(bounds[3]) >= mVertsY)
        return;
    LotRecordVector overlapping;
    const float elevation = lot->GetElevation();
    for (int32_t y = bounds[1]; y <= bounds[3]; ++y) {
        for (int32_t x = bounds[0]; x <= bounds[2]; ++x) {
            const int32_t query[4] = {x - 1, y - 1, x + 1, y + 1};
            hood->CollectLotsOverlapping(query, &overlapping);
            bool hasOtherLot = false;
            // ORIGINAL-BUG: 0x4aef68 compares overlap-list record pointer bits against lotId (CollectLotsOverlapping
            // returns lot record pointers, not integer IDs).
            for (void *entry : overlapping) {
                int32_t entryWord = 0;
                std::memcpy(&entryWord, &entry, sizeof(entryWord));
                if (entryWord != lotId) {
                    hasOtherLot = true;
                    break;
                }
            }
            if (!hasOtherLot && !occ->FindOccupantsInRect(query, kOccupantMaskRoad, nullptr))
                SetHeightAt(static_cast<uint32_t>(x), static_cast<uint32_t>(y), elevation, true);
        }
    }
}

// 0x4ad450 (cdecl, EH, 1,299 B): INI callback for [PaintInfos]. Key = paint id, value = "weight, name, flag, altName, curve".
void __cdecl cTSNHoodTerrain::ParsePaintInfoCallback(const cIGZString *key, const cIGZString *value, void *)
{
    cRZString remaining;
    remaining.mString.assign(value->ToChar(), value->Strlen());
    const uint8_t id = static_cast<uint8_t>(StringKeyParser::ParseNumber(key->ToChar()));
    cTSNHoodTerrainPaintInfo &info = NHoodPaintInfos()[id];
    if (MaxTypeId() < id) MaxTypeId() = id;
    cRZString weightTok;
    rzini::SplitOff(remaining, ",", weightTok);
    info.mWeightMultiplier = static_cast<float>(rztext::ParseDouble(weightTok.ToChar()));
    cRZString nameTok;
    rzini::SplitOff(remaining, ",", nameTok);
    info.mName.mString.assign(nameTok.mString);
    rzini::TrimBoth(info.mName);
    cRZString flagTok;
    rzini::SplitOff(remaining, ",", flagTok);
    info.mFlag = static_cast<uint8_t>(StringKeyParser::ParseNumber(flagTok.ToChar()));
    cRZString altTok;
    rzini::SplitOff(remaining, ",", altTok);
    info.mAltName.mString.assign(altTok.mString);
    rzini::TrimBoth(info.mAltName);
    info.mFalloffCurve.ParseFromString(remaining);
    std::vector<startupobj::CurvePoint> points;
    GetCurvePoints(info.mFalloffCurve, points);
    if (!points.empty()) {
        const float maxDist = points.back().x;
        info.mMaxDistance = maxDist;
        info.mRadiusCells = static_cast<int32_t>(std::ceil(static_cast<double>(maxDist / 10.0f)));
    }
}

// 0x4ad970 (cdecl, EH, 471 B): INI callback for [PaintMapTable_<type>]. Key = row index (0..31), value = 16 comma-separated ids.
void __cdecl cTSNHoodTerrain::ParsePaintMapRowCallback(const cIGZString *key, const cIGZString *value, void *userData)
{
    cRZString remaining;
    remaining.mString.assign(value->ToChar(), value->Strlen());
    // ORIGINAL-BUG: 0x4ada0d..0x4ada1a indexes paintMap[row] without bounds checking (rows > 31 write past the 0x828-byte entry).
    const uint32_t row = StringKeyParser::ParseNumber(key->ToChar());
    auto *const paintMap = static_cast<uint32_t (*)[16]>(userData);
    cRZString token;
    for (int col = 0; col < 16; ++col) {
        rzini::SplitOff(remaining, ",", token);
        paintMap[row][col] = StringKeyParser::ParseNumber(token.ToChar());
    }
}

// 0x4adb50 (cdecl, EH, 786 B): INI callback for [TerrainTypeInfos]. Key = type name, value = "cliffPaintId, beachPaintId".
void __cdecl cTSNHoodTerrain::ParseTerrainTypeInfoCallback(const cIGZString *key, const cIGZString *value, void *)
{
    cRZString remaining;
    remaining.mString.assign(value->ToChar(), value->Strlen());
    cTSNHoodTerrainTypeEntry entry;
    entry.mName.mString.assign(key->ToChar(), key->Strlen());
    cRZString cliffTok;
    rzini::SplitOff(remaining, ",", cliffTok);
    entry.mCliffPaintId = StringKeyParser::ParseNumber(cliffTok.ToChar());
    entry.mBeachPaintId = StringKeyParser::ParseNumber(remaining.ToChar());
    TerrainTypes().push_back(entry);
}

// 0x4b0c00 (cdecl, EH, 4,351 B): loads terrain paint infos, terrain types, paint map tables, and tunables from the INI
// files listed by app option 0x4c4f2aeb (walked last to first so earlier paths override later ones).
void __cdecl cTSNHoodTerrain::LoadTerrainTypes()
{
    cRZString value;
    cRZIniFile ini;
    cRZString path;
    bool loadedAny = false;
    NHoodPaintInfos().clear();

    appdebugger::ListHeader list{nullptr, 0};
    auto *const sentinel = static_cast<IniPathNode *>(appdebugger::AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    list.mHead = sentinel;
    appinit::GetAppOptionList(kTerrainIniOptionId, &list, 1, 0, 0xffffffffu);
    if (sentinel->mNext != sentinel) {
        IniPathNode *cursor = sentinel;
        do {
            IniPathNode *const node = cursor->mPrev;
            path.mString.assign(node->mText.c_str());
            if (cRZFile::PathExists(*path.AsInterface())) {
                loadedAny = true;
                ini.cRZIniFile::SetPath(*path.AsInterface());
                {
                    cRZString section("PaintInfos");
                    ini.cRZIniFile::ForEachKey(*section.AsInterface(), &ParsePaintInfoCallback, nullptr);
                }
                TerrainTypes().clear();
                {
                    cRZString section("TerrainTypeInfos");
                    ini.cRZIniFile::ForEachKey(*section.AsInterface(), &ParseTerrainTypeInfoCallback, nullptr);
                }
                for (cTSNHoodTerrainTypeEntry &entry : TerrainTypes()) {
                    cRZString section;
                    section.mString = std::string("PaintMapTable_") + entry.mName.mString;
                    ini.cRZIniFile::ForEachKey(*section.AsInterface(), &ParsePaintMapRowCallback, entry.mPaintMap);
                }
                if (ReadIniTunable(ini, "MaxBeachAltitude", value))
                    MaxBeachAltitude() = static_cast<float>(rztext::ParseDouble(value.ToChar()));
                if (ReadIniTunable(ini, "MaxBeachWidthInCells", value))
                    MaxBeachWidthInCells() = static_cast<uint8_t>(StringKeyParser::ParseNumber(value.ToChar()));
                if (ReadIniTunable(ini, "HeightRangeForTemperatureDistribution", value))
                    HeightRangeForTemp() = static_cast<float>(rztext::ParseDouble(value.ToChar()));
                const float degMin = ReadIniTunable(ini, "CliffAngleMin", value)
                                         ? static_cast<float>(rztext::ParseDouble(value.ToChar()))
                                         : 35.0f;
                CliffCosMin() = static_cast<float>(std::cos(static_cast<double>(degMin * kPiApprox / 180.0f)));
                const float degMax = ReadIniTunable(ini, "CliffAngleMax", value)
                                         ? static_cast<float>(rztext::ParseDouble(value.ToChar()))
                                         : 55.0f;
                CliffCosMax() = static_cast<float>(std::cos(static_cast<double>(degMax * kPiApprox / 180.0f)));
                CliffInvRange() = (CliffCosMin() <= CliffCosMax()) ? 0.0f : (1.0f / (CliffCosMin() - CliffCosMax()));
                if (ReadIniTunable(ini, "WaterDepthThresholdForPaint", value))
                    WaterDepthThresholdForPaint() = static_cast<float>(rztext::ParseDouble(value.ToChar()));
                if (ReadIniTunable(ini, "MaxRoadProximityValue", value))
                    MaxRoadProximityValue() = static_cast<uint8_t>(StringKeyParser::ParseNumber(value.ToChar()));
            }
            cursor = node;
        } while (cursor != sentinel->mNext);
        if (loadedAny) TypesLoaded() = 1;
    }
    appdebugger::DestroyStringListNodes(&list, list.mHead);
    FreeThroughAllocatorService(list.mHead, 1);
}

// ---- adapters (the RVA hooks): bodies of this file ----

using Adapters = cTSNHoodTerrainAdapters;

void __fastcall Adapters::InvalidateRect(Self *self, void *, const uint32_t *rect)
{
    [[msvc::forceinline_calls]] return self->Self::InvalidateRect(rect);
}

void __fastcall Adapters::ResampleGrid(cITSNHoodTerrain *face, void *, int32_t step)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::ResampleGrid(step);
}

float __fastcall Adapters::GetInterpolatedHeight(cITSNHoodTerrain *face, void *, float x, float z)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetInterpolatedHeight(x, z);
}

void __fastcall Adapters::GetHeightRange(cITSNHoodTerrain *face, void *, const uint32_t *rect, float *minHeight, float *maxHeight)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetHeightRange(rect, minHeight, maxHeight);
}

void __fastcall Adapters::UpdateNormals(cITSNHoodTerrain *face, void *, bool force)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::UpdateNormals(force);
}

void __fastcall Adapters::RebuildDerivedMaps(cITSNHoodTerrain *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::RebuildDerivedMaps();
}

bool __fastcall Adapters::SetTerrainType(cITSNHoodTerrain *face, void *, cIGZString *name)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SetTerrainType(name);
}

void __fastcall Adapters::SetVertexFlag(cITSNHoodTerrain *face, void *, const uint32_t *vertex, bool set, bool sendNow)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SetVertexFlag(vertex, set, sendNow);
}

void __fastcall Adapters::GetVertexTerrainTypes(cITSNHoodTerrain *face, void *, uint32_t x, uint32_t y, TerrainTypeIdVector *out)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetVertexTerrainTypes(x, y, out);
}

void __fastcall Adapters::GetRectTerrainTypes(cITSNHoodTerrain *face, void *, const uint32_t *rect, TerrainTypeIdVector *out)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetRectTerrainTypes(rect, out);
}

uint8_t __fastcall Adapters::GetVertexTypeWeight(cITSNHoodTerrain *face, void *, uint32_t type, uint32_t x, uint32_t y)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetVertexTypeWeight(type, x, y);
}

void __fastcall Adapters::GetRectTypeWeights(cITSNHoodTerrain *face, void *, const uint32_t *rect, TerrainTypeIdVector *out, uint32_t count)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetRectTypeWeights(rect, out, count);
}

uint8_t *__fastcall Adapters::GetTypeWeightMap(cITSNHoodTerrain *face, void *, uint8_t type)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetTypeWeightMap(type);
}

void __fastcall Adapters::GetTerrainTypeIds(cITSNHoodTerrain *face, void *, TerrainTypeIdVector *out)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetTerrainTypeIds(out);
}

bool __fastcall Adapters::GetTypeName(cITSNHoodTerrain *face, void *, uint8_t type, cIGZString *out)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetTypeName(type, out);
}

bool __fastcall Adapters::GetTypeAltName(cITSNHoodTerrain *face, void *, uint8_t type, cIGZString *out)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetTypeAltName(type, out);
}

uint8_t __fastcall Adapters::GetTypeFlag(cITSNHoodTerrain *face, void *, uint8_t type)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetTypeFlag(type);
}

void __fastcall Adapters::SlopeRect(cITSNHoodTerrain *face, void *, const int32_t *rect, float angleDegrees, int32_t passes, float strength, uint32_t lockLots)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SlopeRect(rect, angleDegrees, passes, strength, lockLots);
}

void __fastcall Adapters::ImportHeights(cITSNHoodTerrain *face, void *, cITSLotInfo *lot)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::ImportHeights(lot);
}

void __fastcall Adapters::RaiseRect(cITSNHoodTerrain *face, void *, const uint32_t *rect, float delta)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::RaiseRect(rect, delta);
}

void __fastcall Adapters::SetRectHeight(cITSNHoodTerrain *face, void *, const uint32_t *rect, float height)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SetRectHeight(rect, height);
}

bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::DoMessage(message);
}
