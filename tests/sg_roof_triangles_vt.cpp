// The roof triangles' compiler tables (src/sg/RoofTriangles.h, lane 261210b) against the game's, for tests/vt_pairs.cpp:
// the polygon (abstract: read by a probe) and the 28 concrete triangles; and their slot layout against the game's tables.
#include "difftest.h"
#include "sg_roof_triangles_ours.h"
#include "vt_pairs.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_nTSSG_cBaseEvenTriangleFirst_vftable=??_7cBaseEvenTriangleFirst@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cBaseEvenTriangleSecond_vftable=??_7cBaseEvenTriangleSecond@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cBaseOddTriangleFirst_vftable=??_7cBaseOddTriangleFirst@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cBaseOddTriangleSecond_vftable=??_7cBaseOddTriangleSecond@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cSnowEvenTriangleFirst_vftable=??_7?$tTriangleSnow@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cSnowEvenTriangleSecond_vftable=??_7?$tTriangleSnow@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cSnowOddTriangleFirst_vftable=??_7?$tTriangleSnow@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cSnowOddTriangleSecond_vftable=??_7?$tTriangleSnow@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleFirstGable_vftable=??_7?$tTriangleGable@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleSecondGable_vftable=??_7?$tTriangleGable@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleFirstGable_vftable=??_7?$tTriangleGable@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleSecondGable_vftable=??_7?$tTriangleGable@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleFirstHalfGable_vftable=??_7?$tTriangleHalfGable@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleSecondHalfGable_vftable=??_7?$tTriangleHalfGable@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleFirstHalfGable_vftable=??_7?$tTriangleHalfGable@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleSecondHalfGable_vftable=??_7?$tTriangleHalfGable@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleFirstHipped_vftable=??_7?$tTriangleHipped@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleSecondHipped_vftable=??_7?$tTriangleHipped@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleFirstHipped_vftable=??_7?$tTriangleHipped@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleSecondHipped_vftable=??_7?$tTriangleHipped@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleFirstHalfHipped_vftable=??_7?$tTriangleHalfHipped@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleSecondHalfHipped_vftable=??_7?$tTriangleHalfHipped@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleFirstHalfHipped_vftable=??_7?$tTriangleHalfHipped@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleSecondHalfHipped_vftable=??_7?$tTriangleHalfHipped@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleFirstMansard_vftable=??_7?$tTriangleMansard@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cEvenTriangleSecondMansard_vftable=??_7?$tTriangleMansard@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleFirstMansard_vftable=??_7?$tTriangleMansard@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cOddTriangleSecondMansard_vftable=??_7?$tTriangleMansard@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@6B@")

namespace {

// cBasePolygon's own table (it is abstract: no polygon alone is made). Read while it is the object's table: in the
// constructor of a second base, which runs after cBasePolygon's and before the probe's own table is stored.
const void *BasePolygonVTable()
{
    static const void *const table = [] {
        struct Capture {
            explicit Capture(const void *polygon) { std::memcpy(&word, polygon, sizeof(word)); }
            const void *word;
        };
        struct Probe : nTSSG::cBasePolygon, Capture {
            Probe() : cBasePolygon(0, nullptr), Capture(static_cast<const nTSSG::cBasePolygon *>(this)) {}
            void AddPositionIndices() override {}
            void AddTexCoordIndices() override {}
        };
        return Probe().word;
    }();
    return table;
}

const vtpair::Entry kPairs[] = {
    {"nTSSG::cBasePolygon", 0xdc25c4u, &BasePolygonVTable},
    {"nTSSG::cBaseEvenTriangleFirst", 0xdc25d4u, [] { return static_cast<const void *>(&ts2_nTSSG_cBaseEvenTriangleFirst_vftable); }},
    {"nTSSG::cBaseEvenTriangleSecond", 0xdc263cu, [] { return static_cast<const void *>(&ts2_nTSSG_cBaseEvenTriangleSecond_vftable); }},
    {"nTSSG::cBaseOddTriangleFirst", 0xdc26a4u, [] { return static_cast<const void *>(&ts2_nTSSG_cBaseOddTriangleFirst_vftable); }},
    {"nTSSG::cBaseOddTriangleSecond", 0xdc270cu, [] { return static_cast<const void *>(&ts2_nTSSG_cBaseOddTriangleSecond_vftable); }},
    {"nTSSG::cSnowEvenTriangleFirst", 0xdc25e4u, [] { return static_cast<const void *>(&ts2_nTSSG_cSnowEvenTriangleFirst_vftable); }},
    {"nTSSG::cSnowEvenTriangleSecond", 0xdc264cu, [] { return static_cast<const void *>(&ts2_nTSSG_cSnowEvenTriangleSecond_vftable); }},
    {"nTSSG::cSnowOddTriangleFirst", 0xdc26b4u, [] { return static_cast<const void *>(&ts2_nTSSG_cSnowOddTriangleFirst_vftable); }},
    {"nTSSG::cSnowOddTriangleSecond", 0xdc271cu, [] { return static_cast<const void *>(&ts2_nTSSG_cSnowOddTriangleSecond_vftable); }},
    {"nTSSG::cEvenTriangleFirstGable", 0xdc25f4u, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleFirstGable_vftable); }},
    {"nTSSG::cEvenTriangleSecondGable", 0xdc265cu, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleSecondGable_vftable); }},
    {"nTSSG::cOddTriangleFirstGable", 0xdc26c4u, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleFirstGable_vftable); }},
    {"nTSSG::cOddTriangleSecondGable", 0xdc272cu, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleSecondGable_vftable); }},
    {"nTSSG::cEvenTriangleFirstHalfGable", 0xdc2a14u, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleFirstHalfGable_vftable); }},
    {"nTSSG::cEvenTriangleSecondHalfGable", 0xdc2a5cu, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleSecondHalfGable_vftable); }},
    {"nTSSG::cOddTriangleFirstHalfGable", 0xdc2aa4u, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleFirstHalfGable_vftable); }},
    {"nTSSG::cOddTriangleSecondHalfGable", 0xdc2aecu, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleSecondHalfGable_vftable); }},
    {"nTSSG::cEvenTriangleFirstHipped", 0xdc2774u, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleFirstHipped_vftable); }},
    {"nTSSG::cEvenTriangleSecondHipped", 0xdc27c8u, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleSecondHipped_vftable); }},
    {"nTSSG::cOddTriangleFirstHipped", 0xdc281cu, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleFirstHipped_vftable); }},
    {"nTSSG::cOddTriangleSecondHipped", 0xdc2870u, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleSecondHipped_vftable); }},
    {"nTSSG::cEvenTriangleFirstHalfHipped", 0xdc2b34u, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleFirstHalfHipped_vftable); }},
    {"nTSSG::cEvenTriangleSecondHalfHipped", 0xdc2b88u, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleSecondHalfHipped_vftable); }},
    {"nTSSG::cOddTriangleFirstHalfHipped", 0xdc2bdcu, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleFirstHalfHipped_vftable); }},
    {"nTSSG::cOddTriangleSecondHalfHipped", 0xdc2c30u, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleSecondHalfHipped_vftable); }},
    {"nTSSG::cEvenTriangleFirstMansard", 0xdc28c4u, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleFirstMansard_vftable); }},
    {"nTSSG::cEvenTriangleSecondMansard", 0xdc2918u, [] { return static_cast<const void *>(&ts2_nTSSG_cEvenTriangleSecondMansard_vftable); }},
    {"nTSSG::cOddTriangleFirstMansard", 0xdc296cu, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleFirstMansard_vftable); }},
    {"nTSSG::cOddTriangleSecondMansard", 0xdc29c0u, [] { return static_cast<const void *>(&ts2_nTSSG_cOddTriangleSecondMansard_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the slot layout against the game's tables ----
//
// Each table's slot i: on the game side, the entry recorded for it (its RVA); on ours, the member that slot is declared
// as (its vcall thunk dispatches through slot i). Every constructor is hooked, so the game builds no object with its own
// table; slot bodies keep a hook row only where an original caller still calls them directly. The members' behaviour against those RVAs is tested in tests/sg_roof_triangles*.cpp and
// tests/classes_round4.cpp; this pins that each member sits at the game's slot for it.
template <class T, size_t N, class... M>
void CheckLayout(difftest::Context &ctx, const char *name, uint32_t tableRva, const uint32_t (&rvas)[N], M... members)
{
    static_assert(sizeof...(M) == N, "one member per slot");
    void *const *game = ctx.Original<void *const *>(tableRva);
    size_t i = 0;
    const auto slot = [&](auto member) {
        ++ctx.cases;
        if (game[i] != ctx.Original<void *>(rvas[i]))
            ctx.Fail("%s: game slot %zu holds %p, not 0x%x", name, i, game[i], rvas[i]);
        uint32_t offset = ~0u;
        if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset) || offset != i * 4)
            ctx.Fail("%s: our member for slot %zu dispatches through byte offset 0x%x", name, i, offset);
        if (shape::VirtualMemberCode(member, roofours::Ours<T>::VTable()) == nullptr)
            ctx.Fail("%s: our slot %zu is empty", name, i);
        ++i;
    };
    (slot(members), ...);
}

#define ROOF_BASE_SLOTS(T) &T::AddNormalIndices, &T::AddPositionIndices, &T::AddTexCoordIndices
#define ROOF_GABLE_SLOTS(T)                                                                                            \
    ROOF_BASE_SLOTS(T), &T::SetNormalCopy, &T::ChooseTexCoord, &T::PickXPositive, &T::PickXNegative,                   \
        &T::PickYPositive, &T::PickYNegative, &T::AddCornersXNegative, &T::AddCornersXPositive,                        \
        &T::AddCornersYNegative, &T::AddCornersYPositive, &T::CountMarked, &T::CountRaised, &T::PairRaised, &T::Span
#define ROOF_HIPPED_SLOTS(T) ROOF_GABLE_SLOTS(T), &T::CountHips, &T::ChooseOneHip, &T::ChooseTwoHips
#define ROOF_LAYOUT(A, FAMILY, table, ...)                                                                             \
    CheckLayout<nTSSG::A>(ctx, #A, table, {__VA_ARGS__}, ROOF_##FAMILY##_SLOTS(nTSSG::A))

} // namespace

DIFF_TEST(RoofTriangle_VTableLayout, 0xdc25c4)
{
    // The polygon's own table (abstract: slots 1 and 2 are the runtime's pure-call stub on both sides).
    {
        void *const *game = ctx.Original<void *const *>(0xdc25c4u);
        const auto *ours = static_cast<void *const *>(BasePolygonVTable());
        ++ctx.cases;
        if (game[0] != ctx.Original<void *>(0x413360u) || game[1] != ctx.Original<void *>(0x8261bau) ||
            game[2] != ctx.Original<void *>(0x8261bau))
            ctx.Fail("cBasePolygon: game table is not {0x413360, _purecall, _purecall}");
        if (ours[0] != roofours::Body<nTSSG::cBaseEvenTriangleFirst>(&nTSSG::cBasePolygon::AddNormalIndices))
            ctx.Fail("cBasePolygon: our slot 0 is not the AddNormalIndices the triangles inherit");
    }
    ROOF_LAYOUT(cBaseEvenTriangleFirst, BASE, 0xdc25d4u, 0x413360u, 0x413540u, 0x413800u);
    ROOF_LAYOUT(cBaseEvenTriangleSecond, BASE, 0xdc263cu, 0x413360u, 0x4135e0u, 0x4138c0u);
    ROOF_LAYOUT(cBaseOddTriangleFirst, BASE, 0xdc26a4u, 0x413360u, 0x4136a0u, 0x413990u);
    ROOF_LAYOUT(cBaseOddTriangleSecond, BASE, 0xdc270cu, 0x413360u, 0x413740u, 0x413a50u);
    ROOF_LAYOUT(cSnowEvenTriangleFirst, BASE, 0xdc25e4u, 0x413390u, 0x413540u, 0x413800u);
    ROOF_LAYOUT(cSnowEvenTriangleSecond, BASE, 0xdc264cu, 0x4133f0u, 0x4135e0u, 0x4138c0u);
    ROOF_LAYOUT(cSnowOddTriangleFirst, BASE, 0xdc26b4u, 0x413450u, 0x4136a0u, 0x413990u);
    ROOF_LAYOUT(cSnowOddTriangleSecond, BASE, 0xdc271cu, 0x4134b0u, 0x413740u, 0x413a50u);
    ROOF_LAYOUT(cEvenTriangleFirstGable, GABLE, 0xdc25f4u, 0x413360u, 0x413540u, 0x413b20u, 0x414870u, 0x413e30u, 0x4142f0u, 0x413f20u, 0x4144c0u, 0x414160u, 0x4148b0u, 0x414bc0u, 0x414a70u, 0x414d10u, 0x414e50u, 0x414750u, 0x414810u, 0x4145f0u);
    ROOF_LAYOUT(cEvenTriangleSecondGable, GABLE, 0xdc265cu, 0x413360u, 0x4135e0u, 0x413be0u, 0x414890u, 0x413e30u, 0x4143a0u, 0x413f90u, 0x4140b0u, 0x414210u, 0x414920u, 0x414c30u, 0x414ae0u, 0x414a00u, 0x414e80u, 0x414780u, 0x414830u, 0x4145f0u);
    ROOF_LAYOUT(cOddTriangleFirstGable, GABLE, 0xdc26c4u, 0x413360u, 0x4136a0u, 0x413ca0u, 0x414890u, 0x413e30u, 0x414410u, 0x414040u, 0x414530u, 0x414280u, 0x414990u, 0x414ca0u, 0x414b50u, 0x414d80u, 0x414e80u, 0x414780u, 0x414850u, 0x4145f0u);
    ROOF_LAYOUT(cOddTriangleSecondGable, GABLE, 0xdc272cu, 0x413360u, 0x413740u, 0x413d60u, 0x414890u, 0x413e30u, 0x414210u, 0x4140b0u, 0x4143a0u, 0x413f90u, 0x414a00u, 0x414ae0u, 0x414920u, 0x414c30u, 0x414e80u, 0x414780u, 0x414830u, 0x4145f0u);
    ROOF_LAYOUT(cEvenTriangleFirstHalfGable, GABLE, 0xdc2a14u, 0x413360u, 0x413540u, 0x413b20u, 0x414870u, 0x413e30u, 0x4142f0u, 0x413f20u, 0x4144c0u, 0x414160u, 0x4148b0u, 0x414bc0u, 0x414a70u, 0x414d10u, 0x414e50u, 0x414750u, 0x414810u, 0x414640u);
    ROOF_LAYOUT(cEvenTriangleSecondHalfGable, GABLE, 0xdc2a5cu, 0x413360u, 0x4135e0u, 0x413be0u, 0x414890u, 0x413e30u, 0x4143a0u, 0x413f90u, 0x4140b0u, 0x414210u, 0x414920u, 0x414c30u, 0x414ae0u, 0x414a00u, 0x414e80u, 0x414780u, 0x414830u, 0x414640u);
    ROOF_LAYOUT(cOddTriangleFirstHalfGable, GABLE, 0xdc2aa4u, 0x413360u, 0x4136a0u, 0x413ca0u, 0x414890u, 0x413e30u, 0x414410u, 0x414040u, 0x414530u, 0x414280u, 0x414990u, 0x414ca0u, 0x414b50u, 0x414d80u, 0x414e80u, 0x414780u, 0x414850u, 0x414640u);
    ROOF_LAYOUT(cOddTriangleSecondHalfGable, GABLE, 0xdc2aecu, 0x413360u, 0x413740u, 0x413d60u, 0x414890u, 0x413e30u, 0x414210u, 0x4140b0u, 0x4143a0u, 0x413f90u, 0x414a00u, 0x414ae0u, 0x414920u, 0x414c30u, 0x414e80u, 0x414780u, 0x414830u, 0x414640u);
    ROOF_LAYOUT(cEvenTriangleFirstHipped, HIPPED, 0xdc2774u, 0x413360u, 0x413540u, 0x413b20u, 0x414870u, 0x413ef0u, 0x4142f0u, 0x413f20u, 0x4144c0u, 0x414160u, 0x4148b0u, 0x414bc0u, 0x414a70u, 0x414d10u, 0x414e50u, 0x414750u, 0x414810u, 0x4145f0u, 0x414df0u, 0x414eb0u, 0x415710u);
    ROOF_LAYOUT(cEvenTriangleSecondHipped, HIPPED, 0xdc27c8u, 0x413360u, 0x4135e0u, 0x413be0u, 0x414890u, 0x413ef0u, 0x4143a0u, 0x413f90u, 0x4140b0u, 0x414210u, 0x414920u, 0x414c30u, 0x414ae0u, 0x414a00u, 0x414e80u, 0x414780u, 0x414830u, 0x4145f0u, 0x414e20u, 0x415100u, 0x4157f0u);
    ROOF_LAYOUT(cOddTriangleFirstHipped, HIPPED, 0xdc281cu, 0x413360u, 0x4136a0u, 0x413ca0u, 0x414890u, 0x413ef0u, 0x414410u, 0x414040u, 0x414530u, 0x414280u, 0x414990u, 0x414ca0u, 0x414b50u, 0x414d80u, 0x414e80u, 0x414780u, 0x414850u, 0x4145f0u, 0x414e20u, 0x4152d0u, 0x4158d0u);
    ROOF_LAYOUT(cOddTriangleSecondHipped, HIPPED, 0xdc2870u, 0x413360u, 0x413740u, 0x413d60u, 0x414890u, 0x413ef0u, 0x414210u, 0x4140b0u, 0x4143a0u, 0x413f90u, 0x414a00u, 0x414ae0u, 0x414920u, 0x414c30u, 0x414e80u, 0x414780u, 0x414830u, 0x4145f0u, 0x414e20u, 0x415500u, 0x4159b0u);
    ROOF_LAYOUT(cEvenTriangleFirstHalfHipped, HIPPED, 0xdc2b34u, 0x413360u, 0x413540u, 0x413b20u, 0x414870u, 0x413ef0u, 0x4142f0u, 0x413f20u, 0x4144c0u, 0x414160u, 0x4148b0u, 0x414bc0u, 0x414a70u, 0x414d10u, 0x414e50u, 0x414750u, 0x414810u, 0x414690u, 0x414df0u, 0x414eb0u, 0x415710u);
    ROOF_LAYOUT(cEvenTriangleSecondHalfHipped, HIPPED, 0xdc2b88u, 0x413360u, 0x4135e0u, 0x413be0u, 0x414890u, 0x413ef0u, 0x4143a0u, 0x413f90u, 0x4140b0u, 0x414210u, 0x414920u, 0x414c30u, 0x414ae0u, 0x414a00u, 0x414e80u, 0x414780u, 0x414830u, 0x414690u, 0x414e20u, 0x415100u, 0x4157f0u);
    ROOF_LAYOUT(cOddTriangleFirstHalfHipped, HIPPED, 0xdc2bdcu, 0x413360u, 0x4136a0u, 0x413ca0u, 0x414890u, 0x413ef0u, 0x414410u, 0x414040u, 0x414530u, 0x414280u, 0x414990u, 0x414ca0u, 0x414b50u, 0x414d80u, 0x414e80u, 0x414780u, 0x414850u, 0x414690u, 0x414e20u, 0x4152d0u, 0x4158d0u);
    ROOF_LAYOUT(cOddTriangleSecondHalfHipped, HIPPED, 0xdc2c30u, 0x413360u, 0x413740u, 0x413d60u, 0x414890u, 0x413ef0u, 0x414210u, 0x4140b0u, 0x4143a0u, 0x413f90u, 0x414a00u, 0x414ae0u, 0x414920u, 0x414c30u, 0x414e80u, 0x414780u, 0x414830u, 0x414690u, 0x414e20u, 0x415500u, 0x4159b0u);
    ROOF_LAYOUT(cEvenTriangleFirstMansard, HIPPED, 0xdc28c4u, 0x413360u, 0x413540u, 0x413b20u, 0x414870u, 0x413ef0u, 0x4142f0u, 0x413f20u, 0x4144c0u, 0x414160u, 0x4148b0u, 0x414bc0u, 0x414a70u, 0x414d10u, 0x414e50u, 0x414750u, 0x414810u, 0x414720u, 0x414df0u, 0x414eb0u, 0x415710u);
    ROOF_LAYOUT(cEvenTriangleSecondMansard, HIPPED, 0xdc2918u, 0x413360u, 0x4135e0u, 0x413be0u, 0x414890u, 0x413ef0u, 0x4143a0u, 0x413f90u, 0x4140b0u, 0x414210u, 0x414920u, 0x414c30u, 0x414ae0u, 0x414a00u, 0x414e80u, 0x414780u, 0x414830u, 0x414720u, 0x414e20u, 0x415100u, 0x4157f0u);
    ROOF_LAYOUT(cOddTriangleFirstMansard, HIPPED, 0xdc296cu, 0x413360u, 0x4136a0u, 0x413ca0u, 0x414890u, 0x413ef0u, 0x414410u, 0x414040u, 0x414530u, 0x414280u, 0x414990u, 0x414ca0u, 0x414b50u, 0x414d80u, 0x414e80u, 0x414780u, 0x414850u, 0x414720u, 0x414e20u, 0x4152d0u, 0x4158d0u);
    ROOF_LAYOUT(cOddTriangleSecondMansard, HIPPED, 0xdc29c0u, 0x413360u, 0x413740u, 0x413d60u, 0x414890u, 0x413ef0u, 0x414210u, 0x4140b0u, 0x4143a0u, 0x413f90u, 0x414a00u, 0x414ae0u, 0x414920u, 0x414c30u, 0x414e80u, 0x414780u, 0x414830u, 0x414720u, 0x414e20u, 0x415500u, 0x4159b0u);
}

#undef ROOF_LAYOUT
#undef ROOF_HIPPED_SLOTS
#undef ROOF_GABLE_SLOTS
#undef ROOF_BASE_SLOTS
