#include "world/cRoomManager.h"
#include "game/vtable.h"
#include "ifaces/cIGZMessageServer.h"
#include "ts/cTSPersistSystem.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/WorldTileRects.h"

#include <algorithm>
#include <cstdlib>
#include <new>

namespace nTSWorld {

namespace {

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}
void *MessageServer() { return GetCachedMessageServer(); }

// The tile record a room's list holds for every quarter of a whole tile.
constexpr uint8_t kWholeTile = 0xf;
// FirstQuadrant's and RandomQuadrant's answer for an id without tiles.
constexpr TileQuadrant kNoQuadrant{-1, -1, 0, 0xff};

bool SameTile(const TileQuadrant &a, const TileQuadrant &b) { return a.x == b.x && a.y == b.y && a.level == b.level; }

// QueueSegment's neighbours of a quarter: a corner's two sides, and a side's two corners.
struct QuadrantPair {
    uint8_t a, b;
};
QuadrantPair CornerSides(uint8_t corner)
{
    switch (corner) {
    case 3: return {2, 1};
    case 6: return {4, 2};
    case 9: return {1, 8};
    case 12: return {8, 4};
    default: return {0, 0};
    }
}
QuadrantPair SideCorners(uint8_t side)
{
    switch (side) {
    case 1: return {3, 9};
    case 2: return {6, 3};
    case 4: return {12, 6};
    case 8: return {9, 12};
    default: return {0, 0};
    }
}

} // namespace

cRoomManager::cRoomManager() = default;
cRoomManager::~cRoomManager() noexcept = default;

cRoomManager *__cdecl cRoomManager::Create() { return new cRoomManager; }

cRoomManager *__fastcall cRoomManagerAdapters::Construct(void *memory, void *) { return ::new (memory) cRoomManager; }

// ---- cIGZUnknown ----

bool cRoomManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out || (iid != 1 && iid != kIid)) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cRoomManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// ---- cIRoomManager ----

bool cRoomManager::Read(void *fileRef, uint32_t instance)
{
    if (PersistSystem()->ReadResourceFromSegment(static_cast<cIGZSerializable *>(mGrid.Get()), fileRef, instance, 0) != 0)
        return false; // 0 on success
    Rebuild();
    return true;
}

void cRoomManager::Write(void *fileRef, uint32_t instance)
{
    PersistSystem()->WriteResourceToFileRef(static_cast<cIGZSerializable *>(mGrid.Get()), fileRef, instance);
}

bool cRoomManager::Reset()
{
    mGrid->Fill(RoomIDTile{}); // the grid is used unchecked, as the original does
    mPending.clear();
    mQuadrants.clear();
    mDirty.clear();
    Rebuild();
    return true;
}

void cRoomManager::Init(int32_t x0, int32_t y0, int32_t level0, int32_t x1, int32_t y1, int32_t level1)
{
    mOriginX = x0;
    mOriginY = y0;
    mOriginZ = level0;
    const int32_t sizeX = x1 - x0 + 1, sizeY = y1 - y0 + 1, sizeZ = level1 - level0 + 1;
    mGrid = new RoomIDGrid;
    mGrid->Resize(sizeX, sizeY, sizeZ);
    mGrid->Fill(RoomIDTile{});

    mQuadrants.clear();
    auto &room0 = mQuadrants[0];
    room0.reserve(size_t(sizeX) * size_t(sizeY));
    for (int32_t level = level0; level <= level1; ++level)
        for (int32_t x = x0; x <= x1; ++x)
            for (int32_t y = y0; y <= y1; ++y)
                room0.push_back({x, y, level, kWholeTile});
}

void cRoomManager::ShiftLevels(int32_t delta, bool top)
{
    if (delta == 0) return;
    const int32_t originX = mOriginX, originY = mOriginY, originZ = mOriginZ;
    const int32_t sizeX = mGrid->mSizeX, sizeY = mGrid->mSizeY;
    const int32_t topLevel = mGrid->mSizeZ + originZ; // one past the highest level
    mGrid->ShiftLevels(delta, top);
    const int32_t newOriginZ = top ? originZ : originZ - delta;

    if (delta < 0) {
        // The dropped levels leave every list.
        const int32_t first = top ? topLevel + delta : originZ;
        const int32_t last = top ? topLevel - 1 : originZ - delta - 1;
        for (auto &[id, tiles] : mQuadrants)
            std::erase_if(tiles, [&](const TileQuadrant &q) { return q.level >= first && q.level <= last; });
    } else {
        // The added levels are room 0, whole.
        auto &room0 = mQuadrants[0];
        const int32_t first = top ? topLevel : originZ - delta;
        const int32_t last = top ? topLevel + delta - 1 : originZ - 1;
        for (int32_t level = first; level <= last; ++level)
            for (int32_t x = originX; x < originX + sizeX; ++x)
                for (int32_t y = originY; y < originY + sizeY; ++y) {
                    room0.push_back({x, y, level, kWholeTile});
                    mGrid->At(x - originX, y - originY, level - newOriginZ) = RoomIDTile{};
                }
    }
    if (!top) mOriginZ -= delta;
}

void cRoomManager::QueueSegment(const float *segment, uint16_t id)
{
    TileQuadrant q{};
    worldrect::SegmentToQuadrants(&q, segment);
    bool merged = false;
    if (worldmath::IsCornerQuadrant(int8_t(q.quadrant))) {
        // A corner takes over the queued changes of its two sides.
        const QuadrantPair sides = CornerSides(q.quadrant);
        for (const uint8_t side : {sides.a, sides.b}) {
            const auto it = mPending.find({q.x, q.y, q.level, side});
            if (it != mPending.end()) {
                mPending.erase(it);
                merged = true;
            }
        }
    } else {
        // A side next to a queued corner is not queued itself: the corner is marked merged instead.
        // ORIGINAL-BUG: for quadrant 0 or 15 the original looks up keys whose quadrant is the id parameter's (garbage)
        // high byte; ours looks up quadrant 0. The test does not feed such segments (see tests/world_room_manager.cpp).
        const QuadrantPair corners = SideCorners(q.quadrant);
        const auto a = mPending.find({q.x, q.y, q.level, corners.a});
        if (a != mPending.end()) {
            a->second.merged = true;
            merged = true;
        }
        const auto b = mPending.find({q.x, q.y, q.level, corners.b});
        if (b != mPending.end()) {
            b->second.merged = true;
            return;
        }
        if (merged) return;
    }
    mPending.try_emplace(q, RoomChange{id, merged}); // a quarter already queued keeps its change
}

void cRoomManager::ApplyChanges()
{
    // The room the changed quarters belonged to: read from each quarter, before it changes, until one is in a room
    // other than -1 (the original keeps -1 as its "not read yet" value, so a quarter in room -1 reads the next one).
    int16_t from = -1;
    int16_t last = -1;
    for (const auto &[q, change] : mPending) {
        last = int16_t(change.id);
        if (from == -1) from = RoomAtUnchecked(&q);
        SetRoom(change.id, &q);
    }
    for (const auto &[q, change] : mPending)
        if (!change.merged) FloodNeighbours(from, int16_t(change.id), &q);
    mPending.clear();
    MarkDirty(last);
}

void cRoomManager::BroadcastDirty()
{
    void *const server = MessageServer();
    auto *const message = new cRZMessage2Standard; // cRZMessage2Standard's operator new is noexcept: null on failure
    if (!message) return;
    message->AddRef();
    if (mKind >= 0 && mKind < 3) message->SetType(kRoomMessage[mKind]);
    for (const int16_t id : mDirty) {
        if (mQuadrants.find(id) == mQuadrants.end()) continue;
        message->SetData1(uint32_t(int32_t(id)));
        As<ifaces::cIGZMessageServer>(server)->MessageSend(message);
    }
    mDirty.clear();
    message->Release();
}

void cRoomManager::SetRoom(uint16_t id, const TileQuadrant *q)
{
    RoomIDTile &tile = TileAt(q);
    // ORIGINAL-BUG: with an empty mask the original moves the tile out of an uninitialised id; ours moves it out of
    // room 0. Only non-empty masks reach here in game.
    int16_t old = 0;
    for (int i = 0; i < 4; ++i) {
        if (!(q->quadrant & (1u << i))) continue;
        old = tile.segment[i];
        if (old != int16_t(id)) tile.segment[i] = int16_t(id);
    }
    MoveQuadrant(q, old, int16_t(id));
}

int16_t cRoomManager::RoomAt(const TileQuadrant *q, bool outsideIsMinusOne)
{
    if (!mGrid) return outsideIsMinusOne ? -1 : 0;
    const int32_t x = q->x - mOriginX, y = q->y - mOriginY, z = q->level - mOriginZ;
    if (x < 0 || x >= mGrid->mSizeX || y < 0 || y >= mGrid->mSizeY || z < 0 || z >= mGrid->mSizeZ)
        return outsideIsMinusOne ? -1 : 0;
    return RoomAtUnchecked(q);
}

void cRoomManager::QuadrantsOf(int16_t id, QuadrantList *out)
{
    const auto it = mQuadrants.find(id);
    if (it == mQuadrants.end()) return;
    out->clear();
    out->reserve(it->second.size());
    for (const TileQuadrant &q : it->second) out->push_back(q);
}

TileQuadrant cRoomManager::FirstQuadrant(int16_t id)
{
    const auto it = mQuadrants.find(id);
    if (it == mQuadrants.end() || it->second.empty()) return kNoQuadrant;
    return it->second.front();
}

void cRoomManager::RoomIds(RoomIdSet *out)
{
    out->clear();
    for (const auto &[id, tiles] : mQuadrants)
        if (id != 0 && id != -1) out->insert(id);
}

void cRoomManager::RoomIdsOnLevel(int32_t level, RoomIdSet *out)
{
    out->clear();
    for (const auto &[id, tiles] : mQuadrants)
        if (id != 0 && id != -1 && FirstQuadrant(id).level == level) out->insert(id);
}

TileQuadrant cRoomManager::RandomQuadrant(int16_t id)
{
    const auto it = mQuadrants.find(id);
    if (it == mQuadrants.end() || it->second.empty()) return kNoQuadrant;
    return it->second[size_t(std::rand()) % it->second.size()];
}

// ---- helpers ----

void cRoomManager::Rebuild()
{
    mQuadrants.clear();
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    mOriginZ = world->GetMinLevel();
    worlditer::TileBoxIterator tiles{};
    tiles.ConstructAll(world);
    for (; !tiles.Done(); tiles.Next()) {
        worlditer::TileCoord tile{};
        tiles.Get(&tile);
        std::map<int16_t, uint8_t> masks; // the quarters of each room on this tile
        for (int i = 0; i < 4; ++i) {
            const uint8_t bit = uint8_t(1u << i);
            const TileQuadrant quarter{tile.x, tile.y, tile.level, bit};
            masks[cRoomManager::RoomAt(&quarter, false)] |= bit;
        }
        for (const auto &[id, mask] : masks) mQuadrants[id].push_back({tile.x, tile.y, tile.level, mask});
    }
}

int16_t cRoomManager::RoomAtUnchecked(const TileQuadrant *q) const
{
    const RoomIDTile &tile = TileAt(q);
    for (int i = 0; i < 4; ++i)
        if (q->quadrant & (1u << i)) return tile.segment[i];
    return -1;
}

void cRoomManager::MoveQuadrant(const TileQuadrant *q, int16_t from, int16_t to)
{
    auto &source = mQuadrants[from];
    auto &target = mQuadrants[to];
    const auto old = std::find_if(source.begin(), source.end(), [&](const TileQuadrant &r) { return SameTile(r, *q); });
    if (old != source.end()) {
        if ((old->quadrant & q->quadrant) == old->quadrant)
            source.erase(old);
        else
            old->quadrant &= uint8_t(~q->quadrant);
    }
    const auto entry = std::find_if(target.begin(), target.end(), [&](const TileQuadrant &r) { return SameTile(r, *q); });
    if (entry != target.end())
        entry->quadrant |= q->quadrant;
    else
        target.push_back(*q);
}

void cRoomManager::FloodNeighbours(int16_t from, int16_t to, const TileQuadrant *q)
{
    if (from == to) return;
    for (uint32_t step = 0; step < 2; ++step) {
        TileQuadrant next{};
        worldmath::StepQuadrantTile(&next, q, step);
        FloodFill(from, to, &next);
    }
}

void cRoomManager::FloodFill(int16_t from, int16_t to, const TileQuadrant *q)
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (RoomAtUnchecked(q) != from) return;
    SetRoom(uint16_t(to), q);
    for (uint32_t step = 0; step < 3; ++step) {
        TileQuadrant next{};
        worldmath::StepQuadrantTile(&next, q, step);
        if (world->IsInWorld(float(next.x), float(next.y))) FloodFill(from, to, &next);
    }
}

void cRoomManager::MarkDirty(int16_t id)
{
    if (id != -1) mDirty.insert(id);
}

} // namespace nTSWorld
