#include "world/cWorldRoof.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZOStream.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "world/PersistService.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldMessageData.h"
#include "world/WorldService.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cPlainRoofTypes.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <set>

namespace nTSWorld {

namespace {

constexpr uint32_t kSaveVersion = 3;
constexpr float kDefaultPitch = 0.5f;
constexpr float kBelowRoofMargin = 0.5f; // asked of a roof from a level below its own
constexpr float kNoHeight = -1.0f;       // a roof type's height outside its slopes
constexpr float kAboveGround = 0.001f;
constexpr float kLowRoofHeight = 0.2f;   // what a type 15 roof counts as over the ground
constexpr float kClearance = 0.1f;

// The roof types (tRoofObject::mType) the layer treats on their own.
enum : int32_t {
    kFlatGableType = 9,   // stored and saved one tile in from its corners; never re-pitched
    kRoomRoofType = 6,    // the walled roof: tiles under it lose support when it goes; never pitched when added
    kPlainHipType = 7,    // never re-pitched
    kLowRoofType = 15,
    kFlatGableType2 = 22, // as 9
};

// A new roof of `type` (1 to 22) between the corners, or null for any other type.
cBaseRoofType *MakeRoof(int32_t type, uint32_t id, const tRoofCorner *a, const tRoofCorner *b)
{
    const tRoofCorner &corner0 = *a;
    const tRoofCorner &corner1 = *b;
    switch (type) {
    case 1: return new cHalfGableRoofType(id, corner0, corner1, type);
    case 2: return new cHalfHippedRoofType(id, corner0, corner1);
    case 3: return new cTallGableRoofType(id, corner0, corner1);
    case 4: return new cGableRoofType(id, corner0, corner1, type);
    case 5: return new cHippedRoofType(id, corner0, corner1, type);
    case 6: return new cMansardRoofType(id, corner0, corner1);
    case 7: return new cConicalRoofType(id, corner0, corner1);
    case 8: return new cDomeRoofType(id, corner0, corner1);
    case 9: return new cOctogonalRoofType(id, corner0, corner1, 1, type);
    case 10: return new cDiagonalGableRoofType(id, corner0, corner1, type);
    case 11: return new cDiagonalTallGableRoofType(id, corner0, corner1);
    case 12: return new cDiagonalHippedRoofType(id, corner0, corner1, type);
    case 13: return new cDiagonalHalfGableRoofType(id, corner0, corner1, type);
    case 14: return new cDiagonalHalfHippedRoofType(id, corner0, corner1);
    case 15: return new cGlassGableRoofType(id, corner0, corner1);
    case 16: return new cHippedRoofType(id, corner0, corner1, type);
    case 17: return new cGableRoofType(id, corner0, corner1, type);
    case 18: return new cHalfGableRoofType(id, corner0, corner1, type);
    case 19: return new cDiagonalHippedRoofType(id, corner0, corner1, type);
    case 20: return new cDiagonalGableRoofType(id, corner0, corner1, type);
    case 21: return new cDiagonalHalfGableRoofType(id, corner0, corner1, type);
    case 22: return new cOctogonalRoofType(id, corner0, corner1, 1, type);
    default: return nullptr;
    }
}

int32_t LevelOf(const tRoofCorner *corner)
{
    return static_cast<int32_t>(corner->level);
}

// A standard message of `type`, counted.
// ORIGINAL-BUG: its operator new is noexcept and may return null, which SetType then dereferences (as the original).
cRZMessage2Standard *NewMessage(uint32_t type)
{
    auto *const message = new cRZMessage2Standard;
    if (message) message->AddRef();
    message->SetType(type);
    return message;
}

void Send(cRZMessage2Standard *message)
{
    As<ifaces::cIGZMessageServer>(GetCachedMessageServer())->MessageSend(message);
}

template <class T> void ReleaseIf(T *ptr)
{
    if (ptr) ptr->Release();
}

// A message of `type` carrying a new Data(args...), sent at once.
template <class Data, class... Args> void Post(uint32_t type, Args... args)
{
    cRZMessage2Standard *const message = NewMessage(type);
    Data *const data = new Data(args...);
    if (data) data->AddRef();
    message->SetIGZUnknown(data);
    Send(message);
    ReleaseIf(data);
    ReleaseIf(message);
}

// The "changed" message for each roof of the level (each held while it is posted).
void PostChanged(const cWorldRoof::LevelRoofs &roofs)
{
    for (const auto &entry : roofs) {
        const cRZAutoRefCount<cBaseRoofType> roof = entry.second;
        Post<cRoofRemoveSpec>(cWorldRoof::kChangedMessage, static_cast<int32_t>(roof->mRoofId));
    }
}

void AppendIds(RoofIds *out, const cWorldRoof::LevelRoofs &roofs)
{
    for (const auto &entry : roofs) out->push_back(entry.first);
}

// The order the normals are kept in: by z, then x, then y (z and x equal to within 32 representable values).
struct RoofNormalLess {
    bool operator()(const nGZCompGeom::Vec3 &a, const nGZCompGeom::Vec3 &b) const
    {
        if (!nGZCompGeom::NearlyEqual(a.z, b.z)) return a.z < b.z;
        if (!nGZCompGeom::NearlyEqual(a.x, b.x)) return a.x < b.x;
        return a.y < b.y;
    }
};

} // namespace

cBaseRoofType *cWorldRoof::FindRoof(int32_t id) const
{
    const auto level = mRoofLevels.find(id);
    if (level == mRoofLevels.end()) return nullptr;
    const LevelRoofs &roofs = mLevels[level->second];
    const auto found = roofs.find(id);
    return found == roofs.end() ? nullptr : found->second.Get();
}

bool cWorldRoof::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kIID) {
        *out = static_cast<cIWorldRoof *>(this);
    } else if (riid == kSerializableIID) {
        *out = static_cast<cIGZSerializable *>(this);
    } else {
        return cRZUnknown::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

bool cWorldRoof::Init()
{
    ScopedRef ref;
    AcquireWorldDBRef(&ref);
    mWorld.Assign(static_cast<cIWorldDB *>(ref.mObject));
    mLevels.resize(kLevelSlots);
    ref.ReleaseObject();
    return true;
}

bool cWorldRoof::Shutdown()
{
    mLevels.clear();
    mWorld.Clear();
    return true;
}

void cWorldRoof::Write(void *writer)
{
    PersistSystem()->WriteResourceToFileRef(static_cast<cIGZSerializable *>(this), writer, 0);
}

void cWorldRoof::Load(void *segment)
{
    Reset();
    PersistSystem()->ReadResourceFromSegment(static_cast<cIGZSerializable *>(this), segment, 0, 0);
}

void cWorldRoof::Reset()
{
    mLevels.clear();
    mLevels.resize(kLevelSlots);
    mRoofLevels.clear();
    mLastId = 0;
    mPattern = 0;
}

int32_t cWorldRoof::StoreRoof(const tRoofCorner *a, const tRoofCorner *b, int32_t type, float pitch,
                              uint32_t unidentifiedWord,
                              int32_t id)
{
    if (id == -1) id = static_cast<int32_t>(++mLastId);
    mLastId = (std::max)(mLastId, static_cast<uint32_t>(id)); // even for a type it cannot make
    cBaseRoofType *const roof = MakeRoof(type, static_cast<uint32_t>(id), a, b);
    if (!roof) return -1;
    roof->AddRef();
    roof->mUnidentified2c = unidentifiedWord;
    if (type != kRoomRoofType) roof->SetPitch(pitch);
    roof->ResizeHeights();
    roof->BuildHeights();
    const int32_t level = LevelOf(a);
    // ORIGINAL-BUG: an explicit id already held is filed again without leaving the level map it was in, which keeps
    // the old roof there, orphaned (the id map now names the new level; the test never re-adds a held id).
    mLevels[level][id] = roof;
    mRoofLevels[id] = level;
    roof->Release();
    return id;
}

void cWorldRoof::PostAllRoofsChanged()
{
    for (const LevelRoofs &roofs : mLevels) PostChanged(roofs);
}

int32_t cWorldRoof::AddRoof(const tRoofCorner *a, const tRoofCorner *b, int32_t type, float pitch,
                            uint32_t unidentifiedWord,
                            int32_t id)
{
    const int32_t roofId = StoreRoof(a, b, type, pitch, unidentifiedWord, id);
    cRZMessage2Standard *const message = NewMessage(kAddedMessage);
    auto *const data = new cRoofAddSpec(roofId, a->x, a->y, LevelOf(a), b->x, b->y, LevelOf(b), type);
    if (data) data->AddRef();
    message->SetIGZUnknown(data);
    Send(message);
    PostLevelChanged(LevelOf(a));
    ReleaseIf(data);
    ReleaseIf(message);
    return roofId;
}

int32_t cWorldRoof::AddRoofQuietly(const tRoofCorner *a, const tRoofCorner *b, int32_t type, uint32_t unidentifiedWord,
                                   int32_t id)
{
    return StoreRoof(a, b, type, mPitch, unidentifiedWord, id);
}

void cWorldRoof::PostRefresh()
{
    cRZMessage2Standard *const message = NewMessage(kRefreshMessage);
    Send(message);
    ReleaseIf(message);
}

bool cWorldRoof::RemoveRoof(int32_t id)
{
    const auto found = mRoofLevels.find(id);
    if (found == mRoofLevels.end()) return false;
    const int32_t level = found->second;
    if (!DeleteRoof(id)) return false;
    PostLevelChanged(level);
    return true;
}

bool cWorldRoof::DeleteRoof(int32_t id)
{
    const auto entry = mRoofLevels.find(id);
    if (entry == mRoofLevels.end()) return false;
    LevelRoofs &roofs = mLevels[entry->second];
    const auto found = roofs.find(id);
    if (found == roofs.end()) return false;

    const cBaseRoofType *const roof = found->second.Get();
    const int32_t level = static_cast<int32_t>(roof->mLevel);
    const float minY = roof->GetMinY();
    const float minX = roof->GetMinX();
    const float maxY = roof->GetMaxY();
    const float maxX = roof->GetMaxX();
    const int32_t type = roof->mType;

    // A walled roof's tiles inside its walls, on the level above it.
    worlditer::TileCoord lo{-1, -1, 0};
    worlditer::TileCoord hi{-1, -1, 0};
    if (type == kRoomRoofType) {
        const float wall = worldsvc::CachedWorldDB()->GetWallHeight();
        const tRoofObject *const walled = GetRoof(id);
        const float x0 = walled->mX0 > walled->mX1 ? walled->mX1 : walled->mX0;
        const float y0 = walled->mY0 > walled->mY1 ? walled->mY1 : walled->mY0;
        const float x1 = walled->mX1 > walled->mX0 ? walled->mX1 : walled->mX0;
        const float y1 = walled->mY1 > walled->mY0 ? walled->mY1 : walled->mY0;
        lo = {static_cast<int32_t>(wall + x0), static_cast<int32_t>(wall + y0),
              static_cast<int32_t>(walled->mLevel) + 1};
        hi = {static_cast<int32_t>(x1 - wall - 1.0f), static_cast<int32_t>(y1 - wall - 1.0f),
              static_cast<int32_t>(walled->mLevel) + 1};
    }

    mRoofLevels.erase(entry);
    roofs.erase(found); // releases the roof

    cRZMessage2Standard *const removed = NewMessage(kRemovedMessage);
    auto *const data = new cRoofAddSpec(id, minX, minY, level, maxX, maxY, level, type);
    if (data) data->AddRef();
    removed->SetIGZUnknown(data);
    Send(removed);

    if (type == kRoomRoofType) {
        cRZMessage2Standard *const support = NewMessage(kSupportMessage);
        worlditer::TileBoxIterator tiles;
        tiles.Construct(&lo, &hi);
        while (!tiles.Done()) {
            worlditer::TileCoord tile;
            tiles.Get(&tile);
            auto *const changed = new cSupportChanged(false, cSupportChanged::kRoof, tile.x, tile.y, tile.level, 0xf, -1);
            if (changed) changed->AddRef();
            support->SetIGZUnknown(changed);
            Send(support);
            ReleaseIf(changed);
            tiles.Next();
        }
        ReleaseIf(support);
    }

    ReleaseIf(data);
    ReleaseIf(removed);
    return true;
}

bool cWorldRoof::PostLevelChanged(int32_t level)
{
    const int32_t count = mWorld->GetLevelCount();
    for (int32_t i = (std::max)(level - 2, 0); i <= level + 2 && i < count; ++i) PostChanged(mLevels[i]);
    return true;
}

void cWorldRoof::SetPitch(float pitch)
{
    mPitch = pitch;
    for (const LevelRoofs &roofs : mLevels) {
        for (const auto &entry : roofs) {
            const int32_t type = entry.second->mType;
            const cRZAutoRefCount<cBaseRoofType> roof = entry.second;
            if (type != kFlatGableType && type != kPlainHipType && type != kFlatGableType2) roof->SetPitch(pitch);
        }
    }
    PostRefresh();
}

void cWorldRoof::SetRoofPitch(int32_t id, float pitch)
{
    const auto level = mRoofLevels.find(id);
    if (level == mRoofLevels.end()) return;
    const LevelRoofs &roofs = mLevels[level->second];
    const auto found = roofs.find(id);
    if (found != roofs.end()) {
        const cRZAutoRefCount<cBaseRoofType> roof = found->second;
        roof->SetPitch(pitch);
    }
    PostRefresh();
}

void cWorldRoof::SetVisible(bool visible)
{
    mVisible = visible;
    Post<cRoofVisibilityChange>(kVisibilityMessage, mVisible != 0);
}

float cWorldRoof::CeilingHeightAt(const WorldPoint *point, bool gableEndsOnly)
{
    RoofIds ids;
    GetRoofIdsOnLevel(&ids, point->level, false);
    float best = 0.0f;
    bool found = false;
    for (const int32_t id : ids) {
        if (gableEndsOnly) {
            if (!HasGableEnds(id)) continue;
            found = true;
            if (!IsOnGableEnd(id, point)) continue;
        } else {
            found = true;
        }
        const float height = RoofHeightAt(id, point->x, point->y, point->level, true);
        best = height > best ? height : best;
    }
    if (found) return best;
    const WorldPoint above{point->x, point->y, point->level + 1};
    return static_cast<float>(worldheights::GroundHeightAt(&above));
}

float cWorldRoof::RoofCeilingHeightAt(const WorldPoint *point)
{
    RoofIds ids;
    GetRoofIdsOnLevel(&ids, point->level, false);
    float best = 0.0f;
    bool found = false;
    for (const int32_t id : ids) {
        const float height = RoofHeightAt(id, point->x, point->y, point->level, true);
        if (height != -FLT_MAX) {
            best = height > best ? height : best;
            found = true;
        }
    }
    if (found) return best;
    const WorldPoint above{point->x, point->y, point->level + 1};
    return static_cast<float>(worldheights::GroundHeightAt(&above));
}

float cWorldRoof::TopRoofHeight(float x, float y, int32_t *outLevel, bool includeEaves)
{
    float best = 0.0f;
    for (int32_t level = 0; level < mWorld->GetLevelCount(); ++level) {
        const WorldPoint point{x, y, level};
        if (!HasRoofAt(&point, includeEaves)) continue;
        const float height = CeilingHeightAt(&point, false);
        if (outLevel && height > best) *outLevel = level;
        best = height > best ? height : best;
    }
    return best;
}

tRoofObject *cWorldRoof::GetRoof(int32_t id)
{
    return FindRoof(id);
}

void cWorldRoof::GetRoofIdsOnLevel(RoofIds *out, int32_t level, bool nearby)
{
    const int32_t count = mWorld->GetLevelCount();
    if (!nearby) {
        AppendIds(out, mLevels[level]);
        return;
    }
    for (int32_t i = (std::max)(level - 1, 0); i <= level + 2 && i < count; ++i) AppendIds(out, mLevels[i]);
}

void cWorldRoof::GetRoofIdsOfType(RoofIds *out, int32_t level, int32_t type)
{
    if (level < 0) return;
    for (const auto &entry : mLevels[level]) {
        if (entry.second->mType == type) out->push_back(static_cast<int32_t>(entry.second->mRoofId));
    }
}

void cWorldRoof::GetAllRoofIds(RoofIds *out)
{
    const int32_t count = mWorld->GetLevelCount();
    for (int32_t level = 0; level < count; ++level) AppendIds(out, mLevels[level]);
}

void cWorldRoof::ListRoofsInRect(RoofIds *out, int32_t level, float x0, float x1, float y0, float y1)
{
    if (level < 0 || level > mWorld->GetMaxLevel()) return;
    // ORIGINAL-BUG: the high bound is compared with the low one instead of x0 (y0), so it is always x1 (y1); every
    // caller passes the corners in order.
    const float minX = x1 < x0 ? x1 : x0;
    const float maxX = x1 > minX ? x1 : minX;
    const float minY = y1 < y0 ? y1 : y0;
    const float maxY = y1 > minY ? y1 : minY;
    for (const auto &entry : mLevels[level]) {
        if (entry.second->OverlapsRect(minX, maxX, minY, maxY)) out->push_back(entry.first);
    }
}

float cWorldRoof::RoofHeightAt(int32_t id, float x, float y, int32_t level, bool interpolate)
{
    cBaseRoofType *const roof = FindRoof(id);
    if (!roof) return 0.0f;
    const float margin = level < static_cast<int32_t>(roof->mLevel) ? kBelowRoofMargin : 0.0f;
    return interpolate ? roof->InterpolatedHeight(x, y, margin) : roof->CellHeight(x, y, 0.0f);
}

double cWorldRoof::RoofHeightAbove(int32_t id, float x, float y, int32_t level, bool nearCorners)
{
    cBaseRoofType *const roof = FindRoof(id);
    if (!roof) return 0.0;
    const int32_t roofLevel = static_cast<int32_t>(roof->mLevel);
    const float height = roof->InterpolatedHeight(x, y, level < roofLevel ? kBelowRoofMargin : 0.0f);
    if (level + 1 != roofLevel || height != kNoHeight) return height;
    if (!nearCorners || !roof->NearCorners(x, y)) return 0.0;
    const WorldPoint ground{x, y, roofLevel};
    return worldheights::GroundHeightAt(&ground) + static_cast<double>(kAboveGround);
}

bool cWorldRoof::HasRoofAt(const WorldPoint *point, bool includeEaves)
{
    if (point->level < 0) return false;
    for (const auto &entry : mLevels[point->level]) {
        cBaseRoofType *const roof = entry.second.Get();
        if (!roof->ContainsVertex(point->x, point->y)) continue;
        if (includeEaves || !roof->IsOverEaves(point->x, point->y)) return true;
    }
    return false;
}

bool cWorldRoof::RoofContainsPoint(int32_t id, const float *point)
{
    cBaseRoofType *const roof = FindRoof(id);
    return roof && roof->ContainsVertex(point[0], point[1]);
}

uint8_t cWorldRoof::RidgeEdgesAt(int32_t id, float x, float y, int32_t)
{
    cBaseRoofType *const roof = FindRoof(id);
    return roof ? roof->RidgeEdges(x, y) : 0;
}

uint8_t cWorldRoof::HipEdgesAt(int32_t id, float x, float y, int32_t)
{
    cBaseRoofType *const roof = FindRoof(id);
    return roof ? roof->HipEdges(x, y) : 0;
}

bool cWorldRoof::IsOverEavesAt(int32_t id, float x, float y)
{
    cBaseRoofType *const roof = FindRoof(id);
    return roof && roof->IsOverEaves(x, y);
}

bool __cdecl cWorldRoof::HasGableEndsType(int32_t type)
{
    switch (type) {
    case 1: case 2: case 3: case 4: case 10: case 11: case 13: case 14: case 15: case 17: case 18: case 20: case 21:
        return true;
    default:
        return false;
    }
}

bool cWorldRoof::HasGableEnds(int32_t id)
{
    const tRoofObject *const roof = GetRoof(id);
    return roof && HasGableEndsType(roof->mType);
}

bool cWorldRoof::IsOnAnyGableEnd(const WorldPoint *point)
{
    if (point->level < 0) return false;
    for (const auto &entry : mLevels[point->level]) {
        const cRZAutoRefCount<cBaseRoofType> roof = entry.second;
        if (IsOnGableEnd(entry.first, point) && roof->ContainsVertex(point->x, point->y)) return true;
    }
    return false;
}

bool __cdecl cWorldRoof::OnDiagonalEdge(const float *lo, const float *hi, const float *point, int32_t edge)
{
    const int32_t loX = static_cast<int32_t>(lo[0]);
    const int32_t loY = static_cast<int32_t>(lo[1]);
    const int32_t hiX = static_cast<int32_t>(hi[0]);
    const int32_t hiY = static_cast<int32_t>(hi[1]);
    const bool wide = std::abs(hiX - loX) >= std::abs(hiY - loY);
    float y;
    switch (edge) {
    case 0: y = static_cast<float>(wide ? loY - loX : hiY - hiX) + point[0]; break;
    case 1: y = static_cast<float>(hiY + hiX) - point[0]; break;
    case 2: y = static_cast<float>(loY + loX) - point[0]; break;
    case 3: y = static_cast<float>(wide ? hiY - hiX : loY - loX) + point[0]; break;
    default: return false;
    }
    return point[1] == y;
}

bool cWorldRoof::IsOnGableEnd(int32_t id, const WorldPoint *point)
{
    const tRoofObject *const roof = GetRoof(id);
    float lo[2];
    float hi[2];
    const float corner0[2] = {roof->mX0, roof->mY0};
    const float corner1[2] = {roof->mX1, roof->mY1};
    OrderRoofCorners(corner0, corner1, &lo[0], &lo[1], &hi[0], &hi[1]);
    const float minX = roof->mX0 > roof->mX1 ? roof->mX1 : roof->mX0;
    const float maxX = roof->mX1 > roof->mX0 ? roof->mX1 : roof->mX0;
    const float minY = roof->mY0 > roof->mY1 ? roof->mY1 : roof->mY0;
    const float maxY = roof->mY1 > roof->mY0 ? roof->mY1 : roof->mY0;
    const float x = point->x;
    const float y = point->y;
    const float at[2] = {x, y};
    const int32_t type = roof->mType;
    const bool ridgeAlongX = roof->mRidgeAlongX != 0;
    const bool noEavesX = roof->mNoEavesX != 0;
    const bool noEavesY = roof->mNoEavesY != 0;
    const auto onEdge = [&](int32_t edge) { return OnDiagonalEdge(lo, hi, at, edge); };
    const bool halfGable = type == 1 || type == 18;      // the gables with one sloped side
    const bool halfDiagonal = type == 13 || type == 21;  // as diagonal ones

    switch (type) {
    case 1: case 3: case 4: case 15: case 17: case 18:
        if (ridgeAlongX) {
            if (x == minX || x == maxX) return true;
            if (!halfGable) return false;
            return noEavesY ? y == maxY : y == minY;
        }
        if (y == minY || y == std::floor(maxY)) return true;
        if (!halfGable) return false;
        return noEavesX ? x == maxX : x == minX;
    case 2:
        if (ridgeAlongX) return noEavesX ? x == maxX : x == minX;
        return noEavesY ? y == maxY : y == minY;
    case 10: case 11: case 13: case 20: case 21:
        if (ridgeAlongX) {
            if (halfDiagonal && onEdge(noEavesY ? 0 : 3)) return true;
            return onEdge(1) || onEdge(2);
        }
        if (onEdge(0) || onEdge(3)) return true;
        if (!halfDiagonal) return false;
        return onEdge(noEavesX ? 1 : 2);
    case 14:
        if (ridgeAlongX) return onEdge(noEavesX ? 1 : 2);
        return onEdge(noEavesY ? 0 : 3);
    default:
        return false;
    }
}

bool cWorldRoof::IsClearOfRoofs(float clearance, const WorldPoint *point, bool nearCorners)
{
    const WorldPoint below{point->x, point->y, point->level - 1};
    if (!HasRoofAt(point, true) && !HasRoofAt(&below, true)) return true;
    RoofIds ids;
    GetRoofIdsOnLevel(&ids, point->level, true);
    float best = 0.0f;
    const float ground = static_cast<float>(worldheights::GroundHeightAt(point));
    for (const int32_t id : ids) {
        const tRoofObject *const roof = GetRoof(id);
        const float height =
            static_cast<float>(RoofHeightAbove(id, point->x, point->y, point->level, nearCorners));
        const float counted = roof->mType == kLowRoofType ? ground + kLowRoofHeight : height;
        best = counted > best ? counted : best;
    }
    return !(ground + clearance > best && best > ground + kClearance);
}

bool cWorldRoof::TileUnderRoof(const int32_t *tile)
{
    RoofIds ids;
    GetRoofIdsOfType(&ids, tile[2] - 1, kRoomRoofType);
    const int32_t wall = static_cast<int32_t>(mWorld->GetWallHeight());
    for (const int32_t id : ids) {
        const tRoofObject *const roof = GetRoof(id);
        const int32_t minX = static_cast<int32_t>(roof->mX0 > roof->mX1 ? roof->mX1 : roof->mX0);
        const int32_t maxX = static_cast<int32_t>(roof->mX1 > roof->mX0 ? roof->mX1 : roof->mX0);
        const int32_t minY = static_cast<int32_t>(roof->mY0 > roof->mY1 ? roof->mY1 : roof->mY0);
        const int32_t maxY = static_cast<int32_t>(roof->mY1 > roof->mY0 ? roof->mY1 : roof->mY0);
        if (tile[0] >= minX + wall && tile[1] >= minY + wall && tile[0] < maxX - wall && tile[1] < maxY - wall)
            return true;
    }
    return false;
}

bool cWorldRoof::RoofNormalAt(float x, float y, int32_t level, float *normal)
{
    using nGZCompGeom::Vec3;
    const float top = TopRoofHeight(x, y, nullptr, true);
    RoofIds ids;
    GetRoofIdsOnLevel(&ids, level, false);
    std::set<Vec3, RoofNormalLess, GZServiceAllocator<Vec3>> normals;
    for (const int32_t id : ids) {
        float found[3] = {0.0f, 0.0f, 0.0f};
        if (SurfaceNormalAt(id, x, y, top, found)) normals.insert(Vec3{found[0], found[1], found[2]});
    }
    if (normals.size() < 2) return false;
    Vec3 sum{0.0f, 0.0f, 0.0f};
    for (const Vec3 &each : normals) {
        sum.x += each.x;
        sum.y += each.y;
        sum.z += each.z;
    }
    const float length = static_cast<float>(std::sqrt(static_cast<double>(sum.x * sum.x + sum.y * sum.y + sum.z * sum.z)));
    const float inverse = 1.0f / length;
    normal[0] = sum.x * inverse;
    normal[1] = sum.y * inverse;
    normal[2] = sum.z * inverse;
    return true;
}

bool cWorldRoof::SurfaceNormalAt(int32_t id, float x, float y, float height, float *normal)
{
    const tRoofObject *const roof = GetRoof(id);
    const int32_t level = static_cast<int32_t>(roof->mLevel);
    if (!nGZCompGeom::NearlyEqual(RoofHeightAt(id, x, y, level, true), height)) return false;
    const LevelRoofs &roofs = mLevels[level];
    const auto found = roofs.find(id);
    return found != roofs.end() && found->second->SurfaceNormal(x, y, normal, 0.0f);
}

bool cWorldRoof::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kSaveVersion);
    stream->SetUint32(static_cast<uint32_t>(mRoofLevels.size()));
    for (const auto &entry : mRoofLevels) {
        const tRoofObject *const roof = GetRoof(entry.first);
        if (!roof) continue;
        // The flat gables keep their corners one tile in; they are saved as given.
        const float inset = roof->mType == kFlatGableType || roof->mType == kFlatGableType2 ? 1.0f : 0.0f;
        stream->SetSint32(static_cast<int32_t>(roof->mRoofId));
        stream->SetFloat32(inset + roof->mX0);
        stream->SetFloat32(inset + roof->mY0);
        stream->SetSint32(static_cast<int32_t>(roof->mLevel));
        stream->SetFloat32(roof->mX1 - inset);
        stream->SetFloat32(roof->mY1 - inset);
        stream->SetSint32(static_cast<int32_t>(roof->mLevel1));
        stream->SetUint32(static_cast<uint32_t>(roof->mType));
        stream->SetUint32(mPattern);
        stream->SetFloat32(roof->mPitch);
        stream->SetSint32(static_cast<int32_t>(roof->mUnidentified2c));
    }
    return true;
}

bool cWorldRoof::Read(ifaces::cIGZIStream *stream)
{
    // ORIGINAL-BUG: the reads' results are not checked, so a short stream leaves the original's locals as they were;
    // ours start at 0.
    uint32_t classId = 0;
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version < 1 || version > kSaveVersion) return false;
    uint32_t count = 0;
    stream->GetUint32(&count);
    mPitch = kDefaultPitch;
    for (uint32_t i = 0; i < count; ++i) {
        float pitch = kDefaultPitch;
        int32_t unidentifiedWord = 0;
        uint32_t id = 0;
        tRoofCorner a{};
        tRoofCorner b{};
        int32_t aLevel = 0;
        int32_t bLevel = 0;
        uint32_t type = 0;
        stream->GetUint32(&id);
        stream->GetFloat32(&a.x);
        stream->GetFloat32(&a.y);
        stream->GetSint32(&aLevel);
        stream->GetFloat32(&b.x);
        stream->GetFloat32(&b.y);
        stream->GetSint32(&bLevel);
        stream->GetUint32(&type);
        stream->GetUint32(&mPattern);
        if (version > 1) stream->GetFloat32(&pitch);
        if (version > 2) stream->GetSint32(&unidentifiedWord);
        a.level = static_cast<uint32_t>(aLevel);
        b.level = static_cast<uint32_t>(bLevel);
        StoreRoof(&a, &b, static_cast<int32_t>(type), pitch, static_cast<uint32_t>(unidentifiedWord),
                  static_cast<int32_t>(id));
        mLastId = (std::max)(id + 1, mLastId);
    }
    return true;
}

cIWorldRoof *__cdecl cWorldRoofAdapters::Create()
{
    return new (std::nothrow) cWorldRoof;
}

} // namespace nTSWorld
