// Fixture for nGZSceneDBAnim::cActiveAnimEvent (lane 261121f, row AN-6c; src/sg/cActiveAnimEvent.h). It builds on
// tests/anim_active_fixture.h (the base's fakes gF, the sides, the allocators, the base bodies) and adds:
//   - XFake: a fake of 64 slots (the owners answer up to slot 62), with its own vbptr (rows: its cIGZUnknown, its
//     owner), float and double answers (st0), answers that change on the second ask, and a second table per fake
//     (its calls logged as slot + 0x100) for the cases that swap a vtable under the code;
//   - the roles: the channel and keys the constructor makes, the owner side (Advance, Update), the request side
//     (UpdateFromRequest: the request, its owner, clip, event-key list and keys, the owner's handlers);
//   - the class's three vtable copies (the image's slots, ours on our side), the layouts (vbtable rows the image's or
//     moved), pokes (a word stored after the n-th call: a callee changing the object or a fake's vtable), and the FP
//     environment (x87 precision and rounding, MXCSR rounding, FTZ, DAZ).
#pragma once
#include "anim_active_fixture.h"
#include "sg/cActiveAnimEvent.h"
#include "vtable_faces.h"

#include <bit>
#include <xmmintrin.h>

namespace aefx {

using namespace aafx;
using nGZSceneDBAnim::cActiveAnimEvent;
using nGZSceneDBAnim::cActiveAnimEventAdapters;

constexpr uint32_t kEvVt = 0xe657a8, kEvUnkVt = 0xe657d8, kEvFaceVt = 0xe657e8;
constexpr uint32_t kEvVbt = 0xe65834, kEvVbtFace = 0xe65844, kEvVbtEvent = 0xe6584c;
constexpr unsigned kEvSlots = 11, kEvUnkSlots = 3, kEvFaceSlots = 19;
constexpr int32_t kNoStart = cActiveAnimEvent::kNoStart, kNoEnd = cActiveAnimEvent::kNoEnd;

// Our class's tables (the compiler's: the three vtables, the three vbtables, and the interfaces' own vtables the
// most-derived constructor stores while it builds the virtual bases), each with the image's of the same face: a word
// that is one of ours is recorded as the image's (VtWord), so the two sides compare as one and a table at the wrong
// face does not.
#define AEFX_TABLES(X)                                                                                                    \
    X(EventVt, "??_7cActiveAnimEvent@nGZSceneDBAnim@@6B@", 0xe657a8)                                                          \
    X(EventVtUnknown, "??_7cActiveAnimEvent@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe657d8)                                      \
    X(EventVtFace, "??_7cActiveAnimEvent@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe657e8)                                       \
    X(EventVbt, "??_8cActiveAnimEvent@nGZSceneDBAnim@@7BcActiveAnim@1@@", 0xe65834)                                           \
    X(EventVbtFace, "??_8cActiveAnimEvent@nGZSceneDBAnim@@7BcIActiveAnim@1@@", 0xe65844)                                      \
    X(EventVbtEvent, "??_8cActiveAnimEvent@nGZSceneDBAnim@@7BcIActiveAnimEvent@1@@", 0xe6584c)                                \
    X(EventIGZUnknown, "??_7cIGZUnknown@@6B@", 0xd9b428)                                                                       \
    X(EventIActiveAnim, "??_7cIActiveAnim@nGZSceneDBAnim@@6B01@@", 0xe64a88)                                                  \
    X(EventIActiveAnimUnknown, "??_7cIActiveAnim@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64ad8)                                 \
    X(EventIEventUnknown, "??_7cIActiveAnimEvent@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe65748)                                 \
    X(EventIEventFace, "??_7cIActiveAnimEvent@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe65758)
} // namespace aefx
VTFACES_TABLES(AEFX_TABLES);
namespace aefx {
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(AEFX_TABLES, w, aafx::VtWord(w)); }
// Our constructor (the hook's target on 0xa09030), thiscall with the most-derived flag.
inline void *OurConstructor() { return const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimEvent_Constructor); }

// ---- XFake ----
constexpr unsigned kXSlots = 64;
struct XFake;
using XHandler = uint32_t (*)(XFake *self, unsigned slot, const uint32_t *args);
struct XFake {
    void **vt;
    int32_t *vbptr; // +4: rows[1] its cIGZUnknown (itself: -4), rows[2] its owner (a request's)
    uint32_t id;
    int32_t refs;
    uint32_t word[8];
    int32_t rows[4];
    void *table[kXSlots], *alt[kXSlots];
    XHandler handler[kXSlots];
    uint32_t ret[kXSlots], ret2[kXSlots]; // the first ask's answer, the later asks'
    uint64_t dret[kXSlots], dret2[kXSlots];
    uint32_t asked[kXSlots];
    // per argument: 'p' a pointer (its record), 'd' data, 'b' a byte passed in a dword (its low byte: the upper three
    // are the caller's stack, which the image's consumers do not read, e.g. 0x2b7ed0's `cmp byte ptr [esp+0x14], 0`)
    char kinds[kXSlots][10];
    bool noThrow[kXSlots];
    void Reset(uint32_t newId);
    template <size_t N> void Set(unsigned slot, const char (&argKinds)[N], uint32_t result = 0, XHandler fn = nullptr);
    void SetD(unsigned slot, uint64_t first, uint64_t second); // a slot of no arguments answering a double in st0
    void Unknown(const void *to) { rows[1] = int32_t(P(to) - P(reinterpret_cast<const uint8_t *>(this) + 4)); }
    void Owner(const void *to) { rows[2] = int32_t(P(to) - P(reinterpret_cast<const uint8_t *>(this) + 4)); }
};
inline bool gXAgain = false; // the call being answered is a second (or later) ask of its slot

inline uint32_t XDispatch(XFake *self, unsigned slot, const uint32_t *a, unsigned n, bool alt)
{
    Ev(evCall), Ev(self->id), Ev(slot | (alt ? 0x100u : 0u));
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(VtWord(Word(probe))));
    for (unsigned i = 0; i < n; ++i)
        Ev(self->kinds[slot][i] == 'p' ? Rec(a[i]) : self->kinds[slot][i] == 'b' ? a[i] & 0xffu : a[i]);
    if (!self->noThrow[slot] && ++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
    gXAgain = self->asked[slot]++ > 0;
    uint32_t r;
    if (self->handler[slot]) r = self->handler[slot](self, slot, a);
    else if (slot == 1) r = uint32_t(++self->refs);
    else if (slot == 2) r = uint32_t(--self->refs);
    else r = gXAgain ? self->ret2[slot] : self->ret[slot];
    if (gMutate) gMutate();
    return r;
}
namespace detail {
template <unsigned S, bool A> struct XGen {
    static uint32_t __fastcall F0(XFake *s, void *) { return XDispatch(s, S, nullptr, 0, A); }
    static uint32_t __fastcall F1(XFake *s, void *, uint32_t a)
    {
        const uint32_t v[] = {a};
        return XDispatch(s, S, v, 1, A);
    }
    static uint32_t __fastcall F2(XFake *s, void *, uint32_t a, uint32_t b)
    {
        const uint32_t v[] = {a, b};
        return XDispatch(s, S, v, 2, A);
    }
    static uint32_t __fastcall F3(XFake *s, void *, uint32_t a, uint32_t b, uint32_t c)
    {
        const uint32_t v[] = {a, b, c};
        return XDispatch(s, S, v, 3, A);
    }
    // The event handler's slot 0: nine words.
    static uint32_t __fastcall F9(XFake *s, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e,
                                  uint32_t f, uint32_t g, uint32_t h, uint32_t i)
    {
        const uint32_t v[] = {a, b, c, d, e, f, g, h, i};
        return XDispatch(s, S, v, 9, A);
    }
    static double __fastcall FD(XFake *s, void *)
    {
        XDispatch(s, S, nullptr, 0, A);
        return std::bit_cast<double>(gXAgain ? s->dret2[S] : s->dret[S]);
    }
    static void __fastcall Unexpected(XFake *s, void *)
    {
        std::fprintf(stderr, "aefx: unexpected call of fake %#x slot %u\n", s->id, S);
        std::abort();
    }
};
constexpr unsigned kGenKinds = 7; // 0-3 the argument counts, 4 F9, 5 FD, 6 Unexpected
inline void *gXGen[2][kXSlots][kGenKinds];
template <bool A, size_t... S> void XFill(std::index_sequence<S...>)
{
    ((gXGen[A][S][0] = reinterpret_cast<void *>(&XGen<S, A>::F0), gXGen[A][S][1] = reinterpret_cast<void *>(&XGen<S, A>::F1),
      gXGen[A][S][2] = reinterpret_cast<void *>(&XGen<S, A>::F2), gXGen[A][S][3] = reinterpret_cast<void *>(&XGen<S, A>::F3),
      gXGen[A][S][4] = reinterpret_cast<void *>(&XGen<S, A>::F9), gXGen[A][S][5] = reinterpret_cast<void *>(&XGen<S, A>::FD),
      gXGen[A][S][6] = reinterpret_cast<void *>(&XGen<S, A>::Unexpected)),
     ...);
}
} // namespace detail

inline void XFake::Reset(uint32_t newId)
{
    if (!detail::gXGen[0][0][0]) {
        detail::XFill<false>(std::make_index_sequence<kXSlots>());
        detail::XFill<true>(std::make_index_sequence<kXSlots>());
    }
    vt = table;
    vbptr = rows;
    id = newId;
    refs = 1000;
    std::memset(word, 0, sizeof(word));
    rows[0] = -4, rows[1] = -4, rows[2] = 0, rows[3] = 0;
    for (unsigned i = 0; i < kXSlots; ++i) {
        table[i] = detail::gXGen[0][i][6], alt[i] = detail::gXGen[1][i][6];
        handler[i] = nullptr, ret[i] = ret2[i] = 0, dret[i] = dret2[i] = 0, asked[i] = 0, noThrow[i] = false;
    }
    std::memset(kinds, 0, sizeof(kinds));
    Set(1, "");
    Set(2, "");
    noThrow[1] = noThrow[2] = true;
}
template <size_t N> void XFake::Set(unsigned slot, const char (&argKinds)[N], uint32_t result, XHandler fn)
{
    static_assert(N - 1 < 4 || N - 1 == 9, "0-3 or 9 arguments");
    const unsigned g = N - 1 == 9 ? 4 : unsigned(N - 1);
    table[slot] = detail::gXGen[0][slot][g], alt[slot] = detail::gXGen[1][slot][g];
    ret[slot] = ret2[slot] = result;
    handler[slot] = fn;
    std::memset(kinds[slot], 0, sizeof(kinds[slot]));
    for (size_t i = 0; i + 1 < N; ++i) kinds[slot][i] = argKinds[i];
}
inline void XFake::SetD(unsigned slot, uint64_t first, uint64_t second)
{
    table[slot] = detail::gXGen[0][slot][5], alt[slot] = detail::gXGen[1][slot][5];
    dret[slot] = first, dret2[slot] = second;
    handler[slot] = nullptr;
}
// A slot that counts like AddRef / Release but may throw (the handlers' and the owners' counts are their own slots).
inline uint32_t XAddRef(XFake *self, unsigned, const uint32_t *) { return uint32_t(++self->refs); }
inline uint32_t XRelease(XFake *self, unsigned, const uint32_t *) { return uint32_t(--self->refs); }

// ---- the roles ----
enum : unsigned {
    xChannel = 0, // the event channel the constructor makes
    xKey0 = 1,    // 1-4: its event keys (7 SetTime, 8 SetValue)
    xExtra = 5,   // what a member's Release stores back into it (the destructor's second release finds it)
    xOwner = 6,   // the owner (real face slot 12): 0 QueryInterface (as its own unknown), 2, 29, 47, 62
    xOwnerUnk = 7, // the owner's cIGZUnknown when its row leads away (0 QueryInterface, 1, 2)
    xRealFace = 8, // the real face when the vbtable leads to a fake (12 the owner)
    xUnk = 9,      // the object's cIGZUnknown when the vbtable leads to a fake (1, 2)
    xRequest = 10, // the choreography request (18 clip, 22 kind, 33 event-key list; row 1 its unknown, row 2 its owner)
    xReqUnk = 11,  // the request's cIGZUnknown when its row leads away
    xQOwner = 12,  // the request's owner (28 handler list, 35, 41, 47, 55 handler, 56, 62)
    xClip = 13,    // 22 the speed
    xList = 14,    // the request's event-key list (6 key at, 13 count, 18 / 19 index of a time)
    xKeyIn0 = 15,  // 15-22: its keys (11 the time)
    xHandlers = 23, // the owner's handler list (4 handler at, 56 count)
    xHandler0 = 24, // 24-27: the handlers (0 the event, counted through their own unknown)
    xSelf = 28,     // the object's own slots stubbed (primary 1, 5, 9, 10 logged)
    kX = 29
};
constexpr unsigned kKeysIn = 8, kHandlers = 4;
inline XFake gX[kX];

// ---- the tables ----
inline void *gEvVt[kEvSlots], *gEvVtAlt[kEvSlots], *gEvUnkVt[kEvUnkSlots], *gEvFaceVt[kEvFaceSlots];
inline int32_t gEvRow[4][4]; // 0 the object's vbtable (the rest spare)

inline uint8_t *Adj(void *at)
{
    uint8_t *const p = static_cast<uint8_t *>(at);
    return p - Word(p - 4);
}
// Our face slots as the image's vtordisp thunks run them: the hooks' adapters on `this` less the vtordisp.
inline void __fastcall OursAdvance(void *f, void *, int32_t t) { cActiveAnimEventAdapters::Advance(Adj(f), nullptr, t); }
inline void __fastcall OursShift(void *f, void *, int32_t d) { cActiveAnimEventAdapters::AddTime(Adj(f), nullptr, d); }
inline void __fastcall OursUpdate(void *f, void *) { cActiveAnimEventAdapters::Update(Adj(f), nullptr); }
inline bool __fastcall OursQuery(void *u, void *, uint32_t riid, void **ppv)
{
    return cActiveAnimEventAdapters::QueryInterface(Adj(u), nullptr, riid, ppv);
}

// The object's own slots stubbed: logged as xSelf's (the object's record first). Slot 5 answers the key list (+0x20)
// as the image's shared body does; slot 1 (in gEvVtAlt only) stands for a pushback through a swapped table.
inline uint32_t __fastcall SelfSlot1(void *obj, void *, uint32_t key)
{
    const uint32_t v[] = {P(obj), key};
    return XDispatch(&gX[xSelf], 1, v, 2, false);
}
inline uint32_t __fastcall SelfSlot5(void *obj, void *)
{
    const uint32_t v[] = {P(obj)};
    XDispatch(&gX[xSelf], 5, v, 1, false);
    return Word(static_cast<uint8_t *>(obj) + 0x20);
}
inline uint32_t __fastcall SelfSlot9(void *obj, void *, uint32_t time)
{
    const uint32_t v[] = {P(obj), time};
    return XDispatch(&gX[xSelf], 9, v, 2, false);
}
inline uint32_t __fastcall SelfSlot10(void *obj, void *, uint32_t time, uint32_t request)
{
    const uint32_t v[] = {P(obj), time, request};
    return XDispatch(&gX[xSelf], 10, v, 3, false);
}

// The vtable copies: the image's slots; on our side our bodies (the base's verified slots, the class's). `stubSelf`
// puts the logging stubs in primary slots 9 and 10 (Advance's callees) and 5 (UpdateFromRequest's key list).
inline void EventTables(int side, bool stubAdvance = false, bool stubKeys = false)
{
    for (unsigned i = 0; i < kEvSlots; ++i) gEvVt[i] = ImageSlot(kEvVt, i);
    for (unsigned i = 0; i < kEvUnkSlots; ++i) gEvUnkVt[i] = ImageSlot(kEvUnkVt, i);
    for (unsigned i = 0; i < kEvFaceSlots; ++i) gEvFaceVt[i] = ImageSlot(kEvFaceVt, i);
    if (side) {
        gEvVt[0] = reinterpret_cast<void *>(&cActiveAnimEventAdapters::DeletingDestructor);
        gEvVt[1] = Addr(&nGZSceneDBAnim::cActiveAnimAdapters::EventKeysPushBack), gEvVt[2] = Addr(&nGZSceneDBAnim::cActiveAnimAdapters::EventKeysRemoveAt);
        gEvVt[3] = Addr(&nGZSceneDBAnim::cActiveAnimAdapters::EventKeysEraseFrom), gEvVt[4] = Addr(&nGZSceneDBAnim::cActiveAnimAdapters::EventKeysClear);
        gEvVt[6] = Addr(&nGZSceneDBAnim::cActiveAnimAdapters::EventKeysGetAt), gEvVt[7] = Addr(&nGZSceneDBAnim::cActiveAnimAdapters::EventKeysFind);
        gEvVt[8] = Addr(&nGZSceneDBAnim::cActiveAnimAdapters::EventKeysCount);
        gEvVt[9] = reinterpret_cast<void *>(&cActiveAnimEventAdapters::UpdateWithoutRequest);
        gEvVt[10] = reinterpret_cast<void *>(&cActiveAnimEventAdapters::UpdateFromRequest);
        gEvUnkVt[0] = reinterpret_cast<void *>(&OursQuery);
        gEvFaceVt[0] = reinterpret_cast<void *>(&OursAdvance);
        gEvFaceVt[1] = reinterpret_cast<void *>(&OursShift);
        gEvFaceVt[10] = reinterpret_cast<void *>(&OursUpdate);
    }
    if (stubAdvance) {
        gEvVt[9] = reinterpret_cast<void *>(&SelfSlot9);
        gEvVt[10] = reinterpret_cast<void *>(&SelfSlot10);
    }
    if (stubKeys) gEvVt[5] = reinterpret_cast<void *>(&SelfSlot5);
    for (unsigned i = 0; i < kEvSlots; ++i) gEvVtAlt[i] = gEvVt[i];
    gEvVtAlt[1] = reinterpret_cast<void *>(&SelfSlot1);
}

// ---- the pokes: a word stored after the n-th fake call (counted over every fake), alike on both sides ----
struct Poke {
    uint32_t after;
    void *at;
    uint32_t value;
};
inline Poke gPokes[4];
inline unsigned gPokeCount = 0, gPokeCalls = 0;
inline void RunPokes()
{
    ++gPokeCalls;
    for (unsigned i = 0; i < gPokeCount; ++i)
        if (gPokes[i].after == gPokeCalls) {
            Ev(evMutate), Ev(i);
            Put(static_cast<uint8_t *>(gPokes[i].at), gPokes[i].value);
        }
}
inline void AddPoke(uint32_t after, void *at, uint32_t value)
{
    if (gPokeCount < std::size(gPokes)) gPokes[gPokeCount++] = {after, at, value};
}
// A fake's table swapped for its second one (or back).
inline uint32_t Swapped(const XFake &f) { return P(f.vt == f.table ? f.alt : f.table); }

// ---- the side's start ----
inline void StartEvent(int side, bool stubAdvance = false, bool stubKeys = false)
{
    StartActive(side);
    for (unsigned i = 0; i < kX; ++i) gX[i].Reset(0x700 + i);
    svcfx::AddRange(gX, sizeof(gX), 0x18000000);
    svcfx::AddRange(gEvVt, sizeof(gEvVt), 0x19000000);
    svcfx::AddRange(gEvVtAlt, sizeof(gEvVtAlt), 0x1a000000);
    svcfx::AddRange(gEvUnkVt, sizeof(gEvUnkVt), 0x1b000000);
    svcfx::AddRange(gEvFaceVt, sizeof(gEvFaceVt), 0x1c000000);
    svcfx::AddRange(gEvRow, sizeof(gEvRow), 0x1d000000);
    EventTables(side, stubAdvance, stubKeys);
    gPokeCount = gPokeCalls = 0;
    gMutate = &RunPokes;
    gXAgain = false;
    XFake &self = gX[xSelf];
    self.Set(1, "pp"), self.Set(5, "p"), self.Set(9, "pd"), self.Set(10, "pdp");
}

// ---- the object ----
// Where the virtual bases sit: 0 the image's (unknown +0x64, face +0x6c, the image's vbtables), 1 the face moved to
// +0x74 (vtordisp 8), 2 the unknown at +0x6c and the face at +0x74 (vtordisps 8), 3 the unknown and the real face
// fakes (xUnk, xRealFace).
inline uint32_t UnknownOffset(unsigned layout) { return layout == 2 ? 0x6c : 0x64; }
inline uint32_t FaceOffset(unsigned layout) { return layout == 1 || layout == 2 ? 0x74 : 0x6c; }
inline uint8_t *FaceOf(unsigned layout) { return gSelf + FaceOffset(layout); }
inline uint8_t *UnknownOf(unsigned layout) { return gSelf + UnknownOffset(layout); }

// The base's words and the vbtable rows for `layout`; the members drawn (the caller sets what it needs).
inline void LayEvent(std::mt19937 &fill, unsigned layout, bool ourTables = true)
{
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gSelf + i, Drawn(fill()));
    Put(gSelf, ourTables ? P(gEvVt) : P(GameAddress<void>(kEvVt)));
    int32_t *const row = gEvRow[0];
    row[0] = -4, row[3] = 0x70;
    if (layout == 3) {
        row[1] = int32_t(P(&gX[xUnk]) - P(gSelf + 4)), row[2] = int32_t(P(&gX[xRealFace]) - P(gSelf + 4));
    } else {
        row[1] = int32_t(UnknownOffset(layout)) - 4, row[2] = int32_t(FaceOffset(layout)) - 4;
    }
    if (layout == 0) PutP(gSelf + 4, GameAddress<void>(kEvVbt));
    else PutP(gSelf + 4, row);
    Put(gSelf + 8, fill() & 0xffff);
    Put(gSelf + 0xc, 0);
    Put(gSelf + 0x10, P(&gX[xOwner]));
    for (uint32_t o : {0x14u, 0x18u, 0x1cu, 0x24u, 0x28u, 0x2cu}) Put(gSelf + o, 0);
    PutP(gSelf + 0x20, &gF[fKeys]);
    Put(gSelf + 0x30, Drawn(fill() % 3));
    const uint32_t u = UnknownOffset(layout), f = FaceOffset(layout);
    Put(gSelf + u - 4, u - 0x64);
    PutP(gSelf + u, ourTables ? static_cast<void *>(gEvUnkVt) : GameAddress<void>(kEvUnkVt));
    Put(gSelf + f - 4, f - 0x6c);
    PutP(gSelf + f, ourTables ? static_cast<void *>(gEvFaceVt) : GameAddress<void>(kEvFaceVt));
    if (f + 4 < 0x80) PutP(gSelf + f + 4, GameAddress<void>(kEvVbtFace));
    if (layout == 0) PutP(gSelf + 0x74, GameAddress<void>(kEvVbtEvent));
}
inline void DumpObject(Blob &b, const uint8_t *at = gSelf, uint32_t bytes = 0x80)
{
    for (uint32_t i = 0; i < bytes; i += 4) b.push_back(Rec(VtWord(Word(at + i))));
}
inline void DumpX(Blob &b)
{
    for (const XFake &f : gX) b.push_back(uint32_t(f.refs)), b.push_back(Rec(P(f.vt)));
    DumpFakes(b);
    b.push_back(gF[fKeys].word[0]);
}

// ---- the FP environment ----
inline uint16_t GetCw()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}
inline void SetCw(uint16_t cw) { __asm fldcw cw }
constexpr uint16_t kDefaultCw = 0x027f;
struct FpEnv {
    uint16_t cw;  // precision 24 or 53 bits, any rounding
    uint32_t csr; // any rounding; FTZ, DAZ; the masks
};
inline FpEnv DrawFp(std::mt19937 &rng)
{
    FpEnv e;
    e.cw = uint16_t(0x007f | (rng() % 2 ? 0x200 : 0) | (rng() % 4) << 10);
    const unsigned csrRc = rng() % 3 == 0 ? rng() % 4 : (e.cw >> 10 & 3);
    e.csr = 0x1f80 | csrRc << 13 | (rng() % 4 == 0 ? 0x8000 : 0) | (rng() % 4 == 0 ? 0x40 : 0);
    return e;
}
inline unsigned PcPath(const FpEnv &e) { return (e.cw >> 9) & 1; } // 0: 24 bits, 1: 53
// Runs the call under the environment (restored after, also when it throws); pushes how it ended, the control word and
// MXCSR after (its flags too).
template <class Call> int UnderFp(Blob &b, const FpEnv &e, Call &&call)
{
    const unsigned saved = _mm_getcsr();
    uint16_t cwAfter = 0;
    unsigned csrAfter = 0;
    const int how = Ended(b, [&] {
        _mm_setcsr(e.csr);
        SetCw(e.cw);
        try {
            call();
        } catch (...) {
            cwAfter = GetCw(), csrAfter = _mm_getcsr();
            SetCw(kDefaultCw), _mm_setcsr(saved);
            throw;
        }
        cwAfter = GetCw(), csrAfter = _mm_getcsr();
        SetCw(kDefaultCw), _mm_setcsr(saved);
    });
    b.push_back(cwAfter), b.push_back(csrAfter);
    return how;
}

// ---- values ----
// A double worth answering in st0: float-exact values (equal times, the window's ends), full doubles (the stores' and
// the product's rounding), zeros, infinities, denormals (float and double), huge, NaNs with payloads (quiet and
// signalling, either sign).
inline uint64_t DrawDouble(std::mt19937 &rng)
{
    switch (rng() % 12) {
    case 0: return rng() % 2 ? 0 : 0x8000000000000000ull;
    case 1: return std::bit_cast<uint64_t>(double(int(rng() % 9) - 2) * 0.5);
    case 2: return std::bit_cast<uint64_t>(double(int(rng() % 41) - 10) * 0.25);
    case 3: return (rng() % 2 ? 0x7ff8000000000000ull : 0xfff8000000000000ull) | (uint64_t(rng()) << 20) | rng() % 5;
    case 4: return (rng() % 2 ? 0x7ff0000000000000ull : 0xfff0000000000000ull) | (uint64_t(rng() % 0x7ffff + 1) << 29);
    case 5: return rng() % 2 ? 0x7ff0000000000000ull : 0xfff0000000000000ull;
    case 6: return std::bit_cast<uint64_t>(double(std::bit_cast<float>(uint32_t(rng() % 0x800000 + 1))) * (rng() % 2 ? 1 : -1));
    case 7: return std::bit_cast<uint64_t>((rng() % 2 ? 1e-310 : 3.0e-300) * double(rng() % 100 + 1));
    case 8: return std::bit_cast<uint64_t>((rng() % 2 ? 3.4e38 : 1.0e300) * (1.0 + double(rng() % 100) / 7.0));
    case 9: return std::bit_cast<uint64_t>(double(std::bit_cast<float>(uint32_t(0x3c000000 + rng() % 0x6000000))));
    default: {
        const uint64_t mant = (uint64_t(rng()) << 32 | rng()) & 0xfffffffffffffull;
        const uint64_t exp = 1023 - 8 + rng() % 16;
        return (rng() % 4 == 0 ? 0x8000000000000000ull : 0) | exp << 52 | mant;
    }
    }
}
// A float word (a member's laid time): the double's float, or a NaN payload of its own.
inline uint32_t DrawFloatBits(std::mt19937 &rng)
{
    if (rng() % 8 == 0) return (rng() % 2 ? 0x7f800000u : 0xff800000u) | (rng() % 0x7fffff + 1);
    return std::bit_cast<uint32_t>(float(std::bit_cast<double>(DrawDouble(rng))));
}

} // namespace aefx
