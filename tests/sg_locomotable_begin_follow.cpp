// Differential test of nTSSG::cLocomotable's BeginFollow (cILocomotable face slot 0, 0x27f720; lane 261127r;
// src/sg/LocomotableBeginFollow.h) on tests/sg_locomotable_follow_fx.h (the stepfx world), widened here (bffx) with the
// slots the body calls: the primary's 45 Advance, 46 IsWalking, 51 TurnNotches, 68 FollowAnimationTick and 69
// MakeStepEvents; the person face's GetPersonData; the loco handler's 0 SetLocoSet, 4 EntryAt and 7 EntryCount and its
// loco sets (7 FindNext, 12 WeightedTime, 17 AnyMoving); the new paths (cIPath: 0 AddWayPoint, 2 RemoveWayPoint, 5
// SetStrategy, 6 Prepare, 16 WayPointCount, 23 GetStrategy) and cubic strategies the framework object hands out; the
// world database the service object (0x10c9378) answers; route A's count (slot 3); the owner's category.
//
// Stood in on both sides: cLocomotableWalkStyleBodies::RoutePointPosition (0x287520, verified; answering drawn points,
// levels, kinds and shorts per index), SurfaceHeightAt (0x7e4c00, a drawn sequence) and GZCOM
// (0x1ae18d). RotateByQuaternion and the world database getter run on both sides (ours on ours, the image's inline).
//
// Test limits (demands beyond what the game ensures are not made): the queue and the loco handler are always written
// (the original uses both unchecked: find and handler modes 0 and 2 only); the framework always writes a path for the
// path class (the original adds to it unchecked); TurnNotches always writes its notch count; the route's point count is
// at most 8 (lastB at least baseB - 1). uint16 / int16 arguments are compared by their low 16 bits (the original stores
// that much), bool arguments by their low byte.
#include "sg_locomotable_follow_fx.h"

#include "code_patch.h"
#include "rz/StaticGetters.h"
#include "sg/LocomotableBeginFollow.h"
#include "sg/LocomotableWalkStyle.h"
#include "world/WorldHeights.h"

#include <cmath>
#include <limits>

namespace bffx {

using animfx::NoneSlots;
using animfx::VbObj;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using locofx::gw;
using stepfx::gf;

#define BFFX_IFACE(var, name, n, slots)                                                                                 \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// cLocomotable's primary table as BeginFollow calls it (sg/cILocomotable.h's cLocomotableOwnVirtuals): 45 Advance(walk,
// command, text, step), 46 IsWalking(walk), 51 TurnNotches(heading, offset, int *notches) (a float), 68
// FollowAnimationTick(bool), 69 MakeStepEvents.
BFFX_IFACE(kPrimary, "cLocomotable", 70, ([] {
               auto r = NoneSlots<70>();
               r[45] = {4, Ret::Int, true, "Advance", "ausu"};
               r[46] = {1, Ret::Int, true, "IsWalking", "a"};
               r[51] = {3, Ret::Float, true, "TurnNotches", "fF3a"};
               r[68] = {1, Ret::Int, true, "FollowAnimationTick", "b"};
               r[69] = {0, Ret::Int, true, "MakeStepEvents", ""};
               return r;
           }()));
// The person face (cITSPerson, released through its own slot 2): 10 GetPersonData(field, flag) (a uint16 in ax).
BFFX_IFACE(kPerson, "cITSPerson", 50, ([] {
               auto r = NoneSlots<50>();
               r[1] = {0, Ret::Int, true, "AddRef", ""};
               r[2] = {0, Ret::Int, true, "Release", ""};
               r[10] = {2, Ret::Int, true, "GetPersonData", "uu"};
               return r;
           }()));
// cIChoreoHandlerLoco (sg/cChoreoHandlerLoco.h): 0 SetLocoSet(set), 4 EntryAt(index), 7 EntryCount.
BFFX_IFACE(kHandler, "cIChoreoHandlerLoco", 8, ([] {
               auto r = NoneSlots<8>();
               r[0] = {1, Ret::Int, true, "SetLocoSet", "a"};
               r[4] = {1, Ret::Int, true, "EntryAt", "u"};
               r[7] = {0, Ret::Int, true, "EntryCount", ""};
               return r;
           }()));
// cILocoSet (sg/cLocoSet.h): 7 FindNext(kind, after), 12 WeightedTime(20 weights) (a float), 17 AnyMoving.
BFFX_IFACE(kSet, "cILocoSet", 18, ([] {
               auto r = NoneSlots<18>();
               r[7] = {2, Ret::Int, true, "FindNext", "uu"};
               r[12] = {1, Ret::Float, true, "WeightedTime", "F20"};
               r[17] = {0, Ret::Int, true, "AnyMoving", ""};
               return r;
           }()));
// cIPath (ifaces/cIPath.h; the new paths): 0 AddWayPoint(position, kind, route index), 2 RemoveWayPoint(index), 5
// SetStrategy, 6 Prepare, 16 WayPointCount, 23 GetStrategy.
BFFX_IFACE(kPath, "cIPath", 24, ([] {
               auto r = NoneSlots<24>();
               r[0] = {3, Ret::Int, true, "AddWayPoint", "F3uu"};
               r[2] = {1, Ret::Int, true, "RemoveWayPoint", "u"};
               r[5] = {1, Ret::Int, true, "SetStrategy", "a"};
               r[6] = {0, Ret::Int, true, "Prepare", ""};
               r[16] = {0, Ret::Int, true, "WayPointCount", ""};
               r[23] = {0, Ret::Int, true, "GetStrategy", ""};
               return r;
           }()));
// Route A (a point list; the class is not established): 3 Count. Its points are the RoutePointPosition stand-in's.
BFFX_IFACE(kRoute, "RoutePoints", 5, ([] {
               auto r = NoneSlots<5>();
               r[3] = {0, Ret::Int, true, "Count", ""};
               return r;
           }()));
#undef BFFX_IFACE

constexpr uint32_t kObjectsTag = 0x7e500000, kRouteTag = 0x7e510000;
constexpr uint32_t kPathClass = 0x1c1d06ad, kCubicClass = 0xbc27c513;
constexpr uint32_t kServiceCell = 0x10c9378, kWorldDBId = 0x4a037ee3;
constexpr unsigned kPaths = 4, kStrategies = 3, kSets = 2, kPoints = 8, kSequence = 8;

struct Objects {
    VbObj paths[kPaths];           // the paths the framework hands out (own kPath, word 1 counted)
    VbObj strategies[kStrategies]; // the cubic strategies (word 1 counted)
};
struct World {
    Objects objs;
    uint8_t routeB[16]; // route B (only its address is passed on)
    Fake path[kPaths], pathBase[kPaths], strategyBase[kStrategies], set[kSets], routeA, service, db;
    unsigned paths, strategies;  // handed out so far
    unsigned cubicMode;          // the cubic strategy: 0 true and written, 1 nothing, 2 false and written
    unsigned dbMode;             // the world database: likewise
    uint32_t entries[4];         // EntryAt per index: 0 null, else set k - 1
    uint32_t person[6];          // GetPersonData's answers for 0x70-0x75
    float pos[kPoints][3];       // the route points' positions
    uint32_t level[kPoints], kind[kPoints], shorts[kPoints];
    float height[kSequence];     // SurfaceHeightAt's answers in call order
    unsigned heightCalls;
    int32_t notches[2];          // TurnNotches' counts and answers in call order
    float turn[2];
    unsigned turnCalls;
};
inline World gb;

// ---- handlers ----
inline uint32_t PersonData(Fake &, const uint32_t *a)
{
    const uint32_t field = a[0] - 0x70;
    return field < 6 ? gb.person[field] : 0xbeef0000u | (a[0] & 0xff);
}
inline uint32_t EntryAt(Fake &, const uint32_t *a)
{
    const uint32_t e = a[0] < 4 ? gb.entries[a[0]] : 0;
    return e ? P(&gb.set[(e - 1) % kSets]) : 0;
}
inline uint32_t TurnNotches(Fake &, const uint32_t *a)
{
    const unsigned call = gb.turnCalls++ % 2;
    *reinterpret_cast<int32_t *>(uintptr_t(a[2])) = gb.notches[call];
    return std::bit_cast<uint32_t>(gb.turn[call]);
}
inline uint32_t AddWayPoint(Fake &self, const uint32_t *) { return ++self.value[0], 0; }
inline uint32_t RemoveWayPoint(Fake &self, const uint32_t *) { return --self.value[0], 0; }
inline uint32_t SetStrategy(Fake &self, const uint32_t *a) { return self.value[1] = a[0], 0; }
inline uint32_t WayPointCount(Fake &self, const uint32_t *) { return self.value[0]; }
inline uint32_t GetStrategy(Fake &self, const uint32_t *) { return self.value[1]; }
// cIGZCOM::GetClassObject(class, iid, out): a new path (counted) for the path class, a cubic strategy per cubicMode,
// else the base world's classes.
inline uint32_t GetClassObject(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (a[0] == kPathClass) {
        const unsigned i = gb.paths++ % kPaths;
        ++gb.pathBase[i].refs;
        *out = &gb.objs.paths[i];
        return 1;
    }
    if (a[0] == kCubicClass) {
        if (gb.cubicMode == 1) return 0;
        const unsigned i = gb.strategies++ % kStrategies;
        ++gb.strategyBase[i].refs;
        *out = &gb.objs.strategies[i];
        return gb.cubicMode == 0 ? 1 : 0x100;
    }
    return locofx::GetClassObject(self, a);
}
// The service object's slot 5 (id, iid, out): the world database (counted) per dbMode.
inline uint32_t Service(Fake &, const uint32_t *a)
{
    if (a[0] != kWorldDBId || gb.dbMode == 1) return 0;
    ++gb.db.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gb.db;
    return gb.dbMode == 0 ? 1 : 0x100;
}

// ---- stand-ins (both sides) ----
inline float *__cdecl StandRoute(float *out, uint32_t index, void *routeA, void *routeB, int32_t baseB,
                                 int32_t *outLevel, uint32_t *outWord40, int32_t *outShort)
{
    drawfx::Note("route point", {index, drawfx::Ptr(routeA), drawfx::Ptr(routeB), uint32_t(baseB), uint32_t(*outLevel)});
    const unsigned i = index % kPoints;
    std::memcpy(out, gb.pos[i], sizeof gb.pos[i]);
    *outLevel = int32_t(gb.level[i]);
    *outWord40 = gb.kind[i];
    *outShort = int32_t(gb.shorts[i]);
    return out;
}
inline float __cdecl StandHeight(const float *point)
{
    uint32_t words[3];
    std::memcpy(words, point, sizeof words);
    drawfx::Note("surface height", {words[0], words[1], words[2]});
    return gb.height[gb.heightCalls++ % kSequence];
}

inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    stepfx::Build(seed, cells);
    using animfx::InitVb;
    gw.primary.Reset<kPrimary>(400);
    gw.primary.Embed(gw.block);
    gw.primary.On(51, &TurnNotches);
    gf.person.Reset<kPerson>(601);
    gf.person.On(10, &PersonData);
    gw.handler.Reset<kHandler>(454);
    gw.handler.On(4, &EntryAt);
    InitVb(gw.objs.handler, &gw.handler, &gw.handlerBase, &gf.handlerFace);
    gw.com.On(3, &GetClassObject);

    for (unsigned i = 0; i < kPaths; ++i) {
        gb.path[i].Reset<kPath>(700 + i);
        gb.path[i].On(0, &AddWayPoint);
        gb.path[i].On(2, &RemoveWayPoint);
        gb.path[i].On(5, &SetStrategy);
        gb.path[i].On(16, &WayPointCount);
        gb.path[i].On(23, &GetStrategy);
        gb.pathBase[i].Reset<animfx::kUnknown>(710 + i);
    }
    for (unsigned i = 0; i < kStrategies; ++i) gb.strategyBase[i].Reset<animfx::kUnknown>(720 + i);
    for (unsigned i = 0; i < kSets; ++i) gb.set[i].Reset<kSet>(730 + i);
    gb.routeA.Reset<kRoute>(740);
    gb.service.Reset<animfx::kFramework>(741);
    gb.service.On(5, &Service);
    gb.db.Reset<animfx::kUnknown>(742);

    std::memset(&gb.objs, 0, sizeof gb.objs);
    for (unsigned i = 0; i < kPaths; ++i) InitVb(gb.objs.paths[i], &gb.path[i], &gb.pathBase[i], nullptr);
    for (unsigned i = 0; i < kStrategies; ++i) InitVb(gb.objs.strategies[i], nullptr, &gb.strategyBase[i], nullptr);
    drawfx::AddRange(&gb.objs, sizeof gb.objs, kObjectsTag);
    std::memset(gb.routeB, 0, sizeof gb.routeB);
    drawfx::AddRange(gb.routeB, sizeof gb.routeB, kRouteTag);

    gb.paths = gb.strategies = gb.heightCalls = gb.turnCalls = 0;
    gb.cubicMode = gb.dbMode = 0;
    std::memset(gb.entries, 0, sizeof gb.entries);
    std::memset(gb.person, 0, sizeof gb.person);
    std::memset(gb.pos, 0, sizeof gb.pos);
    std::memset(gb.level, 0, sizeof gb.level);
    std::memset(gb.kind, 0, sizeof gb.kind);
    std::memset(gb.shorts, 0, sizeof gb.shorts);
    std::memset(gb.height, 0, sizeof gb.height);
    std::memset(gb.notches, 0, sizeof gb.notches);
    std::memset(gb.turn, 0, sizeof gb.turn);
    // The service object: present for most seeds, absent (nothing asked) for some.
    cells.Set(kServiceCell, seed % 7 == 3 ? nullptr : static_cast<const void *>(&gb.service));
}

} // namespace bffx

namespace {

using bffx::gb;
using drawfx::Fake;
using drawfx::P;
using locofx::gw;
using stepfx::gf;
using B = nTSSG::cLocomotableBeginFollowBodies;

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kNotch = 0.7853982f;

template <class T, size_t N> T Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }

const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 2};
const float kSigned[] = {0.0f, -0.0f, 1.0f, -1.0f, 1e-30f, -1e-30f};

float Draw(std::mt19937 &rng, float scale, const float *odd, size_t oddCount)
{
    if (rng() % 4) return float(int(rng() % 2001) - 1000) / 1000.0f * scale;
    return odd[rng() % oddCount];
}
template <size_t N> float Draw(std::mt19937 &rng, float scale, const float (&odd)[N]) { return Draw(rng, scale, odd, N); }
uint32_t Word(float f) { return std::bit_cast<uint32_t>(f); }
// A 16-bit value with a drawn high half (the callee's answer or the argument word's garbage).
uint32_t Half(std::mt19937 &rng, int32_t v) { return (rng() % 2 ? rng() << 16 : 0u) | (uint32_t(v) & 0xffff); }

// The route: points 0-7 from a start, each step drawn from exact lengths (so the legs' sums meet 0.25, 0.5 and 0.75
// exactly) times a scale, or all at the start; levels mostly the owner's, kinds 3 (a node) or others.
void DrawRoute(std::mt19937 &rng, int32_t level)
{
    static const float kSteps[] = {0.0f, 0.25f, -0.25f, 0.5f, 0.125f, 0.0625f, -0.5f, 0.75f, 0.1f};
    static const float kScales[] = {1.0f, 1.0f, 1.0f, 0.5f, 2.0f, 0.1f, 4.0f, 10.0f};
    static const uint32_t kKinds[] = {3, 3, 0, 1, 0x103};
    const unsigned mode = rng() % 8;
    const float scale = Pick(rng, kScales);
    float at[3] = {Draw(rng, 20.0f, kSigned), Draw(rng, 20.0f, kSigned), Draw(rng, 3.0f, kSigned)};
    for (unsigned i = 0; i < bffx::kPoints; ++i) {
        std::memcpy(gb.pos[i], at, sizeof at);
        gb.level[i] = rng() % 6 ? uint32_t(level) : rng() % 2 ? uint32_t(level + 1) : rng();
        gb.kind[i] = Pick(rng, kKinds);
        gb.shorts[i] = rng();
        if (mode == 0) continue; // every point at the start
        const unsigned axes = rng() % 3;
        if (axes != 1) at[0] += Pick(rng, kSteps) * scale;
        if (axes != 0) at[1] += Pick(rng, kSteps) * scale;
        if (rng() % 3 == 0) at[2] += Pick(rng, kSteps);
        if (mode == 1 && rng() % 2) std::memcpy(at, gb.pos[0], sizeof at); // back to the start
    }
}

DIFF_TEST(SG_LocomotableBeginFollow, 0x27f720)
{
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                  uint32_t, uint32_t);
    using Ours = void(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                    uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                    uint32_t, uint32_t, uint32_t, uint32_t);
    shape::StandIn route{0x287520, &nTSSG::cLocomotableWalkStyleBodies::RoutePointPosition, &bffx::StandRoute};
    shape::StandIn height{0x7e4c00, &worldheights::SurfaceHeightAt, &bffx::StandHeight};
    shape::StandIn framework{0x1ae18d, &GZCOM, &locofx::StandFramework};
    sgfx::CheckSides(ctx, "BeginFollow", 1500, &bffx::Build, [&](bool original, std::mt19937 &rng) {
        // Headings around a notch's half (floor's equality case), facings around the turn and quarter-turn limits.
        static const float kHeadings[] = {0.0f, kNotch * 0.5f, std::nextafter(kNotch * 0.5f, 0.0f),
                                          std::nextafter(kNotch * 0.5f, 1.0f), -kNotch * 0.5f, kNotch, 3.0f, -3.0f,
                                          kNaN};
        static const float kFacings[] = {0.0f,   0.01f, -0.01f, 0.0099f, 0.0101f, 1e-7f, -1e-7f, kNotch,
                                         kNotch + 0.01f, 1.5707964f, -1.5707964f, 3.0f, -3.0f, 3.1415927f};
        static const float kDelays[] = {-1.0f, -0.0f, 0.0f, 1e-30f, -1e-30f, 1.0f, 250.0f, kNaN};
        static const float kTurns[] = {0.0f, -0.0f, 0.3f, -0.3f, 1e-30f, 1.0f, 0.9f, 0.05f, 2.0f};
        static const int32_t kShares[] = {-50, 0, 30, 50, 100, 150, 99, 1};
        static const int32_t kStyles[] = {1, 2, 19, 20, -1, 5, 0, 7};
        static const int32_t kLevels[] = {0, 1, 2, -1, 3};
        static const uint32_t kCounts[] = {0, 1, 2, 3, 0xffffffffu};
        static const uint32_t kFinds[] = {0xffffffffu, 0, 3, 0xffffffffu};

        locofx::DrawRecord(locofx::kLive, rng);
        locofx::DrawRecord(locofx::kSaved, rng);
        gw.primary.Returns(46, Pick(rng, kBools));
        gf.personMode = rng() % 6 ? 0 : 1 + rng() % 2;
        gw.findMode = rng() % 4 ? 0 : 2;
        gw.handlerMode = rng() % 4 ? 0 : 2;
        gw.handler.Returns(7, Pick(rng, kCounts));
        for (uint32_t &e : gb.entries) e = rng() % 4 ? 1 + rng() % 2 : 0;
        for (Fake &s : gb.set) {
            s.Returns(7, Pick(rng, kFinds));
            s.ReturnsFloat(12, Draw(rng, 3.0f, kSigned));
            s.Returns(17, Pick(rng, kBools));
        }
        gb.person[5] = Half(rng, Pick(rng, kShares));
        gb.person[0] = Half(rng, Pick(rng, kShares));
        gb.person[1] = Half(rng, Pick(rng, kShares));
        gb.person[2] = Half(rng, Pick(rng, kStyles));
        gb.person[3] = Half(rng, Pick(rng, kShares));
        gb.person[4] = Half(rng, Pick(rng, kStyles));
        const int32_t level = Pick(rng, kLevels);
        gw.owner.Returns(36, Half(rng, level));
        for (float &t : endfx::ge.transform) t = Draw(rng, 20.0f, kSigned);
        gb.cubicMode = rng() % 4 ? 0 : 1 + rng() % 2;
        gb.dbMode = rng() % 4 ? 0 : 1 + rng() % 2;
        DrawRoute(rng, level);
        for (float &h : gb.height) h = Draw(rng, 3.0f, kSigned);
        for (unsigned i = 0; i < 2; ++i) {
            gb.notches[i] = rng() % 4 ? int32_t(rng() % 9) - 4 : int32_t(rng());
            gb.turn[i] = rng() % 3 ? Pick(rng, kTurns) : Draw(rng, 2.0f, kSigned);
        }
        if (rng() % 8 == 0) gb.notches[0] = int32_t(rng() % 9) - 4; // keep the big counts rare

        // The route: A with 0-4 points (or none), B with 0-4 from baseB (or none).
        uint32_t countA = rng() % 5, countB = rng() % 5;
        void *routeA = rng() % 4 ? static_cast<void *>(&gb.routeA) : nullptr;
        void *routeB = rng() % 3 ? static_cast<void *>(gb.routeB) : nullptr;
        uint32_t facing = Word(rng() % 2 ? Pick(rng, kFacings) : Draw(rng, 3.2f, kSigned));
        uint32_t heading = Word(rng() % 2 ? Pick(rng, kHeadings) : Draw(rng, 4.0f, kSigned));
        // Planted: a two-point quick walk along an axis (directions 0, +-pi/2 and pi exactly, legs 0.25 or less) with
        // facings and headings that meet the quarter-turn limit (|fromFacing| = float pi/2) and the no-turn limit
        // (|turn| = 0.01) exactly and one step either side.
        if (rng() % 4 == 0) {
            static const float kAxis[] = {0.25f, -0.25f, 0.125f, -0.125f};
            static const float kQuickFacings[] = {0.0f, -0.0f, 1e-7f, -1e-7f, 0.01f, -0.01f, std::nextafter(0.01f, 0.0f),
                                                  std::nextafter(0.01f, 1.0f),-1.5707964f, 1.5707964f, std::nextafter(1.5707964f, 0.0f),
                                                  std::nextafter(1.5707964f, 2.0f), 3.1415927f};
            static const float kQuickHeadings[] = {0.0f, -2 * kNotch, 2 * kNotch, -3 * kNotch, 3 * kNotch, 4 * kNotch,
                                                   0.3f, -0.3f};
            countA = 2;
            routeA = &gb.routeA;
            routeB = nullptr;
            const float step = Pick(rng, kAxis);
            std::memcpy(gb.pos[1], gb.pos[0], sizeof gb.pos[1]);
            gb.pos[1][rng() % 2] += step;
            gb.level[0] = gb.level[1] = uint32_t(level);
            facing = Word(Pick(rng, kQuickFacings));
            heading = Word(Pick(rng, kQuickHeadings));
            // FindNext's not-found test is `!= -1`: plant -1, its neighbours -2 and 0, and a far negative.
            static const uint32_t kPlantedFinds[] = {0, 0, 0, 0xffffffffu, 0xfffffffeu, 0x80000000u, 1};
            for (Fake &s : gb.set) s.Returns(7, Pick(rng, kPlantedFinds));
        }
        gb.routeA.Returns(3, countA);
        const int32_t baseB = int32_t(rng() % 7) - 3;
        const int32_t lastB = routeB ? baseB + int32_t(countB) - 1 : int32_t(rng());

        const uint32_t pose = Half(rng, rng() % 3 ? 0 : int32_t(rng() % 4)), halfBA = Half(rng, int32_t(rng()));
        const uint32_t phaseGuid = rng(), halfC0 = Half(rng, int32_t(rng())), leadC2 = Half(rng, int32_t(rng() % 5) - 2);
        const uint32_t scale = Word(Draw(rng, 2.0f, kSigned)), delay = Word(Pick(rng, kDelays));
        const uint32_t segmentEndTick = rng(), speed = Word(Draw(rng, 3.0f, kSigned)), speed4C = Word(Draw(rng, 3.0f, kSigned));
        const uint32_t outBlend = Word(Draw(rng, 1.0f, kSigned)), valueB0 = Word(Draw(rng, 1.0f, kSigned));
        const uint32_t tail = Word(Draw(rng, 1.0f, kSigned));
        void *const face = gw.block + B::kLocomotableFace;
        if (original)
            ctx.Original<Fn>(0x27f720)(face, pose, halfBA, phaseGuid, facing, P(routeA), P(routeB), uint32_t(baseB),
                                       uint32_t(lastB), heading, scale, delay, segmentEndTick, speed, speed4C, outBlend,
                                       valueB0, tail, halfC0, leadC2);
        else
            reinterpret_cast<Ours>(&B::BeginFollow)(face, nullptr, pose, halfBA, phaseGuid, facing, P(routeA), P(routeB),
                                                    uint32_t(baseB), uint32_t(lastB), heading, scale, delay, segmentEndTick,
                                                    speed, speed4C, outBlend, valueB0, tail, halfC0, leadC2);
        for (const Fake &p : gb.path) drawfx::Note("path", {p.id, p.value[0], p.value[1] ? drawfx::Ptr(p.value[1]) : 0u});
        locofx::NoteState();
    });
}

} // namespace
