// The lot imposter's diagonal roof shells (scenegraph row LT2a2d, src/sg/RoofImposterMeshDiagonal.cpp): the free
// __cdecl writers 0x3f94a0 half gable, 0x3f8f50 gable, 0x3faa20 hipped and 0x3f98e0 half hipped, each building its
// diagonal roof type (the constructor stood in, the block drawn), the original against ours
// (tests/sg_roof_imposter_fx.h).
#include "roof_type_code.h"
#include "sg_roof_imposter_fx.h"

namespace sgroof {
namespace {

// The diagonal writers' shapes, each counted: the half gable's (along axis1, the high flag), the gable's and hipped's
// (along axis1), the half hipped's (across axis1, that axis's flag, the ridge along the cut).
enum DiagonalShapes : unsigned { kHalfGableShapes, kRidgeShapes, kHalfHippedShapes };

struct DiagonalCase {
    const char *name;
    uint32_t rva;
    OursFn ours;
    DiagonalShapes shapes;
    uint32_t throwSpan; // a drawn throw lands on one of the first throwSpan calls (a little past the longest run)
};

// The half hipped's cell counts, its comparison planted: the larger count against twice the smaller (the larger halved
// vertex count against the smaller count less 1), equal or one either side; else drawn.
void DrawDiagonalHalfHippedCells(std::mt19937 &g, uint32_t &countU, uint32_t &countV)
{
    if (g() % 3) {
        countU = DrawCount(g), countV = DrawCount(g);
        return;
    }
    const uint32_t lesser = g() % 30, delta = g() % 3; // the larger: 2 * lesser - 1, 2 * lesser or 2 * lesser + 1
    const uint32_t larger = 2 * lesser + delta == 0 ? 0 : 2 * lesser + delta - 1;
    const bool swap = g() % 2 != 0;
    countU = swap ? larger : lesser, countV = swap ? lesser : larger;
}

// The writer under test is a free function that builds its type through `new` and the type's constructor; the caller
// has patched that constructor (image and ours) to StandTypeCtor / StandTypeCtorNoType.
void RunDiagonal(difftest::Context &ctx, const DiagonalCase &c)
{
    Cells cells;
    svcfx::gEv.reserve(1 << 12);
    shape::CodePatch newImage{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch newOurs{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&NewStub)};
    shape::DeleteRecorder deletes;
    deletes.Keep(&KeepType);
    deletes.Hook(&LogDelete);
    gThread = GetCurrentThreadId();
    // The shapes, the throws by the call they land on, the flag classes; the half hipped's comparisons (vertex count y :
    // x, half y : half x, the larger half : the smaller count less 1) on narrow counts.
    uint32_t shapes[8] = {}, throwsAt[8] = {}, unthrown = 0, completed = 0, flagClasses[3][3] = {}, wideCells = 0,
             cornerKinds[kKinds] = {}, limitPitches[3] = {}, countOrder[3] = {}, halfOrder[3] = {}, runOrder[3] = {};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            SetFaceSlots();
            std::mt19937 g(seed * 2654435761u + c.rva);
            for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) {
                const uint32_t w = uint32_t(g());
                std::memcpy(gRoofObject + off, &w, 4);
            }
            const uint32_t vt = P(gRoofObjectVT);
            std::memcpy(gRoofObject, &vt, 4);
            unsigned flags[3];
            for (unsigned i = 0; i < 3; ++i) gRoofObject[0x25 + i] = DrawFlag(g, flags[i]);
            const unsigned pitchClass = g() % 4;
            const float pitch = pitchClass == 0   ? Draw(g, Kind(g() % kKinds), 2.0f)
                                : pitchClass == 1 ? FloatOf(Bits(0.5f) + uint32_t(g() % 5) - 2u)
                                                  : Draw(g, kNice, 2.0f);
            PutFloat(gRoofObject, 0x28, pitch);
            // The constructor's block: drawn words, the corners mostly nice, the counts small or wide.
            for (uint32_t off = 0; off < kTypeSize; off += 4) {
                const uint32_t w = uint32_t(g());
                std::memcpy(gTypeDraw + off, &w, 4);
            }
            const Kind cornerKind = Kind(g() % kKinds);
            for (uint32_t i = 0; i < 8; ++i)
                PutFloat(gTypeDraw, 0x50 + 4 * i, g() % 4 ? Draw(g, kNice, 40.0f) : Draw(g, cornerKind, 40.0f));
            uint32_t countU, countV;
            if (c.shapes == kHalfHippedShapes) DrawDiagonalHalfHippedCells(g, countU, countV);
            else countU = DrawCount(g), countV = DrawCount(g);
            std::memcpy(gTypeDraw + 0xd0, &countU, 4), std::memcpy(gTypeDraw + 0xd4, &countV, 4);
            std::memset(gType, 0xcd, sizeof gType);
            gPool[0] = gType, gPoolCount = 1, gPoolNext = 0;
            gTypeVT[0] = nullptr;
            gTypeVT[1] = reinterpret_cast<void *>(&TypeAddRef);
            gTypeVT[2] = reinterpret_cast<void *>(&TypeRelease);
            gTypeRoofVT[0] = reinterpret_cast<void *>(&TypeCount<0>);
            gTypeRoofVT[1] = reinterpret_cast<void *>(&TypeCount<1>);
            svcfx::AddRange(gType, sizeof gType, 0x750000);
            svcfx::AddRange(gTypeVT, sizeof gTypeVT, 0x760000);
            svcfx::AddRange(gTypeRoofVT, sizeof gTypeRoofVT, 0x770000);
            Face *mesh = &gFaces[g() % 4];
            // Half the drawn throws on the first eight calls (the new, constructor and AddRef among them), half anywhere.
            const uint32_t throwDraw = g() % 4;
            gThrowAt = throwDraw == 0 ? 1 + g() % 8 : throwDraw == 1 ? 1 + g() % c.throwSpan : 0;
            gCalls = 0;
            ctx.Mark(side ? "ours" : "original");
            uint32_t thrown = 0;
            gArmed = true;
            deletes.Begin();
            try {
                if (side == 0) ctx.Original<WriterFn>(c.rva)(gRoofObject, reinterpret_cast<Mesh *>(mesh));
                else c.ours(reinterpret_cast<const Roof *>(gRoofObject), reinterpret_cast<Mesh *>(mesh));
            } catch (int e) {
                thrown = uint32_t(e);
            }
            deletes.End();
            gArmed = false;
            Blob out = svcfx::gEv;
            out.push_back(0xeeee), out.push_back(thrown), out.push_back(gCalls);
            for (int i = 0; i < deletes.Count(); ++i) // the type's deletes and the size passed
                if (deletes.At(i).block == gType) out.push_back(deletes.At(i).size);
            out.push_back(0xeeef);
            for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) {
                uint32_t w;
                std::memcpy(&w, gRoofObject + off, 4);
                out.push_back(w);
            }
            for (uint32_t off = 0; off < kTypeSize; off += 4) { // the block as left (the two vtable words by name)
                uint32_t w;
                std::memcpy(&w, gType + off, 4);
                out.push_back(off == 0 || off == 8 ? (w == P(gTypeVT) ? 1u : w == P(gTypeRoofVT) ? 2u : w) : w);
            }
            svcfx::CaptureFakes(out);
            deletes.Release();
            outcome[side] = out;
            if (side == 0) {
                const bool axis1 = flags[0] != 0;
                const bool axisFlag = (axis1 ? flags[1] : flags[2]) != 0; // the half hipped's cut edge
                switch (c.shapes) {
                case kHalfGableShapes: ++shapes[2 * axis1 + ((axis1 ? flags[2] : flags[1]) != 0)]; break;
                case kRidgeShapes: ++shapes[axis1]; break;
                case kHalfHippedShapes:
                    if (countU < 0x100000u && countV < 0x100000u) { // narrow: the vertex counts are 2 * cells + 1
                        const uint32_t xs = 2 * countU + 1, ys = 2 * countV + 1;
                        const uint32_t shortRun = (ys < xs ? ys : xs) - 1, halfRun = (ys >> 1) > (xs >> 1) ? ys >> 1 : xs >> 1;
                        ++shapes[4 * axis1 + 2 * axisFlag + (halfRun > shortRun)];
                        ++countOrder[ys < xs ? 0 : ys == xs ? 1 : 2];
                        ++halfOrder[(ys >> 1) < (xs >> 1) ? 0 : (ys >> 1) == (xs >> 1) ? 1 : 2];
                        ++runOrder[halfRun < shortRun ? 0 : halfRun == shortRun ? 1 : 2];
                    }
                    break;
                }
                for (unsigned i = 0; i < 3; ++i) ++flagClasses[i][flags[i]];
                if (gThrowAt) {
                    if (!thrown) ++unthrown;
                    else ++throwsAt[gThrowAt < 7 ? gThrowAt : 7];
                }
                completed += !thrown;
                if (c.shapes == kHalfHippedShapes) wideCells += countU >= 0x80000000u || countV >= 0x80000000u;
                else wideCells += (axis1 ? countV : countU) >= 0x80000000u;
                ++cornerKinds[cornerKind];
                if (pitchClass == 1) ++limitPitches[Bits(pitch) < Bits(0.5f) ? 0 : Bits(pitch) == Bits(0.5f) ? 1 : 2];
            }
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], c.name, seed)) return;
    }
    static const unsigned kShapeCounts[3] = {4, 2, 8};
    for (unsigned s = 0; s < kShapeCounts[c.shapes]; ++s)
        if (shapes[s] < 40) ctx.Fail("path: shape %u hit %u times (under 40)", s, shapes[s]);
    if (c.shapes == kHalfHippedShapes) {
        for (unsigned o = 0; o < 3; ++o) {
            if (countOrder[o] < 40) ctx.Fail("path: vertex count order %u hit %u times (under 40)", o, countOrder[o]);
            if (halfOrder[o] < 40) ctx.Fail("path: half count order %u hit %u times (under 40)", o, halfOrder[o]);
            if (runOrder[o] < 40) ctx.Fail("path: half against short run order %u hit %u times (under 40)", o, runOrder[o]);
        }
    }
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned v = 0; v < 3; ++v)
            if (flagClasses[i][v] < 40)
                ctx.Fail("path: flag byte +0x%x class %u hit %u times (under 40)", 0x25 + i, v, flagClasses[i][v]);
    // Calls 1 new, 2 the constructor, 3 AddRef, then the writer's own (the roof's counts, the mesh).
    for (unsigned i = 1; i < 8; ++i)
        if (throwsAt[i] < 20) ctx.Fail("path: a throw at call %u%s %u times (under 20)", i, i == 7 ? " or later" : "", throwsAt[i]);
    if (unthrown < 40) ctx.Fail("path: a drawn throw not reached %u times (under 40)", unthrown);
    if (completed < 40) ctx.Fail("path: runs to the end %u (under 40)", completed);
    if (wideCells < 40) ctx.Fail("path: cells at or over 2^31 %u times (under 40)", wideCells);
    for (unsigned k = 0; k < kKinds; ++k)
        if (cornerKinds[k] < 40) ctx.Fail("path: a corner %s hit %u times (under 40)", kKindNames[k], cornerKinds[k]);
    static const char *const kLimitNames[3] = {"under", "at", "over"};
    for (unsigned i = 0; i < 3; ++i)
        if (limitPitches[i] < 40) ctx.Fail("path: the pitch just %s 0.5 hit %u times (under 40)", kLimitNames[i], limitPitches[i]);
}

} // namespace
} // namespace sgroof

DIFF_TEST(ImposterRoof_DrawDiagonalHalfGable, 0x3f94a0)
{
    shape::StandIn ctor(0x7f4950, roofcode::Of(ts2code_DiagonalHalfGableCtor), &sgroof::StandTypeCtor);
    static const sgroof::DiagonalCase kCase = {"imposter diagonal half gable", 0x3f94a0,
                                               &nTSSG::ImposterRoof::DrawDiagonalHalfGable, sgroof::kHalfGableShapes, 40};
    sgroof::RunDiagonal(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawDiagonalGable, 0x3f8f50)
{
    shape::StandIn ctor(0x7f47b0, roofcode::Of(ts2code_DiagonalGableCtor), &sgroof::StandTypeCtor);
    static const sgroof::DiagonalCase kCase = {"imposter diagonal gable", 0x3f8f50, &nTSSG::ImposterRoof::DrawDiagonalGable,
                                               sgroof::kRidgeShapes, 40};
    sgroof::RunDiagonal(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawDiagonalHipped, 0x3faa20)
{
    shape::StandIn ctor(0x7f4b40, roofcode::Of(ts2code_DiagonalHippedCtor), &sgroof::StandTypeCtor);
    static const sgroof::DiagonalCase kCase = {"imposter diagonal hipped", 0x3faa20, &nTSSG::ImposterRoof::DrawDiagonalHipped,
                                               sgroof::kRidgeShapes, 60};
    sgroof::RunDiagonal(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawDiagonalHalfHipped, 0x3f98e0)
{
    shape::StandIn ctor(0x7f4af0, roofcode::Of(ts2code_DiagonalHalfHippedCtor), &sgroof::StandTypeCtorNoType);
    static const sgroof::DiagonalCase kCase = {"imposter diagonal half hipped", 0x3f98e0,
                                               &nTSSG::ImposterRoof::DrawDiagonalHalfHipped, sgroof::kHalfHippedShapes, 48};
    sgroof::RunDiagonal(ctx, kCase);
}
