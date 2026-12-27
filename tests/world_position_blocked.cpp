// Differential test for ObjectPlacement::PositionBlocked (0x7e7e00, lane 261216n).
// Fakes: framework (game global 0x10c9378), cIWorldDB (service 0x4a037ee3 / iid 0x49ff7d6f),
// cIPartitionManager (slots 30 IsSolid, 43 WallOnCellEdge, 50 GetWallId), and a stand-in for
// worldstructure::FirstWallSideObjectAtSide (0x7defd0). WorldUtils::CellToSegment (0x7ef1d0) runs
// for real on both sides.
//
// Compared: bool result (al), exact event sequence (GetSystemService, GetPartitions,
// WallOnCellEdge, GetWallId, IsSolid, FirstWallSideObjectAtSide, Release), and worldDb refcount.
#include "code_patch.h"
#include "difftest.h"

#include "world/ObjectPlacement.h"
#include "world/WorldStructureQueries.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace posblocked_test {

std::vector<std::string> gEvents;

void Event(const char *fmt, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0, uint32_t e = 0)
{
    char buf[128];
    std::snprintf(buf, sizeof(buf), fmt, a, b, c, d, e);
    gEvents.emplace_back(buf);
}

uint32_t Bits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

std::string FirstDifference(const std::vector<std::string> &a, const std::vector<std::string> &b)
{
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "at event %zu: ", i);
    return buf + (i < a.size() ? a[i] : std::string("(end)")) + " vs " + (i < b.size() ? b[i] : std::string("(end)"));
}

struct Config {
    uint32_t wallMask = 0;       // bits 0..5 correspond to edge bits 0x01..0x20
    uint32_t solidMask = 0;      // bits 0..5
    uint32_t sideObjectMask = 0; // bits 0..5
    uint32_t currentBit = 0;
};

Config gCfg;

int BitIndex(uint32_t bit)
{
    switch (bit) {
    case 0x01: return 0;
    case 0x02: return 1;
    case 0x04: return 2;
    case 0x08: return 3;
    case 0x10: return 4;
    case 0x20: return 5;
    default: return -1;
    }
}

struct FakePartitions {
    const void *const *vtable;
};

struct PartitionAdapters {
    static uint32_t __fastcall Noop(void *, void *) { return 0; }
    static bool __fastcall WallOnCellEdge(FakePartitions *, void *, const worlditer::TileCoordBit *edge)
    {
        gCfg.currentBit = edge->bit;
        const int idx = BitIndex(edge->bit);
        const bool has = idx >= 0 && ((gCfg.wallMask >> idx) & 1u) != 0;
        Event("WallOnCellEdge %d,%d,%d,%#x=%d", static_cast<uint32_t>(edge->x), static_cast<uint32_t>(edge->y),
              static_cast<uint32_t>(edge->level), edge->bit, has ? 1 : 0);
        return has;
    }
    static uint32_t __fastcall GetWallId(FakePartitions *, void *, const worldstructure::WallSegment *seg)
    {
        Event("GetWallId %08x,%08x->%08x,%08x", Bits(seg->from.x), Bits(seg->from.y), Bits(seg->to.x), Bits(seg->to.y));
        return 0x1234u;
    }
    static bool __fastcall IsSolid(FakePartitions *, void *, const worldstructure::WallSegment *seg)
    {
        const int idx = BitIndex(gCfg.currentBit);
        const bool solid = idx >= 0 && ((gCfg.solidMask >> idx) & 1u) != 0;
        Event("IsSolid %08x,%08x->%08x,%08x", Bits(seg->from.x), Bits(seg->from.y), Bits(seg->to.x), Bits(seg->to.y));
        return solid;
    }
};

struct PartitionsVTable {
    const void *slots[52] = {};
    PartitionsVTable()
    {
        slots[30] = reinterpret_cast<const void *>(&PartitionAdapters::IsSolid);        // +0x78
        slots[43] = reinterpret_cast<const void *>(&PartitionAdapters::WallOnCellEdge); // +0xac
        slots[50] = reinterpret_cast<const void *>(&PartitionAdapters::GetWallId);      // +0xc8
    }
};

const PartitionsVTable kPartitionsVTable;
FakePartitions gPartitions{kPartitionsVTable.slots};

struct FakeWorldDB {
    const void *const *vtable;
    int32_t refs = 0;
};

struct WorldDBAdapters {
    static uint32_t __fastcall AddRef(FakeWorldDB *db, void *)
    {
        Event("worldDb AddRef");
        return static_cast<uint32_t>(++db->refs);
    }
    static uint32_t __fastcall Release(FakeWorldDB *db, void *)
    {
        Event("worldDb Release");
        return static_cast<uint32_t>(--db->refs);
    }
    static FakePartitions *__fastcall GetPartitions(FakeWorldDB *, void *)
    {
        Event("GetPartitions");
        return &gPartitions;
    }
};

struct WorldDBVTable {
    const void *slots[40] = {};
    WorldDBVTable()
    {
        slots[1] = reinterpret_cast<const void *>(&WorldDBAdapters::AddRef);
        slots[2] = reinterpret_cast<const void *>(&WorldDBAdapters::Release);
        slots[39] = reinterpret_cast<const void *>(&WorldDBAdapters::GetPartitions); // +0x9c
    }
};

const WorldDBVTable kWorldDBVTable;
FakeWorldDB gWorldDB{kWorldDBVTable.slots, 0};

struct FakeFramework {
    const void *const *vtable;
};

struct FrameworkAdapters {
    static bool __fastcall GetSystemService(FakeFramework *, void *, uint32_t serviceId, uint32_t iid, void **out)
    {
        Event("GetSystemService %08x %08x", serviceId, iid);
        if (serviceId == nTSWorld::cWorldDB::kServiceId && iid == nTSWorld::cWorldDB::kIid) {
            *out = &gWorldDB;
            WorldDBAdapters::AddRef(&gWorldDB, nullptr);
            return true;
        }
        *out = nullptr;
        return false;
    }
};

struct FrameworkVTable {
    const void *slots[6] = {};
    FrameworkVTable() { slots[5] = reinterpret_cast<const void *>(&FrameworkAdapters::GetSystemService); }
};

const FrameworkVTable kFrameworkVTable;
FakeFramework gFramework{kFrameworkVTable.slots};

uint8_t gDummySideObject = 0x5a;

void *__cdecl StandFirstWallSideObjectAtSide(const worlditer::TileCoordBit *side)
{
    const int idx = BitIndex(side->bit);
    const bool has = idx >= 0 && ((gCfg.sideObjectMask >> idx) & 1u) != 0;
    Event("SideObj %d,%d,%d,%#x", static_cast<uint32_t>(side->x), static_cast<uint32_t>(side->y),
          static_cast<uint32_t>(side->level), side->bit);
    return has ? &gDummySideObject : nullptr;
}

class FrameworkScope {
public:
    explicit FrameworkScope(difftest::Context &ctx)
        : mCell(ctx.image.At<void *>(0x10c9378)), mSaved(*mCell)
    {
        *mCell = &gFramework;
    }
    ~FrameworkScope() { *mCell = mSaved; }
    FrameworkScope(const FrameworkScope &) = delete;
    FrameworkScope &operator=(const FrameworkScope &) = delete;

private:
    void **mCell;
    void *mSaved;
};

} // namespace posblocked_test

DIFF_TEST(WorldObjectPlacement_PositionBlocked, 0x7e7e00)
{
    using namespace posblocked_test;
    using Fn = uint8_t(__cdecl *)(const float *, float, bool, bool);
    const Fn original = ctx.Original<Fn>(0x7e7e00);
    FrameworkScope fwScope(ctx);
    shape::StandIn sideStandIn{0x7defd0, &worldstructure::FirstWallSideObjectAtSide, &StandFirstWallSideObjectAtSide};

    const float kNaN = std::numeric_limits<float>::quiet_NaN();
    const float kPositions[][3] = {
        {2.5f, 3.5f, std::bit_cast<float>(int32_t(0))},
        {2.1f, 3.2f, std::bit_cast<float>(int32_t(1))},
        {-1.25f, -2.75f, std::bit_cast<float>(int32_t(-1))}, // negative coords exercise floor()
        {5.9f, 4.9f, std::bit_cast<float>(int32_t(2))},
        {1.0f, 1.0f, std::bit_cast<float>(int32_t(0))},     // exact corner
        {0.5f, 0.5f, std::bit_cast<float>(int32_t(0))},     // exact diagonal intersection
        {0.2f, 0.8f, std::bit_cast<float>(int32_t(0))},     // on 0x10 diagonal
        {0.7f, 0.7f, std::bit_cast<float>(int32_t(0))},     // on 0x20 diagonal
        {3.1f, 3.8f, std::bit_cast<float>(int32_t(0))},     // near +y / -x
        {3.8f, 3.1f, std::bit_cast<float>(int32_t(0))},     // near +x / -y
        {1.4f, 1.6f, std::bit_cast<float>(int32_t(0x7f800001))}, // raw non-float level bits
    };
    const float kRadii[] = {0.0f, 0.1f, 0.25f, 0.3f, 0.4f, 0.5f, 0.8f, 1.2f, kNaN};

    auto check = [&](const char *label, const float *pos, float radius, bool blockSolid, bool blockSide,
                     uint32_t wallMask, uint32_t solidMask, uint32_t sideMask) {
        bool result[2] = {};
        int32_t refs[2] = {};
        std::vector<std::string> events[2];
        for (int side = 0; side < 2; ++side) {
            gCfg = {wallMask, solidMask, sideMask, 0};
            gWorldDB.refs = 0;
            gEvents.clear();
            ctx.Mark(side ? "ours" : "original");
            result[side] = side ? ObjectPlacement::PositionBlocked(pos, radius, blockSolid, blockSide)
                                : (original(pos, radius, blockSolid, blockSide) != 0);
            refs[side] = gWorldDB.refs;
            events[side] = gEvents;
        }
        ++ctx.cases;
        if (result[0] != result[1])
            ctx.Fail("%s: result %d vs %d (pos %.2f,%.2f r=%.2f bs=%d bo=%d w=%#x s=%#x o=%#x)", label, result[0],
                     result[1], pos[0], pos[1], radius, blockSolid, blockSide, wallMask, solidMask, sideMask);
        if (refs[0] != 0 || refs[1] != 0)
            ctx.Fail("%s: leaked worldDb refs %d / %d", label, refs[0], refs[1]);
        if (events[0] != events[1])
            ctx.Fail("%s: events differ %s", label, FirstDifference(events[0], events[1]).c_str());
    };

    // Single-edge sweep over all 6 edge bits, all 4 flag combos, solid/non-solid, side-object/none.
    for (int bitIdx = 0; bitIdx < 6; ++bitIdx) {
        const uint32_t mask = 1u << bitIdx;
        for (const auto &pos : kPositions) {
            for (float r : kRadii) {
                for (int bs = 0; bs < 2; ++bs) {
                    for (int bo = 0; bo < 2; ++bo) {
                        check("edge", pos, r, bs != 0, bo != 0, mask, mask, 0);
                        check("edge_side", pos, r, bs != 0, bo != 0, mask, mask, mask);
                    }
                }
            }
        }
        // Non-solid wall must never block.
        check("nonsolid", kPositions[1], 0.9f, true, true, mask, 0, 0);
    }

    // No walls at all.
    check("empty", kPositions[0], 0.5f, true, true, 0, 0, 0);

    // Exact boundary equality (must NOT block, since original uses strict `>`).
    {
        const float pos1[3] = {1.5f, 1.25f, 0.0f};
        check("eq_bit1", pos1, 0.25f, true, false, 0x01, 0x01, 0);
        const float pos2[3] = {1.25f, 1.5f, 0.0f};
        check("eq_bit2", pos2, 0.25f, true, false, 0x02, 0x02, 0);
        const float pos4[3] = {1.5f, 1.75f, 0.0f};
        check("eq_bit4", pos4, 0.25f, true, false, 0x04, 0x04, 0);
        const float pos8[3] = {1.75f, 1.5f, 0.0f};
        check("eq_bit8", pos8, 0.25f, true, false, 0x08, 0x08, 0);
        // Diagonal exact distance = 0.5 / sqrt(2)
        const float diagDist = static_cast<float>(0.5f / static_cast<float>(std::sqrt(2.0)));
        const float pos10[3] = {1.0f, 1.5f, 0.0f};
        check("eq_bit10", pos10, diagDist, true, false, 0x10, 0x10, 0);
        const float pos20[3] = {1.0f, 1.5f, 0.0f};
        check("eq_bit20", pos20, diagDist, true, false, 0x20, 0x20, 0);
    }

    // Multiple walls: first wall non-solid or non-blocking, second wall blocks.
    check("multi_second", kPositions[3], 0.3f, true, true, 0x3f, 0x08, 0);
    check("multi_all_solid", kPositions[2], 0.4f, true, false, 0x3f, 0x3f, 0x03);
    check("multi_side_endpoints", kPositions[4], 0.2f, true, false, 0x3f, 0x3f, 0x3f);
}
