#pragma once
// Shared fixture of the blend difftests (lane 261119a, row AN-3e): tests/anim_blend_interval.cpp (cBlendInterval's
// life and pool) and tests/anim_blend_interval_math.cpp (its face's float slots).
//   - built on tests/anim_events_fixture.h (read only): its fakes, buffers, allocators and records;
//   - the interval sits at gObj + 0x20 (room before and after it for moved vtordisps); a second one, the decoy, at
//     gSrc + 0x20, where a moved vbtable leads the face's call of its own slot 11;
//   - the vtables are copies of the image's: gVt[0] primary, gVt[1] the cIGZUnknown, gVt[2] the face. On the original
//     side every slot is the image's (the face slots its vtordisp thunks); on ours the slots with a body of ours are a
//     stand-in of the image's thunk (`sub ecx, [ecx - 4]`) into our body, as in game (the thunks stay the image's and
//     jump into our hooked bodies);
//   - the interval's pool globals (0x1068260..0x106826c) are saved and restored around a test;
//   - floats are drawn as bit patterns (NaNs with their payloads kept: stored as words, never through a float);
//   - since lane 261123a cBlendInterval is a real C++ class: our side's slots reach our overrides through the hook rows'
//     adapters (cBlendIntervalAdapters), and our compiler's tables, where our constructor or destructor stores them,
//     are recorded as the image's of the same face (BLFX_TABLES, tests/vtable_faces.h).
#include "anim_events_fixture.h"
#include "sg/cBlendInterval.h"
#include "vtable_faces.h"

#include <float.h>

#include <bit>

// ---- cBlendInterval's tables (lane 261123a, real C++ inheritance) ----
// Our compiler's vtables and vbtables, each recorded as the image's table of the same face: an object our constructor
// or destructor stamped compares with one the image's stamped, and a table at the wrong face does not.
#define BLFX_TABLES(X)                                                                                                     X(BiVt, "??_7cBlendInterval@nGZSceneDBAnim@@6B@", 0xe66e14)                                                             X(BiUnknownVt, "??_7cBlendInterval@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe66e1c)                                         X(BiFaceVt, "??_7cBlendInterval@nGZSceneDBAnim@@6BcIBlendInterval@1@@", 0xe66e2c)                                       X(BiVbt, "??_8cBlendInterval@nGZSceneDBAnim@@7B01@@", 0xe66e60)                                                         X(BiFaceVbt, "??_8cBlendInterval@nGZSceneDBAnim@@7BcIBlendInterval@1@@", 0xe66e6c)
VTFACES_TABLES(BLFX_TABLES);

// ---- cBlendFunction2's tables (lane 261123c, real C++ inheritance), likewise ----
#define BLFX_FUNCTION_TABLES(X)                                                                                         \
    X(BfVt, "??_7cBlendFunction2@nGZSceneDBAnim@@6B@", 0xe66d20)                                                        \
    X(BfUnknownVt, "??_7cBlendFunction2@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe66d28)                                    \
    X(BfFaceVt, "??_7cBlendFunction2@nGZSceneDBAnim@@6BcIBlendFunction2@1@@", 0xe66d38)                                 \
    X(BfVbt, "??_8cBlendFunction2@nGZSceneDBAnim@@7B01@@", 0xe66db4)                                                    \
    X(BfFaceVbt, "??_8cBlendFunction2@nGZSceneDBAnim@@7BcIBlendFunction2@1@@", 0xe66dc0)
VTFACES_TABLES(BLFX_FUNCTION_TABLES);

namespace blfx {

using namespace evfx;
using nGZSceneDBAnim::cBlendInterval;
using nGZSceneDBAnim::cBlendIntervalAdapters;

// A word that is one of our cBlendInterval tables as the image's (else the word).
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(BLFX_TABLES, w, VTFACES_MAP(BLFX_FUNCTION_TABLES, w, w)); }

constexpr uint32_t kVbt = 0xe66e60, kFaceVbt = 0xe66e6c, kPrimaryVt = 0xe66e14, kUnknownVt = 0xe66e1c,
                   kFaceVt = 0xe66e2c;
constexpr uint32_t kIidUnknown = 1, kIidInterval = 0x4b96aa0d;
constexpr unsigned kFaceSlots = 13;
constexpr uint32_t kPool[] = {0x1068260, 0x1068264, 0x1068268, 0x106826c};

inline uint8_t *Obj() { return gObj + 0x20; }
inline uint8_t *Decoy() { return gSrc + 0x20; }
inline uint8_t *FaceOf(uint8_t *obj) { return obj + 0x28; }

struct BlendScope : evfx::Scope {
    uint32_t pool[std::size(kPool)];
    BlendScope()
    {
        for (size_t i = 0; i < std::size(kPool); ++i) pool[i] = *GameAddress<uint32_t>(kPool[i]);
    }
    ~BlendScope()
    {
        for (size_t i = 0; i < std::size(kPool); ++i) *GameAddress<uint32_t>(kPool[i]) = pool[i];
    }
};
inline void SetBlendPool(uint32_t element, uint32_t block, const void *blocks, const void *freeList)
{
    *GameAddress<uint32_t>(kPool[0]) = element;
    *GameAddress<uint32_t>(kPool[1]) = block;
    *GameAddress<uint32_t>(kPool[2]) = P(blocks);
    *GameAddress<uint32_t>(kPool[3]) = P(freeList);
}
inline void DumpBlendPool(Blob &b)
{
    for (uint32_t g : kPool) b.push_back(Rec(*GameAddress<uint32_t>(g)));
}

// ---- floating-point modes: x87 precision 24 / 53 bits, one rounding mode on both the x87 and the SSE unit ----
struct FpMode {
    difftest::X87Pc pc;
    unsigned rc;
};
inline const FpMode kModes[] = {{difftest::X87Pc::Bits24, _RC_NEAR}, {difftest::X87Pc::Bits24, _RC_UP},
                                {difftest::X87Pc::Bits24, _RC_DOWN}, {difftest::X87Pc::Bits24, _RC_CHOP},
                                {difftest::X87Pc::Bits53, _RC_NEAR}, {difftest::X87Pc::Bits53, _RC_UP},
                                {difftest::X87Pc::Bits53, _RC_DOWN}, {difftest::X87Pc::Bits53, _RC_CHOP}};
struct Rounding {
    unsigned x87 = 0, sse = 0;
    explicit Rounding(unsigned rc) : Rounding(rc, rc) {}
    // The x87 unit's `rc`, the SSE unit's `sseRc` (a body computing on the x87 must not depend on MXCSR).
    Rounding(unsigned rc, unsigned sseRc)
    {
        __control87_2(0, 0, &x87, &sse);
        unsigned a, b;
        __control87_2(rc, _MCW_RC, &a, nullptr);
        __control87_2(sseRc, _MCW_RC, nullptr, &b);
    }
    ~Rounding()
    {
        unsigned a, b;
        __control87_2(x87, _MCW_RC, &a, nullptr);
        __control87_2(sse, _MCW_RC, nullptr, &b);
    }
};

// ---- float draws (bit patterns) ----
inline uint32_t Sign(std::mt19937 &rng) { return rng() % 2 ? 0x80000000u : 0; }
// An edge value: a zero, a denormal, the extremes, an infinity, a quiet or signalling NaN (payload drawn), or any bits.
inline uint32_t EdgeBits(std::mt19937 &rng)
{
    const uint32_t s = Sign(rng);
    switch (rng() % 10) {
    case 0: return s;
    case 1: return s | (1 + rng() % 0x7fffffu);
    case 2: return s | 0x7f7fffffu;
    case 3: return s | 0x00800000u;
    case 4: return s | 0x7f800000u;
    case 5: return s | 0x7fc00000u | (rng() & 0x3fffffu);
    case 6: return s | 0x7f800000u | (1 + rng() % 0x3fffffu);
    case 7: return s | (0x7f000000u + rng() % 0x7fffffu); // huge
    case 8: return s | (0x00800000u + rng() % 0x07000000u); // tiny normal
    default: return rng();
    }
}
// A value with a full significand (precision-sensitive) near 2^e, e in [-4, 4].
inline uint32_t FullBits(std::mt19937 &rng)
{
    return Sign(rng) | uint32_t(127 - 4 + rng() % 9) << 23 | (rng() & 0x7fffffu);
}
// A plain value: a small set, a decimal in [-10, 10], or a full significand.
inline uint32_t PlainBits(std::mt19937 &rng)
{
    static const float kNice[] = {0.f, 1.f, 0.5f, 2.f, 0.25f, 3.f, -1.f, 0.1f, 1e-6f, 1e-5f, 7.f, -0.5f, 10.f};
    switch (rng() % 4) {
    case 0: return Bits(kNice[rng() % std::size(kNice)]);
    case 1: return Bits(float(int32_t(rng() % 20001) - 10000) / 1000.0f);
    case 2: return FullBits(rng);
    default: return Bits(float(rng() % 1001) / 100.0f);
    }
}
// Mostly plain, one in `edge` an edge value.
// Registered as drawn (normwords::Drawn): float bits look like addresses (0x3f800000 ...).
inline uint32_t DrawBits(std::mt19937 &rng, unsigned edge = 6,
                         const std::source_location &where = std::source_location::current())
{
    return Drawn(rng() % edge ? PlainBits(rng) : EdgeBits(rng), where);
}
inline bool IsNaN(uint32_t bits) { return (bits & 0x7fffffffu) > 0x7f800000u; }
inline uint32_t Hi(double v) { return uint32_t(std::bit_cast<uint64_t>(v) >> 32); }
inline uint32_t Lo(double v) { return uint32_t(std::bit_cast<uint64_t>(v)); }

// ---- our side's slots: the image's vtordisp thunk (this - [this - 4]) into the hook row's adapter ----
inline uint8_t *Adjust(void *self) { return static_cast<uint8_t *>(self) - int32_t(Word(static_cast<uint8_t *>(self) - 4)); }
inline uint32_t __fastcall OurQueryInterface(void *self, void *, uint32_t riid, void **ppv)
{
    return cBlendIntervalAdapters::QueryInterface(Adjust(self), nullptr, riid, ppv);
}
inline void __fastcall OurSetStart(void *self, void *, uint32_t v)
{
    cBlendIntervalAdapters::SetStart(Adjust(self), nullptr, std::bit_cast<float>(v));
}
inline uint32_t __fastcall OurIsConstant(void *self, void *) { return cBlendIntervalAdapters::IsConstant(Adjust(self), nullptr); }
inline uint32_t __fastcall OurAnyNegative(void *self, void *) { return cBlendIntervalAdapters::AnyNegative(Adjust(self), nullptr); }
inline float __fastcall OurEvaluate(void *self, void *, uint32_t t)
{
    return cBlendIntervalAdapters::Evaluate(Adjust(self), nullptr, std::bit_cast<float>(t));
}
inline float __fastcall OurIntegral(void *self, void *, uint32_t from, uint32_t to)
{
    return cBlendIntervalAdapters::Integral(Adjust(self), nullptr, std::bit_cast<float>(from), std::bit_cast<float>(to));
}
inline double __fastcall OurSolve(void *self, void *, uint32_t from, uint32_t amount, float *at)
{
    return cBlendIntervalAdapters::Solve(Adjust(self), nullptr, std::bit_cast<float>(from), std::bit_cast<float>(amount), at);
}

// The slots as the tests call them (float results read as doubles: st0 as it comes back).
using QueryFn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
using SetFn = void(__fastcall *)(void *, void *, uint32_t);
using BoolFn = uint32_t(__fastcall *)(void *, void *);
using EvaluateFn = double(__fastcall *)(void *, void *, uint32_t);
using IntegralFn = double(__fastcall *)(void *, void *, uint32_t, uint32_t);
using SolveFn = double(__fastcall *)(void *, void *, uint32_t, uint32_t, float *);

inline void Tables(int side)
{
    CopyVt(0, kPrimaryVt, 1, side, {{0, reinterpret_cast<void *>(&cBlendIntervalAdapters::DeletingDestructor)}});
    CopyVt(1, kUnknownVt, 3, side, {{0, reinterpret_cast<void *>(&OurQueryInterface)}});
    CopyVt(2, kFaceVt, kFaceSlots, side,
           {{1, reinterpret_cast<void *>(&OurSetStart)}, {8, reinterpret_cast<void *>(&OurIsConstant)},
            {9, reinterpret_cast<void *>(&OurAnyNegative)}, {10, reinterpret_cast<void *>(&OurEvaluate)},
            {11, reinterpret_cast<void *>(&OurIntegral)}, {12, reinterpret_cast<void *>(&OurSolve)}});
}
template <class Fn> Fn FaceSlot(unsigned slot) { return reinterpret_cast<Fn>(gVt[2][slot]); }

// The vbtable gVbt[t]: the real words, word 1 and 2 shifted (or word 2 leading from `self` + 4 to `to`).
inline const int32_t *Vbt(unsigned t, int32_t s1, int32_t s2, const uint8_t *self = nullptr, const void *to = nullptr)
{
    const int32_t *const real = GameAddress<int32_t>(kVbt);
    gVbt[t][0] = real[0], gVbt[t][1] = real[1] + s1, gVbt[t][2] = real[2] + s2, gVbt[t][3] = 0;
    if (to) gVbt[t][2] = int32_t(P(to) - P(self + 4));
    return gVbt[t];
}

inline void NoteLaid(const uint8_t *from, uint32_t bytes);
// An interval at `self`: its words drawn, then the tables (vbptr `vbt`, null the real one), vtordisps `ud` and `fd`,
// the reference count and mode drawn, A, B and D as given.
inline void LayInterval(uint8_t *self, std::mt19937 &fill, const int32_t *vbt, int32_t ud, int32_t fd, uint32_t a,
                        uint32_t b, uint32_t d)
{
    for (uint32_t i = 0; i < 0x30; i += 4) Put(self + i, Drawn(fill()));
    PutP(self, gVt[0]), PutP(self + 4, vbt ? static_cast<const void *>(vbt) : GameAddress<void>(kVbt));
    Put(self + 8, fill() % 4 ? fill() % 5 : Drawn(fill())); // drawn: data that may equal a live address (lane 261126ah)
    Put(self + 0xc, fill() % 3 ? fill() % 3 : Drawn(fill()));
    Put(self + 0x10, a), Put(self + 0x14, b), Put(self + 0x18, d);
    Put(self + 0x1c, uint32_t(ud)), PutP(self + 0x20, gVt[1]);
    Put(self + 0x24, uint32_t(fd)), PutP(self + 0x28, gVt[2]);
    PutP(self + 0x2c, GameAddress<void>(kFaceVbt));
    NoteLaid(self, 0x30);
}
// A drawn vtordisp: mostly 0, else a small multiple of 4 either way (-12 to 16: the moved face's A and B words stay
// below the object's +0x24).
inline int32_t DrawVd(std::mt19937 &rng) { return rng() % 4 ? 0 : 4 * (int32_t(rng() % 8) - 3); }

// gArea filled with drawn words (kept): a word still as filled compares raw, a changed one as a record. A drawn word
// run through Rec would turn into a record whenever it happens to fall on a live address (the layout differs from run
// to run), so filler must never be mapped.
inline uint32_t gAreaFill[sizeof(gArea) / 4];
inline void FillArea(std::mt19937 &fill)
{
    for (uint32_t i = 0; i < sizeof(gArea); i += 4) Put(gArea + i, gAreaFill[i / 4] = Drawn(fill()));
}
inline uint32_t AreaWord(uint32_t offset)
{
    const uint32_t w = Word(gArea + offset);
    return w == gAreaFill[offset / 4] ? w : Rec(w);
}
inline void DumpArea(Blob &b, uint32_t from, uint32_t to)
{
    for (uint32_t i = from; i < to; i += 4) b.push_back(AreaWord(i));
}
// DumpArea with our cBlendInterval tables recorded as the image's (lane 261123a: an interval built in the area).
inline void DumpAreaTables(Blob &b, uint32_t from, uint32_t to)
{
    for (uint32_t i = from; i < to; i += 4) {
        const uint32_t w = Word(gArea + i), mapped = VtWord(w);
        b.push_back(mapped != w ? Rec(mapped) : AreaWord(i));
    }
}

// The buffers' first 0x80 bytes as laid (FillObjects, then LayInterval's words): a word still as laid compares raw
// (both sides lay them alike), a changed one as a record (as with gArea's filler), our tables as the image's (VtWord).
inline uint32_t gObjLaid[0x20], gSrcLaid[0x20];
inline void FillObjects(std::mt19937 &fill)
{
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, gObjLaid[i / 4] = Drawn(fill())), Put(gSrc + i, gSrcLaid[i / 4] = Drawn(fill()));
}
inline void NoteLaid(const uint8_t *from, uint32_t bytes)
{
    for (uint32_t i = 0; i < bytes; i += 4) {
        const uint8_t *const p = from + i;
        if (p >= gObj && p + 4 <= gObj + 0x80) gObjLaid[(p - gObj) / 4] = Word(p);
        else if (p >= gSrc && p + 4 <= gSrc + 0x80) gSrcLaid[(p - gSrc) / 4] = Word(p);
    }
}
inline uint32_t LaidWord(const uint8_t *base, const uint32_t *laid, uint32_t offset)
{
    const uint32_t w = Word(base + offset);
    return w == laid[offset / 4] ? w : Rec(VtWord(w));
}
// The buffers' words.
inline void DumpObjects(Blob &b)
{
    for (uint32_t i = 0; i < 0x80; i += 4) b.push_back(LaidWord(gObj, gObjLaid, i));
    for (uint32_t i = 0; i < 0x80; i += 4) b.push_back(LaidWord(gSrc, gSrcLaid, i));
}

} // namespace blfx
