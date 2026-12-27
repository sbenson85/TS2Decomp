// Differential tests for the path planner's heuristics and the game's filters (lane 261211q, row WL-P1a):
// nPathPlanner::cDistancePathHeuristic::Estimate 0x20d380, cNoisyDistancePathHeuristic::Estimate 0x20d3f0, and
// cTSPathFilter (SetObject 0x457840, Clearance 0x4564e0, IsRestricted 0x4582f0, SnapAngle 0x457560) and
// cTSPortalPointFilter (SetObject 0x457940, AdjustPoint 0x4574d0).
//
// The image's bodies run on copies of our objects (their tables are never read by these bodies). SetObject runs against
// worldfx fakes: the app (TSGlobals's cache) answers an object table whose FindObject (slot 29) finds an object fake or
// nothing; the object's QueryInterface (slot 0) answers a person fake, whose IsHuman (slot 38) and Release (slot 2) are
// logged; GetAttribute (slot 13) and GetPortalPointOffset (slot 46) give drawn values. Every fake call is compared.
//
// Narrowings (docs/verification.md):
// - The heuristics' results are compared as floats: their callers store them (0x20ae9b, 0x20b082 `fstp dword`).
// - An object's QueryInterface that answers true always writes a person (the image calls it unchecked at 0x4578c3).
// - IsRestricted's filter holds 0 or 1 at +7 (a bool; SetObject writes only those).
#include "difftest.h"
#include "vt_pairs.h"
#include "worldfx.h"

#include "world/PathHeuristics.h"
#include "world/PathPlannerPath.h"
#include "world/cTSPathFilter.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

using worldfx::Fake;
using worldfx::gLog;

#pragma comment(linker, "/alternatename:_ts2_PP_Distance_vftable=??_7cDistancePathHeuristic@nPathPlanner@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PP_Noisy_vftable=??_7cNoisyDistancePathHeuristic@nPathPlanner@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PP_TSPathFilter_vftable=??_7cTSPathFilter@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PP_TSPortalPointFilter_vftable=??_7cTSPortalPointFilter@@6B@")
extern "C" const void *const ts2_PP_Distance_vftable[];
extern "C" const void *const ts2_PP_Noisy_vftable[];
extern "C" const void *const ts2_PP_TSPathFilter_vftable[];
extern "C" const void *const ts2_PP_TSPortalPointFilter_vftable[];

namespace {

const vtpair::Entry kPathPlannerFilterPairs[] = {
    {"nPathPlanner::cDistancePathHeuristic", 0xda74d4,
     [] { return static_cast<const void *>(ts2_PP_Distance_vftable); }},
    {"nPathPlanner::cNoisyDistancePathHeuristic", 0xda74dc,
     [] { return static_cast<const void *>(ts2_PP_Noisy_vftable); }},
    {"cTSPathFilter", 0xdc879c, [] { return static_cast<const void *>(ts2_PP_TSPathFilter_vftable); }},
    {"cTSPortalPointFilter", 0xdc87b0, [] { return static_cast<const void *>(ts2_PP_TSPortalPointFilter_vftable); }},
};
REGISTER_VT_PAIRS(kPathPlannerFilterPairs);

uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

using EstimateFn = float(__thiscall *)(void *, float, float, float, float, const float *);

} // namespace

DIFF_TEST(PathPlanner_DistancePathHeuristic_Estimate, 0x20d380)
{
    const auto orig = ctx.Original<EstimateFn>(0x20d380);
    const auto hook = reinterpret_cast<EstimateFn>(&nPathPlanner::cPathHeuristicAdapters::Distance);
    nPathPlanner::cDistancePathHeuristic heuristic;
    std::mt19937 rng(0x20d380);
    std::uniform_real_distribution<float> coord(-3000.0f, 3000.0f);
    for (int i = 0; i < 2000; ++i) {
        float goal[2] = {coord(rng), coord(rng)};
        float x = coord(rng), y = coord(rng);
        switch (i % 5) {
        case 0: x = goal[0], y = goal[1]; break;
        case 1: x = goal[0]; break;
        case 2: y = goal[1]; break;
        default: break;
        }
        if (i % 7 == 0) x *= 1.0e5f;
        const float level = coord(rng), cost = coord(rng);
        const float a = orig(&heuristic, x, y, level, cost, goal);
        const float b = heuristic.Estimate(x, y, level, cost, goal);
        const float h = hook(&heuristic, x, y, level, cost, goal);
        ++ctx.cases;
        if (Bits(a) != Bits(b) || Bits(a) != Bits(h))
            ctx.Fail("case %d (%g, %g) to (%g, %g): original %.9g, ours %.9g, hook entry %.9g", i, x, y, goal[0],
                     goal[1], a, b, h);
    }
}

// The noisy heuristic: the distance itself under 3, then noise drawn from the object's own generator (uniform in
// [0, min(cost / 10, 3)]), faded in between 3 and 6. Each side runs its own copy of one generator state; the states are
// compared after every call (a draw too many or too few shows).
DIFF_TEST(PathPlanner_NoisyDistancePathHeuristic_Estimate, 0x20d3f0)
{
    using nPathPlanner::cNoisyDistancePathHeuristic;
    const auto orig = ctx.Original<EstimateFn>(0x20d3f0);
    const auto hook = reinterpret_cast<EstimateFn>(&nPathPlanner::cPathHeuristicAdapters::NoisyDistance);
    std::mt19937 rng(0x20d3f0);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (int round = 0; round < 20; ++round) {
        cNoisyDistancePathHeuristic ours, theirs;
        std::memcpy(static_cast<void *>(&theirs), &ours, sizeof(ours)); // the same generator state
        for (int i = 0; i < 200; ++i) {
            float goal[2] = {unit(rng) * 100.0f, unit(rng) * 100.0f};
            // distances mostly under 8 (the three bands), some far; costs from 0 to past 30 (the noise's cap)
            const float reach = i % 10 == 0 ? 500.0f : 8.0f;
            const float angle = unit(rng) * 6.2831853f;
            float dist = unit(rng) * reach;
            float x = goal[0] + dist * std::cos(angle), y = goal[1] + dist * std::sin(angle);
            if (i % 7 == 3) { // exactly on a band's edge: 3 (noise starts) or 6 (fully faded in), on whole coordinates
                goal[0] = float(rng() % 100);
                goal[1] = float(rng() % 100);
                dist = i % 2 ? 3.0f : 6.0f;
                x = goal[0] + dist;
                y = goal[1];
            }
            const float cost = i % 13 == 0 ? 0.0f : (i % 17 == 0 ? -unit(rng) * 5.0f : unit(rng) * 45.0f);
            const float level = unit(rng);
            const float a = orig(&theirs, x, y, level, cost, goal);
            const float b = i % 2 ? ours.Estimate(x, y, level, cost, goal) : hook(&ours, x, y, level, cost, goal);
            ++ctx.cases;
            if (Bits(a) != Bits(b)) {
                ctx.Fail("round %d case %d (distance %g, cost %g): original %.9g, ours %.9g", round, i, dist, cost, a, b);
                break;
            }
            if (std::memcmp(reinterpret_cast<const uint8_t *>(&theirs) + 4, reinterpret_cast<const uint8_t *>(&ours) + 4,
                            sizeof(ours) - 4) != 0) {
                ctx.Fail("round %d case %d (distance %g, cost %g): generator states differ", round, i, dist, cost);
                break;
            }
        }
    }
}

namespace {

// The fakes SetObject runs against, and what they answer this case.
Fake gTable, gObject, gPerson;
struct Answers {
    bool found = false;
    bool qiWrites = false;
    uint32_t qiResult = 0;
    uint32_t isHuman = 0;
    uint32_t attribute = 0;
} gAnswers;

uint32_t FindObject(Fake *, const uint32_t *) { return gAnswers.found ? P(&gObject) : 0; }

uint32_t QueryPerson(Fake *, const uint32_t *args)
{
    if (gAnswers.qiWrites) *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = P(&gPerson);
    return gAnswers.qiResult;
}

uint32_t IsHuman(Fake *, const uint32_t *) { return gAnswers.isHuman; }
uint32_t Attribute(Fake *, const uint32_t *) { return gAnswers.attribute; }

struct FilterWorld {
    worldfx::Scope scope;
    worldfx::Catalog cat;
    FilterWorld()
    {
        gTable.Reset(900);
        gObject.Reset(901);
        gPerson.Reset(902);
        cat.Rebuild();
        cat.Plug(scope);
        cat.App().Set(26, 0, P(&gTable));
        gTable.Set(29, 1, 0, &FindObject);
        gObject.Set(0, 2, 0, &QueryPerson);
        gObject.Set(13, 1, 0, &Attribute);
        gPerson.Set(38, 0, 0, &IsHuman);
        gPerson.Set(2, 0, 0);
        gLog.reserve(512);
    }
};

void DrawAnswers(std::mt19937 &rng, int c)
{
    gAnswers.found = c % 5 != 0;
    gAnswers.qiWrites = c % 4 != 1;
    // the result's low byte is the bool; the bytes above are drawn (the image tests al: 0x4578bc)
    gAnswers.qiResult = (rng() & 0xffffff00u) | (gAnswers.qiWrites && c % 3 != 0 ? 1u : 0u);
    gAnswers.isHuman = (rng() & 0xffffff00u) | (c % 2 ? 1u : 0u);
    gAnswers.attribute = rng(); // the image keeps the low word (0x4578dc movzx)
}

// An object id: small and negative ones too (the image sign-extends it, 0x457886 movsx).
int16_t DrawId(std::mt19937 &rng) { return int16_t(rng()); }

} // namespace

DIFF_TEST(PathPlanner_TSPathFilter_SetObject, 0x457840)
{
    using SetFn = void(__thiscall *)(void *, const int16_t *);
    const auto orig = ctx.Original<SetFn>(0x457840);
    const auto hook = reinterpret_cast<SetFn>(&cTSPathFilterAdapters::SetObject);
    FilterWorld world;
    std::mt19937 rng(0x457840);
    for (int c = 0; c < 600; ++c) {
        DrawAnswers(rng, c);
        cTSPathFilter a, b;
        a.mObjectId = b.mObjectId = int16_t(rng());
        a.mSnaps = b.mSnaps = rng() & 1;
        a.mTurnsFreely = b.mTurnsFreely = rng() & 1;
        a.mFacing = b.mFacing = float(int32_t(rng())) * 1.0e-9f;
        const int16_t id = DrawId(rng);
        const int16_t *const arg = c % 11 == 0 ? nullptr : &id;
        gLog.clear();
        orig(&a, arg);
        const std::vector<uint32_t> logA = gLog;
        gLog.clear();
        if (c % 2) b.SetObject(arg);
        else hook(&b, arg);
        ++ctx.cases;
        if (gLog != logA)
            ctx.Fail("case %d (id %d%s): the fakes' calls differ (%zu log words, ours %zu)", c, id,
                     arg ? "" : ", null", logA.size(), gLog.size());
        if (std::memcmp(reinterpret_cast<uint8_t *>(&a) + 4, reinterpret_cast<uint8_t *>(&b) + 4, 8) != 0)
            ctx.Fail("case %d (id %d): original {%d, %u, %u, %08x}, ours {%d, %u, %u, %08x}", c, id, a.mObjectId,
                     a.mSnaps, a.mTurnsFreely, Bits(a.mFacing), b.mObjectId, b.mSnaps, b.mTurnsFreely,
                     Bits(b.mFacing));
    }
}

DIFF_TEST(PathPlanner_TSPortalPointFilter_SetObject, 0x457940)
{
    using SetFn = void(__thiscall *)(void *, const int16_t *);
    const auto orig = ctx.Original<SetFn>(0x457940);
    const auto hook = reinterpret_cast<SetFn>(&cTSPathFilterAdapters::PortalSetObject);
    FilterWorld world;
    std::mt19937 rng(0x457940);
    std::uniform_real_distribution<float> offset(-2.0f, 2.0f);
    for (int c = 0; c < 400; ++c) {
        DrawAnswers(rng, c);
        gObject.SetFloat(46, 0, c % 7 == 0 ? 0.0f : offset(rng));
        cTSPortalPointFilter a, b;
        a.mObjectId = b.mObjectId = int16_t(rng());
        a.mUnidentified06[0] = b.mUnidentified06[0] = uint8_t(rng());
        a.mUnidentified06[1] = b.mUnidentified06[1] = uint8_t(rng());
        a.mOffset = b.mOffset = offset(rng);
        const int16_t id = DrawId(rng);
        const int16_t *const arg = c % 11 == 0 ? nullptr : &id;
        gLog.clear();
        orig(&a, arg);
        const std::vector<uint32_t> logA = gLog;
        gLog.clear();
        if (c % 2) b.SetObject(arg);
        else hook(&b, arg);
        ++ctx.cases;
        if (gLog != logA)
            ctx.Fail("case %d (id %d): the fakes' calls differ (%zu log words, ours %zu)", c, id, logA.size(),
                     gLog.size());
        if (std::memcmp(reinterpret_cast<uint8_t *>(&a) + 4, reinterpret_cast<uint8_t *>(&b) + 4, 8) != 0)
            ctx.Fail("case %d (id %d): original {%d, %08x}, ours {%d, %08x}", c, id, a.mObjectId, Bits(a.mOffset),
                     b.mObjectId, Bits(b.mOffset));
    }
}

// Clearance and IsRestricted: constants of the filter and its +7 flag.
DIFF_TEST(PathPlanner_TSPathFilter_Clearance, 0x4564e0)
{
    using ClearanceFn = float(__thiscall *)(void *);
    using RestrictedFn = uint32_t(__thiscall *)(void *);
    const auto origClearance = ctx.Original<ClearanceFn>(0x4564e0);
    const auto origRestricted = ctx.Original<RestrictedFn>(0x4582f0);
    const auto hookClearance = reinterpret_cast<ClearanceFn>(&cTSPathFilterAdapters::Clearance);
    const auto hookRestricted = reinterpret_cast<RestrictedFn>(&cTSPathFilterAdapters::IsRestricted);
    cTSPathFilter filter;
    for (int turns = 0; turns < 2; ++turns) {
        filter.mTurnsFreely = turns != 0;
        nPathPlanner::cPathFilter &face = filter;
        ++ctx.cases;
        const float ca = origClearance(&filter), cb = face.Clearance(), ch = hookClearance(&filter);
        if (Bits(ca) != Bits(cb) || Bits(ca) != Bits(ch)) ctx.Fail("Clearance: original %.9g, ours %.9g / %.9g", ca, cb, ch);
        const uint8_t ra = uint8_t(origRestricted(&filter)), rb = face.IsRestricted(),
                      rh = uint8_t(hookRestricted(&filter));
        if (ra != rb || ra != rh) ctx.Fail("IsRestricted (turns freely %d): original %u, ours %u / %u", turns, ra, rb, rh);
    }
}

// SnapAngle: unsnapped angles kept; mode != 0 rounded to eighth-turns; mode 0 walked towards the facing's nearest
// eighth-turn within 40 degrees. Angles across several turns either way, facings from the notches and drawn.
DIFF_TEST(PathPlanner_TSPathFilter_SnapAngle, 0x457560)
{
    using SnapFn = float(__thiscall *)(void *, float, int32_t);
    const auto orig = ctx.Original<SnapFn>(0x457560);
    const auto hook = reinterpret_cast<SnapFn>(&cTSPathFilterAdapters::SnapAngle);
    std::mt19937 rng(0x457560);
    std::uniform_real_distribution<float> wide(-100.0f, 100.0f), turn(-3.2f, 3.2f);
    for (int c = 0; c < 20000; ++c) {
        cTSPathFilter filter;
        filter.mSnaps = c % 9 != 0;
        filter.mFacing = c % 3 == 0 ? float(int32_t(rng() % 8) - 4) * 0.785398163f : turn(rng);
        float angle = c % 4 == 0 ? wide(rng)
                      : c % 4 == 1 ? filter.mFacing + float(int32_t(rng() % 17) - 8) * 0.34906585f // 20 degrees
                                   : turn(rng);
        int32_t mode = c % 5 == 0 ? int32_t(rng()) : int32_t(c % 2);
        if (c % 50 == 7) { // the comparisons' edges exactly (facing 0): +-pi and +-40 degrees
            static constexpr float kEdges[] = {3.14159265f, -3.14159265f, 0.6981317f, -0.6981317f};
            filter.mSnaps = true;
            filter.mFacing = 0.0f;
            angle = kEdges[c / 50 % 4];
            mode = 0;
        }
        const float a = orig(&filter, angle, mode);
        const float b = c % 2 ? static_cast<nPathPlanner::cPathFilter &>(filter).SnapAngle(angle, mode)
                              : hook(&filter, angle, mode);
        ++ctx.cases;
        if (Bits(a) != Bits(b))
            ctx.Fail("case %d (angle %.9g, facing %.9g, mode %d, snaps %d): original %.9g, ours %.9g", c, angle,
                     filter.mFacing, mode, filter.mSnaps, a, b);
    }
}

// AdjustPoint: the point moved back along the approach angle by the object's offset, unless the offset is 0, the angle
// is the "none" marker -999 or the portal side's second word has bit 0x200.
DIFF_TEST(PathPlanner_TSPortalPointFilter_AdjustPoint, 0x4574d0)
{
    using AdjustFn = void(__thiscall *)(void *, float *, float *, float, const void *);
    const auto orig = ctx.Original<AdjustFn>(0x4574d0);
    const auto hook = reinterpret_cast<AdjustFn>(&cTSPathFilterAdapters::AdjustPoint);
    std::mt19937 rng(0x4574d0);
    std::uniform_real_distribution<float> coord(-300.0f, 300.0f), angles(-10.0f, 10.0f), offset(-2.0f, 2.0f);
    for (int c = 0; c < 5000; ++c) {
        const uint32_t flags = c % 6 == 0 ? (rng() | 0x200u) : (rng() & ~0x200u);
        const nPathPlanner::cPortalSideWords words{uint32_t(rng()), flags}; // a portal side's words
        cTSPortalPointFilter filter;
        filter.mOffset = c % 7 == 0 ? (c % 14 == 0 ? -0.0f : 0.0f) : offset(rng);
        const float angle = c % 8 == 0 ? -999.0f : angles(rng);
        float xa = coord(rng), ya = coord(rng), xb = xa, yb = ya;
        orig(&filter, &xa, &ya, angle, &words);
        if (c % 2) static_cast<nPathPlanner::cPortalPointFilter &>(filter).AdjustPoint(&xb, &yb, angle, &words);
        else hook(&filter, &xb, &yb, angle, &words);
        ++ctx.cases;
        if (Bits(xa) != Bits(xb) || Bits(ya) != Bits(yb))
            ctx.Fail("case %d (angle %.9g, offset %.9g, flags %08x): original (%.9g, %.9g), ours (%.9g, %.9g)", c, angle,
                     filter.mOffset, flags, xa, ya, xb, yb);
    }
}
