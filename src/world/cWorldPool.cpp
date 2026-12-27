#include "world/cWorldPool.h"

#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "world/WorldCatalog.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

namespace nTSWorld {

namespace {

constexpr uint32_t kSaveVersion = 1;
constexpr float kEdge = 0.01f;

PoolRect RectOf(const PoolRecord &pool)
{
    return {pool.mX, pool.mY, static_cast<float>(pool.mWidth) + pool.mX, static_cast<float>(pool.mHeight) + pool.mY};
}

// The rectangle between two corners, grown (or, negative, shrunk) by `margin` on every side.
PoolRect Between(const int32_t *a, const int32_t *b, float margin = 0.0f)
{
    return {static_cast<float>((std::min)(a[0], b[0])) - margin, static_cast<float>((std::min)(a[1], b[1])) - margin,
            static_cast<float>((std::max)(a[0], b[0])) + margin, static_cast<float>((std::max)(a[1], b[1])) + margin};
}

PoolRect Overlap(const PoolRect &a, const PoolRect &b)
{
    return {(std::max)(a.minX, b.minX), (std::max)(a.minY, b.minY),
            (std::min)(a.maxX, b.maxX), (std::min)(a.maxY, b.maxY)};
}

PoolRect Union(const PoolRect &a, const PoolRect &b)
{
    return {(std::min)(a.minX, b.minX), (std::min)(a.minY, b.minY),
            (std::max)(a.maxX, b.maxX), (std::max)(a.maxY, b.maxY)};
}

float AreaOf(const PoolRect &rect)
{
    return (rect.maxY - rect.minY) * (rect.maxX - rect.minX);
}

// Equal to within 32 representable values.
bool NearlyEqual(float a, float b)
{
    const auto ordinal = [](float value) {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits >> 31 ? (bits ^ 0x7fffffffu) + 1u : bits;
    };
    const auto difference = static_cast<int32_t>(ordinal(a) - ordinal(b));
    return difference >= -32 && difference <= 31;
}

// A standard message of `type` carrying a copy of the pool's values, sent at once.
void SendPoolMessage(uint32_t type, const PoolRecord &pool)
{
    auto *const message = new cRZMessage2Standard; // its operator new is noexcept: may be null
    if (message) message->AddRef();
    message->SetType(type); // used unchecked, as the original does
    auto *const data = new (std::nothrow) cPoolSpecData(pool);
    if (data) data->AddRef();
    message->SetIGZUnknown(data);
    As<ifaces::cIGZMessageServer>(GetCachedMessageServer())->MessageSend(message);
    if (data) data->Release();
    if (message) message->Release();
}

ifaces::cITSPersistSystem *PersistSystem()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

} // namespace

bool cPoolSpecData::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIID) return out && cRZUnknown::QueryInterface(riid, out);
    *out = this;
    AddRef();
    return true;
}

bool cWorldPool::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kIID) {
        *out = static_cast<cIWorldPool *>(this);
    } else if (riid == kSerializableIID) {
        *out = static_cast<cIGZSerializable *>(this);
    } else {
        return cRZUnknown::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

bool cWorldPool::Init()
{
    mWorld = worldsvc::CachedWorldDB();
    return true;
}

bool cWorldPool::Shutdown()
{
    mPools.clear();
    return true;
}

void cWorldPool::Write(void *writer)
{
    PersistSystem()->WriteResourceToFileRef(As<ifaces::cIGZSerializable>(static_cast<cIGZSerializable *>(this)),
                                            writer, 0);
}

void cWorldPool::Load(void *segment)
{
    Reset();
    PersistSystem()->ReadResourceFromSegment(static_cast<cIGZSerializable *>(this), segment, 0, 0);
}

void cWorldPool::Reset()
{
    mLastId = 0;
    mPools.clear();
}

int32_t cWorldPool::StorePool(PoolRecord pool)
{
    if (pool.mId == -1) pool.mId = ++mLastId;
    mPools[pool.mId] = pool;
    return pool.mId;
}

int32_t cWorldPool::AddPool(const float *a, const float *b, int32_t unidentified18, float unidentified1c,
                            float unidentified20, int32_t id)
{
    PoolRecord pool;
    pool.mId = id;
    pool.mX = a[0] > b[0] ? b[0] : a[0];
    pool.mY = a[1] > b[1] ? b[1] : a[1];
    std::memcpy(&pool.mLevel, &a[2], sizeof(pool.mLevel)); // the third word of a corner is its level
    pool.mWidth = static_cast<int32_t>(std::fabs(a[0] - b[0]));
    pool.mHeight = static_cast<int32_t>(std::fabs(a[1] - b[1]));
    pool.mUnidentified18 = unidentified18;
    pool.mUnidentified1c = unidentified1c;
    pool.mUnidentified20 = unidentified20;
    pool.mId = StorePool(pool);
    SendPoolMessage(kPoolAddedMessage, pool);
    return pool.mId;
}

bool cWorldPool::RemovePool(int32_t id)
{
    const auto found = mPools.find(id);
    if (found == mPools.end()) return false;
    PoolRecord pool = found->second;
    pool.mId = id;
    mPools.erase(found); // gone before anyone hears of it (the curved layer posts first)
    SendPoolMessage(kPoolRemovedMessage, pool);
    return true;
}

const PoolRecord *cWorldPool::GetPool(int32_t id)
{
    const auto found = mPools.find(id);
    return found == mPools.end() ? nullptr : &found->second;
}

void cWorldPool::ListPools(PoolIds *out)
{
    for (const auto &entry : mPools) out->push_back(entry.first);
}

void cWorldPool::ListPoolsInside(PoolIds *out, const int32_t *a, const int32_t *b)
{
    const PoolRect inner = Between(a, b, -kEdge);
    for (const auto &entry : mPools) {
        const PoolRect rect = RectOf(entry.second);
        if (rect.Intersects(inner) || inner.Contains(rect)) out->push_back(entry.second.mId);
    }
}

void cWorldPool::ListPoolsOnBorder(PoolIds *out, const int32_t *a, const int32_t *b)
{
    const PoolRect inner = Between(a, b, -kEdge);
    const PoolRect outer = Between(a, b, kEdge);
    for (const auto &entry : mPools) {
        const PoolRect rect = RectOf(entry.second);
        if (rect.Intersects(inner) || inner.Contains(rect)) continue;
        if (outer.Intersects(rect)) out->push_back(entry.second.mId);
    }
}

bool cWorldPool::CutsPoolsCleanly(const int32_t *a, const int32_t *b)
{
    const PoolRect area = Between(a, b);
    const PoolRect inner = Between(a, b, -kEdge);
    for (const auto &entry : mPools) {
        const PoolRecord &pool = entry.second;
        const PoolRect rect = RectOf(pool);
        const PoolRect cut = Overlap(area, rect);
        if (!rect.Intersects(inner)) continue;
        if (static_cast<int32_t>(cut.maxY - cut.minY) != pool.mHeight &&
            static_cast<int32_t>(cut.maxX - cut.minX) != pool.mWidth) {
            return false;
        }
        const auto oneTile = [](float from, float to) {
            return std::abs(static_cast<int32_t>(from) - static_cast<int32_t>(to)) == 1;
        };
        if (oneTile(cut.minX, rect.minX) || oneTile(cut.maxX, rect.maxX) || oneTile(cut.minY, rect.minY) ||
            oneTile(cut.maxY, rect.maxY)) {
            return false;
        }
    }
    return true;
}

void cWorldPool::ListRemainders(PoolRects *out, const int32_t *a, const int32_t *b)
{
    const PoolRect area = Between(a, b);
    const PoolRect inner = Between(a, b, -kEdge);
    for (const auto &entry : mPools) {
        const PoolRecord &pool = entry.second;
        const PoolRect rect = RectOf(pool);
        const PoolRect cut = Overlap(area, rect);
        const int32_t cutWidth = static_cast<int32_t>(cut.maxX - cut.minX);
        const int32_t cutHeight = static_cast<int32_t>(cut.maxY - cut.minY);
        if (pool.mWidth == cutWidth && pool.mHeight == cutHeight) continue; // the whole pool goes
        if (!rect.Intersects(inner)) continue;
        if (pool.mWidth == cutWidth) { // a band across: what is below and above it
            const PoolRect below{rect.minX, rect.minY, rect.maxX, cut.minY};
            const PoolRect above{rect.minX, cut.maxY, rect.maxX, rect.maxY};
            if (cut.minY > rect.minY && rect.maxY > cut.maxY) {
                out->push_back(below);
                out->push_back(above);
            } else {
                out->push_back(NearlyEqual(rect.minY, cut.minY) ? above : below);
            }
        } else if (pool.mHeight == cutHeight) { // a band down: what is left and right of it
            const PoolRect left{rect.minX, rect.minY, cut.minX, rect.maxY};
            const PoolRect right{cut.maxX, rect.minY, rect.maxX, rect.maxY};
            if (cut.minX > rect.minX && rect.maxX > cut.maxX) {
                out->push_back(left);
                out->push_back(right);
            } else {
                out->push_back(NearlyEqual(rect.minX, cut.minX) ? right : left);
            }
        }
    }
}

bool cWorldPool::CanAddPool(const int32_t *a, const int32_t *b)
{
    const PoolRect added = Between(a, b);
    const PoolRect grown = Between(a, b, kEdge);
    const float addedArea = AreaOf(added);
    float total = addedArea;
    for (const auto &entry : mPools) {
        const PoolRect rect = RectOf(entry.second);
        if (!rect.Intersects(grown)) continue;
        const float area = AreaOf(rect);
        total += area;
        // Each touching pool must make a rectangle with the new one (tested pair by pair).
        if (AreaOf(Union(added, rect)) != area + addedArea) return false;
    }
    return total <= kMaxArea;
}

float cWorldPool::DepthAt(const float *position)
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    worldmath::TileQuadrant quadrant;
    worldmath::PositionToTileQuadrant(&quadrant, position);
    const WorldTile tile{quadrant.x, quadrant.y, quadrant.level, static_cast<int8_t>(quadrant.quadrant)};
    const uint32_t foundation = world->GetDeckFoundation(&tile);
    return worldcatalog::IsDeckFoundation(&foundation) ? kDepth : 0.0f;
}

bool cWorldPool::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kSaveVersion);
    stream->SetUint32(static_cast<uint32_t>(mPools.size()));
    for (const auto &entry : mPools) {
        const PoolRecord &pool = entry.second;
        stream->SetSint32(entry.first);
        stream->SetFloat32(pool.mX);
        stream->SetFloat32(pool.mY);
        stream->SetSint32(pool.mLevel);
        stream->SetSint32(pool.mWidth);
        stream->SetSint32(pool.mHeight);
        stream->SetSint32(pool.mUnidentified18);
        stream->SetFloat32(pool.mUnidentified1c);
        stream->SetFloat32(pool.mUnidentified20);
    }
    return true;
}

// Adds the saved pools (Load empties the layer first) and leaves the next id above all of them.
bool cWorldPool::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0, version = 0, count = 0;
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    stream->GetUint32(&version);
    if (version != kSaveVersion) return false;
    stream->GetUint32(&count);
    for (uint32_t i = 0; i < count; ++i) {
        PoolRecord pool{};
        stream->GetSint32(&pool.mId);
        stream->GetFloat32(&pool.mX);
        stream->GetFloat32(&pool.mY);
        stream->GetSint32(&pool.mLevel);
        stream->GetSint32(&pool.mWidth);
        stream->GetSint32(&pool.mHeight);
        stream->GetSint32(&pool.mUnidentified18);
        stream->GetFloat32(&pool.mUnidentified1c);
        stream->GetFloat32(&pool.mUnidentified20);
        StorePool(pool);
        mLastId = (std::max)(pool.mId + 1, mLastId);
    }
    return true;
}

cIWorldPool *__cdecl cWorldPoolAdapters::Create()
{
    return new (std::nothrow) cWorldPool;
}

} // namespace nTSWorld
