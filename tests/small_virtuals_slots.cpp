// Differential tests for the SmallVirtuals slots (src/misc/SmallVirtuals.h, src/gz/GraphicsError.h) that were held by
// byte match alone: each runs the original and ours on the same inputs, with the objects they call into made of
// tests/slot_probe.h's logging slots, and compares the result, the calls made (slot, receiver, arguments) and the
// object afterwards. The deleting destructors of these classes are in tests/deleting_destructors.cpp.
#include "difftest.h"
#include "slot_probe.h"
#include "vt_pairs.h"

#include "gz/GraphicsError.h"
#include "misc/SmallVirtuals.h"
#include "ts/cTSUserToolTerrainBrush.h"
#include "sg_roof_triangles_ours.h"

#include <bit>
#include <cstring>
#include <random>
#include <vector>

namespace {

struct Run {
    uint32_t result;
    std::vector<uint32_t> log;
};

// Runs `call` with the probe reset to `seed` and keeps what it logged.
template <class Call> Run Probe(uint32_t seed, Call call)
{
    probe::Reset(seed);
    uint32_t r = call();
    return {r, probe::Log()};
}

template <class T> bool Same(const T &a, const T &b) { return std::memcmp(&a, &b, sizeof(T)) == 0; }

void Compare(difftest::Context &ctx, const char *name, uint32_t i, const Run &a, const Run &b, bool objectsSame = true)
{
    ++ctx.cases;
    if (a.result != b.result || a.log != b.log || !objectsSame)
        ctx.Fail("%s case %u: original 0x%x (%zu log words), ours 0x%x (%zu); objects %s", name, i, a.result, a.log.size(),
                 b.result, b.log.size(), objectsSame ? "same" : "differ");
}

uint32_t Low(bool b) { return b ? 1u : 0u; } // our bool results: the caller tests al

} // namespace

// nGZEvent::cNullEvent slot 3 (0x157710, the type id) and slot 6 (0x1559b0, CloneInto: the vtable into caller memory,
// returning it; the word past it must stay).
DIFF_TEST(NullEvent_GetEventType_CloneInto, 0x157710)
{
    auto getType = ctx.Original<uint32_t(__thiscall *)(const void *)>(0x157710);
    auto clone = ctx.Original<void *(__thiscall *)(const void *, void *)>(0x1559b0);
    std::mt19937 rng(0x41470001);
    for (uint32_t i = 0; i < 200; ++i) {
        // Real-vptr construction (docs/verification.md): CloneInto writes our vtable; vtpair::Same accepts the paired image vtable.
        nGZEvent::cNullEvent event;
        ++ctx.cases;
        if (getType(&event) != event.GetEventType()) ctx.Fail("GetEventType: original 0x%x, ours 0x%x", getType(&event), event.GetEventType());
        uint32_t room[2][2] = {{rng(), rng()}, {}};
        std::memcpy(room[1], room[0], sizeof room[0]);
        void *r0 = clone(&event, room[0]);
        void *r1 = event.CloneInto(room[1]);
        ++ctx.cases;
        if (r0 != room[0] || r1 != room[1] || !vtpair::Same(room[0][0], room[1][0]) || room[0][1] != room[1][1])
            ctx.Fail("CloneInto case %u: vtable 0x%x / 0x%x, guard 0x%x / 0x%x", i, room[0][0], room[1][0], room[0][1], room[1][1]);
    }
}

// nTSSG::cTSSGObjectsFilter slot 0 (0x3ac280): the node's slot 48 with 0xf; the full eax compared.
DIFF_TEST(TSSGObjectsFilter_IsIncluded, 0x3ac280)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(const void *, void *)>(0x3ac280);
    probe::Table table;
    table.Set<48, 1>();
    probe::Object node{table.slots};
    nTSSG::cTSSGObjectsFilter filter;
    const auto *const tree = reinterpret_cast<const nGZSceneGraph::cICompositionTreeNode *>(&node); // the probe's table
    for (uint32_t i = 0; i < 400; ++i) {
        Run a = Probe(i, [&] { return orig(&filter, &node); });
        Run b = Probe(i, [&] { return filter.Classify(tree); });
        Compare(ctx, "ObjectsFilter", i, a, b);
    }
}

// nTSSG::cBasePolygon slot 0 (0x413360): the owner's slot 36 with the id, three times. cBasePolygon is abstract, so
// our side is the body behind slot 0 of a class that keeps it (cBaseEvenTriangleFirst's table), on a 0xc-byte block
// (a drawn vtable word, the id, the owner) as the original's.
DIFF_TEST(BasePolygon_NotifyOwner, 0x413360)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fn[2] = {ctx.Original<Fn>(0x413360),
                      reinterpret_cast<Fn>(roofours::Body<nTSSG::cBaseEvenTriangleFirst>(
                          &nTSSG::cBasePolygon::AddNormalIndices))};
    probe::Table table;
    table.Set<36, 1>();
    probe::Object owner{table.slots};
    std::mt19937 rng(0x41470002);
    for (uint32_t i = 0; i < 100; ++i) {
        uint32_t polygon[2][3];
        const void *ownerWord = &owner;
        polygon[0][0] = rng();
        polygon[0][1] = rng();
        std::memcpy(&polygon[0][2], &ownerWord, 4);
        std::memcpy(polygon[1], polygon[0], sizeof polygon[0]);
        Run a = Probe(i, [&] { fn[0](polygon[0]); return 0u; });
        Run b = Probe(i, [&] { fn[1](polygon[1]); return 0u; });
        Compare(ctx, "NotifyOwner", i, a, b, Same(polygon[0], polygon[1]));
    }
}

// nGZGraphic4::cError slot 0 (0x15a900, the hooked adapter): codes 0..2 have their own text, others "UNKNOWN". Ours
// returns its own literals, so the texts are compared, not the pointers.
DIFF_TEST(GraphicsError_GetText, 0x15a900)
{
    auto orig = ctx.Original<const char *(__thiscall *)(const void *)>(0x15a900);
    std::mt19937 rng(0x41470003);
    for (uint32_t i = 0; i < 300; ++i) {
        int32_t code = i < 8 ? int32_t(i) - 3 : i < 10 ? (i == 8 ? INT32_MIN : INT32_MAX) : int32_t(rng());
        uint32_t error[2] = {uint32_t(rng()), uint32_t(code)};
        const char *a = orig(error);
        const char *b = nGZGraphic4::cErrorAdapters::GetText(reinterpret_cast<const nGZGraphic4::cError *>(error), nullptr);
        ++ctx.cases;
        if (!a || !b || std::strcmp(a, b) != 0) ctx.Fail("code %d: original \"%s\", ours \"%s\"", code, a ? a : "(null)", b ? b : "(null)");
    }
}

// cGameTipFilter slot 0 (0x6549fa): a null tip is refused; otherwise the tip's slot 4 (its category, 0..31: a bit
// number of the mask) against the mask. Masks: none, all, one bit, random.
DIFF_TEST(GameTipFilter_IsIncluded, 0x6549fa)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(const void *, void *)>(0x6549fa);
    probe::Table table;
    table.Set<4, 0>();
    probe::Object tip{table.slots};
    std::mt19937 rng(0x41470004);
    for (uint32_t i = 0; i < 2000; ++i) {
        uint32_t category = rng() % 32;
        uint32_t bits = i % 4 == 0 ? 0u : i % 4 == 1 ? ~0u : i % 4 == 2 ? 1u << (rng() % 32) : rng();
        cGameTipFilter filter(bits);
        void *object = i % 16 == 0 ? nullptr : &tip;
        probe::Fixed() = category;
        Run a = Probe(i, [&] { return orig(&filter, object) & 0xff; });
        Run b = Probe(i, [&] { return Low(filter.IsIncluded(object)); });
        Compare(ctx, "GameTipFilter", i, a, b);
    }
    probe::Fixed() = -1;
}

// cTSUISimCtrl slot 1 (0x7d4f42): the Sim held (AddRef new, Release old, nothing when it is the same) and, with
// `refresh`, the control's own slot 3.
DIFF_TEST(TSUISimCtrl_SetSim, 0x7d4f42)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, void *, uint32_t)>(0x7d4f42);
    probe::Table own, simTable;
    own.Set<3, 0>();
    simTable.Set<1, 0>();
    simTable.Set<2, 0>();
    probe::Object sims[2] = {{simTable.slots}, {simTable.slots}};
    void *choices[3] = {nullptr, &sims[0], &sims[1]};
    std::mt19937 rng(0x41470005);
    for (uint32_t i = 0; i < 300; ++i) {
        void *held = choices[rng() % 3];
        void *sim = choices[rng() % 3];
        bool refresh = rng() & 1;
        alignas(cTSUISimCtrl) uint8_t ctrl[2][sizeof(cTSUISimCtrl)];
        void *const vt = own.slots;
        std::memcpy(ctrl[0], &vt, 4);
        std::memcpy(ctrl[0] + 4, &held, 4);
        std::memcpy(ctrl[1], ctrl[0], sizeof(ctrl[0]));
        Run a = Probe(i, [&] { orig(ctrl[0], sim, refresh); return 0u; });
        Run b = Probe(i, [&] {
            reinterpret_cast<cTSUISimCtrl *>(ctrl[1])->cTSUISimCtrl::SetSim(sim, refresh);
            return 0u;
        });
        // The receiver of slot 3 is the control itself: normalise it to its side.
        for (Run *r : {&a, &b})
            for (uint32_t &w : r->log)
                if (w == probe::Word(ctrl[r == &b])) w = 0xc7c7c7c7;
        Compare(ctx, "SetSim", i, a, b, Same(ctrl[0], ctrl[1]));
    }
}

// nTSSG::cObjectImposterFilter slot 0 (0x3f8950): a null node is included; else slot 25 with the imposter id, and
// when it answers true, slot 26 (included when it answers zero). The full eax compared.
DIFF_TEST(ObjectImposterFilter_IsIncluded, 0x3f8950)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(const void *, void *)>(0x3f8950);
    probe::Table table;
    table.Set<25, 1>();
    table.Set<26, 0>();
    probe::Object node{table.slots};
    nTSSG::cObjectImposterFilter filter;
    for (uint32_t i = 0; i < 1000; ++i) {
        void *object = i % 16 == 0 ? nullptr : &node;
        Run a = Probe(i, [&] { return orig(&filter, object); });
        Run b = Probe(i, [&] { return filter.Classify(reinterpret_cast<const nGZSceneGraph::cICompositionTreeNode *>(object)); });
        Compare(ctx, "ObjectImposterFilter", i, a, b);
    }
}

// nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter slot 0 (0xaeacd0): 2 when the node's slot 48 answers true for the
// mask bit, else whether slot 25 refuses the interface id. The full eax compared.
DIFF_TEST(BranchNodesMaskBitAndIIDFilter_IsIncluded, 0xaeacd0)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(const void *, void *)>(0xaeacd0);
    probe::Table table;
    table.Set<25, 1>();
    table.Set<48, 1>();
    probe::Object node{table.slots};
    std::mt19937 rng(0x41470006);
    for (uint32_t i = 0; i < 1000; ++i) {
        nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter filter(rng(), rng());
        Run a = Probe(i, [&] { return orig(&filter, &node); });
        Run b = Probe(i, [&] { return nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::Classify(
                                &filter, nullptr, reinterpret_cast<const nGZSceneGraph::cICompositionTreeNode *>(&node)); });
        Compare(ctx, "MaskBitAndIIDFilter", i, a, b);
    }
}

// cTSAnchorFilter slot 0 (0x74367d): a non-null window whose id (slot 78) is mType and whose slot 87 answers true.
DIFF_TEST(TSAnchorFilter_IsIncluded, 0x74367d)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(const void *, void *)>(0x74367d);
    probe::Table table;
    table.Set<78, 0>();
    table.Set<87, 0>();
    probe::Object window{table.slots};
    std::mt19937 rng(0x41470008);
    for (uint32_t i = 0; i < 2000; ++i) {
        cTSAnchorFilter filter(i % 8 == 0 ? -1 : int32_t(rng() % 4));
        probe::Wanted() = uint32_t(filter.mType);
        void *target = i % 16 == 0 ? nullptr : &window;
        Run a = Probe(i, [&] { return orig(&filter, target) & 0xff; });
        Run b = Probe(i, [&] { return Low(filter.IsIncluded(target)); });
        Compare(ctx, "AnchorFilter", i, a, b);
    }
}

// cTSUserToolTerrainBrush slot 7 (0x79c51d): the point into the position and the last position; the brush compared.
DIFF_TEST(TerrainBrush_SetPosition, 0x79c51d)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, const void *)>(0x79c51d);
    std::mt19937 rng(0x41470009);
    for (uint32_t i = 0; i < 200; ++i) {
        alignas(cTSUserToolTerrainBrush) uint8_t brush[2][sizeof(cTSUserToolTerrainBrush)];
        for (size_t k = 0; k < sizeof(brush[0]); ++k) brush[0][k] = uint8_t(rng());
        std::memcpy(brush[1], brush[0], sizeof(brush[0]));
        const cTSUserToolTerrainBrush::Point point{std::bit_cast<float>(uint32_t(rng())), std::bit_cast<float>(uint32_t(rng()))};
        orig(brush[0], &point);
        cTSUserToolTerrainBrushAdapters::SetPosition(reinterpret_cast<cTSUserToolTerrainBrush *>(brush[1]), nullptr, &point);
        ++ctx.cases;
        if (!Same(brush[0], brush[1])) ctx.Fail("SetPosition case %u: the brushes differ", i);
    }
}
