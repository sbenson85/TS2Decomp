#include "sg_roof_layout.h"
#include "code_patch.h"

#include <bit>
#include <random>

namespace sgroof {

#define SG_TABLE(name, face, suffix)                                                                                  \
    __pragma(comment(linker, "/alternatename:_sgvt_" #name #face "=??_7" #name "@nTSSG@@6B" suffix "@"))             \
    extern "C" const void *sgvt_##name##face[]
#define SG_ROOF(name, primary, type, object, size)                                                                    \
    SG_TABLE(name, Scene, "");                                                                                       \
    SG_TABLE(name, Type, "cRZUnknown@@");                                                                            \
    SG_TABLE(name, Object, "tRoofObject@nTSWorld@@");                                                                \
    static_assert(sizeof(nTSSG::name) == size);                                                                       \
    static_assert(nTSSG::name::kVTable == primary);
SG_TABLE(cBaseSGRoof, Scene, "");
SG_TABLE(cBaseSGRoofSnow, Scene, "");
#include "sg_roof_tables.inc"
#undef SG_ROOF
#undef SG_TABLE

#define SG_PAIR(name, face, rva) {"nTSSG::" #name "::" #face, rva, []() -> const void * { return sgvt_##name##face; }}
#define SG_ROOF(name, primary, type, object, size)                                                                    \
    SG_PAIR(name, Scene, primary), SG_PAIR(name, Type, type), SG_PAIR(name, Object, object),
const vtpair::Entry kRoofPairs[] = {
    SG_PAIR(cBaseSGRoof, Scene, 0xdbff14),
    SG_PAIR(cBaseSGRoofSnow, Scene, 0xdbff78),
#include "sg_roof_tables.inc"
};
REGISTER_VT_PAIRS(kRoofPairs);
#undef SG_ROOF
#undef SG_PAIR

namespace {

struct RoofCase {
    const Table *tables;
    uint32_t worldType, worldObject;
    unsigned typeSlots;
};

#define SG_ROOF(name, scene, type, object, size)                                                                      \
    {Layout<nTSSG::name>::tables, nTSSG::name::RoofType::kVTable, nTSSG::name::RoofType::kRoofVTable,                 \
     size == 0xec ? 23u : 21u},
constexpr RoofCase kCases[] = {
#include "sg_roof_tables.inc"
};
#undef SG_ROOF

void CheckInherited(difftest::Context &ctx, const RoofCase &roof)
{
    for (unsigned index : {1u, 2u}) {
        const uint32_t scene = roof.tables[index].rva;
        const uint32_t world = index == 1 ? roof.worldType : roof.worldObject;
        auto **derived = vtpair::OurTable(scene);
        auto **base = vtpair::OurTable(world);
        if (!derived || !base) {
            ctx.Fail("missing table pair for %x or %x", scene, world);
            return;
        }
        for (unsigned slot = 0; slot < (index == 1 ? roof.typeSlots : 2); ++slot) {
            const bool inherited = slot != 3;
            if ((GameAddress<void *>(scene)[slot] == GameAddress<void *>(world)[slot]) != inherited ||
                (derived[slot] == base[slot]) != inherited)
                ctx.Fail("inheritance mismatch: %x vs %x, slot %u", scene, world, slot);
        }
    }
}

struct Calls {
    uint32_t order, receiver, first, second, margin;
    bool operator==(const Calls &) const = default;
};

Calls calls;
int32_t columns, rows;

int32_t __fastcall Columns(void *self, void *)
{
    calls.order = calls.order * 10 + 1;
    calls.receiver = reinterpret_cast<uint32_t>(self);
    return columns;
}

int32_t __fastcall Rows(void *self, void *)
{
    calls.order = calls.order * 10 + 2;
    calls.receiver = reinterpret_cast<uint32_t>(self);
    return rows;
}

float __fastcall Vertex(void *self, void *, uint32_t column, uint32_t row)
{
    calls = {calls.order * 10 + 3, reinterpret_cast<uint32_t>(self), column, row, 0};
    return float(int32_t(column - row)) * 0.25f + 0.5f;
}

template <uint32_t Kind> float __fastcall Interpolate(void *self, void *, float x, float y, float margin)
{
    calls = {calls.order * 10 + Kind, reinterpret_cast<uint32_t>(self), std::bit_cast<uint32_t>(x),
             std::bit_cast<uint32_t>(y), std::bit_cast<uint32_t>(margin)};
    return x + y * 0.125f;
}

struct Result {
    uint32_t edges, height, grid, typeCount, sceneCount;
    const void *heights, *object, *shape, *node;
    Calls hipCalls, heightCalls, gridCalls;
    bool operator==(const Result &) const = default;
};

Result Sample(nTSSG::cBaseSGRoof &scene, nTSWorld::cBaseRoofType &type, uint32_t column, uint32_t row)
{
    Result result{};
    calls = {};
    result.edges = scene.GridHipEdges(column, row);
    result.hipCalls = calls;
    calls = {};
    result.height = std::bit_cast<uint32_t>(scene.HeightAt(float(column) - 2.75f, float(row) + 0.125f));
    result.heightCalls = calls;
    calls = {};
    result.grid = std::bit_cast<uint32_t>(scene.GridHeight(column, row));
    result.gridCalls = calls;
    result.heights = scene.GetHeights();
    result.object = scene.GetRoofObject();
    result.shape = scene.GetShape();
    result.node = scene.GetGeometryNode();
    result.typeCount = type.RefCount();
    result.sceneCount = scene.RefCount();
    return result;
}

void CheckGridSlots(difftest::Context &ctx)
{
    shape::StandIn plain(0x7fbb90, vtpair::OurTable(nTSWorld::cGableRoofType::kVTable)[9], &Interpolate<4>);
    shape::StandIn diagonal(0x7fb6d0, vtpair::OurTable(nTSWorld::cDiagonalGableRoofType::kVTable)[9], &Interpolate<5>);
    struct FoldedSlot {
        unsigned slot;
        uint32_t rva;
    };
    constexpr FoldedSlot folded[] = {
        {15, 0x3ec6e0}, {15, 0x3ec710}, {15, 0x3ec770}, {16, 0x3ec410}, {16, 0x3ec440},
        {17, 0x3ec390}, {18, 0x3ec400}, {23, 0x3ec370}, {23, 0x3ec380},
    };
    for (const auto &entry : folded) {
        bool covered = false;
        for (const auto &roof : kCases) {
            auto **scene = GameAddress<void *>(roof.tables[0].rva);
            if (scene[entry.slot] == GameAddress<void>(entry.rva)) covered = true;
        }
        if (!covered) ctx.Fail("no roof exercises slot %u at %x", entry.slot, entry.rva);
    }
    std::mt19937 random(0x3ec380);
    for (const RoofCase &roof : kCases) {
        CheckInherited(ctx, roof);
        alignas(16) uint8_t block[0xec];
        auto &scene = *reinterpret_cast<nTSSG::cBaseSGRoof *>(block);
        auto &type = *reinterpret_cast<nTSWorld::cBaseRoofType *>(block + 0x14);
        void *typeTable[23], *counts[] = {shape::CodeOf(&Columns), shape::CodeOf(&Rows)};
        for (uint32_t seed = 0; seed < 512; ++seed) {
            for (auto &byte : block) byte = uint8_t(random());
            columns = 1 + random() % 12;
            rows = 1 + random() % 12;
            type.mX0 = type.mY0 = 0.0f;
            type.mX1 = float(int(seed % 3) - 1);
            type.mY1 = float(int((seed / 3) % 3) - 1);
            type.mNoEavesX = seed & 1;
            type.mNoEavesY = (seed >> 1) & 1;
            uint32_t column = seed % 7 ? random() % columns : random();
            uint32_t row = seed % 11 ? random() % rows : random();
            Result result[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                auto table = [side](uint32_t rva) { return side ? vtpair::OurTable(rva) : GameAddress<void *>(rva); };
                std::memcpy(typeTable, table(roof.tables[1].rva), roof.typeSlots * sizeof(void *));
                typeTable[20] = shape::CodeOf(&Vertex);
                void **faces[] = {table(roof.tables[0].rva), typeTable, counts};
                for (unsigned index = 0; index < 3; ++index)
                    std::memcpy(block + roof.tables[index].offset, &faces[index], sizeof(void *));
                result[side] = Sample(scene, type, column, row);
            }
            ++ctx.cases;
            if (result[0] != result[1]) {
                ctx.Fail("roof %x seed %u, edges %x/%x height %x/%x grid %x/%x", roof.tables[0].rva, seed,
                         result[0].edges, result[1].edges, result[0].height, result[1].height,
                         result[0].grid, result[1].grid);
                return;
            }
        }
    }
}

} // namespace
} // namespace sgroof

DIFF_TEST(SceneRoof_GridSlots, 0x3ec380) { sgroof::CheckGridSlots(ctx); }
