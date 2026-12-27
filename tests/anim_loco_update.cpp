// Differential tests of nGZSceneDBAnim::cLocoCycle's update (face slot 0, body 0xa0aba0 behind the image's vtordisp
// thunk 0xa0ab8e; lane 261119h, row AN-4d) and of the counted pointer assignment it uses (0x26bdc0). Fixture:
// tests/anim_loco_update_fixture.h. The update is called through the cycle's face vtable copy (slot 0: the image's
// thunk on the original's side, ours through the same adjustment on ours); the cycle set, the target, the animations,
// +0x7c, the inner cycles and the instances are nodes, or a real cLocoCycle as the inner cycle, +0x7c or the linked one.
//
// Narrowing (docs/verification.md): no callee changes a vtable pointer (the cycle's primary one, an instance face's) during
// the update. The original reads slot 1 of the cycle (PlayAnimation) and slot 19 of an instance face (SetRate) before
// the Rate() calls that make their arguments, and calls the pointer read; ours are plain virtual calls, which read it
// after. Only an object changing class inside a getter could show the difference.
#include "anim_loco_update_fixture.h"

namespace {

using namespace lufx;
using nGZSceneDBAnim::CountedPointer;

// The nodes' roles.
constexpr unsigned kSet = 0, kSetFace2 = 1, kTarget = 2, kMain = 3, kSide = 6, kRef7c = 8, kCycle = 9, kOwnFace2 = 11,
                   kInst = 12, kInsts = 8;
constexpr uint32_t kNone = 0x7fffff00u;

bool gOdd = false;
// A float: mostly round values near the update's working range, some drawn, one in eight an edge value.
uint32_t Nice(std::mt19937 &rng)
{
    static const float k[] = {0.f, 0.5f, 1.f, 2.f, 3.f, 0.25f, 0.75f, -0.5f, -1.f, 1.5f, 4.f, 10.f, 100.f, 0.001f,
                              0.0005f, -0.f, 0.6f, 55.f, -2.f, 0.1f, 0.500001f, 0.5000005f};
    const unsigned p = rng() % 8;
    if (p < 5) return Bits(k[rng() % std::size(k)]);
    if (p < 7) return Bits(float(int(rng() % 2001) - 1000) / 250.0f);
    gOdd = true;
    return EdgeBits(rng);
}
// NaN, infinity or denormal.
bool OddBits(uint32_t w) { return (w & 0x7f800000u) == 0x7f800000u || ((w & 0x7f800000u) == 0 && (w & 0x7fffffu)); }
float NiceF(std::mt19937 &rng) { return std::bit_cast<float>(Nice(rng)); }
// A time near `base`.
uint32_t Near(std::mt19937 &rng, float base)
{
    static const float d[] = {-2.f, -1.f, -0.5f, 0.f, 0.25f, 0.5f, 1.f, 2.f, 3.f, 5.f, -0.25f, 0.125f};
    if (rng() % 6 == 0) return Nice(rng);
    return Bits(base + d[rng() % std::size(d)]);
}
// A float slot's answers (all four calls): a float's value as a double, sometimes wider; one in three slots loaded
// from a float.
void AnsFloats(unsigned n, unsigned sub, unsigned slot, std::mt19937 &rng, auto &&draw)
{
    const bool asFloat = rng() % 3 == 0;
    gAnsFloat[n][sub][slot] = asFloat;
    for (unsigned k = 0; k < kAnswers; ++k) {
        const uint32_t bits = draw();
        if (asFloat) gAns[n][sub][slot][k] = bits;
        else AnsD(n, sub, slot, k, rng() % 6 ? double(std::bit_cast<float>(bits)) : ptfx::WideNear(rng, bits));
    }
}
void AnsNice(unsigned n, unsigned sub, unsigned slot, std::mt19937 &rng)
{
    AnsFloats(n, sub, slot, rng, [&] { return Nice(rng); });
}
// A byte answer: its low byte 0 one in `zeroOneIn`, else 1 or 0x80; the upper bytes drawn.
uint32_t Byte(std::mt19937 &rng, unsigned zeroOneIn)
{
    const uint32_t upper = rng() % 2 ? rng() & 0xffffff00u : 0;
    return upper | (rng() % zeroOneIn == 0 ? 0 : rng() % 3 ? 1 : 0x80);
}
void AnsBytes(unsigned n, unsigned sub, unsigned slot, std::mt19937 &rng, unsigned zeroOneIn)
{
    for (unsigned k = 0; k < kAnswers; ++k) AnsI(n, sub, slot, k, Byte(rng, zeroOneIn));
}
void AnsInts(unsigned n, unsigned sub, unsigned slot, std::mt19937 &rng, auto &&draw)
{
    for (unsigned k = 0; k < kAnswers; ++k) AnsI(n, sub, slot, k, draw());
}

bool RunKind(uint32_t kind) { return kind - 100u < 100u; }
bool StillKind(uint32_t kind) { return kind == 6 || kind == 7 || RunKind(kind); }

// The case's real cLocoCycle (an inner cycle, +0x7c or the linked one): a registered block of drawn floats, its
// tables and its inner word (null, or a cycle node).
uint8_t *PlaceReal(std::mt19937 &fill, std::mt19937 &draw)
{
    uint8_t *at = nullptr;
    Building([&] { at = static_cast<uint8_t *>(NewStub(cLocoCycle::kSize)); });
    for (uint32_t off = 0; off < cLocoCycle::kSize; off += 4) Put(at + off, Nice(fill));
    Put(at + 8, 1 + fill() % 4);
    PutP(at, gCycPrimVt);
    PutP(at + 4, GameAddress<int32_t>(kCycleVbt));
    Put(at + 0x94, 0), PutP(at + 0x98, gCycUnkVt);
    Put(at + 0x9c, 0), PutP(at + 0xa0, gCycFaceVt);
    PutP(at + 0xa4, GameAddress<void>(kCycleFaceVbt));
    for (uint32_t off : {0x0cu, 0x10u, 0x14u, 0x18u, 0x6cu, 0x70u, 0x74u, 0x78u, 0x7cu, 0x80u}) Put(at + off, 0);
    Put(at + 0x84, draw() % 4 ? 0 : P(Face(kCycle + draw() % 2)));
    return at;
}

// What a case changes from a callee (gMutate): a float or word member, an instance pointer, the counter, the cycle's
// vbptr, the set's or an instance's vbptr, the inner cycle, a counted member, a weight.
struct Mutation {
    uint8_t *at = nullptr;
    uint32_t value = 0;
};
Mutation DrawMutation(std::mt19937 &rng, uint8_t *obj)
{
    switch (rng() % 9) {
    case 0: return {obj + 0x1c + 4 * (rng() % 20), Nice(rng)};
    case 1: return {obj + 0x6c + 4 * (rng() % 4), P(Prim(kInst + rng() % kInsts))};
    case 2: return {obj + 0x88, rng() % 2 ? kNone : uint32_t(1000 + rng() % 300)};
    case 3: return {obj + 4, P(gCycVbt[rng() % 2])};
    case 4: return {reinterpret_cast<uint8_t *>(&gNodes[kSet].vbptr), P(gNodes[kSet].alt)};
    case 5: {
        const unsigned n = kInst + rng() % kInsts;
        return {reinterpret_cast<uint8_t *>(&gNodes[n].vbptr), P(gNodes[n].alt)};
    }
    case 6: return {obj + 0x84, rng() % 2 ? 0u : P(Face(kCycle + rng() % 2))};
    case 7: {
        const uint32_t off = 0x0c + 4 * (rng() % 4);
        if (off >= 0x14 && rng() % 2) return {obj + off, 0u}; // the side pair's animations may go (read once each)
        return {obj + off, P(Prim(off < 0x14 ? kMain + rng() % 3 : kSide + rng() % 2))};
    }
    default: return {obj + 0x8c + 4 * (rng() % 2), Nice(rng)};
    }
}

// A churned word (ArmChurn) and its four values: the flags byte's word, the primary vtable, a float member, a weight,
// an instance, the counter, a counted member, the vbptr, the inner cycle; pointers never null (but the inner cycle's).
struct Churn {
    uint8_t *at;
    uint32_t values[4];
};
Churn DrawChurn(std::mt19937 &rng, uint8_t *obj)
{
    Churn c{};
    const unsigned pick = rng() % 12;
    if (pick >= 10) { // the words handed to PlayAnimation (a6, a7, a12, a14), read against the calls before it
        static const uint32_t kPlayWords[] = {0x28, 0x2c, 0x30, 0x68};
        c.at = obj + kPlayWords[rng() % 4];
        for (uint32_t &v : c.values) v = Nice(rng);
        return c;
    }
    if (pick == 9) { // a main instance's face table (vtable read against its calls)
        const uint32_t inst = Word(obj + 0x6c + 4 * (rng() % 2));
        const unsigned n = inst ? (inst - P(Prim(0))) / sizeof(Node) : kInst + rng() % kInsts;
        c.at = reinterpret_cast<uint8_t *>(&gNodes[n].face);
        for (uint32_t &v : c.values) rng(), v = Word(c.at); // held (file header); the draw keeps the case stream
        return c;
    }
    static const uint32_t kFirst[] = {0x54, 0, 0x1c, 0x8c, 0x6c, 0x88, 0x0c, 4, 0x84};
    static const uint32_t kWords[] = {1, 1, 20, 2, 4, 1, 4, 1, 1};
    const uint32_t off = kFirst[pick] + 4 * (rng() % kWords[pick]);
    c.at = obj + off;
    for (uint32_t &v : c.values) {
        switch (pick) {
        case 0: v = rng() & 0xffff8181u; break;
        case 1: rng(), v = Word(c.at); break; // held (file header); the draw keeps the case stream
        case 2:
        case 3: v = Nice(rng); break;
        case 4: v = P(Prim(kInst + rng() % kInsts)); break;
        case 5: v = rng() % 2 ? kNone : uint32_t(1000 + rng() % 300); break;
        case 6: v = P(Prim(off < 0x14 ? kMain + rng() % 3 : kSide + rng() % 2)); break;
        case 7: v = P(gCycVbt[rng() % 2]); break;
        default: v = rng() % 3 == 0 ? 0u : P(Face(kCycle + rng() % 2)); break;
        }
    }
    return c;
}

uint32_t Member(std::mt19937 &draw, unsigned nullOneIn, unsigned first, unsigned count)
{
    return draw() % nullOneIn == 0 ? 0 : P(Prim(first + draw() % count));
}

// ---- the update ----
DIFF_TEST(LocoCycle_Update, 0xa0aba0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, int32_t, void *, void *);
    LocoScope scope;
    static const char *const names[] = {
        "no ref0c",       "early return",   "inner",           "inner real",       "+0x7c share",
        "timed",          "timed counter",  "fade",            "no fade",          "stay (-1)",
        "speed change",   "same speeds",    "ratio",           "side share",       "start main",
        "start second",   "slot 3",         "drop sides",      "start side 2",     "start side 3",
        "negative turn",  "phase (run)",    "phase (covered)", "not running",      "counter set",
        "done",           "linked",         "mutated",         "x87 and SSE apart", "odd floats",
        "precision 24",   "face moved",     "main null",       "churned",          "near same speeds"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed);
        const FpMode mode = kModes[rng() % std::size(kModes)];
        const bool apart = rng() % 3 == 0;
        const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
        Blob out[2];
        // the case, as drawn (the same on both sides)
        bool past = false, inner = false, real = false, ref10 = false, ref18 = false, timed = false, counter = false,
             change = false, same = false, startMain = false, mainNull = false, linked = false, moved = false,
             mutated = false, fadeOn = false, hasRef7c = false, noRef0c = false, odd = false, churned = false, nearSame = false;
        uint32_t kind = 0, result = 0, weightIn = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartUpdate(side, kSet);
            gOdd = false;
            std::mt19937 fill(seed * 7 + 5), draw(seed * 3 + 1);
            // leads: the set's face (node 1's one in four), the instances' cIGZUnknown and face (another's sometimes)
            if (draw() % 4 == 0) Lead(kSet, 2, kSetFace2);
            Lead(kSet, 2, draw() % 2 ? kSetFace2 : kSet, true);
            for (unsigned i = kInst; i < kInst + kInsts; ++i) {
                if (draw() % 5 == 0) Lead(i, 1, kInst + draw() % kInsts);
                if (draw() % 6 == 0) Lead(i, 2, kInst + draw() % kInsts);
                Lead(i, draw() % 2 ? 1 : 2, kInst + draw() % kInsts, true);
            }
            // the cycle's floats and words
            const int32_t now = int32_t(draw() % 3 ? 1000 + draw() % 200 : draw());
            const float begin = draw() % 3 == 0 ? 0.f : NiceF(draw);
            const uint32_t end = Near(draw, begin), time = Near(draw, begin);
            const uint32_t fade = draw() % 3 == 0 ? 0 : draw() % 4 ? Bits(float(1 + draw() % 8) * 0.25f) : Nice(draw);
            const uint32_t changeAt = Near(draw, std::bit_cast<float>(time));
            // one in eight: 0 and 1e-5f either way (1e-5 as a double is the threshold, the float just under it)
            const bool tiny = draw() % 8 == 0;
            const uint32_t rateFrom = tiny ? 0u : Nice(draw);
            const uint32_t rateTo = tiny ? (draw() % 2 ? 0x3727c5acu : 0xb727c5acu)
                                    : draw() % 4 == 0 ? (draw() % 2 ? rateFrom : rateFrom + 1) : Nice(draw);
            const bool hasInner = draw() % 2 == 0, realInner = hasInner && draw() % 3 == 0;
            const bool realRef7c = draw() % 6 == 0, realLinked = draw() % 6 == 0;
            // the set (node 0) and its faces (nodes 0, 1)
            static const uint32_t kModesOfSet[] = {1, 1, 1, 0, 2, 0x101, 0xffffffffu, 1};
            const uint32_t setMode = kModesOfSet[draw() % std::size(kModesOfSet)];
            AnsAllI(kSet, kPrim, 22, setMode);
            AnsNice(kSet, kPrim, 24, draw);
            AnsNice(kSet, kPrim, 27, draw);
            AnsInts(kSet, kPrim, 29, draw, [&] { return draw() % 3 ? draw() % 9 : draw(); });
            AnsNice(kSet, kPrim, 38, draw);
            for (unsigned f : {kSet, kSetFace2}) {
                AnsFloats(f, kFace, 62, draw, [&] { return draw() % 4 ? time : Near(draw, begin); });
                AnsBytes(f, kFace, 60, draw, 2);
                // (one in ten: far enough from now that the difference wraps)
                AnsInts(f, kFace, 35, draw, [&] {
                    return draw() % 10 == 0 ? uint32_t(now) + 0x7fffffffu - draw() % 100
                                            : uint32_t(now) - draw() % 200 + 50;
                });
                AnsInts(f, kFace, 37, draw, [&] { return draw() % 4 ? draw() % 300 : draw(); });
                AnsInts(f, kFace, 43, draw, [&] { return draw() % 4 ? draw() % 5 : draw(); });
                AnsNice(f, kFace, 44, draw);
                AnsNice(f, kFace, 49, draw);
            }
            // one in twelve: slot 44 answers 0.001 and the scale and in-weight are -1, so a main weight can be exactly
            // the least (0.001) with a negative in-weight
            const bool least = draw() % 12 == 0;
            if (least)
                for (unsigned f : {kSet, kSetFace2}) AnsFloats(f, kFace, 44, draw, [] { return Bits(0.001f); });
            // (half of them with a scale, side share and in-weight of 1, so a side weight can be exactly the least too)
            const bool leastOnes = least && draw() % 2;
            if (leastOnes) AnsFloats(kSet, kPrim, 38, draw, [] { return Bits(1e6f); });
            AnsNice(kTarget, kPrim, 67, draw);
            static const uint32_t kKinds[] = {1, 6, 7, 10, 100, 150, 199, 200, 99, 0, 5, 0x80000064u, 100, 1, 120};
            const uint32_t kindOf = kKinds[draw() % std::size(kKinds)];
            for (unsigned a = kMain; a < kMain + 3; ++a) {
                AnsNice(a, kPrim, 36, draw);
                AnsAllI(a, kPrim, 38, kindOf);
                AnsNice(a, kPrim, 39, draw);
            }
            for (unsigned a = kSide; a < kSide + 2; ++a)
                if (leastOnes) AnsFloats(a, kPrim, 45, draw, [] { return Bits(1.0f); });
                else AnsNice(a, kPrim, 45, draw);
            AnsNice(kRef7c, kPrim, 49, draw);
            // the cycle nodes (faces): 35 (Innermost: a cycle), 49, 50 (weights), 58 (a byte); node 11 the same
            for (unsigned c : {kCycle, kCycle + 1, kOwnFace2}) {
                if (leastOnes) AnsFloats(c, kFace, 49, draw, [] { return Bits(1.0f); });
                else AnsNice(c, kFace, 49, draw);
                AnsNice(c, kFace, 50, draw);
                AnsBytes(c, kFace, 58, draw, 3);
            }
            // one in eight: the out-weights exactly at the done bound (0.500001)
            if (draw() % 8 == 0)
                for (unsigned c : {kCycle, kCycle + 1, kOwnFace2})
                    AnsFloats(c, kFace, 50, draw, [] { return Bits(0.500001f); });
            // one in twelve: in-weights of +inf on both sides of the inner share (keep the default NaN) and out-weights
            // as NaNs of their own (the product keeps the first operand's)
            if (draw() % 12 == 0) {
                AnsFloats(kRef7c, kPrim, 49, draw, [] { return 0x7f800000u; });
                for (unsigned c : {kCycle, kCycle + 1, kOwnFace2}) {
                    AnsFloats(c, kFace, 49, draw, [] { return 0x7f800000u; });
                    AnsFloats(c, kFace, 50, draw, [&] { return 0x7fc00000u | (draw() & 0x3fffffu); });
                }
            }
            // the instances
            for (unsigned i = kInst; i < kInst + kInsts; ++i) {
                AnsBytes(i, kPrim, 9, draw, 3);
                AnsInts(i, kFace, 28, draw, [&] {
                    static const uint32_t k[] = {0, 1, 0x100, 0, 1};
                    return k[draw() % std::size(k)];
                });
                AnsInts(i, kFace, 35, draw, [&] { return uint32_t(now) - draw() % 100 + 30; });
                AnsInts(i, kFace, 36, draw, [&] { return draw() % 4 ? 1000 + draw() % 500 : draw(); });
                AnsInts(i, kFace, 38, draw, [&] { return draw() % 3 ? draw() % 9 : draw(); });
                AnsNice(i, kFace, 40, draw);
                AnsBytes(i, kFace, 46, draw, 2);
                AnsInts(i, kFace, 47, draw, [&] { return draw() % 3 ? draw() % 9 : draw(); });
            }
            // the real cycle, then the cycle under test (the object's word 2 leading to node 11 one in six)
            uint8_t *const realCycle = realInner || realRef7c || realLinked ? PlaceReal(fill, draw) : nullptr;
            const uint32_t realFace = realCycle ? P(realCycle + 0xa0) : 0;
            for (unsigned c : {kCycle, kCycle + 1, kOwnFace2})
                AnsInts(c, kFace, 35, draw, [&] {
                    const unsigned pick = draw() % 4;
                    return pick == 3 && realFace ? realFace : P(Face(kCycle + pick % 2));
                });
            uint8_t *const obj = PlaceObject(fill, cLocoCycle::kSize);
            gUpdObj = obj;
            gCycVbt[1][2] = int32_t(P(Face(kOwnFace2)) - P(obj + 4));
            const bool faceMoved = draw() % 6 == 0;
            LayCycleTables(obj, gCycVbt[faceMoved ? 1 : 0]);
            Lay(obj + 8, 1 + fill() % 4);
            const uint32_t members[] = {
                draw() % 12 == 0 ? 0 : P(Prim(kMain + draw() % 3)), Member(draw, 3, kMain, 3), Member(draw, 3, kSide, 2),
                Member(draw, 4, kSide, 2)};
            for (unsigned m = 0; m < 4; ++m) Lay(obj + 0x0c + 4 * m, members[m], members[m] != 0);
            gSideAnims[0] = Prim(kSide), gSideAnims[1] = Prim(kSide + 1);
            Lay(obj + 0x1c, fade), Lay(obj + 0x20, Bits(begin)), Lay(obj + 0x24, end);
            Lay(obj + 0x28, Nice(fill)), Lay(obj + 0x2c, Nice(fill)), Lay(obj + 0x30, fill() % 3 ? fill() % 9 : fill());
            for (uint32_t off = 0x34; off <= 0x44; off += 4) Lay(obj + off, Nice(fill));
            if (fill() % 12 == 0) // two speeds as NaNs of their own (the blend's sum keeps the first operand's)
                Lay(obj + 0x40, 0x7fc00000u | (fill() & 0x3fffffu)), Lay(obj + 0x44, 0xffc00000u | (fill() & 0x3fffffu));
            Lay(obj + 0x48, changeAt), Lay(obj + 0x4c, Nice(fill)), Lay(obj + 0x50, Nice(fill));
            Lay(obj + 0x54, (fill() & 0xffff00ffu) | (fill() % 2 ? 0 : (fill() % 2 ? 1 : 0x80)) << 8);
            Lay(obj + 0x58, Nice(fill)), Lay(obj + 0x5c, rateFrom), Lay(obj + 0x60, rateTo);
            Lay(obj + 0x64, fill() % 4 ? Bits(float(1 + fill() % 8) * 0.5f) : Nice(fill)), Lay(obj + 0x68, Nice(fill));
            uint32_t instances[4];
            for (unsigned i = 0; i < 4; ++i) {
                instances[i] = Member(draw, 2, kInst, kInsts);
                Lay(obj + 0x6c + 4 * i, instances[i], instances[i] != 0);
            }
            const uint32_t ref7c = realRef7c ? realFace : Member(draw, 2, kRef7c, 1);
            const uint32_t link = realLinked ? realFace : Member(draw, 2, kRef7c, 1);
            const uint32_t innerFace = !hasInner ? 0 : realInner ? realFace : P(Face(kCycle + draw() % 2));
            Lay(obj + 0x7c, ref7c, ref7c != 0), Lay(obj + 0x80, link, link != 0), Lay(obj + 0x84, innerFace, innerFace != 0);
            const bool hasCounter = draw() % 2 == 0;
            // one in eight counters just past the sentinel's word (or just under it), one in eight far enough from now
            // that the difference wraps
            static const uint32_t kOddCounters[] = {0x7fffff01u, 0x7fffffffu, 0x7ffffeffu, 0x7fffff80u};
            const unsigned counterPick = draw() % 8;
            Lay(obj + 0x88, !hasCounter         ? kNone
                            : counterPick == 0 ? kOddCounters[draw() % 4]
                            : counterPick == 1 ? uint32_t(now) + 0x7fffffffu - draw() % 100
                                               : uint32_t(now) + draw() % 200 - 60);
            Lay(obj + 0x8c, Nice(fill)), Lay(obj + 0x90, Nice(fill));
            if (leastOnes) Lay(obj + 0x3c, Bits(1.0f));
            else if (least) Lay(obj + 0x3c, Bits(-1.0f)), Lay(obj + 0x8c, Bits(-1.0f));
            // one in sixteen: rates whose square overflows and a tiny change length (the discriminant inf - inf)
            if (fill() % 16 == 0) Lay(obj + 0x5c, Bits(1e20f)), Lay(obj + 0x60, Bits(-1e20f)), Lay(obj + 0x64, Bits(1e-30f));
            const float timeF = std::bit_cast<float>(time);
            const unsigned farPick = fill() % 10;
            if (farPick < 2 && timeF > -1e30f && timeF < 1e30f) {
                // one in five: a change about 2.6e38 back (time - at as a float), rates 1e19 to 2e19 over 1e21, so the
                // blend lands about 0.03 in; the period 0.75 (time - at over it overflows, half of it does not), or a
                // NaN with the first speed another (the phase's sum keeps the first operand's)
                Lay(obj + 0x48, Bits(-2.6e38f)), Lay(obj + 0x5c, Bits(1e19f)), Lay(obj + 0x60, Bits(2e19f));
                Lay(obj + 0x64, Bits(1e21f)), Lay(obj + 0x24, Bits(begin + 2.0f));
                if (farPick == 0) Lay(obj + 0x58, Bits(0.75f));
                else Lay(obj + 0x58, 0x7fc00000u | (fill() & 0x3fffffu)), Lay(obj + 0x40, 0xffc00000u | (fill() & 0x3fffffu));
            } else if (farPick == 2 && timeF > -1e30f && timeF < 1e30f) {
                // one in ten: rates -1.5e38 to 1.5e38 over 0.75 (their difference over it overflows, half of it does not)
                Lay(obj + 0x48, Bits(timeF - 1.0f)), Lay(obj + 0x5c, Bits(-1.5e38f)), Lay(obj + 0x60, Bits(1.5e38f));
                Lay(obj + 0x64, Bits(0.75f));
            }
            const uint32_t atLaid = Word(obj + 0x48), fromLaid = Word(obj + 0x5c), toLaid = Word(obj + 0x60);
            // PlayAnimation's instances (the first null one in four when its kind allows it)
            for (unsigned k = 0; k < std::size(gPlayOut); ++k) gPlayOut[k] = P(Prim(kInst + draw() % kInsts));
            if (!StillKind(kindOf) && draw() % 4 == 0) gPlayOut[0] = 0;
            if (draw() % 5 == 0) gPlayOut[1] = 0;
            // a callee's changes
            unsigned mutateAt = 0;
            churned = false;
            if (draw() % 2 == 0) {
                mutateAt = draw() % 2 ? 1 + draw() % 12 : 1 + draw() % 40;
                const Mutation m1 = DrawMutation(draw, obj);
                // (one in eight of the rest: ref18 gone, after the side share read it)
                const Mutation m2 = draw() % 3 == 0 ? DrawMutation(draw, obj)
                                    : draw() % 8 == 0 ? Mutation{obj + 0x18, 0u}
                                                      : Mutation{};
                ArmMutate(mutateAt, m1.at, m1.value, m2.at, m2.value);
            } else if (draw() % 6 == 0 && (Word(obj + 0x88) != kNone || setMode != 1)) {
                // inside the first face call of slot 8 with a null argument (the first instance's unlink): the first
                // instance gone, or the second one another (not when the timed counter path reads the first after it)
                if (draw() % 2) ArmOnNullArg(kFace, 8, obj + 0x6c, 0u);
                else ArmOnNullArg(kFace, 8, obj + 0x70, P(Prim(kInst + draw() % kInsts)));
            } else if (draw() % 4 != 0) {
                mutateAt = 1 + draw() % 8;
                churned = true;
                const auto [at, values] = DrawChurn(draw, obj);
                ArmChurn(mutateAt, at, values);
            }
            void *const face = obj + 0xa0;
            const Fn fn = reinterpret_cast<Fn>(gCycFaceVt[0]);
            Blob &b = out[side];
            uint32_t r = 0;
            {
                difftest::X87Precision precision(mode.pc);
                Rounding rounding(mode.rc, sseRc);
                Ended(b, [&] { r = fn(face, nullptr, now, Prim(kTarget), Prim(kSet)); });
            }
            gMutate = nullptr;
            b.push_back(r & 0xffu);
            DumpCycle(b, obj, cLocoCycle::kSize);
            if (realCycle) DumpCycle(b, realCycle, cLocoCycle::kSize);
            DumpNodes(b);
            Events(b);
            EndSide(b);
            gUpdObj = nullptr;
            // the case's facts (ours: both sides agree when the check passes)
            noRef0c = !members[0];
            nearSame = tiny;
            odd = false;
            for (uint32_t w : {fade, Bits(begin), end, time, atLaid, fromLaid, toLaid}) odd = odd || OddBits(w);
            past = members[0] && gSeen[kSet][kPrim][22];
            inner = hasInner, real = realInner, ref10 = members[1], ref18 = members[3];
            timed = setMode == 1, counter = hasCounter, kind = kindOf, linked = link;
            const float t = std::bit_cast<float>(time), at = std::bit_cast<float>(atLaid);
            change = t > at;
            same = std::fabs(double(std::bit_cast<float>(fromLaid) - std::bit_cast<float>(toLaid))) < 1e-5;
            startMain = !instances[0];
            mainNull = !gPlayOut[0];
            moved = faceMoved || gNodes[kSet].vbt[2] != int32_t(P(Face(kSet)) - P(&gNodes[kSet].vbptr));
            mutated = mutateAt && gMutateCount >= mutateAt;
            fadeOn = std::bit_cast<float>(fade) > 0.f;
            hasRef7c = ref7c;
            result = r & 0xffu;
            weightIn = Word(obj + 0x8c);
        }
        auto seen = [](unsigned first, unsigned count, unsigned sub, unsigned slot) {
            unsigned n = 0;
            for (unsigned i = first; i < first + count; ++i) n += gSeen[i][sub][slot];
            return n;
        };
        auto played = [](const void *animation) {
            for (unsigned k = 0; k < gPlayCalls && k < std::size(gPlayAnim); ++k)
                if (animation && gPlayAnim[k] == animation) return true;
            return false;
        };
        if (!past) paths.Hit(noRef0c ? 0 : 1);
        if (past) {
            if (inner) paths.Hit(2);
            if (inner && real) paths.Hit(3);
            if (inner && hasRef7c) paths.Hit(4);
            if (!inner && timed) paths.Hit(counter ? 6 : 5);
            if (!inner && !timed) paths.Hit(fadeOn ? 7 : 8);
            if (weightIn == 0xbf800000u) paths.Hit(9);
            if (change) paths.Hit(same ? 11 : 10);
            if (ref10) paths.Hit(12);
            if (ref18) paths.Hit(13);
            if (startMain) paths.Hit(14);
            if (startMain && ref10) paths.Hit(15);
            if (startMain && mainNull) paths.Hit(32);
        }
        if (seen(kInst, kInsts, kPrim, 3)) paths.Hit(16);
        if (seen(kInst, kInsts, kFace, 28)) paths.Hit(17);
        if (played(Prim(kSide))) paths.Hit(18);
        if (played(Prim(kSide + 1))) paths.Hit(19);
        if (seen(kInst, kInsts, kPrim, 4)) paths.Hit(20);
        if (seen(kInst, kInsts, kFace, 11)) paths.Hit(RunKind(kind) ? 21 : 22);
        if (seen(kInst, kInsts, kPrim, 9) && !seen(kInst, kInsts, kFace, 11)) paths.Hit(23);
        if (seen(kInst, kInsts, kFace, 36)) paths.Hit(24);
        if (result) paths.Hit(25);
        if (linked && gSeen[kSet][kPrim][12]) paths.Hit(26);
        if (mutated) paths.Hit(27);
        if (apart) paths.Hit(28);
        if (odd) paths.Hit(29);
        if (mode.pc == difftest::X87Pc::Bits24) paths.Hit(30);
        if (moved) paths.Hit(31);
        if (churned) paths.Hit(33);
        if (nearSame && change) paths.Hit(34);
        if (!svcfx::Same(ctx, out[0], out[1], "loco cycle update", seed)) return;
    }
    paths.Check(ctx, "loco cycle update");
}

// ---- the counted pointer's assignment: the old pointer, the same one, null either side; AddRef and Release through
// each node's own vbptr (word 1, sometimes another node's); a callee's change to the word ----
DIFF_TEST(LocoCycle_UpdateAssign, 0x26bdc0)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x26bdc0), reinterpret_cast<Fn>(Addr(&CountedPointer::Assign))};
    LocoScope scope;
    static const char *const names[] = {"same", "old null", "new null", "both set", "mutated", "led elsewhere"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        unsigned pick = 0;
        bool mutate = false, led = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartUpdate(side, kSet);
            std::mt19937 fill(seed * 5 + 1), draw(seed);
            led = false;
            for (unsigned i = kInst; i < kInst + kInsts; ++i)
                if (draw() % 4 == 0) Lead(i, 1, kInst + draw() % kInsts), led = true;
            uint8_t *const obj = PlaceObject(fill, 0x10);
            uint8_t *const at = obj + 4 * (draw() % 4);
            pick = draw() % 4; // 0 the same, 1 old null, 2 new null, 3 both set
            const uint32_t old = pick == 1 ? 0 : P(Prim(kInst + draw() % kInsts));
            const uint32_t p = pick == 0 ? old : pick == 2 ? 0 : P(Prim(kInst + draw() % kInsts));
            if (pick == 0 && draw() % 3 == 0) Lay(at, 0); // both null
            else LayP(at, Ptr(old));
            const uint32_t pNew = pick == 0 ? Word(at) : p;
            mutate = draw() % 4 == 0;
            if (mutate) ArmMutate(1, at, P(Prim(kInst + draw() % kInsts)));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](at, nullptr, Ptr(pNew)); });
            gMutate = nullptr;
            b.push_back(Rec(P(result)));
            DumpObject(b);
            DumpNodes(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (mutate) paths.Hit(4);
        if (led) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "counted pointer assign", seed)) return;
    }
    paths.Check(ctx, "counted pointer assign");
}

} // namespace
