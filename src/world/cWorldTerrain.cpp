#include "world/cWorldTerrain.h"

#include "world/cLotEdgeHelper.h"

#include "app/AppInit.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZSerializable.h"
#include "ifaces/cITSBaseLotInfo.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/RZMessageServer.h"
#include "rz/RZTextParse.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/nGZLog.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSCatalogProduct.h" // cITSProductTerrainPaint
#include "ts/cTSCatalog.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "world/TSWorld.h"

#include <algorithm>
#include <bit>
#include <cfloat>

namespace nTSWorld {
namespace {

constexpr uint32_t kRecordVersion = 7;
constexpr uint32_t kHeightsInstance = 0x3b76;
constexpr uint32_t kLayerInstance = 0x5cbc; // one per layer from here
constexpr uint32_t kPaintInstance = 0x5cee;
constexpr uint32_t kPersistService = 0x56b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;
constexpr uint32_t kHeightChangeMessage = 0xcb7042a4;
constexpr uint32_t kPaintRemovedMessage = 0xdd;
constexpr uint32_t kContentDirectories = 0xc4f28ba;
constexpr uint8_t kNoPaint = 0xff;
constexpr int32_t kNeighbourX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr int32_t kNeighbourY[8] = {0, -1, -1, -1, 0, 1, 1, 1};

// Calls visit(x, y) for every paint vertex of one of a tile's four triangles, row by row.
template <class Visit> void ForEachInTileQuarter(const TerrainTileQuarter &quarter, Visit visit)
{
    const int32_t x0 = quarter.x * 4, x1 = x0 + 4;
    const int32_t y0 = quarter.y * 4, y1 = y0 + 4;
    const int32_t middle = y0 + 2;
    if (quarter.side > 3) return;
    const int32_t first = quarter.side == 1 ? middle : y0;
    const int32_t last = quarter.side == 3 ? middle : y1;
    for (int32_t y = first; y <= last; ++y) {
        const int32_t row = y - y0;
        int32_t from = x0, to = x1;
        switch (quarter.side) {
        case 0: to = y <= middle ? x0 + row : x1 - row; break;
        case 1: from = x1 - row; to = x0 + row; break;
        case 2: from = y <= middle ? x1 - row : x0 + row; break;
        default: from = x0 + row; to = x1 - row; break;
        }
        for (int32_t x = from; x <= to; ++x) visit(x, y);
    }
}

// Takes `slot` out of a vertex's layers, the later ones moving down.
void RemoveSlot(tVertPaintInfo &vertex, int32_t slot)
{
    for (int32_t i = slot; i < 2; ++i) vertex.mPaint[i] = vertex.mPaint[i + 1];
    vertex.mPaint[2] = kNoPaint;
}

// The persist system, held for one save or load.
class PersistSystemRef {
public:
    PersistSystemRef()
    {
        void *raw = nullptr;
        if (cIGZFrameWork *const framework = RZFramework()) {
            framework->GetSystemService(kPersistService, kPersistSystemIid, &raw);
        }
        mSystem = static_cast<ifaces::cITSPersistSystem *>(raw);
    }
    PersistSystemRef(const PersistSystemRef &) = delete;
    PersistSystemRef &operator=(const PersistSystemRef &) = delete;
    ~PersistSystemRef()
    {
        if (mSystem) mSystem->Release();
    }
    ifaces::cITSPersistSystem *operator->() const { return mSystem; }

private:
    ifaces::cITSPersistSystem *mSystem = nullptr;
};

// nTSWorld::cWaterElevationChange (iid 0x4b70433e), as the height-change message carries it.
class cWaterElevationChangeData : public cIGZUnknown {
public:
    cWaterElevationChangeData(int32_t x, int32_t y, float value) : mX(x), mY(y), mValue(value) {}
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != 0x4b70433e && (out == nullptr || riid != 1)) return false;
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override
    {
        if (mRefCount > 1) return --mRefCount;
        delete this;
        return 0;
    }

    uint32_t mRefCount = 0;
    int32_t mX, mY;
    float mValue;
};
static_assert(sizeof(cWaterElevationChangeData) == 0x14);

cITSCatalog *Catalog() { return static_cast<cITSCatalog *>(TSGlobals()->GetCatalog()); }

cITSLotInfo *LotOf(int32_t lotId)
{
    auto *const neighbourhood = static_cast<cITSNeighborhood *>(TSGlobals()->GetNeighborhood());
    return static_cast<cITSLotInfo *>(neighbourhood->GetLot(lotId));
}

// A standard message of `type`, one reference held.
cRZMessage2Standard *NewMessage(uint32_t type)
{
    auto *const message = new cRZMessage2Standard; // null when the allocation failed
    if (message) message->AddRef();
    message->SetType(type); // used unchecked, as the original does
    return message;
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

} // namespace

size_t cWorldTerrain::PaintNameHash::operator()(const cRZString &name) const
{
    return nGZLog::HashChars(name.ToChar());
}

bool cWorldTerrain::PaintNameEqual::operator()(const cRZString &a, const cRZString &b) const
{
    return a.IsEqual(&b, true);
}

cWorldTerrain::cWorldTerrain()
{
    mRandom.ConstructAt(0xffffffff, 0x8012ce);
}

cWorldTerrain::~cWorldTerrain() noexcept = default;

cIWorldTerrain *__cdecl cWorldTerrain::Create() { return new cWorldTerrain; }

bool cWorldTerrain::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == 0xe4fda3d4) {
        *out = static_cast<cIGZSerializable *>(this);
    } else if (riid == 0xeb589762) {
        *out = static_cast<cIWorldTerrain *>(this);
    } else {
        return rz::cRZUnknown::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

bool __fastcall cWorldTerrain::QueryInterfaceEntry(void *self, void *, uint32_t riid, void **out)
{
    return static_cast<cWorldTerrain *>(static_cast<rz::cRZUnknown *>(self))->cWorldTerrain::QueryInterface(riid, out);
}

uint32_t cWorldTerrain::GetGZCLSID() { return kClassId; }

bool cWorldTerrain::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kRecordVersion);
    stream->SetUint32(mWidth);
    stream->SetUint32(mHeight);
    stream->SetGZStr(&mBasePaintName);
    stream->SetUint32(static_cast<uint32_t>(mLayers.size()));
    for (PaintLayer &layer : mLayers) stream->SetGZStr(&layer.mName);
    return true;
}

bool cWorldTerrain::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0;
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    uint32_t version = 0;
    stream->GetUint32(&version);
    mVersion = version;
    if (version - 1 >= kRecordVersion) return false;
    mDropLotTexturePaint = version < 5;
    // The paint array's reader goes by this (c2DArray<tVertPaintInfo>::Read).
    gTerrainReadVersion = version;
    if (version > 1) {
        stream->GetUint32(reinterpret_cast<uint32_t *>(&mWidth));
        stream->GetUint32(reinterpret_cast<uint32_t *>(&mHeight));
        SetBounds();
    }
    if (version < 3) {
        uint32_t unused = 0;
        stream->GetUint32(&unused);
        return true;
    }
    stream->GetGZStr(&mBasePaintName);
    uint32_t count = 0;
    stream->GetUint32(&count);
    mLayers.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        cRZString name;
        stream->GetGZStr(&name);
        GetPaintLayer(name);
    }
    return true;
}

bool cWorldTerrain::Init()
{
    ReadWaterParameters();
    void *raw = nullptr;
    if (cIGZFrameWork *const framework = RZFramework()) {
        framework->GetSystemService(cWorldDB::kServiceId, cWorldDB::kIid, &raw);
    }
    auto *const world = static_cast<cIWorldDB *>(raw);
    mWorld.Assign(world);
    if (world) world->Release();
    mHeights.Assign(new c2DArray<float>);
    return true;
}

bool cWorldTerrain::Shutdown()
{
    if (mLoaded) Clear();
    mWorld.Clear();
    return true;
}

void cWorldTerrain::Clear()
{
    if (!mLoaded) return;
    mLayerByName.clear();
    mLayers.clear();
    mPaint.Resize(0, 0);
    mBasePaintName = "";
    mLoaded = false;
}

bool cWorldTerrain::Write(void *segment)
{
    PersistSystemRef persist;
    persist->WriteResourceToFileRef(As<ifaces::cIGZSerializable>(static_cast<cIGZSerializable *>(this)), segment, 0);
    persist->WriteResourceToFileRef(As<ifaces::cIGZSerializable>(mHeights.Get()), segment, kHeightsInstance);
    WritePaint(segment);
    return true;
}

void cWorldTerrain::WritePaint(void *segment)
{
    PersistSystemRef persist;
    for (int32_t i = 0; i < static_cast<int32_t>(mLayers.size()); ++i) {
        persist->WriteResourceToFileRef(As<ifaces::cIGZSerializable>(&mLayers[i].mWeights), segment, kLayerInstance + i);
    }
    persist->WriteResourceToFileRef(As<ifaces::cIGZSerializable>(&mPaint), segment, kPaintInstance);
}

bool cWorldTerrain::Load(void *segment, cITSLotInfo *lot)
{
    PersistSystemRef persist;
    if (mLoaded) Clear();
    persist->ReadResourceFromSegment(static_cast<cIGZSerializable *>(this), segment, 0, 0);
    if (persist->ReadResourceFromSegment(mHeights.Get(), segment, kHeightsInstance, 0) != 0) ResetHeights();
    MakeWaterFlags();
    ReadPaint(segment);
    if (mDropLotTexturePaint) DropOldLotTexturePaint();
    DropMissingPaint();
    ResolveBasePaint();
    mBaseLayer = GetPaintLayer(cRZString("terrain-cliff"));
    mLoaded = true;
    if (lot && lot->GetLotNumber() != 0 && mVersion < kRecordVersion) {
        As<ifaces::cITSBaseLotInfo>(lot->GetBaseLotInfo())->ClearFlags(1);
    }
    return true;
}

void cWorldTerrain::ReadPaint(void *segment)
{
    PersistSystemRef persist;
    for (int32_t i = 0; i < static_cast<int32_t>(mLayers.size()); ++i) {
        persist->ReadResourceFromSegment(&mLayers[i].mWeights, segment, kLayerInstance + i, 0);
    }
    if (persist->ReadResourceFromSegment(&mPaint, segment, kPaintInstance, 0) != 0) {
        mPaint.Resize(mPaintWidth, mPaintHeight);
    }
}

bool cWorldTerrain::CreateForLot(int32_t lotId, void *)
{
    if (mLoaded) Clear();
    cITSLotInfo *const lot = LotOf(lotId);
    mWidth = mWorld->GetWidth();
    mHeight = mWorld->GetHeight();
    SetBounds();
    ResetHeights();
    MakeWaterFlags();
    mBaseLayer = GetPaintLayer(cRZString("terrain-cliff"));
    mPaint.Resize(mPaintWidth, mPaintHeight);
    PaintLotTerrain(lot);
    ResolveBasePaint();
    mLoaded = true;
    return true;
}

bool cWorldTerrain::CreateFromSegment(int32_t lotId, void *segment)
{
    if (mLoaded) Clear();
    cITSLotInfo *const lot = LotOf(lotId);
    Load(segment, lot);
    mWidth = mWorld->GetWidth();
    mHeight = mWorld->GetHeight();
    SetBounds();
    ResetHeights();
    MakeWaterFlags();
    PaintLotTerrain(lot);
    ResolveBasePaint();
    mLoaded = true;
    // The segment's paint turned to the lot's rotation.
    cLotEdgeHelper fitter(mWorld.Get(), lotId);
    fitter.RotatePaint(&mPaint, &mLayers);
    return true;
}

void cWorldTerrain::SetBounds()
{
    mMaxX = mWidth;
    mMaxY = mHeight;
    mMinX = 0;
    mMinY = 0;
    mCornerCount = (mWidth + 1) * (mHeight + 1);
    mPaintMaxX = mWidth * 4;
    mPaintMaxY = mHeight * 4;
    mPaintWidth = mPaintMaxX + 1;
    mPaintHeight = mPaintMaxY + 1;
    mPaintCount = mPaintWidth * mPaintHeight;
}

void cWorldTerrain::SetSize(int32_t width, int32_t height)
{
    mWidth = width;
    mHeight = height;
    SetBounds();
}

bool cWorldTerrain::InBounds(int32_t x, int32_t y) const
{
    return static_cast<uint32_t>(x) >= static_cast<uint32_t>(mMinX)
        && static_cast<uint32_t>(x) <= static_cast<uint32_t>(mMaxX)
        && static_cast<uint32_t>(y) >= static_cast<uint32_t>(mMinY)
        && static_cast<uint32_t>(y) <= static_cast<uint32_t>(mMaxY);
}

void cWorldTerrain::SetHeight(int32_t x, int32_t y, float height)
{
    if (!InBounds(x, y)) return;
    HeightOf(x, y) = height;
    PostHeightChange(x, y, height);
}

void cWorldTerrain::PostHeightChange(int32_t x, int32_t y, float height)
{
    cIGZMessageServer2 *const server = MessageServer();
    cRZMessage2Standard *const message = NewMessage(kHeightChangeMessage);
    auto *const change = new cWaterElevationChangeData(x, y, height);
    change->AddRef();
    message->SetIGZUnknown(change);
    server->MessageSend(message);
    change->Release();
    message->Release();
}

float cWorldTerrain::GetHeightAt(float x, float y)
{
    if (!mWorld->IsInWorld(x, y)) return 0.0f;
    // The tile: round(v - 0.5) through the 1.5 * 2^23 bias, one up when that lands on v exactly.
    const auto tile = [](float v, int32_t max) {
        int32_t i = std::bit_cast<int32_t>(v - 0.5f + 12582912.0f) - 0x4b400000;
        if (static_cast<float>(i + 1) == v) ++i;
        return static_cast<uint32_t>(i) < static_cast<uint32_t>(max) ? i : max - 1;
    };
    const int32_t cx = tile(x, mMaxX), cy = tile(y, mMaxY);
    const float fx = x - static_cast<float>(cx), fy = y - static_cast<float>(cy);
    const float h00 = GetHeight(cx, cy);
    const float h11 = GetHeight(cx + 1, cy + 1);
    if (fy >= fx) {
        const float h01 = GetHeight(cx, cy + 1);
        return (h11 - h01) * fx + (h01 - h00) * fy + h00;
    }
    const float h10 = GetHeight(cx + 1, cy);
    return (h11 - h10) * fy + (h10 - h00) * fx + h00;
}

float cWorldTerrain::GetHeight(int32_t x, int32_t y) { return InBounds(x, y) ? HeightOf(x, y) : 0.0f; }

bool cWorldTerrain::IsAboveGround(int32_t x, int32_t y)
{
    return mWorld->GetGroundElevation(x, y) < HeightOf(x, y);
}

bool cWorldTerrain::IsWater(int32_t x, int32_t y)
{
    return mWorld->GetGroundElevation(x, y) - HeightOf(x, y) <= sWaterDepthThreshold;
}

float cWorldTerrain::GetWaterSurfaceOffset() { return sWaterSurfaceOffset; }

float cWorldTerrain::GetWaterDepthThreshold() { return sWaterDepthThreshold; }

void cWorldTerrain::ResetHeights()
{
    mHeights->Resize(mWidth + 1, mHeight + 1);
    for (uint32_t x = mMinX; x <= static_cast<uint32_t>(mMaxX); ++x) {
        for (uint32_t y = mMinY; y <= static_cast<uint32_t>(mMaxY); ++y) {
            HeightOf(x, y) = mWorld->GetGroundElevation(x, y) - sWaterSurfaceOffset;
        }
    }
}

void cWorldTerrain::MakeWaterFlags()
{
    mWaterFlags.Assign(new c2DArray<uint8_t>);
    mWaterFlags->Resize(mWidth + 1, mHeight + 1);
    for (uint32_t x = mMinX; x <= static_cast<uint32_t>(mMaxX); ++x) {
        for (uint32_t y = mMinY; y <= static_cast<uint32_t>(mMaxY); ++y) {
            const bool water = sWaterDepthThreshold >= mWorld->GetGroundElevation(x, y) - HeightOf(x, y);
            mWaterFlags->mData[mWaterFlags->mWidth * y + x] = water ? WaterVertex::kWater : 0;
        }
    }
}

bool cWorldTerrain::HasWaterFlag(int32_t x, int32_t y, uint8_t mask) const
{
    return (mWaterFlags->mData[mWaterFlags->mWidth * y + x] & mask) != 0;
}

void cWorldTerrain::UpdateWater(const TerrainList<TerrainPoint> &points, bool flatten,
                                TerrainList<TerrainHeightChange> &changes)
{
    changes.clear();
    mWaterVertices.clear();
    mWaterIndex.clear();
    for (const TerrainPoint &point : points) {
        const int32_t index = FindWaterVertex(point.x, point.y, true);
        if (!flatten) mWaterVertices[index].flags |= WaterVertex::kWater;
    }
    if (flatten) DigFlattened();
    GrowWater();
    // Levelling adds vertices; only those present now are visited.
    const int32_t count = static_cast<int32_t>(mWaterVertices.size());
    for (int32_t i = 0; i < count; ++i) {
        if (mWaterVertices[i].flags & WaterVertex::kSettled) continue;
        if (mWaterVertices[i].flags & WaterVertex::kWater) LevelWaterBody(mWaterVertices[i]);
        else mWaterVertices[i].flags |= WaterVertex::kSettled;
    }
    SettleDryVertices();
    for (const WaterVertex &vertex : mWaterVertices) {
        RefreshWaterFlag(vertex.x, vertex.y);
        if (vertex.current != vertex.previous) {
            changes.push_back({vertex.x, vertex.y, vertex.previous, vertex.current});
            PostHeightChange(vertex.x, vertex.y, vertex.current);
        }
    }
}

int32_t cWorldTerrain::FindWaterVertex(int32_t x, int32_t y, bool create)
{
    const int32_t key = y * 0x10000 + x;
    const auto found = mWaterIndex.find(key);
    if (found != mWaterIndex.end()) return found->second;
    if (!create) return -1;
    const int32_t index = static_cast<int32_t>(mWaterVertices.size());
    mWaterIndex[key] = index;
    const float height = GetHeight(x, y);
    const float ground = mWorld->GetGroundElevation(x, y);
    mWaterVertices.push_back({x, y, ground, height, height, 0});
    return index;
}

void cWorldTerrain::RefreshWaterFlag(int32_t x, int32_t y)
{
    const float ground = mWorld->GetGroundElevation(x, y);
    const float height = GetHeight(x, y);
    uint8_t &flags = mWaterFlags->mData[mWaterFlags->mWidth * y + x];
    flags &= static_cast<uint8_t>(~WaterVertex::kWater);
    if (sWaterDepthThreshold >= ground - height) flags |= WaterVertex::kWater;
}

void cWorldTerrain::DigFlattened()
{
    for (WaterVertex &vertex : mWaterVertices) {
        if (!HasWaterFlag(vertex.x, vertex.y, WaterVertex::kWater)) {
            vertex.current = vertex.ground - sWaterSurfaceOffset;
            HeightOf(vertex.x, vertex.y) = vertex.current;
        }
        if (sWaterDepthThreshold >= vertex.ground - vertex.current) vertex.flags |= WaterVertex::kWater;
    }
}

void cWorldTerrain::GrowWater()
{
    TerrainList<TerrainPoint> ring, next;
    for (const WaterVertex &vertex : mWaterVertices) ring.push_back({vertex.x, vertex.y});
    do {
        GrowWaterRing(ring, next);
        ring.swap(next);
    } while (!ring.empty());
}

void cWorldTerrain::GrowWaterRing(const TerrainList<TerrainPoint> &from, TerrainList<TerrainPoint> &added)
{
    added.clear();
    for (const TerrainPoint &point : from) {
        for (int32_t d = 0; d < 8; ++d) {
            const int32_t x = point.x + kNeighbourX[d], y = point.y + kNeighbourY[d];
            if (!InBounds(x, y) || FindWaterVertex(x, y, false) >= 0 || !IsWater(x, y)) continue;
            const int32_t index = FindWaterVertex(x, y, true);
            mWaterVertices[index].flags |= WaterVertex::kWater;
            added.push_back({x, y});
        }
    }
}

void cWorldTerrain::LevelWaterBody(WaterVertex &seed)
{
    if (seed.flags & WaterVertex::kSettled) return;
    seed.flags |= WaterVertex::kSettled;
    TerrainList<TerrainPoint> body;
    body.push_back({seed.x, seed.y}); // `seed` is not used again: new vertices may move it
    float lowestShore = FLT_MAX;
    for (size_t i = 0; i < body.size(); ++i) {
        const TerrainPoint point = body[i];
        for (int32_t d = 0; d < 8; ++d) {
            const int32_t x = point.x + kNeighbourX[d], y = point.y + kNeighbourY[d];
            if (!InBounds(x, y)) continue;
            const int32_t found = FindWaterVertex(x, y, true);
            WaterVertex &neighbour = mWaterVertices[found];
            if (!(neighbour.flags & WaterVertex::kWater)) {
                const float ground = mWorld->GetGroundElevation(x, y);
                lowestShore = ground < lowestShore ? ground : lowestShore;
            } else if (!(neighbour.flags & WaterVertex::kSettled)) {
                neighbour.flags |= WaterVertex::kSettled;
                body.push_back({x, y});
            }
        }
    }
    const float level = lowestShore - sWaterDepthThreshold;
    for (const TerrainPoint &point : body) {
        WaterVertex &vertex = mWaterVertices[FindWaterVertex(point.x, point.y, false)];
        const float height =
            sWaterDepthThreshold >= vertex.ground - level ? level : vertex.ground - sWaterSurfaceOffset;
        vertex.current = height;
        if (height != vertex.previous) HeightOf(point.x, point.y) = height;
    }
}

void cWorldTerrain::SettleDryVertices()
{
    for (WaterVertex &vertex : mWaterVertices) {
        if (IsWater(vertex.x, vertex.y)) continue;
        float height = vertex.ground - sWaterSurfaceOffset;
        for (int32_t d = 0; d < 8; ++d) {
            const int32_t x = vertex.x + kNeighbourX[d], y = vertex.y + kNeighbourY[d];
            if (InBounds(x, y) && IsWater(x, y)) {
                height = HeightOf(x, y) - 0.1f;
                break;
            }
        }
        if (vertex.current != height) {
            vertex.current = height;
            HeightOf(vertex.x, vertex.y) = height;
        }
    }
}

uint8_t cWorldTerrain::GetPaintLayer(const cIGZString &name)
{
    const cRZString key(name.Data(), name.Strlen());
    const auto found = mLayerByName.find(key);
    if (found != mLayerByName.end()) return static_cast<uint8_t>(found->second);
    const int32_t index = static_cast<int32_t>(mLayers.size());
    mLayerByName[key] = index;
    mLayers.emplace_back();
    PaintLayer &layer = mLayers.back();
    layer.mName = key.ToChar();
    layer.mWeights.Resize(mPaintWidth, mPaintHeight);
    std::fill(layer.mWeights.mData.begin(), layer.mWeights.mData.end(), uint8_t(0));
    return static_cast<uint8_t>(index);
}

void cWorldTerrain::GetPaintLayerName(uint8_t layer, cIGZString *out) { *out = mLayers[layer].mName; }

uint32_t cWorldTerrain::GetPaintLayerCount() { return static_cast<uint32_t>(mLayers.size()); }

bool cWorldTerrain::UsesPaint(const cIGZString &name)
{
    const uint8_t layer = GetPaintLayer(name);
    for (int32_t y = 0; y <= mPaintMaxY; ++y) {
        for (int32_t x = 0; x <= mPaintMaxX; ++x) {
            const tVertPaintInfo &vertex = PaintOf(x, y);
            if (vertex.mPaint[0] == layer || vertex.mPaint[1] == layer || vertex.mPaint[2] == layer) return true;
        }
    }
    return false;
}

// The first slot when its layer is lighter than both others, else the lighter of the other two.
int32_t cWorldTerrain::FreeWeakestSlot(const tVertPaintInfo &vertex, int32_t x, int32_t y)
{
    const uint8_t second = WeightOf(vertex.mPaint[1], x, y);
    const uint8_t third = WeightOf(vertex.mPaint[2], x, y);
    int32_t slot = 0;
    if (WeightOf(vertex.mPaint[0], x, y) >= std::min(second, third)) slot = second < third ? 1 : 2;
    WeightOf(vertex.mPaint[slot], x, y) = 0;
    return slot;
}

void cWorldTerrain::AddPaint(uint8_t layer, int32_t x, int32_t y, uint8_t add, uint8_t reduceOthers)
{
    tVertPaintInfo &vertex = PaintOf(x, y);
    vertex.mFlag = 0;
    bool found = false;
    for (int32_t i = 0; i < 3 && vertex.mPaint[i] != kNoPaint;) {
        if (vertex.mPaint[i] == layer) {
            found = true;
            ++i;
            continue;
        }
        uint8_t &weight = WeightOf(vertex.mPaint[i], x, y);
        if (reduceOthers < weight) {
            weight = static_cast<uint8_t>(weight - reduceOthers);
            ++i;
        } else {
            weight = 0;
            RemoveSlot(vertex, i);
        }
    }
    if (!found) {
        int32_t slot = 0;
        while (slot < 3 && vertex.mPaint[slot] != kNoPaint) ++slot;
        if (slot == 3) slot = FreeWeakestSlot(vertex, x, y);
        vertex.mPaint[slot] = layer;
        WeightOf(layer, x, y) = 0;
    }
    uint8_t &weight = WeightOf(layer, x, y);
    weight = static_cast<uint8_t>(std::min(255, weight + add));
}

void cWorldTerrain::SetPaint(uint8_t layer, int32_t x, int32_t y, uint8_t value)
{
    if (value == 0) {
        RemovePaint(layer, x, y, 0xff);
        return;
    }
    tVertPaintInfo &vertex = PaintOf(x, y);
    vertex.mFlag = 0;
    int32_t slot = 0;
    while (slot < 3 && vertex.mPaint[slot] != kNoPaint && vertex.mPaint[slot] != layer) ++slot;
    const bool found = slot < 3 && vertex.mPaint[slot] == layer;
    if (slot == 3) slot = FreeWeakestSlot(vertex, x, y);
    if (!found) vertex.mPaint[slot] = layer;
    WeightOf(layer, x, y) = value;
}

void cWorldTerrain::ReducePaint(int32_t x, int32_t y, uint8_t amount)
{
    tVertPaintInfo &vertex = PaintOf(x, y);
    vertex.mFlag = 0;
    for (int32_t i = 0; i < 3 && vertex.mPaint[i] != kNoPaint;) {
        if (vertex.mPaint[i] == mBaseLayer) {
            ++i;
            continue;
        }
        uint8_t &weight = WeightOf(vertex.mPaint[i], x, y);
        if (weight > amount) {
            weight = static_cast<uint8_t>(weight - amount);
            ++i;
        } else {
            weight = 0;
            RemoveSlot(vertex, i);
        }
    }
}

void cWorldTerrain::ClearPaint(int32_t x, int32_t y)
{
    tVertPaintInfo &vertex = PaintOf(x, y);
    vertex.mFlag = 0;
    for (int32_t i = 0; i < 3 && vertex.mPaint[i] != kNoPaint; ++i) {
        WeightOf(vertex.mPaint[i], x, y) = 0;
        vertex.mPaint[i] = kNoPaint;
    }
}

void cWorldTerrain::RemovePaint(uint8_t layer, int32_t x, int32_t y, uint8_t amount)
{
    tVertPaintInfo &vertex = PaintOf(x, y);
    vertex.mFlag = 0;
    for (int32_t i = 0; i < 3; ++i) {
        if (vertex.mPaint[i] == layer) {
            uint8_t &weight = WeightOf(layer, x, y);
            if (weight > amount) {
                weight = static_cast<uint8_t>(weight - amount);
            } else {
                weight = 0;
                RemoveSlot(vertex, i);
            }
            return;
        }
        if (vertex.mPaint[i] == kNoPaint) return;
    }
}

void cWorldTerrain::RemovePaintLayer(uint8_t layer)
{
    for (int32_t y = 0; y <= mPaintMaxY; ++y) {
        for (int32_t x = 0; x <= mPaintMaxX; ++x) RemovePaint(layer, x, y, 0xff);
    }
}

void cWorldTerrain::NormalizePaint(const TerrainRect &rect)
{
    for (int32_t y = rect.y0; y <= rect.y1; ++y) {
        for (int32_t x = rect.x0; x <= rect.x1; ++x) {
            tVertPaintInfo &vertex = PaintOf(x, y);
            if (vertex.mFlag != 0) continue;
            int32_t base = 0, others = 0;
            for (int32_t i = 0; i < 3 && vertex.mPaint[i] != kNoPaint; ++i) {
                (vertex.mPaint[i] == mBaseLayer ? base : others) += WeightOf(vertex.mPaint[i], x, y);
            }
            const int32_t room = base < 255 ? 255 - base : 0;
            if (room < others) {
                for (int32_t i = 0; i < 3 && vertex.mPaint[i] != kNoPaint;) {
                    if (vertex.mPaint[i] != mBaseLayer) {
                        uint8_t &weight = WeightOf(vertex.mPaint[i], x, y);
                        weight = static_cast<uint8_t>(weight * room / others);
                        if (weight == 0) {
                            RemoveSlot(vertex, i);
                            continue;
                        }
                    }
                    ++i;
                }
            }
            vertex.mFlag = 1;
        }
    }
}

uint8_t cWorldTerrain::GetPaintWeight(uint8_t layer, int32_t x, int32_t y) { return WeightOf(layer, x, y); }

uint8_t cWorldTerrain::GetPaintTotal(int32_t x, int32_t y)
{
    if (x < 0 || static_cast<uint32_t>(x) > static_cast<uint32_t>(mPaintMaxX) || y < 0
        || static_cast<uint32_t>(y) > static_cast<uint32_t>(mPaintMaxY)) {
        return 0;
    }
    const tVertPaintInfo &vertex = PaintOf(x, y);
    int32_t total = 0;
    for (int32_t i = 0; i < 3 && vertex.mPaint[i] != kNoPaint; ++i) total += WeightOf(vertex.mPaint[i], x, y);
    return static_cast<uint8_t>(std::min(total, 255));
}

void cWorldTerrain::GetVertexLayers(int32_t x, int32_t y, TerrainList<uint8_t> &layers)
{
    layers.clear();
    const tVertPaintInfo &vertex = PaintOf(x, y);
    for (int32_t i = 0; i < 3 && vertex.mPaint[i] != kNoPaint; ++i) layers.push_back(vertex.mPaint[i]);
}

void cWorldTerrain::GetTileLayers(const TerrainPoint &tile, TerrainList<uint8_t> &layers)
{
    layers.clear();
    // The tile's paint vertices and a tile's width of them on every side.
    const auto clamp = [](int32_t v, int32_t max) {
        if (v < 0) return 0;
        return static_cast<uint32_t>(v) > static_cast<uint32_t>(max) ? max : v;
    };
    const int32_t x0 = clamp(tile.x * 4 - 4, mPaintMaxX), x1 = clamp(tile.x * 4 + 4, mPaintMaxX);
    const int32_t y0 = clamp(tile.y * 4 - 4, mPaintMaxY), y1 = clamp(tile.y * 4 + 4, mPaintMaxY);
    const uint8_t count = static_cast<uint8_t>(mLayers.size());
    for (uint8_t layer = 0; layer < count; ++layer) {
        const auto painted = [&] {
            for (int32_t y = y0; y <= y1; ++y) {
                for (int32_t x = x0; x <= x1; ++x) {
                    if (WeightOf(layer, x, y) != 0) return true;
                }
            }
            return false;
        };
        if (painted()) layers.push_back(layer);
    }
}

uint8_t *cWorldTerrain::GetPaintWeights(uint8_t layer)
{
    return layer < mLayers.size() ? mLayers[layer].mWeights.mData.data() : nullptr;
}

bool cWorldTerrain::VertexHasPaint(uint8_t layer, int32_t x, int32_t y)
{
    const tVertPaintInfo &vertex = PaintOf(x, y);
    for (int32_t i = 0; i < 3 && vertex.mPaint[i] != kNoPaint; ++i)
        if (vertex.mPaint[i] == layer) return true;
    return false;
}

void cWorldTerrain::FadePaintByPlane(const TerrainTileQuarter &quarter, const TerrainPlane &plane)
{
    // The base layer's weight at a vertex is the plane's height there (full where the plane is vertical).
    constexpr float kVertical = 1000000.0f;
    const bool vertical = plane.c == 0.0f || -1.0f / plane.c == kVertical;
    const float scale = vertical ? 0.0f : -1.0f / plane.c;
    ForEachInTileQuarter(quarter, [&](int32_t x, int32_t y) {
        uint8_t value = 255;
        if (!vertical) {
            const float v = ((static_cast<float>(y) * mPaintSpacing) * plane.b
                             + (static_cast<float>(x) * mPaintSpacing) * plane.a + plane.d)
                * scale;
            // (A NaN fades to nothing.)
            value = !(v > 0.0f) ? 0 : v >= 255.0f ? 255 : static_cast<uint8_t>(static_cast<int32_t>(v));
        }
        SetPaint(mBaseLayer, x, y, value);
    });
}

void cWorldTerrain::ClearTileQuarterPaint(const TerrainTileQuarter &quarter)
{
    ForEachInTileQuarter(quarter, [&](int32_t x, int32_t y) { RemovePaint(mBaseLayer, x, y, 0xff); });
}

// eax-ignored: the original leaves an out pointer in eax.
void cWorldTerrain::GetVertexPosition(int32_t x, int32_t y, float *outX, float *outY)
{
    *outX = static_cast<float>(x) * mPaintSpacing;
    *outY = static_cast<float>(y) * mPaintSpacing;
}

void cWorldTerrain::PaintLotTerrain(cITSLotInfo *lot)
{
    int32_t rect[4];
    lot->GetEdgeStrip(rect);
    auto *const neighbourhood = static_cast<cITSNHoodTerrain *>(TSGlobals()->GetNeighborhoodTerrain());
    if (!neighbourhood) return;
    TerrainTypeIdVector types;
    neighbourhood->GetRectTypeWeights(reinterpret_cast<const uint32_t *>(rect), &types, 1);
    if (!types.empty()) neighbourhood->GetTypeAltName(types[0], &mBasePaintName);
}

void cWorldTerrain::GetBasePaintName(cIGZString &out) { out = mBasePaintName; }

void cWorldTerrain::DropOldLotTexturePaint()
{
    if (!mDropLotTexturePaint) return;
    for (int32_t i = 0; i < static_cast<int32_t>(mLayers.size()); ++i) {
        if (mLayers[i].mName.StartsWith("lottexture", 10, true)) RemovePaintLayer(static_cast<uint8_t>(i));
    }
    mBasePaintName = "lottexture-test-01";
    mDropLotTexturePaint = false;
}

void cWorldTerrain::ResolveBasePaint()
{
    cITSCatalog *const catalog = Catalog();
    auto *product = static_cast<cITSProductTerrainPaint *>(catalog->FindTerrainPaint(mBasePaintName.ToChar()));
    if (product) {
        product->AddRef();
    } else {
        mBasePaintName = "";
        if (catalog->GetTerrainPaintCount() != 0) {
            product = static_cast<cITSProductTerrainPaint *>(catalog->GetTerrainPaintAt(0));
            if (product) product->AddRef();
            // ORIGINAL-BUG: the product is used unchecked.
            mBasePaintName = product->GetName();
        }
    }
    if (product) product->Release();
}

void cWorldTerrain::DropMissingPaint()
{
    cITSCatalog *const catalog = Catalog();
    std::vector<uint8_t> missing;
    for (int32_t i = 0; i < static_cast<int32_t>(mLayers.size()); ++i) {
        if (!catalog->FindTerrainPaint(mLayers[i].mName.ToChar())) missing.push_back(static_cast<uint8_t>(i));
    }
    for (uint8_t layer : missing) RemovePaintLayer(layer);
    if (missing.empty()) return;
    cRZMessage2Standard *const message = NewMessage(kPaintRemovedMessage);
    MessageServer()->MessagePost(message, false);
    message->Release();
}

void cWorldTerrain::ReadWaterParameters()
{
    if (sWaterParametersRead) return;
    cRZString value;
    cRZIniFile ini;
    cRZString path;
    GZStringList directories;
    appinit::GetAppOptionList(kContentDirectories, &directories, 1, 0, 0xffffffffu);
    for (auto it = directories.rbegin(); it != directories.rend(); ++it) {
        path = it->c_str();
        if (!cRZFile::PathExists(path)) continue;
        ini.SetPath(path);
        const cRZString section("WaterRepresentationParameters");
        sWaterDepthThreshold = ini.GetString(section, cRZString("WaterLevelBelowTheMinBoundaryHt"), &value)
            ? static_cast<float>(rztext::ParseDouble(value.ToChar()))
            : 0.3f;
        sWaterSurfaceOffset = ini.GetString(section, cRZString("WaterToTerrainSurfaceOffset"), &value)
            ? static_cast<float>(rztext::ParseDouble(value.ToChar()))
            : 2.0f;
        sWaterParametersRead = true;
    }
}

} // namespace nTSWorld
