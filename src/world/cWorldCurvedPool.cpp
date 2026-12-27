#include "world/cWorldCurvedPool.h"

#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "world/WorldService.h"

#include <algorithm>
#include <cmath>
#include <new>

namespace nTSWorld {

namespace {

constexpr uint32_t kSaveVersion = 1;

// A pool's square: one tile each way from its corner.
PoolRect SquareOf(const CurvedPoolRecord &pool)
{
    return {static_cast<float>(pool.mTile[0] - 1), static_cast<float>(pool.mTile[1] - 1),
            static_cast<float>(pool.mTile[0] + 1), static_cast<float>(pool.mTile[1] + 1)};
}

// The rectangle between two corners, grown (or, negative, shrunk) by `margin` on every side.
PoolRect Between(const int32_t *a, const int32_t *b, float margin)
{
    return {static_cast<float>((std::min)(a[0], b[0])) - margin, static_cast<float>((std::min)(a[1], b[1])) - margin,
            static_cast<float>((std::max)(a[0], b[0])) + margin, static_cast<float>((std::max)(a[1], b[1])) + margin};
}

constexpr float kEdge = 0.01f;

// A standard message of `type` carrying the pool's id, sent at once.
void SendPoolMessage(uint32_t type, int32_t id)
{
    auto *const message = new cRZMessage2Standard; // its operator new is noexcept: may be null
    auto *const standard = As<ifaces::cIGZMessage2Standard>(message);
    if (message) standard->AddRef();
    standard->SetType(type); // used unchecked, as the original does
    standard->SetData1(static_cast<uint32_t>(id));
    As<ifaces::cIGZMessageServer>(GetCachedMessageServer())->MessageSend(message);
    if (message) standard->Release();
}

ifaces::cITSPersistSystem *PersistSystem()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

} // namespace

bool cWorldCurvedPool::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kIID) {
        *out = static_cast<cIWorldCurvedPool *>(this);
    } else if (riid == kSerializableIID) {
        *out = static_cast<cIGZSerializable *>(this);
    } else {
        return cRZUnknown::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

bool cWorldCurvedPool::Init()
{
    mWorld = worldsvc::CachedWorldDB();
    return true;
}

bool cWorldCurvedPool::Shutdown()
{
    mPools.clear();
    return true;
}

void cWorldCurvedPool::Write(void *writer)
{
    PersistSystem()->WriteResourceToFileRef(As<ifaces::cIGZSerializable>(static_cast<cIGZSerializable *>(this)),
                                            writer, 0);
}

void cWorldCurvedPool::Load(void *segment)
{
    Reset();
    PersistSystem()->ReadResourceFromSegment(static_cast<cIGZSerializable *>(this), segment, 0, 0);
}

void cWorldCurvedPool::Reset()
{
    mLastId = 0;
    mPools.clear();
}

int32_t cWorldCurvedPool::StorePool(const int32_t *tile, uint32_t direction, int32_t id)
{
    if (id == -1) id = ++mLastId;
    mPools[id] = CurvedPoolRecord{id, {tile[0], tile[1], tile[2]}, direction};
    return id;
}

int32_t cWorldCurvedPool::AddPool(const int32_t *tile, uint32_t direction, int32_t id)
{
    id = StorePool(tile, direction, id);
    SendPoolMessage(kPoolAddedMessage, id);
    return id;
}

bool cWorldCurvedPool::RemovePool(int32_t id)
{
    const auto found = mPools.find(id);
    if (found == mPools.end()) return false;
    SendPoolMessage(kPoolRemovedMessage, id); // while the pool is still there to be read
    mPools.erase(found);
    return true;
}

const CurvedPoolRecord *cWorldCurvedPool::GetPool(int32_t id)
{
    const auto found = mPools.find(id);
    return found == mPools.end() ? nullptr : &found->second;
}

void cWorldCurvedPool::ListPools(CurvedPoolIds *out)
{
    for (const auto &entry : mPools) out->push_back(entry.first);
}

void cWorldCurvedPool::ListPoolsOnBorder(CurvedPoolIds *out, const int32_t *a, const int32_t *b)
{
    const PoolRect inner = Between(a, b, -kEdge);
    const PoolRect outer = Between(a, b, kEdge);
    for (const auto &entry : mPools) {
        const PoolRect square = SquareOf(entry.second);
        if (square.Intersects(inner) || inner.Contains(square)) continue;
        if (outer.Intersects(square)) out->push_back(entry.second.mId);
    }
}

void cWorldCurvedPool::ListPoolsInside(CurvedPoolIds *out, const int32_t *a, const int32_t *b)
{
    const PoolRect inner = Between(a, b, -kEdge);
    for (const auto &entry : mPools) {
        const PoolRect square = SquareOf(entry.second);
        if (square.Intersects(inner) || inner.Contains(square)) out->push_back(entry.second.mId);
    }
}

bool cWorldCurvedPool::FindPoolAt(float x, float y, int32_t *outId)
{
    for (const auto &entry : mPools) {
        if (!SquareOf(entry.second).Holds(x, y)) continue;
        if (outId) *outId = entry.second.mId;
        return true;
    }
    return false;
}

bool cWorldCurvedPool::IsInPool(float x, float y)
{
    for (const auto &entry : mPools) {
        const CurvedPoolRecord &pool = entry.second;
        if (!SquareOf(pool).Holds(x, y)) continue;
        // The circle's centre: the corner of the square the direction names.
        // AddPool's directions are 0, 2, 4 and 6. Any other value (only a damaged save could hold one) keeps these
        // starting values, the query's x for both, as the original does.
        float centreX = x, centreY = x;
        switch (pool.mDirection) {
        case 0: centreX = static_cast<float>(pool.mTile[0] - 1); centreY = static_cast<float>(pool.mTile[1] - 1); break;
        case 2: centreX = static_cast<float>(pool.mTile[0] + 1); centreY = static_cast<float>(pool.mTile[1] - 1); break;
        case 4: centreX = static_cast<float>(pool.mTile[0] + 1); centreY = static_cast<float>(pool.mTile[1] + 1); break;
        case 6: centreX = static_cast<float>(pool.mTile[0] - 1); centreY = static_cast<float>(pool.mTile[1] + 1); break;
        }
        const float dx = centreX - x, dy = centreY - y;
        const float squared = dx * dx + dy * dy;
        return static_cast<float>(std::sqrt(static_cast<double>(squared))) < 2.0f;
    }
    return false;
}

// The count and each pool's id, corner and direction; the level is not saved.
bool cWorldCurvedPool::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kSaveVersion);
    stream->SetUint32(static_cast<uint32_t>(mPools.size()));
    for (const auto &entry : mPools) {
        const CurvedPoolRecord &pool = entry.second;
        stream->SetSint32(entry.first);
        stream->SetSint32(pool.mTile[0]);
        stream->SetSint32(pool.mTile[1]);
        stream->SetUint32(pool.mDirection);
    }
    return true;
}

// Adds the saved pools (Load empties the layer first) at level -1, and leaves the next id above all of them.
bool cWorldCurvedPool::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0, version = 0, count = 0;
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    stream->GetUint32(&version);
    if (version != kSaveVersion) return false;
    stream->GetUint32(&count);
    for (uint32_t i = 0; i < count; ++i) {
        int32_t id = 0;
        int32_t tile[3] = {0, 0, -1};
        uint32_t direction = 0;
        stream->GetSint32(&id);
        stream->GetSint32(&tile[0]);
        stream->GetSint32(&tile[1]);
        stream->GetUint32(&direction);
        StorePool(tile, direction, id);
        mLastId = (std::max)(id + 1, mLastId);
    }
    return true;
}

cIWorldCurvedPool *__cdecl cWorldCurvedPoolAdapters::Create()
{
    return new (std::nothrow) cWorldCurvedPool;
}

} // namespace nTSWorld
