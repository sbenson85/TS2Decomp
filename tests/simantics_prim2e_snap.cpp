// Differential test for the snap worker of SimAntics opcode 0x2e, PrimXObject::SnapTo (0x5a6780), and the wall
// segment's reset WallSegment::Unset (0x350d80) (lane 261219g).
//
// The object, its person interface, the world DB, the partitions and the wall graph are recording fakes whose slots the
// worker calls; both sides run against the same fakes and the logs are compared. Stood in on both sides (shape::StandIn):
// the world DB getter 0x20e0b2, PositionBlocked 0x7e7e00, Validate 0x7e8c60, FirstWallSideObject 0x7defe0, the ground
// height 0x7dddc0 (read by the report constructors, which run for real), SnapState::Add 0x7f0720, and CanSnapIntoSlot
// 0x7e8aa0 (verified in 261219d).
#include "difftest.h"
#include "code_patch.h"

#include "simantics/PrimSpatialHelpers.h"
#include "simantics/PrimX.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "rz/StaticGetters.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

std::vector<uint32_t> gLog;
std::mt19937 gRand;

uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

// What the world answers on this run.
struct Script {
    bool personAnswers;
    uint32_t personData;   // the person data field 0x44 (bit 2 set skips the blocked test)
    bool blocked;          // PositionBlocked
    bool inside;           // IsInside
    int16_t roomHere, roomGoal;
    bool hasGraph;         // GraphForKind answers a graph
    bool crosses;          // AnyWallCrosses
    bool sideObject;       // FirstWallSideObject finds one
    bool hasSegment;       // HasWallSegment
    bool validates;        // Validate
    bool slotFits;         // the slot check
    uint32_t noise;        // junk in the unused bits of the stand-ins' answers (byte answers are masked to their low byte)
};
Script gS;

struct FakeObject {
    void **vt;
};

// --- the object (cTSObject faces by slot) ---
uint8_t gDummyPerson;
void *gPersonVt[16];
FakeObject gPerson{gPersonVt};
void *gSelfVt[232];
FakeObject gSelf{gSelfVt};
void *gWorldVt[80];
FakeObject gWorld{gWorldVt};
void *gPartVt[96];
FakeObject gParts{gPartVt};
void *gGraphVt[24];
FakeObject gGraph{gGraphVt};
FakeObject gTarget{gSelfVt};

uint32_t __fastcall SelfQuery(FakeObject *, void *, uint32_t iid, void **out)
{
    gLog.push_back(0x100u);
    gLog.push_back(iid);
    if (gS.personAnswers) *out = &gPerson;
    return (gS.personAnswers ? 1u : 0u) | gS.noise;
}
uint32_t __fastcall PersonRelease(FakeObject *, void *)
{
    gLog.push_back(0x102u);
    return 0;
}
uint32_t __fastcall PersonData(FakeObject *, void *, uint32_t field, uint32_t flag)
{
    gLog.push_back(0x10au);
    gLog.push_back(field);
    gLog.push_back(flag);
    return gS.personData | (gS.noise & 0xffff0000u);
}
void __fastcall SelfBegin(FakeObject *, void *)
{
    gLog.push_back(0xd7u);
}
void __fastcall SelfEnd(FakeObject *, void *)
{
    gLog.push_back(0xd8u);
}
void __fastcall SelfSetPosition(FakeObject *, void *, const float *p, uint32_t a, uint32_t b)
{
    gLog.insert(gLog.end(), {0xabu, Bits(p[0]), Bits(p[1]), Bits(p[2]), a, b});
}
void __fastcall SelfPutIn(FakeObject *, void *, FakeObject *target, int32_t slot, uint32_t b)
{
    gLog.insert(gLog.end(), {0xaeu, uint32_t(reinterpret_cast<uintptr_t>(target) == reinterpret_cast<uintptr_t>(&gTarget)), uint32_t(slot), b});
}
void __fastcall SelfSetFacing(FakeObject *, void *, const int32_t *f, uint32_t a)
{
    gLog.insert(gLog.end(), {0xaau, uint32_t(*f), a});
}

uint32_t __fastcall WorldInside(FakeObject *, void *, const int32_t *tile)
{
    gLog.insert(gLog.end(), {0x47u, uint32_t(tile[0]), uint32_t(tile[1]), uint32_t(tile[2])});
    return (gS.inside ? 1u : 0u) | gS.noise;
}
void *__fastcall WorldParts(FakeObject *, void *)
{
    gLog.push_back(0x27u);
    return &gParts;
}
int32_t gRoomCall;
uint32_t __fastcall PartRoom(FakeObject *, void *, const float *p, int32_t kind, uint32_t exact)
{
    gLog.insert(gLog.end(), {0x50u, Bits(p[0]), Bits(p[1]), Bits(p[2]), uint32_t(kind), exact});
    const int16_t room = (gRoomCall++ % 2 == 0) ? gS.roomHere : gS.roomGoal;
    return uint32_t(uint16_t(room)) | (gS.noise & 0xffff0000u);
}
void *__fastcall PartGraph(FakeObject *, void *, int32_t kind)
{
    gLog.insert(gLog.end(), {0x28u, uint32_t(kind)});
    return gS.hasGraph ? &gGraph : nullptr;
}
uint32_t __fastcall PartHasSegment(FakeObject *, void *, const float *s)
{
    gLog.push_back(0x2cu);
    for (int i = 0; i < 6; ++i) gLog.push_back(Bits(s[i]));
    return (gS.hasSegment ? 1u : 0u) | gS.noise;
}
uint32_t __fastcall GraphCrosses(FakeObject *, void *, const float *a, const float *b, float *seg, float *hit, float *normal)
{
    gLog.insert(gLog.end(), {0x13u, Bits(a[0]), Bits(a[1]), Bits(a[2]), Bits(b[0]), Bits(b[1]), Bits(b[2]),
                             uint32_t(hit != nullptr), uint32_t(normal != nullptr)});
    for (int i = 0; i < 6; ++i) gLog.push_back(Bits(seg[i])); // the segment as the caller prepared it
    if (gS.crosses) {
        const float written[6] = {1.5f, 2.5f, 3.0f, 4.5f, 5.5f, 6.0f};
        std::memcpy(seg, written, sizeof(written));
    }
    return (gS.crosses ? 1u : 0u) | gS.noise;
}

void *__cdecl StandGetWorldDB()
{
    gLog.push_back(0x20eu);
    return &gWorld;
}
uint8_t __cdecl StandBlocked(const float *p, float radius, bool solid, bool side)
{
    gLog.insert(gLog.end(), {0x7e7u, Bits(p[0]), Bits(p[1]), Bits(p[2]), Bits(radius), uint32_t(solid), uint32_t(side)});
    return uint8_t((gS.blocked ? 1u : 0u) | gS.noise);
}
uint8_t __cdecl StandValidate(const void *subject, const float *p, const int32_t *facing, float size, float size2,
                              uint32_t word, uint32_t state)
{
    gLog.insert(gLog.end(), {0x7e8u, uint32_t(subject == &gSelf), Bits(p[0]), Bits(p[1]), Bits(p[2]), uint32_t(*facing),
                             Bits(size), Bits(size2), word, uint32_t(state != 0)});
    return uint8_t((gS.validates ? 1u : 0u) | gS.noise);
}
void *__cdecl StandSideObject(const float *s)
{
    gLog.push_back(0x7deu);
    for (int i = 0; i < 6; ++i) gLog.push_back(Bits(s[i]));
    return gS.sideObject ? &gDummyPerson : nullptr;
}
float *__cdecl StandGround(float *out, const float *in)
{
    gLog.insert(gLog.end(), {0x7ddu, Bits(in[0]), Bits(in[1]), Bits(in[2])});
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[2] + 0.5f;
    return out;
}
void __fastcall StandAdd(void *, void *, const uint32_t *report)
{
    gLog.insert(gLog.end(), {0x7f0u, report[0], report[1], report[2], report[3], report[4], report[5]});
}
uint8_t __cdecl StandSlotCheck(void *self, void *target, int32_t slot, void *state)
{
    gLog.insert(gLog.end(), {0x7e9u, uint32_t(self == &gSelf), uint32_t(target == &gTarget), uint32_t(slot), uint32_t(state != nullptr)});
    return uint8_t((gS.slotFits ? 1u : 0u) | gS.noise);
}

void BuildFakes()
{
    gSelfVt[0] = reinterpret_cast<void *>(&SelfQuery);
    gSelfVt[170] = reinterpret_cast<void *>(&SelfSetFacing);
    gSelfVt[171] = reinterpret_cast<void *>(&SelfSetPosition);
    gSelfVt[174] = reinterpret_cast<void *>(&SelfPutIn);
    gSelfVt[215] = reinterpret_cast<void *>(&SelfBegin);
    gSelfVt[216] = reinterpret_cast<void *>(&SelfEnd);
    gPersonVt[2] = reinterpret_cast<void *>(&PersonRelease);
    gPersonVt[10] = reinterpret_cast<void *>(&PersonData);
    gWorldVt[39] = reinterpret_cast<void *>(&WorldParts);
    gWorldVt[71] = reinterpret_cast<void *>(&WorldInside);
    gPartVt[40] = reinterpret_cast<void *>(&PartGraph);
    gPartVt[44] = reinterpret_cast<void *>(&PartHasSegment);
    gPartVt[80] = reinterpret_cast<void *>(&PartRoom);
    gGraphVt[19] = reinterpret_cast<void *>(&GraphCrosses);
}

} // namespace

DIFF_TEST(PrimX_SnapTo, 0x5a6780)
{
    shape::StandIn world{0x20e0b2, &GetWorldDB, &StandGetWorldDB};
    shape::StandIn blocked{0x7e7e00, &ObjectPlacement::PositionBlocked, &StandBlocked};
    shape::StandIn validate{0x7e8c60, &ObjectPlacement::Validate, &StandValidate};
    shape::StandIn side{0x7defe0, &worldstructure::FirstWallSideObject, &StandSideObject};
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn add{0x7f0720, shape::MemberCode(&ObjectPlacement::SnapState::Add), &StandAdd};
    shape::StandIn slotCheck{0x7e8aa0, &primspatial::SpatialChecks::CanSnapIntoSlot, &StandSlotCheck};
    BuildFakes();

    using Original = uint32_t(__fastcall *)(void *self, void *edx, float, float, float, float, float, float, void *target,
                                            int32_t slot, uint32_t ignoresRoom, uint32_t ignoresWall, int32_t rotation,
                                            uint32_t testOnly, void *state, int16_t *outcome);
    const Original original = ctx.Original<Original>(0x5a6780);
    auto *ours = reinterpret_cast<PrimXObject *>(&gSelf);

    const float kCoords[] = {2.5f, 3.5f, 7.25f, -1.5f};
    std::mt19937 &r = gRand;
    r.seed(0x5a6780);
    for (int i = 0; i < 6000; ++i) {
        gS.personAnswers = r() % 5 != 0;
        gS.personData = (r() % 3 == 0) ? 4u : uint32_t(r() % 8) & ~4u;
        gS.blocked = r() % 4 == 0;
        gS.inside = r() % 5 != 0;
        gS.roomHere = int16_t(r() % 3);
        gS.roomGoal = (r() % 3 == 0) ? gS.roomHere : int16_t(r() % 3);
        gS.hasGraph = r() % 6 != 0;
        gS.crosses = r() % 2 == 0;
        gS.sideObject = r() % 4 == 0;
        gS.hasSegment = r() % 3 != 0;
        gS.validates = r() % 4 != 0;
        gS.slotFits = r() % 4 != 0;
        gS.noise = (r() % 2) ? 0u : (r() & ~0xffu) | 0xff00u * (r() % 2);
        gS.noise &= ~0xffu; // the answer's own low byte stays what the script says
        const float here[3] = {kCoords[r() % 4], kCoords[r() % 4], float(int32_t(r() % 3))};
        const float goal[3] = {(r() % 3 == 0) ? here[0] : kCoords[r() % 4], (r() % 3 == 0) ? here[1] : kCoords[r() % 4],
                               (r() % 4 == 0) ? float(int32_t(r() % 3)) : here[2]};
        float hereZ = here[2], goalZ = goal[2];
        int32_t hz = int32_t(here[2]), gz = int32_t(goal[2]);
        std::memcpy(&hereZ, &hz, 4);
        std::memcpy(&goalZ, &gz, 4);
        void *target = (r() % 2) ? static_cast<void *>(&gTarget) : nullptr;
        const int32_t slot = int32_t(r() % 5);
        const uint32_t ignoresRoom = (r() % 3 == 0) ? 1u : 0u, ignoresWall = (r() % 3 == 0) ? 1u : 0u;
        const int32_t rotation = int32_t(r() % 12) - 2 + ((r() % 4 == 0) ? 0x10000 : 0);
        const uint32_t testOnly = (r() % 3 == 0) ? 1u : 0u;
        const bool withState = r() % 5 != 0, withOutcome = r() % 4 != 0;
        uint32_t stateWord = 0;
        void *state = withState ? static_cast<void *>(&stateWord) : nullptr;

        uint32_t result[2];
        int16_t outcome[2] = {0x55, 0x55};
        std::vector<uint32_t> logs[2];
        for (int s = 0; s < 2; ++s) {
            gLog.clear();
            gRoomCall = 0;
            int16_t *outPtr = withOutcome ? &outcome[s] : nullptr;
            ctx.Mark(s ? "ours" : "original");
            if (s == 0) {
                result[0] = original(&gSelf, nullptr, here[0], here[1], hereZ, goal[0], goal[1], goalZ, target, slot, ignoresRoom | gS.noise,
                                     ignoresWall | gS.noise, rotation, testOnly | gS.noise, state, outPtr);
            } else {
                result[1] = ours->SnapTo({here[0], here[1], hereZ}, {goal[0], goal[1], goalZ}, static_cast<ifaces::cTSObject *>(target), slot, ignoresRoom != 0,
                                         ignoresWall != 0, rotation, testOnly != 0,
                                         reinterpret_cast<ObjectPlacement::SnapState *>(state), outPtr);
            }
            logs[s] = gLog;
        }
        ++ctx.cases;
        if (result[0] != result[1] || outcome[0] != outcome[1] || logs[0] != logs[1])
            ctx.Fail("case %d: result %u / %u, outcome %d / %d, log %zu / %zu words", i, result[0], result[1], outcome[0], outcome[1],
                     logs[0].size(), logs[1].size());
    }
}

DIFF_TEST(WallSegment_Unset, 0x350d80)
{
    using Original = void *(__fastcall *)(void *self, void *edx);
    const Original original = ctx.Original<Original>(0x350d80);
    std::mt19937 r(0x350d80);
    for (int i = 0; i < 200; ++i) {
        uint32_t a[8], b[8];
        for (int k = 0; k < 8; ++k) a[k] = b[k] = r();
        void *const ra = original(a, nullptr);
        void *const rb = reinterpret_cast<worldstructure::WallSegment *>(b)->Unset();
        ++ctx.cases;
        if (std::memcmp(a, b, sizeof(a)) != 0 || ra != a || rb != b) ctx.Fail("Unset case %d: bytes or return differ", i);
    }
}
