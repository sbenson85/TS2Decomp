// Differential tests for cChannelFunctionHair's update, cIChannelFunction face slot 2 (0x9f1170;
// src/sg/cChannelFunctionHairUpdate.cpp, lane 261118g, row AN-2e). Fixtures: tests/anim_channels_fixture.h,
// tests/anim_channels_hair_fixture.h.
//
// Each case runs the original and ours on gObj (the 0xac-byte object; the update's `this` is its face at +0xa0), whose
// vtable is a copy of the class's first five slots: slot 4 (Integrate) a logging stand-in (AnimChannels_HairUpdate) or
// the real slots 1-4 (AnimChannels_HairUpdateRealSlots: the original's on the original side, ours on ours). One logging
// fake per pointer member, each answering per call as the case says and some changing the object (or the globals, or
// the memory an earlier answer points at) during the call:
//   +0x1c the settings' hair face: slots 10 (mode), 11 (the mass, st0), 12 (the placement), 15 (the anchor), 16 / 17
//         (unused answers), 19 (the flag in al), and 13 / 14 for the real Integrate
//   +0x18 the link: slots 4 / 5 answer one of two target blocks or null, per call
//   +0x20 / +0x24: slots 53 / 54 fill their buffer argument and answer it, another transform or the object's own +0x28
//   +0x74: slot 10 (st0, a double), +0x78: slot 8 (st0, a double; its five arguments logged)
// The update's globals (0x1065524..0x106555f) and Integrate's point tables (0x10f5c68..) are seeded and restored.
// Compared: the object's words, the targets', the answers' memory, the globals, the call log with the arguments (stack
// buffers handed to a fake logged by their contents where the update filled them first), the x87 control word and the
// MXCSR without its sticky flags.
//
// Since lane 261123c the update is a virtual member: our side calls the hook row's adapter (the face as `this`), and
// AnimChannels_HairUpdate_Slots runs the tests again with our side calling our compiler's function-face table's slot 2
// and, for the real slots, our primary table's slots 1-4.
#include "anim_channels_function_tables.h"
#include "anim_channels_hair_fixture.h"
#include "sg/cChannelFunctionHair.h"

#include <cmath>
#include <cstdio>

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;
using namespace hairfx;
using chfnfx::gOwnTables;
using chfnfx::Ours;

enum : unsigned { kSettings = 0, kLink, kOwner20, kOwner24, kLimiter, kNoise, kFakeCount };

constexpr uint32_t kObjTag = 0x0c000000, kTargetsTag = 0x0d000000, kAnswersTag = 0x0e000000, kGlobalsTag = 0x0f000000,
                   kTablesTag = 0x10000000;
constexpr uint32_t kGlobals = 0x1065524, kGlobalWords = 15; // 0x1065524..0x106555f
constexpr uint32_t kTables = 0x10f5c68, kTableWords = 36;
constexpr int32_t kNotStarted = int32_t(0x80000100u);

using UpdateFn = void(__thiscall *)(void *, int32_t);

uint32_t *GlobalWords() { return GameAddress<uint32_t>(kGlobals); }
uint32_t *TableWords() { return GameAddress<uint32_t>(kTables); }
struct SavedWords {
    uint32_t globals[kGlobalWords], tables[kTableWords];
    SavedWords()
    {
        std::memcpy(globals, GlobalWords(), sizeof(globals));
        std::memcpy(tables, TableWords(), sizeof(tables));
    }
    ~SavedWords()
    {
        std::memcpy(GlobalWords(), globals, sizeof(globals));
        std::memcpy(TableWords(), tables, sizeof(tables));
    }
};

// ---- the fixture's memory ----
alignas(16) uint8_t gObj[0xb0];
alignas(16) uint8_t gTargets[2][0xe0];
struct Answers {
    float transforms[3][8]; // what slots 53 / 54 copy or answer
    float placement[8];     // the settings' slot 12
    float anchor[4];        // slot 15
    float misc[8];          // slots 16 / 17
    float limits[2][4];     // slots 13 / 14 (the real Integrate)
};
alignas(16) Answers gAnswers;
void *gVt[5];

// ---- the case ----
enum Write : uint32_t { // what the fakes change during their calls
    kW19Started = 1u << 0,   // slot 19: +0xc (the first update's re-read)
    kW19Limiter = 1u << 1,   // slot 19: +0x74 (read after it)
    kW12Angular = 1u << 2,   // slot 12: +0x50 (read again after it)
    kW16Spring = 1u << 3,    // slot 16: +0x5c and the spring constant
    kW17Damping = 1u << 4,   // slot 17: +0x68 and the damping constant
    kW11Noise = 1u << 5,     // slot 11: +0x78 (read after it)
    kW8Object = 1u << 6,     // +0x78's slot 8: +0x2c (read again for the noise's frame), +0x7c.., g58 and g5c
    kWIntPlacement = 1u << 7, // Integrate: the placement (read again after it)
    kW10Placement = 1u << 8, // settings slot 10: the placement's y (read again after it)
    kW54Object = 1u << 9,    // slot 54: +0x44 / +0x50 / +0x28 (the old values are read before it)
    kW74Started = 1u << 10,  // +0x74's slot 10: +0xc
    kW15Anchor = 1u << 11,   // integrate: the anchor's x (read again for mode 0/2's second cross product)
    kW15Placement = 1u << 12, // settings slot 15: the placement's x and w (the pivot is loaded after it)
    kWLinkRead = 1u << 13,    // the link's slots 4 / 5: the placement's rotation and slot 53's last answer (both
                              // are read before the link is asked for its target)
    kW8Source = 1u << 14,     // +0x78's slot 8: +0x78 itself (read again for each sample)
};
struct Case {
    int32_t started, time;
    bool null20, null18, null1c, has74, has78;
    uint32_t flagWord; // slot 19's eax
    double limiter;    // +0x74's slot 10
    int32_t mode;
    double mass; // a float value: the real getter loads a float
    double noise[3];
    float integrateOut[3];
    uint32_t linkAnswers; // 2 bits per call: slot 4's (low byte) and slot 5's (next byte): 0 null, 1 / 2 a target
    uint32_t transformAnswers; // 2 bits per call: 0 the buffer, 1 / 2 transforms[1 / 2] as they are, 3 the object's +0x28
    uint32_t writes;
    // 0 drawn, 1 identity and the anchor against the offset (no flips), 2 a zero anchor (flips), 3 the facing edge:
    // identity, the offset 2^-14 on axis facingAxis and 0 on the others, the anchor there -0.0001f * 2^14, so the two
    // flip tests that sum over that axis meet exactly -0.0001f (every operation exact)
    unsigned placementKind;
    unsigned facingAxis;
    int phaseEdge;          // -1, else the axis whose period is float(dt) and phase 0: the phase reaches exactly 1
    unsigned placementAt;   // 0 gAnswers.placement, 1 the object's +0x44 (aliasing the velocities and the offset)
    unsigned anchorAt;      // 0 gAnswers.anchor, 1 the object's +0x5c
    unsigned transformKind; // 0 drawn, 1 the same identity as the object's (no turn), 2 a turn near the old one
    bool nanPair;
    // at rest: no turn, a zero anchor (every flip taken), zero angular velocity, offset and speed, each zero of a
    // drawn sign: the acceleration's terms are zeros whose signs the flips and negations decide
    bool rest;
};
Case gCase;
uint32_t gCalls[8]; // per kind of call: how many so far (indexes the per-call answers)
uint8_t *gLastAt;   // slot 53's last answer

float Ordinary(std::mt19937 &rng, float scale) { return float(int32_t(rng() % 20001) - 10000) / 10000.0f * scale; }
float Mostly(std::mt19937 &rng, float scale) { return rng() % 7 ? Ordinary(rng, scale) : SomeFloat(rng); }
uint32_t Nan(std::mt19937 &rng, bool negative) { return (negative ? 0xffc00000u : 0x7fc00000u) | (rng() & 0x3fffff); }

void Normalise(float *q)
{
    double s = 0;
    for (int i = 0; i < 4; ++i) s += double(q[i]) * q[i];
    if (s == 0) q[3] = 1, s = 1;
    for (int i = 0; i < 4; ++i) q[i] = float(q[i] / std::sqrt(s));
}
// A transform: translation then quaternion (x, y, z, w).
void DrawTransform(std::mt19937 &rng, float *t)
{
    for (int k = 0; k < 3; ++k) t[k] = Mostly(rng, 3.0f);
    for (int k = 3; k < 7; ++k) t[k] = Ordinary(rng, 1.0f);
    Normalise(t + 3);
    if (rng() % 9 == 0) t[3 + rng() % 4] = SomeFloat(rng);
    if (rng() % 15 == 0) t[6] = rng() % 2 ? 1.0f : -1.0f, t[3] = t[4] = t[5] = 0.0f;
}

double DrawSt0(std::mt19937 &rng, double around)
{
    switch (rng() % 8) {
    case 0: return around;
    case 1: return around + std::ldexp(1.0, -30) * (int32_t(rng() % 7) - 3); // between floats: rounded by RC
    case 2: return double(SomeFloat(rng));
    case 3: return std::ldexp(double(int32_t(rng() % 2001) - 1000), -int(rng() % 40)) + std::ldexp(1.0, -45);
    default: return around * (0.5 + double(rng() % 1000) / 1000.0) + std::ldexp(1.0, -40);
    }
}

void DrawCase(std::mt19937 &rng, Case &c)
{
    c = Case{};
    switch (rng() % 6) { // the last update's time
    case 0: c.started = kNotStarted; break;
    case 1: c.started = int32_t(0x80000000u + rng() % 0x100); break; // below the marker: never the early return
    case 2: c.started = int32_t(0x7fffff00u + rng() % 0x100); break;
    default: c.started = int32_t(rng() % 1000000); break;
    }
    int32_t dt;
    switch (rng() % 8) {
    case 0: dt = 0; break;
    case 1: dt = -int32_t(rng() % 1000 + 1); break;
    case 2: dt = 1; break;
    case 3: dt = int32_t(rng() % 5000); break;
    case 4: dt = int32_t(100000 + rng() % 900000); break;
    default: dt = int32_t(rng() % 100 + 1); break;
    }
    c.time = int32_t(uint32_t(c.started) + uint32_t(dt));
    c.null20 = rng() % 14 == 0;
    c.null18 = rng() % 14 == 0;
    c.null1c = rng() % 14 == 0;
    c.has74 = rng() % 2;
    c.has78 = rng() % 3 != 0;
    // A step that would take the noise phases past 2^24 never ends (ORIGINAL-BUG in the source): none is drawn.
    const int32_t stepTaken = int32_t(uint32_t(c.time) - uint32_t(c.started));
    if (stepTaken > 2000000 || stepTaken < -2000000) c.has78 = false;
    c.flagWord = (uint32_t(rng()) & 0xffffff00u) | (rng() % 4 == 0 ? 1u + rng() % 255 : 0u);
    c.limiter = DrawSt0(rng, 1.25);
    static const int32_t kModes[] = {0, 1, 2, 0, 1, 2, 3, -1, 0x100};
    c.mode = kModes[rng() % std::size(kModes)];
    c.mass = rng() % 5 ? double(float(0.1 + double(rng() % 1000) / 100.0)) : double(SomeFloat(rng));
    for (double &n : c.noise) n = DrawSt0(rng, 0.3);
    for (float &f : c.integrateOut) f = Mostly(rng, 2.0f);
    c.linkAnswers = uint32_t(rng());
    if (rng() % 3) c.linkAnswers |= 0x0505; // mostly targets on the first calls
    c.transformAnswers = uint32_t(rng());
    if (rng() % 2) c.transformAnswers &= ~0xffu; // mostly the buffer
    c.writes = rng() % 3 ? 0u : uint32_t(rng()) & 0x7fff;
    static const unsigned kPlacementKinds[] = {0, 0, 0, 0, 1, 1, 2, 3};
    c.placementKind = kPlacementKinds[rng() % 8];
    c.facingAxis = rng() % 3;
    c.phaseEdge = rng() % 6 == 0 && dt > 0 && dt < (1 << 24) ? int(rng() % 3) : -1;
    c.placementAt = rng() % 6 == 0;
    c.anchorAt = rng() % 8 == 0;
    c.transformKind = rng() % 3;
    c.nanPair = rng() % 8 == 0;
    c.rest = !c.nanPair && rng() % 10 == 0;
    if (c.rest) c.transformKind = 1, c.placementKind = 2;
    if (c.nanPair && rng() % 2) // two noise samples different NaNs (against the anchor's and the offset's NaNs)
        c.noise[0] = double(Float(Nan(rng, false))), c.noise[1] = double(Float(Nan(rng, true)));
    if (c.nanPair && rng() % 2) // the three angles different NaNs: the half-angle products take two each
        for (float &f : c.integrateOut) f = Float(Nan(rng, rng() % 2));
}

// Fills the memory the case reads, from its own generator (the same on both sides).
void Fill(std::mt19937 &rng, const Case &c)
{
    for (size_t i = 0; i < sizeof(gObj); i += 4) Put(gObj + i, uint32_t(rng()));
    for (auto &t : gTargets)
        for (size_t i = 0; i < sizeof(t); i += 4) Put(t + i, uint32_t(rng()));
    float state[19];
    DrawTransform(rng, state);
    for (int k = 7; k < 19; ++k) state[k] = Mostly(rng, 2.0f); // velocities, offset, speed
    std::memcpy(gObj + 0x28, state, sizeof(state));
    for (int k = 0; k < 3; ++k) Put(gObj + 0x7c + 4 * k, uint32_t(rng() % 1000));
    for (int k = 0; k < 3; ++k) {
        float s;
        switch (rng() % 8) {
        case 0: s = float(rng() % 4000) / 1000.0f + 1.0f; break; // carries at once
        case 1: s = rng() % 2 ? Float(Nan(rng, false)) : Float(0xff800000u); break;
        case 2: s = rng() % 2 ? -0.0f : Float(1 + rng() % 0x7fffff); break;
        default: s = float(rng() % 1000) / 1000.0f; break;
        }
        std::memcpy(gObj + 0x88 + 4 * k, &s, 4);
    }
    for (auto &t : gAnswers.transforms) DrawTransform(rng, t);
    if (c.transformKind == 1) { // the object's and the answers' rotations the same identity: no turn
        static const float kId[4] = {0, 0, 0, 1};
        std::memcpy(gObj + 0x34, kId, 16);
        for (auto &t : gAnswers.transforms) std::memcpy(t + 3, kId, 16);
    } else if (c.transformKind == 2) { // a turn near the old one
        for (auto &t : gAnswers.transforms) {
            std::memcpy(t + 3, gObj + 0x34, 16);
            for (int k = 3; k < 7; ++k) t[k] += Ordinary(rng, 0.05f);
            Normalise(t + 3);
        }
    }
    DrawTransform(rng, gAnswers.placement);
    for (int k = 0; k < 3; ++k) gAnswers.anchor[k] = Mostly(rng, 1.0f);
    if (c.placementKind == 1) {
        gAnswers.placement[3] = gAnswers.placement[4] = gAnswers.placement[5] = 0.0f, gAnswers.placement[6] = 1.0f;
        for (int k = 0; k < 3; ++k) {
            gAnswers.placement[k] = Ordinary(rng, 1.0f) + (rng() % 2 ? 0.5f : -0.5f);
            gAnswers.anchor[k] = -2.0f * gAnswers.placement[k];
        }
    } else if (c.placementKind == 2) {
        gAnswers.anchor[0] = gAnswers.anchor[1] = gAnswers.anchor[2] = 0.0f;
    } else if (c.placementKind == 3) {
        gAnswers.placement[3] = gAnswers.placement[4] = gAnswers.placement[5] = 0.0f, gAnswers.placement[6] = 1.0f;
        for (int k = 0; k < 3; ++k) gAnswers.placement[k] = 0.0f;
        gAnswers.placement[c.facingAxis] = 1.0f / 16384.0f;
        gAnswers.anchor[c.facingAxis] = -0.0001f * 16384.0f;
    }
    for (float &f : gAnswers.misc) f = Float(uint32_t(rng()));
    for (int l = 0; l < 2; ++l)
        for (float &f : gAnswers.limits[l]) f = rng() % 6 ? (l ? 1.0f : -1.0f) * float(rng() % 4000 + 1) / 1000.0f : SomeFloat(rng);
    // the globals: spring, damping, mode 1's two, the noise periods (never tiny: the phases stay finite), the noise's
    // third arguments, the offset, the fourth argument (floats) and the fifth (a word)
    float g[kGlobalWords];
    g[0] = rng() % 6 ? float(rng() % 1000 + 1) / 10.0f : SomeFloat(rng);
    g[1] = rng() % 6 ? float(rng() % 1000 + 1) / 100.0f : SomeFloat(rng);
    g[2] = Mostly(rng, 50.0f);
    g[3] = Mostly(rng, 5.0f);
    for (int k = 4; k < 7; ++k) g[k] = rng() % 10 ? float(50 + rng() % 950) : Float(Nan(rng, rng() % 2));
    if (c.phaseEdge >= 0) { // dt / period exactly 1 on a zero phase: the carry at exactly 1.0
        g[4 + c.phaseEdge] = float(int32_t(uint32_t(c.time) - uint32_t(c.started)));
        Put(gObj + 0x88 + 4 * c.phaseEdge, 0u);
    }
    for (int k = 7; k < 14; ++k) g[k] = Mostly(rng, 1.0f);
    std::memcpy(GlobalWords(), g, sizeof(g));
    GlobalWords()[14] = uint32_t(rng());
    for (uint32_t t = 0; t < kTableWords; ++t) {
        const float sign = (t / 9) % 2 ? 1.0f : -1.0f;
        const float f = rng() % 8 ? sign * float(rng() % 5000 + 1) / 1000.0f : SomeFloat(rng);
        std::memcpy(TableWords() + t, &f, 4);
    }
    if (c.rest)
        for (uint32_t off = 0x50; off < 0x74; off += 4) Put(gObj + off, rng() % 2 ? 0x80000000u : 0u);
    if (c.nanPair) { // NaNs of different payloads meeting: velocity minus old velocity, damping plus spring, the noise
        Put(gObj + 0x44, Nan(rng, false));                    // the old linear velocity
        Put(&gAnswers.transforms[0][0], Nan(rng, true));      // the new translation: the new velocity NaN
        Put(&gAnswers.transforms[1][0], Nan(rng, false));
        Put(gObj + 0x5c, Nan(rng, false));                    // the offset: the spring
        Put(gObj + 0x68, Nan(rng, true));                     // the speed: the damping
        Put(gObj + 0x88, Nan(rng, false));                    // the phase; the period
        GlobalWords()[4] = Nan(rng, true);
        Put(gObj + 0x50, Nan(rng, true));                     // the old angular velocity
        if (rng() % 2) Put(gObj + 0x54, Nan(rng, true));      // and its y: the second flip negates a NaN
        if (rng() % 2) { // a NaN turn (the angular velocity) against a NaN placement offset: the cross products
            for (auto &t : gAnswers.transforms) Put(&t[4], Nan(rng, false));
            if (!c.placementAt) Put(&gAnswers.placement[2], Nan(rng, true));
        }
        if (rng() % 2) { // a NaN anchor and a NaN noise offset against the samples
            if (!c.anchorAt) Put(&gAnswers.anchor[1], Nan(rng, false));
            GlobalWords()[11] = Nan(rng, true);
        }
    }
}

uint32_t Next(unsigned kind) { return gCalls[kind]++; }
float *Placement() { return gCase.placementAt ? reinterpret_cast<float *>(gObj + 0x44) : gAnswers.placement; }
float *Anchor() { return gCase.anchorAt ? reinterpret_cast<float *>(gObj + 0x5c) : gAnswers.anchor; }

// ---- the fakes' slots ----
// settings slot 19: the flag word; may change +0xc and +0x74
uint32_t Flag(svcfx::Obj *, uint32_t *)
{
    if (gCase.writes & kW19Started) Put(gObj + 0xc, gCase.started == kNotStarted ? 0x1234u : uint32_t(kNotStarted));
    if (gCase.writes & kW19Limiter) PutP(gObj + 0x74, gCase.has74 ? nullptr : &F(kLimiter));
    return gCase.flagWord;
}
uint32_t Mode(svcfx::Obj *, uint32_t *)
{
    if (gCase.writes & kW10Placement) Put(Placement() + 1, 0x3f000000u + (gCase.writes >> 4));
    return uint32_t(gCase.mode);
}
uint32_t PlacementSlot(svcfx::Obj *, uint32_t *)
{
    Next(7);
    if (gCase.writes & kW12Angular) Put(gObj + 0x54, 0x40400000u);
    return P(Placement());
}
uint32_t AnchorSlot(svcfx::Obj *, uint32_t *)
{
    if (gCase.writes & kW15Placement) Put(Placement() + 0, 0x3f600000u), Put(Placement() + 6, 0x3f000000u);
    return P(Anchor());
}
uint32_t Unused16(svcfx::Obj *, uint32_t *)
{
    if (gCase.writes & kW16Spring) Put(gObj + 0x60, 0xbfc00000u), GlobalWords()[0] = 0x41200000u;
    return P(gAnswers.misc);
}
uint32_t Unused17(svcfx::Obj *, uint32_t *)
{
    if (gCase.writes & kW17Damping)
        Put(gObj + 0x6c, 0x3e800000u), GlobalWords()[1] = 0x40a00000u, GlobalWords()[0] = 0x41700000u; // mode 1 reads the spring constant again
    return P(gAnswers.misc + 4);
}
double __fastcall Mass(svcfx::Obj *self, void *)
{
    svcfx::Ev(0x8b00 | 11);
    svcfx::Ev(self->id);
    if (gCase.writes & kW11Noise) PutP(gObj + 0x78, gCase.has78 ? nullptr : &F(kNoise));
    return gCase.mass;
}
double __fastcall Limiter(svcfx::Obj *self, void *)
{
    svcfx::Ev(0x8b00 | 10);
    svcfx::Ev(self->id);
    if (gCase.writes & kW74Started) Put(gObj + 0xc, uint32_t(kNotStarted));
    return gCase.limiter;
}
double __fastcall NoiseSample(svcfx::Obj *self, void *, int32_t steps, float phase, float third, float fourth,
                              uint32_t fifth)
{
    const uint32_t call = Next(6);
    svcfx::Ev(0x8b00 | 8);
    svcfx::Ev(self->id);
    svcfx::Ev(uint32_t(steps));
    svcfx::Ev(Bits(phase));
    svcfx::Ev(Bits(third));
    svcfx::Ev(Bits(fourth));
    svcfx::Ev(fifth);
    if (gCase.writes & kW8Object) {
        Put(gObj + 0x2c + 4 * (call % 3), 0x3f400000u + call);
        Put(gObj + 0x7c + 4 * ((call + 1) % 3), 0x100u + call);
        GlobalWords()[13] = 0x3e000000u + call;
        GlobalWords()[14] ^= 0x10001u;
    }
    if ((gCase.writes & kW8Source) && call == 0) PutP(gObj + 0x78, &F(kLimiter)); // the next sample asks this one
    return gCase.noise[call % 3];
}
// The link's slots 4 / 5: a target or null, per call. Only the first update's first call of each is tested for null;
// every other answer is stored through unchecked (in both), so it is always a target.
uint32_t LinkAnswer(unsigned slot)
{
    const uint32_t call = Next(slot);
    if (gCase.writes & kWLinkRead) {
        Put(Placement() + 3 + call % 4, 0x3e400000u + call);
        if (gLastAt) Put(gLastAt + 0xc, 0x3ec00000u + call);
    }
    const uint32_t pick = gCase.linkAnswers >> ((slot == 5 ? 8 : 0) + 2 * (call & 3)) & 3;
    const bool mayBeNull = call == 0 && gCalls[7] == 0; // (the main path asks for the placement first)
    if (pick == 0 || pick == 3) return mayBeNull ? 0u : P(gTargets[call & 1]);
    return P(gTargets[pick - 1]);
}
uint32_t Link4(svcfx::Obj *, uint32_t *) { return LinkAnswer(4); }
uint32_t Link5(svcfx::Obj *, uint32_t *) { return LinkAnswer(5); }
// Slots 53 / 54: the buffer filled from a transform; the answer the buffer, a transform or the object's own +0x28.
uint32_t TransformAnswer(unsigned kind, uint32_t *args)
{
    const uint32_t call = Next(kind);
    const uint32_t pick = gCase.transformAnswers >> ((kind == 3 ? 16 : 0) + 2 * (call & 7)) & 3;
    void *const buffer = reinterpret_cast<void *>(uintptr_t(args[0]));
    std::memcpy(buffer, gAnswers.transforms[call % 3], 28);
    if (kind == 2 && (gCase.writes & kW54Object)) {
        Put(gObj + 0x44, 0x3f800000u + call);
        Put(gObj + 0x58, 0xbf800000u + call);
        Put(gObj + 0x28, 0x40000000u + call);
    }
    uint8_t *const answer = pick == 0   ? static_cast<uint8_t *>(buffer)
                            : pick == 3 ? gObj + 0x28
                                        : reinterpret_cast<uint8_t *>(gAnswers.transforms[pick]);
    if (kind == 3) gLastAt = answer;
    return P(answer);
}
uint32_t AttachTransform(svcfx::Obj *, uint32_t *args) { return TransformAnswer(2, args); }
uint32_t Transform53(svcfx::Obj *, uint32_t *args) { return TransformAnswer(3, args); }

void LogThis(void *self) { svcfx::Ev(self == gObj ? 1u : 0xbad); }
// Integrate's stand-in: logs its arguments (out by its record only: the update has not filled it), writes out, may
// change the placement and the anchor, answers a pointer that is not out.
float *__fastcall IntegrateStandIn(void *self, void *, float *out, float dt, const float *accel, int32_t i)
{
    svcfx::Ev(0x7004);
    LogThis(self);
    svcfx::Ev(svcfx::Norm(P(out)));
    svcfx::Ev(Bits(dt));
    LogVec(accel);
    svcfx::Ev(uint32_t(i));
    for (int k = 0; k < 3; ++k) out[k] = gCase.integrateOut[k];
    if (gCase.writes & kWIntPlacement) Put(Placement() + 0, 0x3fa00000u), Put(Placement() + 4, 0x3e000000u);
    if (gCase.writes & kW15Anchor) Put(Anchor(), 0x3f200000u);
    return gAnswers.misc;
}

static const char *const kPaths[] = {
    "early return",     "null +0x20",       "null +0x18",        "null +0x1c",       "first, slot 5 target",
    "first, slot 4 target", "first, no target", "first time, inactive", "limiter above",  "limiter not above",
    "no turn",          "turn",             "mode 0",            "mode 1",           "mode 2",
    "other mode",       "noise",            "noise carry",       "mode 1 inactive",  "mode 0/2 inactive",
    "no flips",         "all flips",        "x87 24 bits",       "x87 53 bits",      "x87 64 bits",
    "step 0 or less, run", "answer the buffer", "answer a transform", "answer the object's +0x28", "nan pair",
    "placement in the object", "anchor in the object", "flag word with al 0, high bits set", "facing edge, mode 0/2",
    "phase exactly 1", "slot 15 changes the placement"};
using UpdatePaths = Paths<std::size(kPaths)>;

void CountPaths(UpdatePaths &paths, const Case &c, const Env &env, const Blob &calls)
{
    paths.Hit(22 + env.pc);
    const int32_t dt = int32_t(uint32_t(c.time) - uint32_t(c.started));
    if (dt < 1 && c.started > kNotStarted) return paths.Hit(0);
    if (c.null20) return paths.Hit(1);
    if (c.null18) return paths.Hit(2);
    if (c.null1c) return paths.Hit(3);
    const bool flag = (c.flagWord & 0xff) != 0;
    if (!flag && c.flagWord) paths.Hit(32);
    if (c.writes & (kW19Started | kW19Limiter | kW74Started)) return; // the rest of the plan no longer holds
    if (c.has74) paths.Hit(c.limiter > 1.25 ? 8 : 9); // (rounding may say otherwise near 1.25: both counted often)
    const bool active = !flag && !(c.has74 && float(c.limiter) > 1.25f);
    if (c.started == kNotStarted && active) {
        const uint32_t five = c.linkAnswers >> 8 & 3, four = c.linkAnswers & 3;
        paths.Hit(five == 1 || five == 2 ? 4 : four == 1 || four == 2 ? 5 : 6);
        return;
    }
    if (c.started == kNotStarted) paths.Hit(7);
    if (dt < 1) paths.Hit(25);
    const uint32_t pick = c.transformAnswers >> 16 & 3;
    (void)calls;
    paths.Hit(26 + (pick == 0 ? 0 : pick == 3 ? 2 : 1));
    if (c.transformKind == 1 && pick != 3 && !(c.writes & kW54Object) && !c.nanPair) paths.Hit(10);
    if (c.transformKind == 2 && !c.nanPair) paths.Hit(11);
    if (c.nanPair) paths.Hit(29);
    if (c.placementAt) paths.Hit(30);
    if (c.anchorAt) paths.Hit(31);
    if (!c.placementAt && !c.anchorAt && !(c.writes & kW10Placement)) {
        if (c.placementKind == 1) paths.Hit(20);
        if (c.placementKind == 2) paths.Hit(21);
        if (c.placementKind == 3 && !(c.writes & kW15Placement) && (c.mode == 0 || c.mode == 2)) paths.Hit(33);
    }
    if (c.writes & kW15Placement) paths.Hit(35);
    const bool noise = c.has78 != bool(c.writes & kW11Noise);
    if (noise) {
        paths.Hit(16);
        if (c.phaseEdge >= 0 && !c.nanPair) paths.Hit(34);
        for (int k = 0; k < 3; ++k) {
            float s;
            std::memcpy(&s, gObj + 0x88 + 4 * k, 4);
            if (s >= 1.0f) { paths.Hit(17); break; }
        }
    }
    if (c.mode == 0) paths.Hit(12);
    else if (c.mode == 1) paths.Hit(13);
    else if (c.mode == 2) paths.Hit(14);
    else paths.Hit(15);
    if (!active && c.mode == 1) paths.Hit(18);
    if (!active && (c.mode == 0 || c.mode == 2)) paths.Hit(19);
}

// One case on one side. `stand`: Integrate's stand-in, else the side's real slots 1-4.
void Run(difftest::Context &ctx, bool stand, int side, uint32_t seed, Blob &o, UpdatePaths *paths)
{
    std::mt19937 rng(seed * 7 + (stand ? 3 : 5));
    DrawCase(rng, gCase);
    const Env env = DrawEnv(rng);
    Fill(rng, gCase);
    std::memset(gCalls, 0, sizeof(gCalls));

    StartSide();
    svcfx::AddRange(gObj, sizeof(gObj), kObjTag);
    svcfx::AddRange(gTargets, sizeof(gTargets), kTargetsTag);
    svcfx::AddRange(&gAnswers, sizeof(gAnswers), kAnswersTag);
    svcfx::AddRange(GlobalWords(), kGlobalWords * 4, kGlobalsTag);
    svcfx::AddRange(TableWords(), kTableWords * 4, kTablesTag);
    svcfx::Obj &settings = F(kSettings);
    settings.Set(10, "", 0u, &Mode);
    settings.Set(11, 0);
    settings.table[11] = reinterpret_cast<void *>(&Mass);
    settings.Set(12, "", 0u, &PlacementSlot);
    settings.Set(13, "", P(gAnswers.limits[0]));
    settings.Set(14, "", P(gAnswers.limits[1]));
    settings.Set(15, "", 0u, &AnchorSlot);
    settings.Set(16, "", 0u, &Unused16);
    settings.Set(17, "", 0u, &Unused17);
    settings.Set(19, "", 0u, &Flag);
    F(kLink).Set(4, "", 0u, &Link4);
    F(kLink).Set(5, "", 0u, &Link5);
    F(kOwner24).Set(54, "p", 0u, &AttachTransform);
    F(kOwner20).Set(53, "p", 0u, &Transform53);
    F(kLimiter).Set(10, 0);
    F(kLimiter).table[10] = reinterpret_cast<void *>(&Limiter);
    F(kNoise).Set(8, 0);
    F(kNoise).table[8] = reinterpret_cast<void *>(&NoiseSample);
    F(kLimiter).Set(8, 0);
    F(kLimiter).table[8] = reinterpret_cast<void *>(&NoiseSample);
    gLastAt = nullptr;

    Put(gObj + 0xc, uint32_t(gCase.started));
    PutP(gObj + 0x18, gCase.null18 ? nullptr : &F(kLink));
    PutP(gObj + 0x1c, gCase.null1c ? nullptr : &F(kSettings));
    PutP(gObj + 0x20, gCase.null20 ? nullptr : &F(kOwner20));
    PutP(gObj + 0x24, &F(kOwner24));
    PutP(gObj + 0x74, gCase.has74 ? &F(kLimiter) : nullptr);
    PutP(gObj + 0x78, gCase.has78 ? &F(kNoise) : nullptr);

    const UpdateFn original = ctx.Original<UpdateFn>(0x9f1170);
    const UpdateFn ours = reinterpret_cast<UpdateFn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Update), 0xe64428, 2));
    gVt[0] = nullptr;
    if (stand) {
        gVt[1] = gVt[2] = gVt[3] = nullptr;
        gVt[4] = reinterpret_cast<void *>(&IntegrateStandIn);
    } else if (side == 0) {
        gVt[1] = ctx.Original<void *>(0x9f22c0);
        gVt[2] = ctx.Original<void *>(0x9f2250);
        gVt[3] = ctx.Original<void *>(0x9f26f0);
        gVt[4] = ctx.Original<void *>(0x9f2a80);
    } else {
        gVt[1] = Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::ZeroBelow), 0xe64400, 1);
        gVt[2] = Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Clamp), 0xe64400, 2);
        gVt[3] = Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::SpringAxis), 0xe64400, 3);
        gVt[4] = Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Integrate), 0xe64400, 4);
    }
    PutP(gObj, gVt);
    // Our compiler's face slot is a vtordisp thunk that reads the word before the face: in the slots test it is 0 (as
    // the constructor leaves it) on both sides.
    if (gOwnTables) Put(gObj + 0x9c, 0u);
    if (paths) CountPaths(*paths, gCase, env, svcfx::gEv); // (before the call: the plan's inputs)
    InEnv(env, o, [&] { (side ? ours : original)(gObj + 0xa0, gCase.time); });
    Words(o, gObj, 0xac);
    Words(o, gTargets, sizeof(gTargets));
    Words(o, &gAnswers, sizeof(gAnswers));
    Words(o, GlobalWords(), kGlobalWords * 4);
    Words(o, TableWords(), kTableWords * 4);
    o.insert(o.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    for (uint32_t n : gCalls) o.push_back(n);
}

void Test(difftest::Context &ctx, bool stand)
{
    Scope scope;
    SavedWords saved;
    UpdatePaths paths{kPaths};
    const char *const what = stand ? "update (Integrate stand-in)" : "update (real slots)";
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Run(ctx, stand, side, seed, outcome[side], side ? &paths : nullptr);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}

} // namespace

DIFF_TEST(AnimChannels_HairUpdate, 0x9f1170) { Test(ctx, true); }
DIFF_TEST(AnimChannels_HairUpdateRealSlots, 0x9f1170) { Test(ctx, false); }

// Our side through our compiler's tables (the function face's slot 2; our primary's slots 1-4 for the real slots).
DIFF_TEST(AnimChannels_HairUpdate_Slots, 0x9f1170)
{
    const chfnfx::OwnTables own;
    Test(ctx, true);
    Test(ctx, false);
}
