// Differential tests for the developers' tool that describes the lot (src/ts/cTSUserToolDebug.h, vtable 0xde8acc).
//
// Tools are built, called through their own tables and destroyed by their own side's code in the lot of
// tests/user_tool_lay_fx.h. What the tool picks is replaced in its table; the tooltips are recorders, so the whole text is
// compared.
//
// Narrowings (docs/verification.md):
// 0x6847a6 narrowed: the quarters of the tile asked about are not compared. The original leaves them unset (0x6847e5 puts a
//   pointer there), and the questions are of whole tiles: slots 57, 59, 60 and 65 of the world and 0x7e18d0 do not read them.
#include "ts_user_tool_small_fx.h"

#include "ts/cTSUserToolDebug.h"
#include "ts/cTSUserToolEyedropper.h"

#include <cstdint>
#include <cstring>

using namespace smallfx;

namespace {

using Debug = cTSUserToolDebug;
using Target = cTSUserToolEyedropper;

constexpr uint32_t kTrials = 3000;
constexpr int kToolSlots = 50;

const void *OwnVTable()
{
    const Debug probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolDebug", Debug::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

struct Under { // the mouse
    uint32_t kind;
    float at[3], terrain[3];
    float segment[6];
    int32_t awning[3];
    bool ground;
    FakeModel *model;
} gUnder;

struct Around {
    Plain weather, awning[3];
    uint32_t visible, outside, awnings;
} gAround;

struct DebugTables {
    Table database = SmallT().database, walling = LotT().walling, catalog = SmallT().catalog, weather, awning;

    DebugTables()
    {
        database
            .On(49, [](Plain *, void *, const Tile *quarter, uint8_t *visible) -> uint32_t {
                if (visible) Die("floor visibility", "out");
                return fuzz::DirtyBool(Bit(gAround.visible, TileHash(quarter) + uint32_t(quarter->segments)));
            })
            .On(57, [](Plain *, void *, const Tile *tile) -> uint32_t {
                return fuzz::DirtyBool(Bit(F().locked, TileHash(tile)));
            })
            .On(59, [](Plain *, void *, const Tile *tile) -> uint32_t {
                return Bit(gAround.awnings, TileHash(tile)) ? TileHash(tile) : 0xffffffffu;
            })
            .On(60, [](Plain *, void *, uint32_t *out, const Tile *tile) -> void * {
                out[0] = TileHash(tile) % 3;
                out[1] = uint32_t(tile->x * 11 + tile->y * 3 + tile->level) % 60;
                return out;
            })
            .On(65, [](Plain *, void *, const Tile *tile) -> int32_t { return int32_t(TileHash(tile)) + 40; })
            .On(100, [](Plain *, void *) -> void * { return &gAround.weather; });
        walling
            .On(50, [](Plain *, void *, const WallSegment *wall) -> uint32_t { return SegmentHash(wall) - 20; })
            .On(51, [](Plain *, void *, WorldName *out, const WallSegment *wall) -> void * {
                return Named(out, {kPatterns[SegmentHash(wall) % std::size(kPatterns)]});
            })
            .On(80, [](Plain *, void *, const float *position, int32_t kind, bool exact) -> uint32_t {
                // A 16-bit answer: the rest of the register is left over.
                return 0x50000u | ((PointHash(position) * uint32_t(kind + 1) - (exact ? 9u : 0u)) & 0xffff);
            });
        catalog.On(61, [](Plain *, void *, uint32_t key) -> void * { return &gAround.awning[key]; });
        weather.On(9, [](Plain *, void *, const float *position) -> uint32_t {
            return fuzz::DirtyBool(Bit(gAround.outside, PointHash(position)));
        });
        awning.On(25, [](Plain *self, void *, int32_t piece) -> const char * {
            static char name[32];
            std::snprintf(name, sizeof(name), "awning%d_%d", self->index, piece);
            return name;
        });
    }
};

struct DebugServices {
    SmallServices lot;

    void Reset(Rng &rng)
    {
        lot.Reset(rng, 0);
        Sm().noCatalog = false;
        static DebugTables tables;
        W().worldDb.vt = tables.database.Slots();
        F().walling.vt = tables.walling.Slots();
        F().catalog.vt = tables.catalog.Slots();
        F().noTerrain = false;
        Place(gAround.weather, tables.weather, "weather");
        for (int i = 0; i < 3; ++i) Place(gAround.awning[i], tables.awning, "awning", i);
        gAround.visible = rng.Next() ^ (rng.Next() << 12);
        gAround.outside = rng.Next() ^ (rng.Next() << 12);
        gAround.awnings = rng.Next() ^ (rng.Next() << 12);
        F().locked = rng.Next() ^ (rng.Next() << 12);
        F().sunken = rng.Next() ^ (rng.Next() << 12);
        F().structures = rng.Next() ^ (rng.Next() << 12);
        L().above = rng.Next() ^ (rng.Next() << 12);

        gUnder.kind = rng.Below(9);
        gUnder.ground = rng.Chance(75);
        AnyPosition(rng, gUnder.at);
        AnyPosition(rng, gUnder.terrain);
        AnyPosition(rng, gUnder.segment);
        AnyPosition(rng, gUnder.segment + 3);
        for (int32_t &place : gUnder.awning) place = int32_t(rng.Below(8));
        gUnder.awning[2] %= 3;
        gUnder.model = &W().model[rng.Below(kObjects)];
        if (rng.Chance(30)) gUnder.model->owner = nullptr;
    }
    static void AnyPosition(Rng &rng, float *out)
    {
        const GroundCursorPos place = AnyPlace(rng);
        std::memcpy(out, &place, sizeof(place));
        out[0] += float(rng.Below(16)) / 64.0f;
        out[1] += float(rng.Below(16)) / 64.0f;
    }
};

struct MadeDebug : madefx::Made<Debug> {
    explicit MadeDebug(difftest::Context &ctx) : madefx::Made<Debug>(ctx, 0x6845f4, 0x68462c)
    {
        Replace(19, kToolSlots, [](void *, void *, cIGZString *text, const float *at, uint32_t duration, int32_t style,
                                   const char *title, uint32_t icon) -> void {
            Log("tooltip at %s: %u %d %s %u", Words(at, 3).c_str(), duration, style, Name(title).c_str(), icon);
            LogLines(text->ToChar());
        });
        Replace(20, kToolSlots, [](void *, void *, cIGZString *text, int32_t style) -> void {
            Log("tooltip at the mouse: %d", style);
            LogLines(text->ToChar());
        });
        Replace(22, kToolSlots, [](void *, void *) -> void { Log("drops tooltips"); });
        Replace(31, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *point, bool underground) -> uint32_t {
            Log("pick floor or terrain %d %d %s %d", x, y, Words(point, 3).c_str(), underground);
            if (gUnder.ground) std::memcpy(point, gUnder.terrain, sizeof(gUnder.terrain));
            return fuzz::DirtyBool(gUnder.ground);
        });
        Replace(37, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *position, float *segment, int32_t *awning,
                                   FakeModel **node, uint32_t *wallId, float *distance) -> uint32_t {
            Log("pick element %d %d %s, wall %s, awning %s %u %08x", x, y, Words(position, 3).c_str(),
                Words(segment, 6).c_str(), Words(awning, 3).c_str(), *wallId, Bits(*distance));
            std::memcpy(position, gUnder.at, sizeof(gUnder.at)); // even when nothing was hit
            if (gUnder.kind == Target::kWallPattern) std::memcpy(segment, gUnder.segment, sizeof(gUnder.segment));
            if (gUnder.kind == Target::kAwning) std::memcpy(awning, gUnder.awning, sizeof(gUnder.awning));
            *node = gUnder.model;
            return gUnder.kind;
        });
    }

private:
    // A log line is short.
    static void LogLines(const char *text)
    {
        for (const char *line = text; *line;) {
            const size_t length = std::strcspn(line, "\n");
            Log("  %.*s%s", int(length), line, line[length] ? "$" : "");
            line += length + (line[length] != 0);
        }
    }
};

template <class Body> void CompareDebug(difftest::Context &ctx, size_t outcomes, Body body)
{
    DebugServices services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeDebug tool(ctx);
            body(rng, tool);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

} // namespace

DIFF_TEST(DebugTool_Constructor, 0x6845f4)
{
    CompareDebug(ctx, 1, [&](Rng &, MadeDebug &tool) { Log("count %u mask %u", tool->mRefCount, tool->mButtonMask); });
}
DIFF_TEST(DebugTool_Create, 0x68465b)
{
    CompareCreated<Debug>(ctx, 0x68465b, &Debug::Create, [](Rng &, Debug *tool) { Log("mask %u", tool->mButtonMask); });
}
DIFF_TEST(DebugTool_Destructor, 0x68462c)
{
    CompareCreated<Debug>(ctx, 0x68465b, &Debug::Create, [](Rng &rng, Debug *tool) {
        if (!rng.Chance(50)) return;
        W().window.count.Add();
        tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
    });
}
DIFF_TEST(DebugTool_DeletingDestructor, 0x684637)
{
    CompareCreated<Debug>(ctx, 0x68465b, &Debug::Create, [](Rng &, Debug *) {});
}
DIFF_TEST(DebugTool_ClassId, 0x68468d)
{
    CompareCreated<Debug>(ctx, 0x68465b, &Debug::Create, [](Rng &, Debug *) {});
}
DIFF_TEST(DebugTool_Deactivate, 0x684656)
{
    CompareDebug(ctx, 1, [&](Rng &, MadeDebug &tool) { tool.Slot<void>(49); });
}
DIFF_TEST(DebugTool_Move, 0x684693)
{
    uint64_t neighborhood = 0, noToolbar = 0, kinds[9] = {};
    CompareDebug(ctx, 1000, [&](Rng &rng, MadeDebug &tool) {
        if (rng.Chance(10)) S().panelMode = 8;
        const int32_t place[2] = {int32_t(rng.Below(400)), int32_t(rng.Below(300))};
        const int32_t *const pos = place;
        ++(S().panelMode == 8 ? neighborhood : kinds[gUnder.kind]);
        const bool without = rng.Chance(20);
        noToolbar += without;
        const Cell toolbar(0x10cc28c, without ? nullptr : *GameAddress<const void *>(0x10cc28c));
        tool.Slot<void>(45, pos);
    });
    fuzz::RequireOccurred(ctx, "there was no toolbar", noToolbar, 100);
    fuzz::RequireOccurred(ctx, "the toolbar showed the neighbourhood", neighborhood, 100);
    for (const uint64_t kind : kinds) fuzz::RequireOccurred(ctx, "every kind of thing was under the mouse", kind, 100);
}
DIFF_TEST(DebugTool_DescribeTileAt, 0x6847a6)
{
    CompareDebug(ctx, 1000, [&](Rng &, MadeDebug &tool) {
        const auto *const position = reinterpret_cast<const GroundCursorPos *>(gUnder.at);
        CallMember(ctx, 0x6847a6, &Debug::DescribeTileAt, tool.Get(), std::cref(*position));
    });
}
DIFF_TEST(DebugTool_DescribeWall, 0x684c40)
{
    CompareDebug(ctx, 1000, [&](Rng &, MadeDebug &tool) {
        const auto *const wall = reinterpret_cast<const WallSegment *>(gUnder.segment);
        CallMember(ctx, 0x684c40, &Debug::DescribeWall, tool.Get(), std::cref(*wall));
    });
}
// The awning's part of the text, of the tiles that have one.
DIFF_TEST(DebugTool_AwningModelName, 0x7f2b80)
{
    uint64_t awnings = 0;
    CompareDebug(ctx, 500, [&](Rng &, MadeDebug &tool) {
        const auto *const position = reinterpret_cast<const GroundCursorPos *>(gUnder.at);
        CallMember(ctx, 0x6847a6, &Debug::DescribeTileAt, tool.Get(), std::cref(*position));
        const Tile tile{int32_t(std::floor(position->x)), int32_t(std::floor(position->y)), position->level, 0xf, {}};
        awnings += Bit(gAround.awnings, TileHash(&tile));
    });
    fuzz::RequireOccurred(ctx, "there was an awning over the tile", awnings, 100);
}
