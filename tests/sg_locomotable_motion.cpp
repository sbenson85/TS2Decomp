// Differential tests for nTSSG::cLocomotable's motion queries (src/sg/LocomotableMotion.cpp): primary slots 62
// PositionAt (0x285740), 63 DirectionAt (0x285080), 64 DistanceAt (0x282430), 65 PointsMeet (0x283830), 66
// FirstCollision (0x282c20) and 67 DistanceToObject (0x282a30). Hook shape: the original runs on the same fakes as ours.
//
// The object is a wide fake (tests/sg_tssg_wide.h, wThis): its vtable answers the primary slots the bodies call (46
// IsWalking and 61 NotAdvancing as the game's 0x285c20 / 0x285c50 answer them, from the record's kind; 64 DistanceAt a
// drawn float), its vbptr points at a table of five words (2 the cIObject face, 4 the cILocomotable face) and the live
// walk record (object +0x1a4) lies in the fake's ret[] words, which the object never answers. Everything else is a wide
// fake: the cIObject face (slots 33 GetParentConst, 54 GetWorldTransform, 120 GetOwner, 121 GetWorldHeading: cObject),
// the parent node (54: a cICompositionTreeNode), the path (17 PositionAt, 19 StrategyDirection, 22 Length: cPath
// 0x9f5e00 / 0x9f5960), the walk request (cIChoreoRequestLoco 19, 20, 22, 24, 25 and, through its vbptr word 2,
// cIChoreoRequest 35, 36, 39, 56, 62: cChoreoRequestLoco / cChoreoRequest), the speed blend (cIBlendFunction2 24
// Integral, counted through its vbptr word 1), the owner and the other object (cTSObject 9 FindModelInterface, 36
// GetCategory, 72 HasLinkedObject, 119 HasStateFlags14, 188 IsAvailable), the app singleton (cell 0x10cc288: 26 the
// object table) and its object table (29 FindObject), the other object's cILocomotable model and this object's own
// cILocomotable face (6 PositionAt). FirstCollision adds the owner's object module (cTSObject 63 GetObjectModule,
// ObjectModule 45 GetPersons: a {begin, end} list of person faces), the person faces (cITSPerson 21 BodyKind, 38
// IsHuman, found by QueryInterface 0x5a69d3d5), the other persons' objects and walkers, and a scripted primary slot
// 65 PointsMeet (per call: the real answer, a hit at a drawn fraction, or a miss) so the earliest-person and tie logic
// is reached.
//
// Compared after each run: the event log (calls with their arguments, the references counted on every fake), the
// result (st0 as a double for slot 64, al for the bools, the pointer for 62 and 63), the out words (sentinel-filled), the
// walk records' bytes and the fakes.
//
// Narrowings (written down, docs/lane/test.md): DistanceToObject's other object always answers a cILocomotable model
// when the body reaches that call: the original reads through a null model otherwise (an access violation the harness
// cannot catch; ORIGINAL-BUG in the source). DirectionAt's headings are never infinite (see AnyHeading: the original's
// wrap never ends). FirstCollision: every person has a walker (the original reads through a null one; ORIGINAL-BUG)
// and the module's list holds no null faces; its ignore id is a 16-bit argument, so the original is passed junk upper
// bits and ours an int16_t. Floats at the game's default float mode only.
#include "difftest.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "sg/LocomotableMotion.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>

namespace {

using namespace svcfx;
using nTSSG::cLocomotableMotionBodies;
using sgwide::W;

constexpr uint32_t kBufTag = 0x6c000000;
constexpr uint32_t kSentinel = 0x5e5e5e5e;
constexpr uint32_t kLiveWalk = 0x1a4;
constexpr uint32_t kWalkBytes = 0xd4;
constexpr uint32_t kNoEndTick = 0x7fffff00;

uint32_t Al(uint32_t v) { return 0xabcd0000u | (v & 1); }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u ^ (v & 0xffff0000u) ^ (v & 0xffffu); }
uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
float Float(uint32_t v)
{
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }

const float kNaN = std::numeric_limits<float>::quiet_NaN();
const float kInf = std::numeric_limits<float>::infinity();

// A float with its edges: zeros, ones, NaN, infinities, tiny, and ordinary values.
float AnyFloat(std::mt19937 &gen)
{
    switch (gen() % 10) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return 1.0f;
    case 3: return -1.0f;
    case 4: return kNaN;
    case 5: return gen() % 2 ? kInf : -kInf;
    case 6: return 1e-6f * float(int32_t(gen() % 21) - 10);
    case 7: return float(int32_t(gen() % 201) - 100);
    default: return float(int32_t(gen() % 200001) - 100000) / 1000.0f;
    }
}

enum : unsigned {
    wThis = 0,
    wObj,
    wParent,
    wPath,
    wReq,
    wReqUnk,
    wChoreo,
    wBlend,
    wBlendUnk,
    wOwner,
    wOther,
    wApp,
    wTable,
    wWalker,
    wWalkerUnk,
    wFace,
    // FirstCollision
    wModule,   // the owner's object module (45: the person list)
    wOwnP,     // the owner's cITSPerson face
    wP0,       // the listed persons' faces (cITSPerson 2 Release, 8 GetSimObject, 21 the body, 38 the upright flag)
    wO0 = wP0 + 4, // their objects (cTSObject 0 QueryInterface, 9, 36, 47, 72, 119, 188)
    wK0 = wO0 + 4, // their cILocomotable models (6, 7, 8, 9), counted through wWalkerUnk
    wEnd = wK0 + 4,
};
static_assert(wEnd <= sgwide::kWide);

// Buffers the bodies are handed (registered: pointers to them log as kBufTag | offset).
struct Buffers {
    uint32_t out[4];       // the out vector / distance (sentinel-filled)
    uint32_t t[2];         // PointsMeet's fraction
    float a[6], b[6];      // PointsMeet's points
    uint8_t walk[kWalkBytes]; // a walk record handed to DirectionAt
    int32_t vb[5];         // the object's virtual-base table
    uint32_t persons[2];   // FirstCollision: the object module's person list {begin, end}
    uint32_t list[4];      // its cITSPerson faces
};
Buffers gBuf;

struct Walk {
    uint32_t kind, path, request, tick, stride, scale;
    uint8_t fill[kWalkBytes];
};

struct Draw {
    Walk live, other;
    bool otherWalk; // DirectionAt gets a separate record rather than the live one
    int32_t time;
    uint32_t distance;                 // slot 64's answer (DistanceAt) as the other bodies see it
    uint32_t length;                   // the path's length
    uint32_t pathPoint[3], pathDir[3]; // the path's answers
    bool parent;
    uint32_t world[7], frame[7];
    uint32_t heading;
    // the request
    uint32_t locoState, startHeading, endHeading, speed, blend, integral;
    int32_t startTick, endTick, currentTick;
    uint32_t started, animTime;
    // DistanceToObject
    uint32_t ownerFlags, ownerAvail, ownerLinked, ownerCat;
    uint32_t found; // 0 none, 1 the other, 2 the owner itself
    uint32_t otherAvail, otherFlags, otherLinked, otherCat;
    int16_t id;
    uint32_t here[3], there[3];
};
Draw gD;

// ---- customs (each writes what its real producer writes) ----
uint32_t KindOf(uint32_t *args) { return *reinterpret_cast<uint32_t *>(uintptr_t(args[0])); }
// 0x285c20: the record's kind is not 0.
uint32_t IsWalking(sgwide::Wide *, uint32_t *args) { return Al(KindOf(args) != 0); }
// 0x285c50: kinds 0, 4, 5, 7 and above 7 answer true (the walk is not moving along its path).
uint32_t NotAdvancing(sgwide::Wide *, uint32_t *args)
{
    const uint32_t kind = KindOf(args);
    return Al(kind == 0 || kind == 4 || kind == 5 || kind >= 7);
}
uint32_t WriteVector(uint32_t *args, const uint32_t *v, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) reinterpret_cast<uint32_t *>(uintptr_t(args[0]))[i] = v[i];
    return args[0];
}
uint32_t World(sgwide::Wide *, uint32_t *args) { return WriteVector(args, gD.world, 7); }
uint32_t Frame(sgwide::Wide *, uint32_t *args) { return WriteVector(args, gD.frame, 7); }
uint32_t PathPoint(sgwide::Wide *, uint32_t *args) { return WriteVector(args, gD.pathPoint, 3); }
uint32_t PathDir(sgwide::Wide *, uint32_t *args) { return WriteVector(args, gD.pathDir, 3); }
uint32_t Here(sgwide::Wide *, uint32_t *args) { return WriteVector(args, gD.here, 3); }
uint32_t There(sgwide::Wide *, uint32_t *args) { return WriteVector(args, gD.there, 3); }
uint32_t Model(sgwide::Wide *, uint32_t *args) // (class, iid, &face): cTSObject::FindModelInterface
{
    sgwide::Out(args, 2, P(&W(wWalker)));
    return Al(1);
}

void PlaceWalk(uint8_t *at, const Walk &w)
{
    std::memcpy(at, w.fill, kWalkBytes);
    const uint32_t words[][2] = {{0, w.kind},       {4, w.path},       {0x1c, w.request},
                                 {0x24, w.tick},    {0x50, w.stride},  {0xa4, w.scale}};
    for (const auto &e : words) std::memcpy(at + e[0], &e[1], 4);
}
uint8_t *LiveWalk() { return reinterpret_cast<uint8_t *>(&W(wThis)) + kLiveWalk; }
static_assert(offsetof(sgwide::Wide, ret) <= kLiveWalk);
static_assert(kLiveWalk + kWalkBytes <= offsetof(sgwide::Wide, ret) + 4 * 89 + 4 * 54);

void Wire()
{
    std::memset(&gBuf, 0, sizeof(gBuf));
    for (uint32_t &w : gBuf.out) w = kSentinel;
    for (uint32_t &w : gBuf.t) w = kSentinel;
    AddRange(&gBuf, sizeof(gBuf), kBufTag);

    sgwide::Wide &self = W(wThis);
    gBuf.vb[0] = -4;
    self.vbt = gBuf.vb;
    gBuf.vb[2] = int32_t(P(&W(wObj)) - P(&self.vbt));
    gBuf.vb[4] = int32_t(P(&W(wFace)) - P(&self.vbt));
    self.Set(46, "p", 0u, &IsWalking);
    self.Set(61, "p", 0u, &NotAdvancing);
    self.SetFloat(64, "d", Float(gD.distance));
    PlaceWalk(LiveWalk(), gD.live);
    PlaceWalk(gBuf.walk, gD.other);

    sgwide::Wide &obj = W(wObj);
    obj.Set(33, 0, gD.parent ? P(&W(wParent)) : 0u);
    obj.Set(54, "p", 0u, &World);
    obj.Set(120, 0, &W(wOwner));
    obj.SetFloat(121, 0, Float(gD.heading));
    W(wParent).Set(54, "p", 0u, &Frame);

    sgwide::Wide &path = W(wPath);
    path.Set(17, "pdd", 0u, &PathPoint);
    path.Set(19, "pd", 0u, &PathDir);
    path.SetFloat(22, 0, Float(gD.length));

    sgwide::Wide &req = W(wReq);
    req.Base(1, &W(wReqUnk));
    req.Base(2, &W(wChoreo));
    req.SetFloat(19, 0, Float(gD.startHeading));
    req.SetFloat(20, 0, Float(gD.endHeading));
    req.Set(22, 0, gD.locoState);
    req.SetFloat(24, 0, Float(gD.speed));
    req.Set(25, 0, gD.blend ? P(&W(wBlend)) : 0u);
    sgwide::Wide &choreo = W(wChoreo);
    choreo.Set(35, 0, uint32_t(gD.startTick));
    choreo.Set(36, "d", uint32_t(gD.endTick));
    choreo.low[36] = 1; // the bool `forever`
    choreo.Set(39, 0, uint32_t(gD.currentTick));
    choreo.Set(56, 0, gD.started);
    choreo.SetFloat(62, 0, Float(gD.animTime));
    W(wBlend).Base(1, &W(wBlendUnk));
    W(wBlend).SetFloat(24, "dd", Float(gD.integral));

    sgwide::Wide &owner = W(wOwner);
    owner.Set(119, 0, gD.ownerFlags);
    owner.Set(188, 0, gD.ownerAvail);
    owner.Set(72, 0, gD.ownerLinked);
    owner.Set(36, 0, gD.ownerCat);
    sgwide::Wide &other = W(wOther);
    other.Set(119, 0, gD.otherFlags);
    other.Set(188, 0, gD.otherAvail);
    other.Set(72, 0, gD.otherLinked);
    other.Set(36, 0, gD.otherCat);
    other.Set(9, "ddp", 0u, &Model);
    owner.Set(9, "ddp", 0u, &Model);
    W(wApp).Set(26, 0, &W(wTable));
    W(wTable).Set(29, "d", gD.found == 0 ? 0u : gD.found == 1 ? P(&W(wOther)) : P(&W(wOwner)));
    W(wWalker).Base(1, &W(wWalkerUnk));
    W(wWalker).Set(6, "pd", 0u, &There);
    W(wFace).Set(6, "pd", 0u, &Here);
}

// ---- draws ----
int32_t Near(std::mt19937 &gen, int32_t to) { return to + int32_t(gen() % 5) - 2; }

void DrawWalk(std::mt19937 &gen, Walk &w)
{
    for (uint8_t &b : w.fill) b = uint8_t(gen());
    w.kind = Pick(gen, {0, 1, 2, 3, 4, 5, 6, 7, 7, 7, 8, gen()});
    w.path = gen() % 6 ? P(&W(wPath)) : 0u;
    w.request = gen() % 3 ? P(&W(wReq)) : 0u;
    w.tick = Pick(gen, {0, 100, 0x7fffffffu, 0x80000000u, gen()});
    w.stride = Bits(gen() % 3 ? float(gen() % 100) / 32.0f : AnyFloat(gen));
    w.scale = Bits(Pick(gen, {0, 1, 2, 3}) == 0 ? AnyFloat(gen) : float(gen() % 33) / 32.0f);
}

uint32_t Quarter(std::mt19937 &gen) { return Bits(float(int32_t(gen() % 17) - 8) * 0.39269909f); }

// A turn's start or end heading off the usual grid: AnyFloat without the infinities. Narrowing (beyond what the game
// reaches): the turn is wrapped into (-pi, pi] by adding or taking 2 pi until it fits, which never ends for an
// infinite heading (or one so large that 2 pi is below its precision), in the original as in ours. The game's headings
// are angles from its own trigonometry, a few turns at most; NaN (which ends the wrap at once) and +-1000 stay drawn.
float AnyHeading(std::mt19937 &gen)
{
    const float h = AnyFloat(gen);
    return std::isinf(h) ? (h > 0 ? 1000.0f : -1000.0f) : h;
}

void DrawCase(std::mt19937 &gen)
{
    DrawWalk(gen, gD.live);
    DrawWalk(gen, gD.other);
    gD.otherWalk = gen() % 3 == 0;
    const int32_t tick = int32_t(gD.live.tick);
    gD.time = Pick(gen, {0, 1, 2}) == 0 ? int32_t(gen()) : Near(gen, tick);

    gD.length = Bits(gen() % 4 ? float(gen() % 400) / 8.0f : AnyFloat(gen));
    const float length = Float(gD.length);
    switch (gen() % 6) { // slot 64's answer: around the length
    case 0: gD.distance = gD.length; break;
    case 1: gD.distance = Bits(std::nextafter(length, -kInf)); break;
    case 2: gD.distance = Bits(std::nextafter(length, kInf)); break;
    case 3: gD.distance = Bits(AnyFloat(gen)); break;
    default: gD.distance = Bits(length * float(gen() % 33) / 32.0f); break;
    }
    for (uint32_t &v : gD.pathPoint) v = Bits(AnyFloat(gen));
    for (uint32_t &v : gD.pathDir) v = Bits(gen() % 4 ? float(int32_t(gen() % 3) - 1) : AnyFloat(gen));
    gD.parent = gen() % 3 != 0;
    for (uint32_t &v : gD.world) v = Bits(AnyFloat(gen));
    if (gen() % 2) { // a rotation about z (unit quaternion) and a translation
        const float half = float(int32_t(gen() % 17) - 8) * 0.19634954f;
        const uint32_t f[7] = {Bits(float(int32_t(gen() % 41) - 20)), Bits(float(int32_t(gen() % 41) - 20)),
                               Bits(float(gen() % 5)), 0, 0, Bits(std::sin(half)), Bits(std::cos(half))};
        std::memcpy(gD.frame, f, sizeof(f));
    } else {
        for (uint32_t &v : gD.frame) v = Bits(AnyFloat(gen));
    }
    gD.heading = gen() % 4 ? Quarter(gen) : Bits(AnyFloat(gen));

    gD.locoState = Pick(gen, {1, 1, 0, 2, 3, 5, 6, 0x101, gen()});
    gD.startHeading = gen() % 5 ? Quarter(gen) : Bits(AnyHeading(gen));
    switch (gen() % 6) { // the turn at and around its wraps
    case 0: gD.endHeading = Bits(Float(gD.startHeading) - 3.14159274f); break;
    case 1: gD.endHeading = Bits(Float(gD.startHeading) + 2.98451304f); break;
    case 2: gD.endHeading = Bits(std::nextafter(Float(gD.startHeading) + 2.98451304f, kInf)); break;
    case 3: gD.endHeading = Bits(AnyHeading(gen)); break;
    default: gD.endHeading = Quarter(gen); break;
    }
    gD.speed = Bits(gen() % 3 ? float(gen() % 64) / 16.0f : AnyFloat(gen));
    gD.blend = gen() % 2;
    gD.integral = Bits(gen() % 3 ? float(gen() % 256) / 8.0f : AnyFloat(gen));
    gD.startTick = Pick(gen, {0, 1, 2}) == 0 ? int32_t(gen()) : Near(gen, gD.time);
    gD.currentTick = Pick(gen, {0, 1, 2}) == 0 ? int32_t(gen()) : Near(gen, gD.time);
    switch (gen() % 5) {
    case 0: gD.endTick = int32_t(kNoEndTick); break;
    case 1: gD.endTick = gD.startTick; break;
    case 2: gD.endTick = Near(gen, gD.time); break;
    case 3: gD.endTick = int32_t(gen()); break;
    default: gD.endTick = gD.startTick + int32_t(gen() % 40); break;
    }
    gD.started = Al(gen() % 2) ^ (gen() % 2 ? 0x100u : 0u);
    gD.animTime = Bits(gen() % 3 ? float(gen() % 400) / 8.0f : AnyFloat(gen));

    gD.ownerFlags = Al(gen() % 6 == 0);
    gD.ownerAvail = Al(gen() % 6 != 0);
    gD.ownerLinked = Al(gen() % 6 == 0);
    gD.ownerCat = Junk16(gen() % 3 | (gen() << 16));
    gD.found = Pick(gen, {0, 1, 1, 1, 1, 2});
    gD.otherFlags = Al(gen() % 6 == 0);
    gD.otherAvail = Al(gen() % 6 != 0);
    gD.otherLinked = Al(gen() % 6 == 0);
    gD.otherCat = gen() % 3 ? (gD.ownerCat & 0xffffu) | (gen() << 16) : Junk16(gen());
    gD.id = int16_t(Pick(gen, {0, 1, 0x7fff, 0x8000, 0xffff, gen()}));
    for (uint32_t &v : gD.here) v = Bits(gen() % 4 ? float(int32_t(gen() % 201) - 100) / 4.0f : AnyFloat(gen));
    for (uint32_t &v : gD.there) v = Bits(gen() % 4 ? float(int32_t(gen() % 201) - 100) / 4.0f : AnyFloat(gen));
}

// PointsMeet's points: the cases at its comparisons (no relative motion, starting exactly at reach, a tangent pass,
// meeting exactly at the end, leaving from exactly at reach, motion near the 1e-5 threshold), then shifted, swapped
// and sometimes a NaN planted.
struct MeetCase {
    float a[6], b[6], radius;
};
MeetCase gM;

void DrawMeet(std::mt19937 &gen)
{
    float a[6] = {}, b[6] = {};
    float r = 5.0f;
    auto I = [&](int span) { return float(int32_t(gen() % uint32_t(2 * span + 1)) - span); };
    switch (gen() % 9) {
    case 0: // still relative to each other
        a[0] = I(10), a[1] = I(10), b[0] = I(10), b[1] = I(10);
        a[3] = a[0] + I(4), a[4] = a[1] + I(4), b[3] = b[0] + (a[3] - a[0]), b[4] = b[1] + (a[4] - a[1]);
        r = float(gen() % 15);
        break;
    case 1: // starting exactly at reach (3, 4, 5)
        b[0] = 3, b[1] = 4, b[3] = I(10), b[4] = I(10);
        break;
    case 2: { // a tangent pass at distance r
        const float y = float(gen() % 6);
        b[0] = -5, b[1] = y, b[3] = 5, b[4] = y, r = y;
        break;
    }
    case 3: // meeting exactly at the end
        b[0] = 10, b[3] = 5;
        break;
    case 4: // leaving from exactly at reach
        b[0] = 5, b[3] = 10;
        break;
    case 5: { // relative motion around the 1e-5 threshold
        const float e = Pick(gen, {0, 1, 2}) == 0 ? 0.0031622776f : std::nextafter(0.0031622776f, gen() % 2 ? kInf : 0.0f);
        b[0] = I(3), b[3] = b[0] - e, r = float(gen() % 5);
        break;
    }
    default:
        for (float *p : {a, b})
            for (int i : {0, 1, 3, 4}) p[i] = gen() % 4 ? I(20) : AnyFloat(gen);
        r = gen() % 4 ? float(gen() % 20) : AnyFloat(gen);
        break;
    }
    if (gen() % 2) { // shift both by integers (exact)
        const float sx = I(50), sy = I(50);
        for (float *p : {a, b}) p[0] += sx, p[3] += sx, p[1] += sy, p[4] += sy;
    }
    if (gen() % 2) std::swap(a, b);
    if (gen() % 3 == 0) r = -r;
    if (gen() % 4 == 0) r = std::nextafter(r, gen() % 2 ? kInf : -kInf);
    if (gen() % 12 == 0) (gen() % 2 ? a : b)[Pick(gen, {0, 1, 3, 4})] = kNaN;
    a[2] = AnyFloat(gen), a[5] = AnyFloat(gen), b[2] = AnyFloat(gen), b[5] = AnyFloat(gen); // z: not read
    std::memcpy(gM.a, a, sizeof(a));
    std::memcpy(gM.b, b, sizeof(b));
    gM.radius = r;
}

// ---- FirstCollision (0x282c20) ----
// The owner (cTSObject: 0 QueryInterface for its cITSPerson face, 36, 47, 63 GetObjectModule, 72, 119, 188), its
// object module (45: the {begin, end} list of cITSPerson faces, ObjectModule), the listed persons (cITSPerson 8
// GetSimObject, 21 the body, 38 the upright flag, 2 Release), their objects (cTSObject 0, 9 FindModelInterface, 36, 47,
// 72, 119, 188) and their cILocomotable models (6 PositionAt, 7 SavedPositionAt, 8 DirectionAt, 9 SavedDirectionAt:
// drawn vectors), this object's face (6, 8) and its own slot 65 PointsMeet (a script: the real answer from our verified
// PointsMeet, a drawn meeting fraction, or no meeting; it logs the twelve floats of both point pairs, since both are
// stack buffers). The QueryInterface and FindModelInterface fakes count a reference on what they hand out, as the
// game's do.
constexpr unsigned kPersons = 4;
constexpr unsigned kScript = 48;
constexpr uint32_t kPersonIid = 0x5a69d3d5;

struct Collide {
    int32_t time0, time1;
    uint32_t ignore;    // the ignored id's word (upper half junk)
    uint32_t savedKind; // the saved walk's kind word (object +0x278)
    uint32_t ownQi, ownBody, ownFlag;
    uint32_t avail, flags, linked, cat, id; // the owner's answers
    unsigned count;
    struct Person {
        uint32_t object; // 0 none, 1 its own, 2 the owner, 3 the one before it's
        uint32_t qi, body, flag;
        uint32_t avail, flags, linked, cat, id;
    } p[kPersons];
    uint32_t vec[kPersons + 1][4][2][3]; // [this face, walker k + 1][slot 6..9][time0 or the other][x y z]
    struct Meet {
        uint32_t mode; // 0 the real answer, 1 a meeting at t, 2 none
        uint32_t t;
    } script[kScript];
};
Collide gC;
unsigned gMeets;

unsigned Index(const sgwide::Wide *w, unsigned first) { return unsigned(w - &W(first)); }
uint32_t Motion(unsigned who, uint32_t *args, unsigned slot)
{
    return WriteVector(args, gC.vec[who][slot - 6][int32_t(args[1]) == gC.time0 ? 0 : 1], 3);
}
template <unsigned Slot> uint32_t FaceMotion(sgwide::Wide *, uint32_t *args) { return Motion(0, args, Slot); }
template <unsigned Slot> uint32_t WalkerMotion(sgwide::Wide *self, uint32_t *args)
{
    return Motion(1 + Index(self, wK0), args, Slot);
}
// cTSObject::QueryInterface (iid, &face): the person face, a reference counted, for cITSPerson's iid.
uint32_t OwnerQi(sgwide::Wide *, uint32_t *args)
{
    if (args[0] != kPersonIid || !gC.ownQi) return Al(0);
    ++W(wOwnP).refs;
    sgwide::Out(args, 1, P(&W(wOwnP)));
    return Al(1);
}
uint32_t OtherQi(sgwide::Wide *self, uint32_t *args)
{
    const unsigned k = Index(self, wO0);
    if (args[0] != kPersonIid || !gC.p[k].qi) return Al(0);
    ++W(wP0 + k).refs;
    sgwide::Out(args, 1, P(&W(wP0 + k)));
    return Al(1);
}
// cTSObject::FindModelInterface (class, iid, &face): the object's cILocomotable model, a reference counted.
uint32_t Walker(sgwide::Wide *self, uint32_t *args)
{
    ++W(wWalkerUnk).refs;
    sgwide::Out(args, 2, P(&W(wK0 + Index(self, wO0))));
    return Al(1);
}
uint32_t Meet(sgwide::Wide *, uint32_t *args)
{
    const float *const a = reinterpret_cast<const float *>(uintptr_t(args[0]));
    const float *const b = reinterpret_cast<const float *>(uintptr_t(args[1]));
    for (int i = 0; i < 6; ++i) Ev(Bits(a[i]));
    for (int i = 0; i < 6; ++i) Ev(Bits(b[i]));
    const Collide::Meet s = gMeets < kScript ? gC.script[gMeets] : Collide::Meet{2, 0};
    ++gMeets;
    float *const t = reinterpret_cast<float *>(uintptr_t(args[3]));
    if (s.mode == 0) return 0xabcd0000u | cLocomotableMotionBodies::PointsMeet(nullptr, nullptr, a, b, Float(args[2]), t);
    if (s.mode == 1) {
        *t = Float(s.t);
        return Al(1);
    }
    return Al(0);
}

void WireCollision()
{
    gMeets = 0;
    sgwide::Wide &self = W(wThis);
    self.Set(65, "ppdp", 0u, &Meet);
    static_assert(0x278 + 4 <= offsetof(sgwide::Wide, ret) + 4 * sgwide::kSlots);
    std::memcpy(reinterpret_cast<uint8_t *>(&self) + 0x278, &gC.savedKind, 4); // ret[142]: never a slot of wThis
    W(wFace).Set(6, "pd", 0u, &FaceMotion<6>);
    W(wFace).Set(8, "pd", 0u, &FaceMotion<8>);

    sgwide::Wide &owner = W(wOwner);
    owner.Set(0, "dp", 0u, &OwnerQi);
    owner.Set(188, 0, gC.avail);
    owner.Set(119, 0, gC.flags);
    owner.Set(72, 0, gC.linked);
    owner.Set(36, 0, gC.cat);
    owner.Set(47, 0, gC.id);
    owner.Set(63, 0, &W(wModule));
    W(wOwnP).Set(21, 0, gC.ownBody);
    W(wOwnP).Set(38, 0, gC.ownFlag);
    W(wModule).Set(45, 0, gBuf.persons);
    gBuf.persons[0] = P(gBuf.list);
    gBuf.persons[1] = P(gBuf.list + gC.count);
    for (unsigned k = 0; k < kPersons; ++k) {
        const Collide::Person &p = gC.p[k];
        gBuf.list[k] = P(&W(wP0 + k));
        sgwide::Wide &person = W(wP0 + k);
        const uint32_t object[] = {0u, P(&W(wO0 + k)), P(&owner), P(&W(wO0 + (k ? k - 1 : 0)))};
        person.Set(8, 0, object[p.object]);
        person.Set(21, 0, p.body);
        person.Set(38, 0, p.flag);
        sgwide::Wide &o = W(wO0 + k);
        o.Set(0, "dp", 0u, &OtherQi);
        o.Set(9, "ddp", 0u, &Walker);
        o.Set(36, 0, p.cat);
        o.Set(47, 0, p.id);
        o.Set(72, 0, p.linked);
        o.Set(119, 0, p.flags);
        o.Set(188, 0, p.avail);
        sgwide::Wide &walker = W(wK0 + k);
        walker.Base(1, &W(wWalkerUnk));
        walker.Set(6, "pd", 0u, &WalkerMotion<6>);
        walker.Set(7, "pd", 0u, &WalkerMotion<7>);
        walker.Set(8, "pd", 0u, &WalkerMotion<8>);
        walker.Set(9, "pd", 0u, &WalkerMotion<9>);
    }
}

// Ticks at the extremes too (the meeting tick is a float truncated back: 0x80000000 out of range).
int32_t AnyTick(std::mt19937 &gen)
{
    switch (gen() % 7) {
    case 0: return 0;
    case 1: return int32_t(gen() % 200);
    case 2: return 0x7fffffff - int32_t(gen() % 3);
    case 3: return int32_t(0x80000000u + gen() % 3);
    case 4: return int32_t(gen());
    case 5: return 16777216 + int32_t(gen() % 5) - 2; // where floats stop holding every integer
    default: return int32_t(gen() % 100001) - 50000;
    }
}
uint32_t Coord(std::mt19937 &gen) { return Bits(gen() % 6 ? float(int32_t(gen() % 17) - 8) * 0.25f : AnyFloat(gen)); }

// Bodies at and beside the three the footprint knows; ids at the int16 edges (the comparison with the ignored id and
// the stored id are 16-bit); categories the same in their low word under other upper bits; directions of no length
// (zeros, -0), a unit heading, NaN; meeting fractions equal to each other (the earliest is kept on a tie), NaN, 0, 1.
void DrawCollision(std::mt19937 &gen)
{
    gC.time0 = AnyTick(gen);
    gC.time1 = gen() % 4 ? AnyTick(gen) : gC.time0;
    gC.savedKind = Pick(gen, {0, 0, 1, 7, 0x100, gen()});
    auto Body = [&] { return Pick(gen, {2, 4, 8, 2, 4, 8, 0, 1, 3, 6, 0x102, gen()}); };
    auto Flag = [&] { return Al(gen() % 2) ^ (gen() % 2 ? 0x100u : 0u); };
    auto Id = [&] { return Junk16(Pick(gen, {1, 2, 0x7fff, 0x8000, 0xffff, gen()}) | (gen() << 16)); };
    gC.ownQi = gen() % 6 != 0;
    gC.ownBody = Body();
    gC.ownFlag = Flag();
    gC.avail = Al(gen() % 10 != 0);
    gC.flags = Al(gen() % 10 == 0);
    gC.linked = Al(gen() % 10 == 0);
    gC.cat = Junk16(gen() % 3 | (gen() << 16));
    gC.id = Id();
    gC.count = gen() % (kPersons + 1);
    for (unsigned k = 0; k < kPersons; ++k) {
        Collide::Person &p = gC.p[k];
        p.object = Pick(gen, {1, 1, 1, 1, 1, 0, 2, 3});
        if (k == 0 && p.object == 3) p.object = 1;
        p.qi = gen() % 6 != 0;
        p.body = Body();
        p.flag = Flag();
        p.avail = Al(gen() % 8 != 0);
        p.flags = Al(gen() % 8 == 0);
        p.linked = Al(gen() % 8 == 0);
        p.cat = gen() % 4 ? (gC.cat & 0xffffu) | (gen() << 16) : Junk16(gen());
        p.id = Id();
    }
    gC.ignore = gC.count && gen() % 3 == 0 ? (gC.p[gen() % gC.count].id & 0xffffu) | 0x3c3c0000u : Junk16(gen());
    for (auto &who : gC.vec)
        for (unsigned s = 0; s < 4; ++s)
            for (auto &v : who[s]) {
                if (s < 2) { // positions
                    for (uint32_t &c : v) c = Coord(gen);
                    continue;
                }
                switch (gen() % 6) { // directions
                case 0: v[0] = v[1] = v[2] = 0; break;
                case 1: v[0] = Bits(-0.0f), v[1] = 0, v[2] = Bits(-0.0f); break;
                case 2: {
                    const float h = float(int32_t(gen() % 17) - 8) * 0.39269909f;
                    v[0] = Bits(-std::sin(h)), v[1] = Bits(std::cos(h)), v[2] = 0;
                    break;
                }
                case 3: for (uint32_t &c : v) c = Coord(gen); v[gen() % 3] = Bits(kNaN); break;
                default: for (uint32_t &c : v) c = Coord(gen); break;
                }
            }
    for (Collide::Meet &m : gC.script) {
        m.mode = Pick(gen, {0, 0, 0, 1, 1, 2});
        m.t = Bits(gen() % 8 ? float(gen() % 5) * 0.25f : gen() % 2 ? kNaN : std::nextafter(0.5f, 1.0f));
    }
}

struct Fixture {
    Globals globals;
    Fixture() { globals.SetWord(kAppCell, 0); }
};

void Start(int side, difftest::Context &ctx)
{
    ResetAll();
    sgwide::ResetWide();
    Wire();
    *GameAddress<void *>(kAppCell) = &W(wApp);
    ctx.Mark(side ? "ours" : "original");
}

void Finish(Blob &b, uint32_t resultWord, uint32_t resultHigh = 0)
{
    b = gEv;
    b.push_back(0xeeee);
    b.push_back(resultWord);
    b.push_back(resultHigh);
    for (uint32_t w : gBuf.out) b.push_back(w);
    for (uint32_t w : gBuf.t) b.push_back(w);
    for (unsigned i = 0; i < kWalkBytes; ++i) b.push_back(LiveWalk()[i]);
    for (unsigned i = 0; i < kWalkBytes; ++i) b.push_back(gBuf.walk[i]);
    sgwide::CaptureWide(b);
}

float *OutVector() { return reinterpret_cast<float *>(gBuf.out); }
nTSSG::cLocomotableOwnVirtuals *Self() { return reinterpret_cast<nTSSG::cLocomotableOwnVirtuals *>(&W(wThis)); }

constexpr uint32_t kSeeds = 6000;

} // namespace

// 0x282430 DistanceAt: no walk, no path, at, before and after the walk's tick, zero / NaN / infinite lengths; a
// standing walk (turning or not); without a request (stride, start fraction, capped at the length); with one, before or
// at its start and current ticks, its blend or its speed, started or not.
DIFF_TEST(sg_locomotable_distance_at, 0x282430)
{
    Fixture fixture;
    using Fn = double(__thiscall *)(void *, int32_t);
    auto original = ctx.Original<Fn>(0x282430);
    gEv.reserve(1 << 12);
    for (uint32_t seed = 0; seed < kSeeds + kSeeds / 2; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x282430u);
        DrawCase(gen);
        // The later seeds draw path lengths with full mantissas, so that a turning walk's product (scale times length)
        // is not exact in float and its precision shows.
        if (seed >= kSeeds) gD.length = Bits(float(int32_t(gen() % 2000001) - 1000000) / 997.0f);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Start(side, ctx);
            const double r = side == 0 ? original(&W(wThis), gD.time)
                                       : cLocomotableMotionBodies::DistanceAt(Self(), nullptr, gD.time);
            uint64_t bits;
            std::memcpy(&bits, &r, 8);
            Finish(outcome[side], uint32_t(bits), uint32_t(bits >> 32));
        }
        Same(ctx, outcome[0], outcome[1], "distance_at", seed);
    }
}

// 0x285740 PositionAt: the path's point (parent frame or identity) or the object's own translation.
DIFF_TEST(sg_locomotable_position_at, 0x285740)
{
    Fixture fixture;
    using Fn = float *(__thiscall *)(void *, float *, int32_t);
    auto original = ctx.Original<Fn>(0x285740);
    gEv.reserve(1 << 12);
    for (uint32_t seed = 0; seed < kSeeds; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x285740u);
        DrawCase(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Start(side, ctx);
            float *const r = side == 0 ? original(&W(wThis), OutVector(), gD.time)
                                       : cLocomotableMotionBodies::PositionAt(Self(), nullptr, OutVector(), gD.time);
            Finish(outcome[side], Norm(P(r)));
        }
        Same(ctx, outcome[0], outcome[1], "position_at", seed);
    }
}

// 0x285080 DirectionAt: the object's heading (no walk, or a path walk of zero length), a turn in place (no end tick,
// the turn wrapped at -pi and 0.95 pi, its ratio at, before and after the request's ticks, an empty interval), the
// request's end heading at and past the path's end, the path's direction in the parent's frame.
DIFF_TEST(sg_locomotable_direction_at, 0x285080)
{
    Fixture fixture;
    using Fn = float *(__thiscall *)(void *, float *, void *, int32_t);
    auto original = ctx.Original<Fn>(0x285080);
    gEv.reserve(1 << 12);
    for (uint32_t seed = 0; seed < kSeeds; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x285080u);
        DrawCase(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Start(side, ctx);
            uint8_t *const walk = gD.otherWalk ? gBuf.walk : LiveWalk();
            auto *const record = reinterpret_cast<nTSSG::LocoWalkState *>(walk);
            float *const r = side == 0
                                 ? original(&W(wThis), OutVector(), walk, gD.time)
                                 : cLocomotableMotionBodies::DirectionAt(Self(), nullptr, OutVector(), record, gD.time);
            Finish(outcome[side], Norm(P(r)));
        }
        Same(ctx, outcome[0], outcome[1], "direction_at", seed);
    }
}

// 0x283830 PointsMeet: see DrawMeet. `this` is not read (a fake object all the same).
DIFF_TEST(sg_locomotable_points_meet, 0x283830)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, const float *, const float *, float, float *);
    auto original = ctx.Original<Fn>(0x283830);
    gEv.reserve(1 << 10);
    for (uint32_t seed = 0; seed < 4 * kSeeds + kSeeds / 2; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x283830u);
        DrawCase(gen);
        DrawMeet(gen);
        // The later seeds plant a NaN radius (a NaN reach, which no point is within) on every kind of motion, the
        // still pair included.
        if (seed >= 4 * kSeeds) gM.radius = gen() % 2 ? kNaN : -kNaN;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Start(side, ctx);
            std::memcpy(gBuf.a, gM.a, sizeof(gM.a));
            std::memcpy(gBuf.b, gM.b, sizeof(gM.b));
            float *const t = reinterpret_cast<float *>(gBuf.t);
            const uint32_t r = side == 0 ? original(&W(wThis), gBuf.a, gBuf.b, gM.radius, t)
                                         : cLocomotableMotionBodies::PointsMeet(Self(), nullptr, gBuf.a, gBuf.b, gM.radius, t);
            Finish(outcome[side], r & 0xff);
            for (float f : gBuf.a) outcome[side].push_back(Bits(f));
            for (float f : gBuf.b) outcome[side].push_back(Bits(f));
        }
        Same(ctx, outcome[0], outcome[1], "points_meet", seed);
    }
}

// 0x282a30 DistanceToObject: the owner flagged, unavailable or linked; no object, the owner itself, the other object
// unavailable, flagged or linked, of another category (the same low word under other upper bits too); both positions
// asked and the 2D distance written.
DIFF_TEST(sg_locomotable_distance_to_object, 0x282a30)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, int32_t, int32_t, float *);
    auto original = ctx.Original<Fn>(0x282a30);
    gEv.reserve(1 << 12);
    for (uint32_t seed = 0; seed < kSeeds; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x282a30u);
        DrawCase(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Start(side, ctx);
            // The id's upper half is junk: the body reads the low word only.
            const int32_t id = int32_t(0x3c3c0000u | uint16_t(gD.id));
            float *const out = OutVector();
            const uint32_t r = side == 0 ? original(&W(wThis), gD.time, id, out)
                                         : cLocomotableMotionBodies::DistanceToObject(Self(), nullptr, gD.time, gD.id, out);
            Finish(outcome[side], r & 0xff);
        }
        Same(ctx, outcome[0], outcome[1], "distance_to_object", seed);
    }
}

// 0x282c20 FirstCollision: see DrawCollision. The owner unusable; no persons up to four; a person with no object, the
// owner itself, the one before it again, unusable, ignored, of another category, with or without a person face; this
// walker's saved walk (the second pass) or not; each body pairing and upright flags (the three meeting tests); ties.
// Narrowings (beyond what the game reaches): every listed person's object answers a cILocomotable model (the original
// reads through a null one otherwise, ORIGINAL-BUG in the source), and the list holds no null faces (the original
// calls through each).
DIFF_TEST(sg_locomotable_first_collision, 0x282c20)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, int32_t, int32_t, int16_t *, int32_t *, int32_t);
    auto original = ctx.Original<Fn>(0x282c20);
    gEv.reserve(1 << 14);
    for (uint32_t seed = 0; seed < kSeeds; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x282c20u);
        DrawCase(gen);
        DrawCollision(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Start(side, ctx);
            WireCollision();
            auto *const id = reinterpret_cast<int16_t *>(&gBuf.out[0]);
            auto *const tick = reinterpret_cast<int32_t *>(&gBuf.out[1]);
            const uint32_t r = side == 0 ? original(&W(wThis), gC.time0, gC.time1, id, tick, int32_t(gC.ignore))
                                         : cLocomotableMotionBodies::FirstCollision(Self(), nullptr, gC.time0, gC.time1,
                                                                                    id, tick, int16_t(gC.ignore));
            Finish(outcome[side], r & 0xff);
            outcome[side].push_back(gMeets);
        }
        Same(ctx, outcome[0], outcome[1], "first_collision", seed);
    }
}
