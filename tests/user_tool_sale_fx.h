#pragma once
// Objects that hold others, link to their neighbours and bring walls, for the functions that sell them
// (src/ts/ObjectSale.h, src/ts/CornerObjectWalls.h): over the object tool's world and the services of its undo records.
//
// The undo manager makes real records: of objects each side's own, of walls the original's, which is not replaced yet. A test
// holds SaleServices for its whole length and calls Reset at the start of each run.
#include "user_tool_undoable_fx.h"

#include "ts/ObjectToolQueries.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstring>

namespace salefx {

using namespace undofx;
using recordfx::Cell;
using worldstructure::WallSegment;

using ObjectRecord = cTSUserToolUndoableObject;
using WallRecord = cTSUserToolUndoableWall;

constexpr uint32_t kObjectRecordTable = 0xdebb54; // cTSUserToolUndoableObject's
constexpr uint32_t kWallRecordTable = 0xdebf5c; // cTSUserToolUndoableWall's

struct SaleWorld {
    Plain catalog;
    int32_t linkFirst[kObjects], linkSecond[kObjects], linkKind[kObjects]; // kind 0: it does not link
    uint32_t bareWalls;                                                    // bit (hash of the segment)
    uint64_t sold, refused, wallsGone;                                     // for RequireOccurred, over the whole test
};
inline SaleWorld gSale;

inline uint32_t SegmentHash(const WallSegment *wall) { return PointHash(&wall->from.x) + 3 * PointHash(&wall->to.x); }

inline bool __cdecl StandLinkData(ifaces::cTSObject *object, int32_t *first, int32_t *second, int32_t *kind)
{
    const int id = static_cast<FakeObject *>(object)->id;
    if (!gSale.linkKind[id]) return false;
    *first = gSale.linkFirst[id];
    *second = gSale.linkSecond[id];
    *kind = gSale.linkKind[id];
    return true;
}

// ---- the records in the log ----

inline void LogRecordAndChildren(cTSUserToolUndoable *record, int depth = 1)
{
    const std::string indent(size_t(depth) * 2, ' ');
    if (HasTable(record, 0, kObjectRecordTable)) {
        auto *const about = static_cast<ObjectRecord *>(record);
        Log("%s%s in mode %u", indent.c_str(), Name(about->mObject.Get()).c_str(), about->mMode);
    } else if (vtpair::WordAt(record, 0) == uint32_t(reinterpret_cast<uintptr_t>(GameAddress<void>(kWallRecordTable)))) {
        for (const WallRecord::Wall &wall : static_cast<WallRecord *>(record)->mWalls) {
            Log("%swall %u at %s: %s, %s", indent.c_str(), wall.mWallId, Words(&wall.mSegment, 6).c_str(),
                wall.mPattern.text ? wall.mPattern.text : "(null)", wall.mOtherPattern.text ? wall.mOtherPattern.text : "(null)");
        }
    }
    Log("%scost %08x, children %zu %zu %zu", indent.c_str(), Bits(record->mValueToFloor), record->mPreChildren.size(),
        record->mMidChildren.size(), record->mPostChildren.size());
    for (const auto *const children : {&record->mPreChildren, &record->mMidChildren, &record->mPostChildren}) {
        for (const auto &child : *children) LogRecordAndChildren(static_cast<cTSUserToolUndoable *>(child.Get()), depth + 1);
    }
}

// ---- the undo manager and the walls ----

inline cTSUserToolUndoable *NewSaleRecord(uint32_t classId)
{
    if (classId == ObjectRecord::kClassId) return recordfx::NewObjectRecord();
    if (classId == WallRecord::kClassId) {
        return reinterpret_cast<cTSUserToolUndoable *(__cdecl *)()>(GameAddress<void>(0x6bb219))();
    }
    Die("record class", std::to_string(classId).c_str());
}

struct SaleTables {
    Table undoManager = T().undoManager, partitions = T().partitions, globals = T().globals, catalog;
    ObjectTable objects;

    SaleTables()
    {
        globals.On(16, [](Plain *, void *) -> void * { return &gSale.catalog; });
        catalog.On(19, [](Plain *, void *, uint32_t key) -> void * { // a bare wall is no product
            Log("wall part %u of the catalogue", key);
            return nullptr;
        });
        undoManager.On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
            Log("new record %#x for %s", classId, Name(*out).c_str());
            cTSUserToolUndoable *const made = NewSaleRecord(classId);
            made->mWorldDB = WorldOfTests(); // as Init sets it
            made->AddRef();
            *out = made;
        });
        partitions
            .On(14, [](Plain *, void *, uint32_t id, const nTSWorld::WorldName *a, const nTSWorld::WorldName *b,
                       const WallSegment *wall) -> uint32_t {
                Log("wall %u up at %s: %s, %s", id, Words(wall, 6).c_str(), a->text ? a->text : "(null)",
                    b->text ? b->text : "(null)");
                return fuzz::DirtyBool(true);
            })
            .On(19, [](Plain *, void *, const WallSegment *wall) -> uint32_t {
                Log("bare wall down at %s", Words(wall, 6).c_str());
                ++gSale.wallsGone;
                return fuzz::DirtyBool(true);
            })
            .On(45, [](Plain *, void *, const WallSegment *wall) -> uint32_t {
                const bool there = Bit(gSale.bareWalls, SegmentHash(wall));
                Log("asked for a bare wall at %s: %d", Words(wall, 6).c_str(), there);
                return fuzz::DirtyBool(there);
            })
            // It was put up the other way round.
            .On(46, [](Plain *, void *, WallSegment *out, const WallSegment *wall) -> void * {
                *out = {wall->to, wall->from};
                return out;
            });
        objects.On(167, [](FakeObject *self, void *, float *out, int32_t index) -> float * {
            // A side of a tile: from a corner to the next.
            static constexpr float kCorners[5][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0}};
            const int side = (self->id + index) % 4;
            const float rect[6] = {kCorners[side][0], kCorners[side][1], 0, kCorners[side + 1][0], kCorners[side + 1][1], 0};
            std::memcpy(out, rect, sizeof(rect));
            return out;
        });
    }
};

struct SaleServices {
    recordfx::RecordServices records;
    Cell world{0x10cc298, &gWorld.worldDb};
    shape::StandIn linkData{0x67b9bd, &objecttool::GetLinkData, &StandLinkData};

    SaleServices() { gSale.sold = gSale.refused = gSale.wallsGone = 0; }

    void Reset(Rng &rng)
    {
        static SaleTables tables;
        records.Reset(rng);
        T().worldDb.On(73, [](Plain *, void *, const nTSWorld::WorldTile *tile) -> bool {
            return Bit(W().inWorld, TileHash(tile));
        });
        W().undoManager.vt = tables.undoManager.Slots();
        W().partitions.vt = tables.partitions.Slots();
        W().globals.vt = tables.globals.Slots();
        Place(gSale.catalog, tables.catalog, "catalogue");
        tables.objects.Use();
        W().inWorld |= rng.Next() | (rng.Next() << 12);
        W().cheat = rng.Chance(8);
        gSale.bareWalls = ~(rng.Next() & (rng.Next() << 8));

        // An object that may not go keeps all that holds it: most may.
        static constexpr uint16_t kTypes[] = {0x70, 0x71, 0x7b, 0x7b, 0x76, 0x76, 0x76, 0x25, 0x13, 0xa7};
        const bool easy = rng.Chance(60);
        for (int i = 0; i < kObjects; ++i) {
            FakeObject &object = W().object[i];
            object.attribute[0x3b] = rng.Pick(kTypes);
            object.attribute[0x3e] = uint16_t(rng.Chance(easy ? 2 : 15) ? 1 : 0);
            object.attribute[0x2b] = uint16_t((easy || rng.Chance(80) ? 2 : 0) | (easy || rng.Chance(70) ? 8 : 0) |
                                              (rng.Chance(80) ? 0x80 : 0));
            object.inUse = rng.Chance(easy ? 2 : 10);
            object.falseTree = rng.Chance(10);
            object.fixed[0] = int32_t(rng.Below(8)) + 3;
            object.fixed[1] = int32_t(rng.Below(8)) + 3;
            object.level = int16_t(rng.Below(3));
            // Neighbours above have higher ids and those below lower ones, so that every walk ends; and some have none.
            const auto above = [&] { return rng.Chance(45) ? -1 : i + 1 + int32_t(rng.Below(3)); };
            const auto below = [&] { return rng.Chance(45) ? -1 : (std::max)(i - 1 - int32_t(rng.Below(3)), -1); };
            object.attribute[0x50] = uint16_t(above());
            object.attribute[0x51] = uint16_t(below());
            gSale.linkFirst[i] = below();
            gSale.linkSecond[i] = above();
            gSale.linkKind[i] = int32_t(rng.Below(9));
        }
    }
};

inline FakeObject *AnyObject(Rng &rng) { return &W().object[rng.Below(kObjects)]; }

} // namespace salefx
