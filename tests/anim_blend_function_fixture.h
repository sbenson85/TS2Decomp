#pragma once
// Shared fixture of cBlendFunction2's difftests (lane 261119b, row AN-3e): tests/anim_blend_function.cpp (life, the
// cIGZUnknown, the piece list, persistence), tests/anim_blend_function_query.cpp (the queries) and
// tests/anim_blend_function_build.cpp (Build).
//   - built on tests/anim_blend_fixture.h (read only): its modes, draws, buffers and laid-word records;
//   - the function sits at gObj + 0x20, its face at +0x2c. Its vtables are copies: gVt[0] primary, gVt[1] the
//     cIGZUnknown, gVt[2] the face as each side runs it (the image's vtordisp thunks on the original side; on ours, for
//     each slot with a body of ours, a stand-in of the thunk jumping into it with the caller's argument words as they
//     are, as in game);
//   - the face's own vtable word holds gVt[3]: the slots the bodies call on themselves (3, 4, 5, 7, 8, 10, 14, 15, 27,
//     30) are logging pass-throughs into gVt[2] (slot 30 may answer a chosen count instead; slot 27 answers an index
//     past the vector from the vector itself, modulo its size, so a lying count stays safe); the others are gVt[2]'s;
//   - pieces are this file's fakes (gPieces): a vtable of logging slots 0..12 (setters storing what they get, getters
//     answering doubles, so a body keeping st0 differs from one storing a float) and a cIGZUnknown reached through the
//     piece's vbptr (+4, word 1) counting AddRef / Release;
//   - the framework (0x1ae18d and ours, stood in) hands out the next free piece from GetClassObject (logged, counted);
//   - streams are evfx fakes 0 (in) and 1 (out);
//   - since lane 261123c cBlendFunction2 is a real C++ class: our side's slots reach our overrides through the hook rows'
//     adapters (cBlendFunction2Adapters), and our compiler's tables, where our constructor or destructor stores them,
//     are recorded as the image's of the same face (BLFX_FUNCTION_TABLES in tests/anim_blend_fixture.h);
//   - every fake call but AddRef / Release may throw an int (evfx's gCalls / gThrowAt) and then runs the case's changes
//     (gChange: drawn per call from a seeded generator, alike on both sides).
#include "anim_blend_fixture.h"
#include "rz/StaticGetters.h"
#include "sg/cBlendFunction2.h"

#include <cmath>

namespace bffx {

using namespace blfx;
using nGZSceneDBAnim::cBlendFunction2;
using nGZSceneDBAnim::cBlendFunction2Adapters;

constexpr uint32_t kVbTable = 0xe66db4, kFaceVbTable = 0xe66dc0, kVTable = 0xe66d20, kVTableUnknown = 0xe66d28,
                   kVTableFace = 0xe66d38;
constexpr uint32_t kIidFunction = 0x8b969d59;
constexpr uint32_t kSentinel = 0x4efffffe;
constexpr unsigned kFunctionSlots = 31;

enum : uint32_t { evPiece = 0xf1, evCount = 0xf2, evSelf = 0xf3, evFramework = 0xf4, evChange = 0xf5 };

inline uint8_t *Face() { return Obj() + 0x2c; }
// ---- the pieces ----
constexpr unsigned kPieces = 40, kListPieces = 16; // pieces 0..15 for laid vectors, the rest handed out
struct Piece {
    void *const *vt;        // +0
    const int32_t *vbptr;   // +4
    void *const *unknownVt; // +8 its cIGZUnknown
    int32_t refs;           // +0xc
    uint32_t mode, a, b, d; // what the setters stored (laid: drawn)
    double ra, rb, rd;      // what slots 5, 6, 7 answer
    double rEvaluate, rIntegral, rSolve;
    uint32_t solveAt; // what Solve writes to its time, when solveWrites
    bool solveWrites;
};
inline Piece gPieces[kPieces];
inline const int32_t gPieceVbt[2] = {0, 4}; // word 1: the cIGZUnknown at +8
inline unsigned gNext = kListPieces;        // the next piece the framework hands out
inline unsigned PieceIndex(const void *p)
{
    return unsigned((static_cast<const uint8_t *>(p) - reinterpret_cast<const uint8_t *>(gPieces)) / sizeof(Piece));
}

// The case's changes: with probability 1 / gChangeOdds per fake call, one drawn change (0: none).
inline std::mt19937 gChangeRng;
inline unsigned gChangeOdds = 0;
inline bool gKeepSize = false;
inline uint32_t VectorWord(unsigned i) { return Word(Obj() + 0xc + 4 * i); }
inline uint32_t VectorSize() { return (VectorWord(1) - VectorWord(0)) / 4; }
inline void Change()
{
    if (!gChangeOdds || gChangeRng() % gChangeOdds) return;
    const unsigned what = gChangeRng() % 6, k = gChangeRng() % kListPieces;
    Ev(evChange), Ev(what), Ev(k);
    Piece &p = gPieces[k];
    switch (what) {
    case 0: p.rd = double(Float(DrawBits(gChangeRng))); break;
    case 1: p.mode = gChangeRng() % 6; break;
    case 2: p.ra = double(Float(DrawBits(gChangeRng))), p.rb = double(Float(DrawBits(gChangeRng))); break;
    case 3: // the vector loses its last piece (not released); never under Clear (gKeepSize: Erase does not check its
            // index, and the image's runs off the end of the vector)
        if (VectorSize() && !gKeepSize) Put(Obj() + 0x10, VectorWord(1) - 4);
        break;
    case 4: Put(Obj() + 0x1c, DrawBits(gChangeRng)); break;
    default: // two pieces of the vector swapped
        if (VectorSize() > 1) {
            uint8_t *const at = static_cast<uint8_t *>(Ptr(VectorWord(0)));
            const uint32_t i = gChangeRng() % VectorSize(), j = gChangeRng() % VectorSize(), w = Word(at + 4 * i);
            Put(at + 4 * i, Word(at + 4 * j)), Put(at + 4 * j, w);
        }
        break;
    }
}
// What a callee sees of the function: its vector's words (records) and its word and start (raw).
inline void Called(uint32_t kind, uint32_t who, uint32_t slot)
{
    Ev(kind), Ev(who), Ev(slot);
    Ev(Rec(VectorWord(0))), Ev(Rec(VectorWord(1))), Ev(LaidWord(gObj, gObjLaid, 0x38)), Ev(LaidWord(gObj, gObjLaid, 0x3c));
}
inline void MayThrow()
{
    if (++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
}

namespace detail {
inline Piece *Of(void *self) { return static_cast<Piece *>(self); }
template <unsigned S> void __fastcall Setter(void *self, void *, uint32_t v)
{
    Piece &p = *Of(self);
    Called(evPiece, PieceIndex(self), S), Ev(v);
    MayThrow();
    if (S == 0) p.mode = v;
    if (S == 1) p.a = v, p.ra = double(Float(v));
    if (S == 2) p.b = v, p.rb = double(Float(v));
    if (S == 3) p.d = v, p.rd = double(Float(v));
    Change();
}
inline uint32_t __fastcall Mode(void *self, void *)
{
    Called(evPiece, PieceIndex(self), 4);
    MayThrow();
    const uint32_t r = Of(self)->mode;
    Change();
    return r;
}
template <unsigned S> double __fastcall Getter(void *self, void *)
{
    Piece &p = *Of(self);
    Called(evPiece, PieceIndex(self), S);
    MayThrow();
    const double r = S == 5 ? p.ra : S == 6 ? p.rb : p.rd;
    Change();
    return r;
}
inline double __fastcall Evaluate(void *self, void *, uint32_t t)
{
    Called(evPiece, PieceIndex(self), 10), Ev(t);
    MayThrow();
    const double r = Of(self)->rEvaluate;
    Change();
    return r;
}
inline double __fastcall Integral(void *self, void *, uint32_t from, uint32_t to)
{
    Called(evPiece, PieceIndex(self), 11), Ev(from), Ev(to);
    MayThrow();
    const double r = Of(self)->rIntegral;
    Change();
    return r;
}
inline double __fastcall Solve(void *self, void *, uint32_t from, uint32_t amount, float *at)
{
    Piece &p = *Of(self);
    Called(evPiece, PieceIndex(self), 12), Ev(from), Ev(amount), Ev(Rec(P(at))), Ev(Word(at));
    MayThrow();
    if (p.solveWrites) Put(at, p.solveAt);
    const double r = p.rSolve;
    Change();
    return r;
}
template <unsigned S> uint32_t __fastcall Count(void *self, void *)
{
    Piece &p = *static_cast<Piece *>(static_cast<void *>(static_cast<uint8_t *>(self) - 8));
    Ev(evCount), Ev(PieceIndex(&p)), Ev(S);
    return uint32_t(S == 1 ? ++p.refs : --p.refs);
}
inline void __fastcall Unexpected(void *self, void *)
{
    std::fprintf(stderr, "bffx: unexpected piece call %p\n", self);
    std::abort();
}
inline void *gPieceVt[16];
inline void *gUnknownVt[3];
inline void Fill()
{
    for (void *&s : gPieceVt) s = reinterpret_cast<void *>(&Unexpected);
    gPieceVt[0] = reinterpret_cast<void *>(&Setter<0>), gPieceVt[1] = reinterpret_cast<void *>(&Setter<1>);
    gPieceVt[2] = reinterpret_cast<void *>(&Setter<2>), gPieceVt[3] = reinterpret_cast<void *>(&Setter<3>);
    gPieceVt[4] = reinterpret_cast<void *>(&Mode), gPieceVt[5] = reinterpret_cast<void *>(&Getter<5>);
    gPieceVt[6] = reinterpret_cast<void *>(&Getter<6>), gPieceVt[7] = reinterpret_cast<void *>(&Getter<7>);
    gPieceVt[10] = reinterpret_cast<void *>(&Evaluate), gPieceVt[11] = reinterpret_cast<void *>(&Integral);
    gPieceVt[12] = reinterpret_cast<void *>(&Solve);
    gUnknownVt[0] = reinterpret_cast<void *>(&Unexpected);
    gUnknownVt[1] = reinterpret_cast<void *>(&Count<1>), gUnknownVt[2] = reinterpret_cast<void *>(&Count<2>);
}
} // namespace detail

// A value a piece answers: a float's (mostly), a float with bits below a float's precision, a double out of a float's
// range, a double NaN whose payload a float drops, or the sentinel.
inline double DrawAnswer(std::mt19937 &rng)
{
    const float f = Float(DrawBits(rng));
    switch (rng() % 10) {
    case 0: return double(f) * (1.0 + std::ldexp(1.0, -30 - int(rng() % 10)));
    case 1: return (rng() % 2 ? 1e39 : 1e-46) * (rng() % 2 ? -1.0 : 1.0) * (1.0 + double(rng() % 100) / 7.0);
    case 2: return std::bit_cast<double>(0x7ff0000000000000ull | (rng() % 2 ? 0x8000000000000ull : 0) | (1 + rng() % 0xffffu));
    case 3: return double(Float(kSentinel));
    default: return double(f);
    }
}
// A mode: 0..5 mostly, sometimes another word.
inline uint32_t DrawMode(std::mt19937 &rng)
{
    switch (rng() % 12) {
    case 0: return 6 + rng() % 3;
    case 1: return rng();
    default: return rng() % 6;
    }
}
inline void LayPiece(Piece &p, std::mt19937 &fill)
{
    p.vt = detail::gPieceVt, p.vbptr = gPieceVbt, p.unknownVt = detail::gUnknownVt;
    p.refs = int32_t(fill() % 4 ? 1 + fill() % 4 : fill() % 1000);
    p.mode = DrawMode(fill), p.a = DrawBits(fill), p.b = DrawBits(fill), p.d = DrawBits(fill);
    p.ra = DrawAnswer(fill), p.rb = DrawAnswer(fill), p.rd = DrawAnswer(fill);
    p.rEvaluate = DrawAnswer(fill), p.rIntegral = DrawAnswer(fill), p.rSolve = DrawAnswer(fill);
    p.solveAt = DrawBits(fill), p.solveWrites = fill() % 4 != 0;
}
inline void LayPieces(std::mt19937 &fill)
{
    for (Piece &p : gPieces) LayPiece(p, fill);
}
// The pieces' counts and what their setters stored.
inline void DumpPieces(Blob &b)
{
    for (const Piece &p : gPieces) b.push_back(uint32_t(p.refs)), b.push_back(p.mode), b.push_back(p.a), b.push_back(p.b), b.push_back(p.d);
}

// ---- the framework ----
struct Framework {
    void *const *vt;
};
inline uint32_t __fastcall FrameworkGetClassObject(void *, void *, uint32_t cls, uint32_t iid, void **out)
{
    Ev(evFramework), Ev(cls), Ev(iid), Ev(Rec(P(out))), Ev(Rec(P(*out)));
    MayThrow();
    if (gNext == kPieces) gNext = kListPieces;
    Piece &p = gPieces[gNext++];
    ++p.refs;
    *out = &p;
    Change();
    return 1;
}
inline void *gFrameworkVt[4];
inline Framework gFramework{gFrameworkVt};
inline void *StandFramework() { return &gFramework; }

// ---- the face slots: our side's stand-ins of the image's thunks (this - [this - 4]) into the hook row's adapter
// (since lane 261123c; the arguments as stack words), and the pass-throughs the face's own calls take ----
template <auto Body, class R, class... A> R __fastcall Our(void *self, void *, A... a)
{
    return reinterpret_cast<R(__fastcall *)(void *, void *, A...)>(Body)(Adjust(self), nullptr, a...);
}
template <class R, class... A> R Forward(unsigned slot, void *self, A... a)
{
    return reinterpret_cast<R(__fastcall *)(void *, void *, A...)>(gVt[2][slot])(self, nullptr, a...);
}
inline uint32_t gCountLie = 0; // slot 30's answer instead of the count (0: the count)
inline bool gLie = false;
inline void SelfCalled(uint32_t slot, void *self)
{
    Called(evSelf, Rec(P(self)), slot);
    MayThrow();
}
namespace detail {
inline uint32_t __fastcall SelfCount(void *self, void *)
{
    SelfCalled(30, self);
    const uint32_t r = gLie ? gCountLie : Forward<uint32_t>(30, self);
    Ev(r);
    Change();
    return r;
}
inline void *__fastcall SelfGet(void *self, void *, uint32_t i)
{
    SelfCalled(27, self), Ev(i);
    const uint32_t n = VectorSize();
    void *r;
    if (i < n) r = Forward<void *>(27, self, i);
    else r = n ? Ptr(Word(static_cast<uint8_t *>(Ptr(VectorWord(0))) + 4 * (i % n))) : &gPieces[0];
    Change();
    return r;
}
template <unsigned S> void __fastcall SelfWord(void *self, void *, uint32_t v)
{
    SelfCalled(S, self), Ev(S == 5 ? Rec(v) : v);
    Forward<void>(S, self, v);
    Change();
}
template <unsigned S> void __fastcall SelfNone(void *self, void *)
{
    SelfCalled(S, self);
    Forward<void>(S, self);
    Change();
}
template <unsigned S> double __fastcall SelfFloat(void *self, void *)
{
    SelfCalled(S, self);
    const double r = Forward<double>(S, self);
    Change();
    return r;
}
} // namespace detail

inline void FunctionTables(int side)
{
    using F = cBlendFunction2Adapters;
    using u = uint32_t;
    if (!detail::gPieceVt[0]) detail::Fill();
    gFrameworkVt[3] = reinterpret_cast<void *>(&FrameworkGetClassObject);
    CopyVt(0, kVTable, 1, side, {{0, reinterpret_cast<void *>(&cBlendFunction2Adapters::DeletingDestructor)}});
    CopyVt(1, kVTableUnknown, 3, side,
           {{0, reinterpret_cast<void *>(&Our<&cBlendFunction2Adapters::QueryInterface, u, u, void **>)}});
    CopyVt(2, kVTableFace, kFunctionSlots, side,
           {{0, reinterpret_cast<void *>(&Our<&F::Read, u, void *>)},
            {1, reinterpret_cast<void *>(&Our<&F::Write, u, void *>)},
            {2, reinterpret_cast<void *>(&Our<&F::Build, u, u, u, u, u, u, u, u, u, u, u, u, u, u>)},
            {3, reinterpret_cast<void *>(&Our<&F::SetWord, void, u>)},
            {5, reinterpret_cast<void *>(&Our<&F::PushBack, void, void *>)},
            {6, reinterpret_cast<void *>(&Our<&F::Insert, void, void *, u>)},
            {7, reinterpret_cast<void *>(&Our<&F::Erase, void, u>)},
            {8, reinterpret_cast<void *>(&Our<&F::Clear, void>)},
            {11, reinterpret_cast<void *>(&Our<&F::End, double>)},
            {12, reinterpret_cast<void *>(&Our<&F::FadeInEnd, double>)},
            {13, reinterpret_cast<void *>(&Our<&F::FadeOutStart, double>)},
            {14, reinterpret_cast<void *>(&Our<&F::Length, double>)},
            {15, reinterpret_cast<void *>(&Our<&F::FadeIn, double>)},
            {16, reinterpret_cast<void *>(&Our<&F::FadeOut, double>)},
            {17, reinterpret_cast<void *>(&Our<&F::Mode4Duration, double>)},
            {18, reinterpret_cast<void *>(&Our<&F::Mode5Duration, double>)},
            {19, reinterpret_cast<void *>(&Our<&F::Evaluate, double, u>)},
            {20, reinterpret_cast<void *>(&Our<&F::FirstStart, double>)},
            {21, reinterpret_cast<void *>(&Our<&F::Peak, double>)},
            {22, reinterpret_cast<void *>(&Our<&F::LastEnd, double>)},
            {23, reinterpret_cast<void *>(&Our<&F::Mode5Start, double>)},
            {24, reinterpret_cast<void *>(&Our<&F::Integral, double, u, u>)},
            {25, reinterpret_cast<void *>(&Our<&F::Solve, u, u, u, float *>)},
            {26, reinterpret_cast<void *>(&Our<&F::FindMode, void *, u>)},
            {28, reinterpret_cast<void *>(&Our<&F::IndexAt, u, u, u>)},
            {29, reinterpret_cast<void *>(&Our<&F::IndexOf, u, void *>)}});
    for (unsigned i = 0; i < 32; ++i) gVt[3][i] = gVt[2][i];
    gVt[3][3] = reinterpret_cast<void *>(&detail::SelfWord<3>);
    gVt[3][4] = reinterpret_cast<void *>(&detail::SelfWord<4>);
    gVt[3][5] = reinterpret_cast<void *>(&detail::SelfWord<5>);
    gVt[3][7] = reinterpret_cast<void *>(&detail::SelfWord<7>);
    gVt[3][8] = reinterpret_cast<void *>(&detail::SelfNone<8>);
    gVt[3][10] = reinterpret_cast<void *>(&detail::SelfFloat<10>);
    gVt[3][14] = reinterpret_cast<void *>(&detail::SelfFloat<14>);
    gVt[3][15] = reinterpret_cast<void *>(&detail::SelfFloat<15>);
    gVt[3][27] = reinterpret_cast<void *>(&detail::SelfGet);
    gVt[3][30] = reinterpret_cast<void *>(&detail::SelfCount);
}
template <class Fn> Fn FnSlot(unsigned slot) { return reinterpret_cast<Fn>(gVt[2][slot]); }

struct FunctionScope : evfx::Scope {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
};

// A side's start: evfx's, the pieces and the framework registered, this fixture's state reset.
inline void StartCase(int side, uint32_t changeSeed = 0, unsigned changeOdds = 0)
{
    StartSide();
    FunctionTables(side);
    svcfx::AddRange(gPieces, sizeof(gPieces), 0x12000000);
    svcfx::AddRange(&gFramework, sizeof(gFramework), 0x13000000);
    gNext = kListPieces, gCountLie = 0, gLie = false;
    gChangeRng.seed(changeSeed), gChangeOdds = changeOdds, gKeepSize = false;
}

// The function at Obj(): its words drawn, then the tables (vbptr the real one), the count drawn, its vector the
// pieces `list` (indices into gPieces, `count` of them) with room for `room` more (null words when both are 0 and
// `nulls`), the word drawn, the start as given, the face's vtordisp `fd`.
inline void LayFunction(std::mt19937 &fill, const unsigned *list, unsigned count, unsigned room, uint32_t start,
                        bool nulls = false, int32_t fd = 0)
{
    uint8_t *const self = Obj();
    for (uint32_t i = 0; i < 0x34; i += 4) Put(self + i, Drawn(fill()));
    PutP(self, gVt[0]), PutP(self + 4, GameAddress<void>(kVbTable));
    Put(self + 8, fill() % 4 ? fill() % 5 : fill());
    if (count + room || !nulls) {
        uint8_t *block = nullptr;
        Building([&] { block = static_cast<uint8_t *>(::operator new((count + room) * 4)); });
        for (unsigned i = 0; i < count + room; ++i) Put(block + 4 * i, i < count ? P(&gPieces[list[i]]) : Drawn(fill()));
        PutP(self + 0xc, block), PutP(self + 0x10, block + 4 * count), PutP(self + 0x14, block + 4 * (count + room));
    } else Put(self + 0xc, 0), Put(self + 0x10, 0), Put(self + 0x14, 0);
    Put(self + 0x18, Drawn(fill())), Put(self + 0x1c, start);
    Put(self + 0x20, 0), PutP(self + 0x24, gVt[1]);
    Put(self + 0x28, uint32_t(fd)), PutP(self + 0x2c, gVt[3]);
    PutP(self + 0x30, GameAddress<void>(kFaceVbTable));
    NoteLaid(self, 0x34);
    // The vector's words are addresses of a block of the case (they differ between the sides): never compared raw.
    for (uint32_t at = 0xc; at <= 0x14; at += 4)
        if (self + at >= gObj && self + at + 4 <= gObj + 0x80) gObjLaid[(self + at - gObj) / 4] = ~Word(self + at);
}
// A list of `count` pieces drawn from the list pieces (repeats allowed, one in four).
inline void DrawList(std::mt19937 &rng, unsigned *list, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) list[i] = i && rng() % 4 == 0 ? list[rng() % i] : rng() % kListPieces;
}
// A piece count: none, one, a few, many (the vector's capacity drawn apart).
inline unsigned DrawCount(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 2 + rng() % 12;
    default: return 2 + rng() % 4;
    }
}

// The function's vector: its items (records), when its begin is a block of the case.
inline void DumpVector(Blob &b)
{
    const uint32_t begin = VectorWord(0), end = VectorWord(1);
    b.push_back(BlockIndex(Ptr(begin)) >= 0 ? 0x7ec70000u | (end - begin) / 4 : 0x7ec7ffffu);
    if (BlockIndex(Ptr(begin)) < 0 || end < begin || end - begin > 0x400) return;
    for (uint32_t at = begin; at < end; at += 4) b.push_back(Rec(Word(Ptr(at))));
}
// Everything a case compares after the call: the buffers, the vector, the pieces, the events, the frees.
inline void DumpAll(Blob &b)
{
    DumpObjects(b);
    DumpVector(b);
    DumpPieces(b);
    b.push_back(gNext);
    Events(b);
    EndSide(b);
}

} // namespace bffx
