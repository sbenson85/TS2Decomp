#pragma once
// The lot the wall, floor pattern and eyedropper tools work on (over tests/user_tool_ground_fx.h): patterns that belong to
// their tiles, rooms, decks and foundations with their products, walls across tiles, the toolbar's settings, and a scene
// window that shows costs, sizes and tooltips.
//
// Undo records are the original's own on both sides: their constructors and slots are not replaced yet.
#include "user_tool_ground_fx.h"
#include "user_tool_made_fx.h"

#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/cRoomManager.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>

namespace layfx {

using namespace groundfx;
using madefx::CompareSeeded;
using madefx::HasTable;

using PatternRecord = cTSUserToolUndoableFloorPattern;
using ElevationRecord = cTSUserToolUndoableFloorElevation;
using WallRecord = cTSUserToolUndoableWall;
using AwningRecord = cTSUserToolUndoableAwning;
using worldmath::TileQuadrant;

constexpr uint32_t kNoDeck = 0xffffffff;
constexpr int kDecks = 8;

struct Lot {
    WorldName pattern[2][kSpan][kSpan][kLevels][4]; // of the side, the tile and the quarter
    uint16_t rotation[2][kSpan][kSpan][kLevels][4];
    uint32_t deck[kSpan][kSpan][kLevels]; // its key: 0 to 7, or none
    uint32_t mixedDecks;                  // bit (hash of the quarter): it has none after all
    int16_t room[kSpan][kSpan];           // 0: outside
    // Bit (hash of the tile): it is above the ground; walls and fences across it, and which way.
    uint32_t above, walls, fences, wallsOtherWay, fencesOtherWay;
    bool quarterTiles; // the toolbar's
    struct {
        Plain plain;
        const char *pattern;
        uint32_t kind;
    } deckProduct[kDecks];

    float picked[3];                           // the place under the mouse, as the window says
    uint32_t pick;                             // what PickFloorOrCeiling says it is
    cTSUserToolBase *tool;                     // that hears of changes
    std::vector<cTSUserToolUndoable *> pushed; // held by the undo manager
    uint64_t moved, pushes;                    // corners and records, for RequireOccurred over the whole test
};
inline Lot gLot;
inline Lot &L() { return gLot; }

inline int Clamped(int32_t value, int32_t low, int32_t count)
{
    return int((std::min)((std::max)(value - low, 0), count - 1));
}
template <class T> T &At(T (&grid)[kSpan][kSpan][kLevels], const Tile &tile)
{
    return grid[Clamped(tile.x, 0, kSpan)][Clamped(tile.y, 0, kSpan)][Clamped(tile.level, kLowest, kLevels)];
}
template <class T> T &At(T (&grid)[kSpan][kSpan][kLevels][4], const Tile &quarter)
{
    return grid[Clamped(quarter.x, 0, kSpan)][Clamped(quarter.y, 0, kSpan)][Clamped(quarter.level, kLowest, kLevels)]
               [QuarterOf(quarter)];
}
inline uint32_t CellHash(const int32_t *cell) { return uint32_t(cell[0] * 3 + cell[1] * 5 + cell[2] * 7); }

struct LotTables {
    Table database = GroundTables().database, walling = GroundTables().walling, catalog = FloorT().catalog;
    Table floorManager = FloorT().floorManager, toolbar = ServiceT().toolbar, window = T().window, deckProduct;

    LotTables()
    {
        database
            .On(13, [](Plain *, void *, const WorldName *name, const Tile *tile) -> void {
                Log("floor at %d %d %d/%d becomes %s", tile->x, tile->y, tile->level, tile->segments, Text(*name));
                At(L().pattern[0], *tile) = *name;
            })
            .On(14, [](Plain *, void *, const uint16_t *turn, const Tile *tile) -> void {
                Log("floor at %d %d %d/%d is turned %u", tile->x, tile->y, tile->level, tile->segments, *turn);
                At(L().rotation[0], *tile) = *turn;
            })
            .On(15, [](Plain *, void *, const WorldName *name, const Tile *tile) -> void {
                Log("ceiling at %d %d %d/%d becomes %s", tile->x, tile->y, tile->level, tile->segments, Text(*name));
                At(L().pattern[1], *tile) = *name;
            })
            .On(16, [](Plain *, void *, const uint16_t *turn, const Tile *tile) -> void {
                Log("ceiling at %d %d %d/%d is turned %u", tile->x, tile->y, tile->level, tile->segments, *turn);
                At(L().rotation[1], *tile) = *turn;
            })
            .On(18, [](Plain *, void *, float elevation, const Tile *corner) -> void {
                Log("corner %d %d %d goes to %08x", corner->x, corner->y, corner->level, Bits(elevation));
                ++L().moved;
                At(F().elevation, *corner) = elevation;
            })
            .On(43, [](Plain *, void *, WorldName *out, const Tile *tile) -> void * { return Named(out, At(L().pattern[0], *tile)); })
            .On(44, [](Plain *, void *, const Tile *tile) -> uint32_t { return 0x70000u | At(L().rotation[0], *tile); })
            .On(45, [](Plain *, void *, WorldName *out, const Tile *tile) -> void * { return Named(out, At(L().pattern[1], *tile)); })
            .On(46, [](Plain *, void *, const Tile *tile) -> uint32_t { return 0x70000u | At(L().rotation[1], *tile); })
            .On(56, [](Plain *, void *, const Tile *corner) -> uint32_t {
                return fuzz::DirtyBool(Bit(L().above, TileHash(corner)));
            })
            .On(58, [](Plain *, void *, const Tile *tile) -> uint32_t {
                return Bit(L().mixedDecks, TileHash(tile) + uint32_t(tile->segments)) ? kNoDeck : At(L().deck, *tile);
            })
            .On(62, [](Plain *, void *, const Tile *corner) -> float { return At(F().elevation, *corner); })
            .On(85, [](Plain *, void *) -> int32_t { return kSpan; })
            .On(86, [](Plain *, void *) -> int32_t { return kSpan + 1; });

        // Walls and fences across the tile: slots 47 and 48; and one from its first corner: 43 and 27.
        walling.On(47, [](Plain *, void *, const int32_t *cell) -> uint32_t { return fuzz::DirtyBool(Bit(L().walls, CellHash(cell))); })
            .On(48, [](Plain *, void *, const int32_t *cell) -> uint32_t { return fuzz::DirtyBool(Bit(L().fences, CellHash(cell))); })
            .On(43, [](Plain *, void *, const int32_t *edge) -> uint32_t {
                return fuzz::DirtyBool(Bit(L().wallsOtherWay, CellHash(edge) + uint32_t(edge[3])));
            })
            .On(27, [](Plain *, void *, const int32_t *edge) -> uint32_t {
                return fuzz::DirtyBool(Bit(L().fencesOtherWay, CellHash(edge) + uint32_t(edge[3])));
            })
            .On(76, [](Plain *, void *, int16_t room, nTSWorld::QuadrantList *out, int32_t kind) -> void {
                if (kind != 2) Die("room tiles", std::to_string(kind).c_str());
                for (int32_t x = 0; x < kSpan; ++x) {
                    for (int32_t y = 0; y < kSpan; ++y) {
                        if (L().room[x][y] != room) continue;
                        for (const int32_t level : {0, 1}) {
                            out->push_back({x, y, level, uint8_t((x * 5 + y * 3) % 7 == 0 ? 3 + 6 * level : 0xf)});
                        }
                    }
                }
            })
            .On(80, [](Plain *, void *, const float *position, int32_t kind, bool exact) -> int32_t {
                if (kind != 2 || !exact) Die("room at position", std::to_string(kind).c_str());
                const int x = Clamped(int32_t(std::floor(position[0])), 0, kSpan);
                const int y = Clamped(int32_t(std::floor(position[1])), 0, kSpan);
                // A 16-bit answer: the rest of the register is left over.
                return 0x50000 | L().room[x][y];
            });

        catalog.On(39, [](Plain *, void *, uint32_t key) -> void * {
            return key < uint32_t(kDecks) && L().deckProduct[key].kind ? &L().deckProduct[key].plain : nullptr;
        });
        deckProduct
            .On(12, [](Plain *self, void *) -> uint32_t { return L().deckProduct[self->index].kind; })
            .On(15, [](Plain *self, void *) -> const char * { return L().deckProduct[self->index].pattern; });

        floorManager.On(15, [](Plain *, void *) -> void { Log("floors updated"); });
        toolbar.On(30, [](Plain *, void *, uint32_t turn) -> void {
                Log("toolbar turned %u", turn & 0xffff);
                S().patternRotation = uint16_t(turn);
            })
            .On(52, [](Plain *, void *, uint32_t on) -> void {
                Log("toolbar quarter tiles %u", on & 0xff);
                L().quarterTiles = uint8_t(on) != 0;
            })
            .On(57, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(L().quarterTiles); });

        window
            .On(17, [](Plain *, void *, uint32_t cursor) -> void { Log("window cursor %#x", cursor); })
            .On(19, [](Plain *, void *, uint32_t on) -> void { Log("window picks walls %u", on & 0xff); })
            .On(26, [](Plain *, void *, int32_t x, int32_t y, int32_t level, float *out, bool deckBelow) -> uint32_t {
                Log("pick at level %d %d %d %d", x, y, level, deckBelow);
                const float at[3] = {L().picked[0], L().picked[1], FromBits(level)};
                std::memcpy(out, at, sizeof(at));
                return fuzz::DirtyBool(L().pick != 0);
            })
            .On(31, [](Plain *, void *, int32_t x, int32_t y, float *out) -> uint32_t {
                Log("pick %d %d", x, y);
                if (L().pick) std::memcpy(out, L().picked, sizeof(L().picked));
                return L().pick;
            })
            .On(36, [](Plain *, void *, const float *at, cIGZString *text, uint32_t duration, int32_t style, const char *title,
                       uint32_t icon) -> bool {
                Log("window tooltip %s at %s: %u %d %s %u", text->ToChar(), Words(at, 3).c_str(), duration, style,
                    Name(title).c_str(), icon);
                return true;
            })
            .On(37, [](Plain *, void *) -> void { Log("window drops tooltips"); })
            .On(38, [](Plain *, void *, int32_t amount, uint32_t flags) -> void { Log("window cost %d %u", amount, flags); })
            .On(39, [](Plain *, void *) -> void { Log("window hides cost"); })
            .On(40, [](Plain *, void *, float length) -> void { Log("window length %08x", Bits(length)); })
            .On(41, [](Plain *, void *, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t diagonal) -> void {
                Log("window rectangle %d %d %d %d %u", x1, y1, x2, y2, diagonal & 0xff);
            })
            .On(42, [](Plain *, void *) -> void { Log("window hides size"); })
            .On(45, [](Plain *, void *, int32_t amount) -> void { Log("window floats %d", amount); });
    }
};
inline LotTables &LotT()
{
    static LotTables tables;
    return tables;
}

// ---- undo records ----

inline void LogPatternChange(const PatternRecord::Change &change)
{
    Log("  %s of %d %d %d/%d: %s turned %u to %s turned %u", change.mOnFloor ? "floor" : "ceiling", change.mQuarter.x,
        change.mQuarter.y, change.mQuarter.level, change.mQuarter.segments, Text(change.mBefore), change.mRotationBefore,
        Text(change.mAfter), change.mRotationAfter);
}
inline void LogRecordOf(uint32_t classId, cTSUserToolUndoable *record);
inline uint32_t ClassOf(cTSUserToolUndoable *record); // from its table
// Counts are left to the allocations at the end: how long a tool holds on to a child record it is done with is its own business.
inline void LogUndoable(cTSUserToolUndoable *record)
{
    for (const auto *const children : {&record->mPreChildren, &record->mMidChildren}) {
        for (const auto &child : *children) {
            Log(children == &record->mPreChildren ? " before it:" : " with it:");
            auto *const other = static_cast<cTSUserToolUndoable *>(child.Get());
            LogRecordOf(ClassOf(other), other);
        }
    }
    Log(" cost %08x, %zu after it", Bits(record->mValueToFloor), record->mPostChildren.size());
}
inline void LogPatternRecord(PatternRecord *record)
{
    Log(" patterns, preview %d", record->mIsPreview);
    for (const PatternRecord::Change &change : record->mChanges) LogPatternChange(change);
    LogUndoable(record);
}
inline void LogElevationRecord(ElevationRecord *record)
{
    for (const auto &[key, change] : record->mElevations) {
        Log("  corner %d %d %d from %08x to %08x", key.x, key.y, key.level, Bits(change.mBefore), Bits(change.mAfter));
    }
    Log(" ground %d, %zu of water", record->mGroundChanged, record->mWaterHeights.size());
    LogUndoable(record);
}
inline void LogWalls(WallRecord *record)
{
    for (const WallRecord::Wall &wall : record->mWalls) {
        Log("  wall %u at %s: %s and %s", wall.mWallId, Words(&wall.mSegment, 6).c_str(), Text(wall.mPattern),
            Text(wall.mOtherPattern));
    }
    for (const WallRecord::Post &post : record->mPosts) {
        Log("  post %u at %s, %u", post.mWallId, Words(&post.mVertex, 3).c_str(), post.mChange);
    }
    Log(" mode %u, full price %d", record->mMode, record->mRefundsFullPrice);
    LogUndoable(record);
}
inline void LogAwnings(AwningRecord *record)
{
    for (const AwningRecord::Change &change : record->mChanges) Log("  awning %s", Words(&change, 5).c_str());
    LogUndoable(record);
}
inline void LogRecordOf(uint32_t classId, cTSUserToolUndoable *record)
{
    switch (classId) {
    case PatternRecord::kClassId: return LogPatternRecord(static_cast<PatternRecord *>(record));
    case ElevationRecord::kClassId: return LogElevationRecord(static_cast<ElevationRecord *>(record));
    case WallRecord::kClassId: return LogWalls(static_cast<WallRecord *>(record));
    case AwningRecord::kClassId: return LogAwnings(static_cast<AwningRecord *>(record));
    case cTSUserToolUndoableObject::kClassId:
        Log("  %s in mode %u", Name(static_cast<cTSUserToolUndoableObject *>(record)->mObject.Get()).c_str(),
            static_cast<cTSUserToolUndoableObject *>(record)->mMode);
        return LogUndoable(record);
    }
    Die("record class", std::to_string(classId).c_str());
}

// The original's factories of the records the tools ask for.
struct RecordKind {
    uint32_t classId, factory;
    const void *table; // of the records made
};
inline RecordKind gRecordKinds[] = {{PatternRecord::kClassId, 0x6b7bf4, nullptr},
                                    {ElevationRecord::kClassId, 0x6b87d1, nullptr},
                                    {WallRecord::kClassId, 0x6bb219, nullptr},
                                    {AwningRecord::kClassId, 0x6bcde8, nullptr},
                                    {cTSUserToolUndoableObject::kClassId, 0x6b5c93, nullptr}};

inline const void *TableOf(const void *object)
{
    const void *table;
    std::memcpy(&table, object, sizeof(table));
    return table;
}
inline uint32_t ClassOf(cTSUserToolUndoable *record)
{
    for (const RecordKind &kind : gRecordKinds) {
        if (kind.table == TableOf(record)) return kind.classId;
    }
    Die("record", "table");
}
inline cTSUserToolUndoable *NewRecord(uint32_t classId)
{
    for (RecordKind &kind : gRecordKinds) {
        if (kind.classId != classId) continue;
        auto *const made = reinterpret_cast<cTSUserToolUndoable *(__cdecl *)()>(GameAddress<void>(kind.factory))();
        made->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb); // as its Init does
        kind.table = TableOf(made);
        return made;
    }
    Die("record class", std::to_string(classId).c_str());
}
// The manager makes real records, and tells the tool that the world changed when one is handed to it.
inline Table &UndoManagerTable()
{
    static Table table = [] {
        Table made = T().undoManager;
        return made
            .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
                Log("new record %#x for %s", classId, Name(*out).c_str());
                cTSUserToolUndoable *const record = NewRecord(classId);
                record->AddRef();
                *out = record;
            })
            .On(4, [](Plain *, void *, cTSUserToolUndoable *record) -> void {
                Log("pushed:");
                LogRecordOf(ClassOf(record), record);
                ++L().pushes;
                record->AddRef();
                L().pushed.push_back(record);
                if (L().tool) L().tool->UnidentifiedSlot12();
            });
    }();
    return table;
}
inline void DropPushed()
{
    for (cTSUserToolUndoable *const record : L().pushed) record->Release();
    L().pushed.clear();
}

// ---- the services ----

struct LotServices {
    GroundServices ground;
    LotServices() { L().pushed.reserve(64); } // so that it does not grow during a run, whose blocks are counted

    void Reset(Rng &rng)
    {
        ground.Reset(rng);
        LotTables &t = LotT();
        Lot &l = gLot;
        W().worldDb.vt = t.database.Slots();
        W().window.vt = t.window.Slots();
        W().undoManager.vt = UndoManagerTable().Slots();
        S().toolbar.vt = t.toolbar.Slots();
        F().catalog.vt = t.catalog.Slots();
        F().floorManager.vt = t.floorManager.Slots();
        F().walling.vt = t.walling.Slots();
        l.tool = nullptr;

        // Most of a level has one pattern; the lot's edge has another, so that nothing spreads beyond it.
        for (int side = 0; side < 2; ++side) {
            for (int level = 0; level < kLevels; ++level) {
                const char *const usual = rng.Chance(30) ? "none" : rng.Pick(kPatterns);
                for (int x = 0; x < kSpan; ++x) {
                    for (int y = 0; y < kSpan; ++y) {
                        const bool edge = x < 2 || y < 2 || x > 9 || y > 9;
                        for (int quarter = 0; quarter < 4; ++quarter) {
                            l.pattern[side][x][y][level][quarter].text =
                                edge ? "edge" : rng.Chance(88) ? usual : rng.Pick(kPatterns);
                            l.rotation[side][x][y][level][quarter] = uint16_t(1u << rng.Below(4));
                        }
                    }
                }
            }
        }
        const uint32_t split = 5 + rng.Below(3);
        for (int x = 0; x < kSpan; ++x) {
            for (int y = 0; y < kSpan; ++y) {
                const bool inside = x >= 3 && y >= 3 && x <= 8 && y <= 8;
                l.room[x][y] = int16_t(!inside ? 0 : uint32_t(x) < split ? 7 : 8);
            }
        }
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        const auto few = [&] { return rng.Chance(60) ? 0u : mask() & mask() & mask(); };
        const bool decks = rng.Chance(60);
        for (auto &column : l.deck) {
            for (auto &tile : column) {
                for (uint32_t &deck : tile) deck = decks && rng.Chance(50) ? rng.Below(kDecks) : kNoDeck;
            }
        }
        l.mixedDecks = few();
        l.above = few();
        l.walls = mask() & mask();
        l.fences = mask() & mask();
        l.wallsOtherWay = mask() & mask();
        l.fencesOtherWay = mask() & mask();
        l.quarterTiles = rng.Chance(40);
        S().patternRotation = uint16_t(1u << rng.Below(4));
        for (int i = 0; i < kDecks; ++i) {
            Place(l.deckProduct[i].plain, t.deckProduct, "deck", i);
            l.deckProduct[i].kind = rng.Below(6); // 0: there is no product
            l.deckProduct[i].pattern = rng.Pick(kPatterns);
        }
        const float at[3] = {rng.Quarter(3, 24), rng.Quarter(3, 24), FromBits(int32_t(rng.Below(3)))};
        std::memcpy(l.picked, at, sizeof(at));
        l.pick = rng.Below(3);
        W().funds = rng.Chance(20) ? int32_t(rng.Below(400)) : 100000;
    }
};

// A tile in the middle of the lot, all of it or a quarter.
inline Tile AnyTile(Rng &rng)
{
    static constexpr int8_t kParts[] = {1, 2, 4, 8, 3, 6, 9, 0xc, 0xf, 0xf, 0xf, 0xf};
    Tile tile{3 + int32_t(rng.Below(6)), 3 + int32_t(rng.Below(6)), int32_t(rng.Below(3)), rng.Pick(kParts), {}};
    std::memset(tile.pad, int(rng.Below(256)), sizeof(tile.pad)); // they mean nothing
    return tile;
}
inline GroundCursorPos AnyPlace(Rng &rng)
{
    return {rng.Quarter(3, 24), rng.Quarter(3, 24), int32_t(rng.Below(4)) - 1};
}

// ---- a tool ----

// The base's own Init is not under test: it finds the world and the undo manager.
inline bool __fastcall StandBaseInit(cTSUserToolBuyBuild *self, void *, uint32_t a1)
{
    Log("base init with %s", Name(reinterpret_cast<const void *>(uintptr_t(a1))).c_str());
    self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
    return false;
}
struct BaseInitStand {
    static void *Ours()
    {
        static const cTSUserToolBuyBuild probe;
        void **table;
        std::memcpy(&table, &probe, sizeof(table));
        return shape::VirtualMemberCode(&cTSUserToolBuyBuild::Init, table);
    }
    shape::StandIn init{0x78e15f, Ours(), &StandBaseInit};
};

// What the tool window gives a tool: a variant for Init, messages for slot 10.
struct Arguments {
    Plain variant, message;
    void *pointer;
    uint32_t number, type, data1;
};
inline Arguments gArguments;
inline void ResetArguments(Rng &rng)
{
    static Table variants = [] {
        Table table;
        return table
            .On(53, [](Plain *, void *, void **out) -> bool {
                *out = gArguments.pointer;
                return true;
            })
            .On(78, [](Plain *, void *) -> void * { return &gArguments.number; });
    }();
    static Table messages = [] {
        Table table;
        return table.On(4, [](Plain *, void *) -> uint32_t { return gArguments.type; })
            .On(9, [](Plain *, void *) -> uint32_t { return gArguments.data1; });
    }();
    Place(gArguments.variant, variants, "variant");
    Place(gArguments.message, messages, "message");
    gArguments.data1 = rng.Below(5) - 2;
}

// A tool of the current side's, in the lot and the window (tests/user_tool_made_fx.h).
template <class T> struct MadeLotTool : madefx::Made<T> {
    MadeLotTool(difftest::Context &ctx, uint32_t constructor, uint32_t destructor)
        : madefx::Made<T>(ctx, constructor, destructor)
    {
        T *const tool = this->Get();
        W().worldDb.count.Add();
        tool->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        W().window.count.Add();
        tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
        tool->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        L().tool = tool;
    }
    ~MadeLotTool()
    {
        L().tool = nullptr;
        DropPushed();
    }
};

} // namespace layfx
