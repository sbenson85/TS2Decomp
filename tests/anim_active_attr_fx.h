// Fixture of the Attribute / Camera tests (lane 261121e, row AN-6b): tests/anim_active_attr.cpp (cActiveAnimAttribute) and
// tests/anim_active_camera.cpp (cActiveAnimCamera). It builds on tests/anim_active_fixture.h (the object's base layout, the
// framework, the allocators) and adds one kind of fake, XF:
//   - an XF is an object of its own: a vtable at +0 (every slot logs its call, its arguments by kind, and answers a value or
//     runs a handler), a vbptr at +4 whose row leads to other XFs (the virtual bases: word 1 an unknown, word 2 a face), 0x118
//     bytes of body from +8 (a record's own fields: the channel's, the outlet's) and the bookkeeping after;
//   - slots up to 71, arities 0 to 3, a call may throw (gThrowAt, the same counter as the fixtures below), gProbe words are
//     logged at every call and gMutate runs after it;
//   - every XF has an alternate vtable (AltVt) whose slots log as slot + 0x100: a case switches one in at a chosen call, so a
//     vtable read before a call and one after it show as different logs.
// The object under test lies at gObj (0x80 bytes, the derived layout of 0x68). Both classes are driven by the same bodies
// (templates over Camera); the class's addresses are in Rvas.
#pragma once
#include "anim_active_fixture.h"
#include "sg/cActiveAnimAttribute.h"
#include "sg/cActiveAnimCamera.h"
#include "sg/cChannelData.h"
#include "sg/cChannelType.h"

#include <cstring>
#include <type_traits>

namespace axf {

using namespace aafx;
using nGZSceneDBAnim::cActiveAnimAttribute;
using nGZSceneDBAnim::cActiveAnimAttributeAdapters;
using nGZSceneDBAnim::cActiveAnimCamera;
using nGZSceneDBAnim::cActiveAnimCameraAdapters;

constexpr unsigned kSlots = 72, kXs = 128;
struct XF;
using XHandler = uint32_t (*)(XF *self, unsigned slot, const uint32_t *args);
struct XF {
    void **vt;          // +0
    int32_t *vbptr;     // +4
    uint8_t body[0x118]; // +8
    uint32_t id;
    int32_t refs;
    uint32_t word[8]; // free words for handlers
    int32_t row[4];
    unsigned arity[kSlots];
    void *table[kSlots], *alt[kSlots];
    XHandler handler[kSlots];
    uint32_t ret[kSlots];
    char kinds[kSlots][4]; // per argument: 'p' pointer (logged as its record), 'd' data, 't' a C string's text
    bool noThrow[kSlots];
};
inline XF gX[kXs];
// This lane's own probe words (gProbe has two): logged after gProbe's at every call of an XF, so a callee's view of more of the
// object (its vtable, its vtordisps, a field) shows in the log.
inline const void *gProbeX[6] = {};
inline void ClearProbeX()
{
    for (const void *&p : gProbeX) p = nullptr;
}

inline uint32_t XDispatch(XF *self, unsigned slot, const uint32_t *a, unsigned n, unsigned logAs)
{
    Ev(evCall), Ev(self->id), Ev(logAs);
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(VtWord(Word(probe))));
    for (const void *probe : gProbeX)
        if (probe) Ev(Rec(VtWord(Word(probe))));
    for (unsigned i = 0; i < n; ++i) {
        const char k = self->kinds[slot][i];
        if (k == 't') LogText(static_cast<const char *>(Ptr(a[i])));
        else Ev(k == 'p' ? Rec(a[i]) : a[i]);
    }
    if (!self->noThrow[slot] && ++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
    uint32_t r;
    if (self->handler[slot]) r = self->handler[slot](self, slot, a);
    else if (slot == 1) r = uint32_t(++self->refs);
    else if (slot == 2) r = uint32_t(--self->refs);
    else r = self->ret[slot];
    if (gMutate) gMutate();
    return r;
}
namespace detail {
template <unsigned S, unsigned Log> struct XGen {
    static uint32_t __fastcall F0(XF *s, void *) { return XDispatch(s, S, nullptr, 0, S + Log); }
    static uint32_t __fastcall F1(XF *s, void *, uint32_t a)
    {
        const uint32_t v[] = {a};
        return XDispatch(s, S, v, 1, S + Log);
    }
    static uint32_t __fastcall F2(XF *s, void *, uint32_t a, uint32_t b)
    {
        const uint32_t v[] = {a, b};
        return XDispatch(s, S, v, 2, S + Log);
    }
    static uint32_t __fastcall F3(XF *s, void *, uint32_t a, uint32_t b, uint32_t c)
    {
        const uint32_t v[] = {a, b, c};
        return XDispatch(s, S, v, 3, S + Log);
    }
    static void __fastcall Unexpected(XF *s, void *)
    {
        std::fprintf(stderr, "axf: unexpected call of XF %#x slot %u\n", s->id, S);
        std::abort();
    }
};
inline void *gGenFn[2][kSlots][5];
template <size_t... S> void FillX(std::index_sequence<S...>)
{
    ((gGenFn[0][S][0] = reinterpret_cast<void *>(&XGen<S, 0>::F0), gGenFn[0][S][1] = reinterpret_cast<void *>(&XGen<S, 0>::F1),
      gGenFn[0][S][2] = reinterpret_cast<void *>(&XGen<S, 0>::F2), gGenFn[0][S][3] = reinterpret_cast<void *>(&XGen<S, 0>::F3),
      gGenFn[0][S][4] = reinterpret_cast<void *>(&XGen<S, 0>::Unexpected),
      gGenFn[1][S][0] = reinterpret_cast<void *>(&XGen<S, 0x100>::F0), gGenFn[1][S][1] = reinterpret_cast<void *>(&XGen<S, 0x100>::F1),
      gGenFn[1][S][2] = reinterpret_cast<void *>(&XGen<S, 0x100>::F2), gGenFn[1][S][3] = reinterpret_cast<void *>(&XGen<S, 0x100>::F3),
      gGenFn[1][S][4] = reinterpret_cast<void *>(&XGen<S, 0x100>::Unexpected)),
     ...);
}
} // namespace detail

template <size_t N> void Set(XF &x, unsigned slot, const char (&argKinds)[N], uint32_t result = 0, XHandler fn = nullptr)
{
    static_assert(N - 1 <= 3, "at most 3 arguments");
    x.arity[slot] = N - 1;
    x.table[slot] = detail::gGenFn[0][slot][N - 1];
    x.alt[slot] = detail::gGenFn[1][slot][N - 1];
    x.ret[slot] = result;
    x.handler[slot] = fn;
    std::memset(x.kinds[slot], 0, 4);
    for (size_t i = 0; i + 1 < N; ++i) x.kinds[slot][i] = argKinds[i];
}
inline void ResetX(XF &x, uint32_t id)
{
    if (!detail::gGenFn[0][0][0]) detail::FillX(std::make_index_sequence<kSlots>());
    std::memset(x.body, 0, sizeof(x.body));
    x.vt = x.table;
    x.vbptr = x.row;
    x.id = id;
    x.refs = 1000;
    std::memset(x.word, 0, sizeof(x.word));
    x.row[0] = -4, x.row[1] = x.row[2] = x.row[3] = 0;
    for (unsigned i = 0; i < kSlots; ++i) {
        x.arity[i] = 0;
        x.table[i] = detail::gGenFn[0][i][4];
        x.alt[i] = detail::gGenFn[1][i][4];
        x.handler[i] = nullptr, x.ret[i] = 0, x.noThrow[i] = false;
    }
    std::memset(x.kinds, 0, sizeof(x.kinds));
    Set(x, 1, "");
    Set(x, 2, "");
    x.noThrow[1] = x.noThrow[2] = true;
}
// The counts (slot 1) of every fake may fail too. The releases (slot 2) never do: a release that throws ends the original in
// std::terminate (the releases run where its frames cannot unwind).
inline void AllowCountThrows()
{
    for (XF &x : gX) x.noThrow[1] = false;
}
inline XF &X(unsigned i) { return gX[i]; }
inline void *XP(unsigned i) { return &gX[i]; }
inline void UseAlt(XF &x) { x.vt = x.alt; }
inline void UseAlt(unsigned i) { gX[i].vt = gX[i].alt; }
inline XF *XAt(const void *p) { return &gX[(static_cast<const uint8_t *>(p) - reinterpret_cast<const uint8_t *>(gX)) / sizeof(XF)]; }

// x's vbtable word `word` leading to `to` (counted from x + 4).
inline void Lead(XF &x, unsigned word, const void *to)
{
    x.row[word] = int32_t(P(to) - P(reinterpret_cast<uint8_t *>(&x) + 4));
}
// x with its cIGZUnknown (virtual base word 1) the XF `unknown`.
inline void WithUnknown(unsigned x, unsigned unknown, unsigned face = ~0u)
{
    Lead(gX[x], 1, &gX[unknown]);
    if (face != ~0u) Lead(gX[x], 2, &gX[face]);
}

// The case's fakes start from nothing: the director's framework answers fake XF kFramework.
inline void *gFrameworkX = nullptr;
inline void *__fastcall XDirectorFramework(void *, void *) { return gFrameworkX; }
inline void StartX(int side, unsigned framework)
{
    StartActive(side);
    for (unsigned i = 0; i < kXs; ++i) ResetX(gX[i], 0x700 + i);
    svcfx::AddRange(gX, sizeof(gX), 0x20000000);
    if (framework == ~0u) return; // aafx's director (gF[fFramework]) stays: the base's key list
    gFrameworkX = &gX[framework];
    svcfx::detail::gDirectorVT[12] = reinterpret_cast<void *>(&XDirectorFramework);
}

// ---- texts ----
// Names and categories: a small set (equal ignoring case, and not), at fixed places in gText.
inline const char *const kWords[] = {"a", "A", "name", "NAME", "Nam", "", "*", "cat", "CAT", "wheel_l"};
constexpr unsigned kWordCount = 10;
inline const char *WordAt(unsigned i)
{
    char *const at = gText + 0x10 * (i % kWordCount);
    return at;
}
inline void LayWords()
{
    for (unsigned i = 0; i < kWordCount; ++i) std::strcpy(gText + 0x10 * i, kWords[i]);
    for (unsigned i = kWordCount; i < 0x40; ++i) std::strcpy(gText + 0x10 * i, "other");
}
inline uint32_t WordP(unsigned i) { return P(WordAt(i)); }

// A byte answered as a boolean: the low byte, with filler in the rest half of the time (the code tests one byte).
inline uint32_t Flag(std::mt19937 &rng, bool v) { return uint32_t(v) | (rng() % 2 ? uint32_t(rng()) << 8 : 0); }

// ---- the saved globals of the data faces' pool and the channel types' cells ----
constexpr uint32_t kPoolWords[] = {0x10632a8, 0x10632ac, 0x10632b0, 0x10632b4, 0x10f5b60, 0x10f5b64, 0x10f5b68, 0x10f5b6c};
struct PoolGuard {
    uint32_t saved[std::size(kPoolWords)];
    PoolGuard()
    {
        for (size_t i = 0; i < std::size(kPoolWords); ++i) saved[i] = *GameAddress<uint32_t>(kPoolWords[i]);
    }
    ~PoolGuard()
    {
        for (size_t i = 0; i < std::size(kPoolWords); ++i) *GameAddress<uint32_t>(kPoolWords[i]) = saved[i];
    }
    // The pool empty with elements of 0x2c and refills of `perBlock` elements (the type cells empty: made again).
    static void Start(unsigned perBlock, unsigned extra)
    {
        *GameAddress<uint32_t>(0x10632a8) = 0x2c;
        *GameAddress<uint32_t>(0x10632ac) = 0x2c * perBlock + extra;
        *GameAddress<uint32_t>(0x10632b0) = 0;
        *GameAddress<uint32_t>(0x10632b4) = 0;
        for (size_t i = 4; i < std::size(kPoolWords); ++i) *GameAddress<uint32_t>(kPoolWords[i]) = 0;
    }
    static void Dump(Blob &b)
    {
        for (size_t i = 0; i < std::size(kPoolWords); ++i) b.push_back(Rec(*GameAddress<uint32_t>(kPoolWords[i])));
    }
};

// ---- the class ----
struct Rvas {
    uint32_t construct, destruct, deleting, factory, findOutlet, makeChannel, update, qi;
    uint32_t vbTable, vTable, vTableUnknown, vTableFace, vbTable60, vbTable64, anyText;
    uint32_t iid;
    const char *name;
};
constexpr Rvas kAttribute = {0x9febe0, 0x9fef20, 0x9ff090, 0x9ff0b0, 0x9ff870, 0x9ff590, 0x9ff130, 0x9ff540,
                             0xe64f98, 0xe64f0c, 0xe64f3c, 0xe64f4c, 0xe64fa8, 0xe64fb0, 0xe64e94, 0x49f5f8a3, "Attribute"};
constexpr Rvas kCamera = {0x9f6a30, 0x9f6d70, 0x9f6ee0, 0x9f6f70, 0x9f77d0, 0x9f7520, 0x9f7000, 0x9f74a0,
                          0xe64bd4, 0xe64b48, 0xe64b78, 0xe64b88, 0xe64be4, 0xe64bec, 0xe64a80, 0xad332890, "Camera"};

// The bodies under test, per side (0 the image's, 1 ours).
struct Bodies2 {
    void *construct, *destruct, *deleting, *factory, *findOutlet, *makeChannel, *update, *qi, *releaseNode;
};
inline Bodies2 gB2[2];
inline const Bodies2 &B2() { return gB2[gSide]; }
template <bool Camera> void LoadBodies2(difftest::Context &ctx)
{
    // Ours: the compiler's constructor (the hook's alias), the class's Create, and the hooks' adapters (the face's and the
    // unknown's bodies take `this` at the face / the unknown, as after the image's vtordisp thunks).
    using C = std::conditional_t<Camera, cActiveAnimCamera, cActiveAnimAttribute>;
    using A = std::conditional_t<Camera, cActiveAnimCameraAdapters, cActiveAnimAttributeAdapters>;
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies(ctx);
    Bodies2 &o = gB2[0];
    o.construct = ctx.Original<void *>(r.construct), o.destruct = ctx.Original<void *>(r.destruct);
    o.deleting = ctx.Original<void *>(r.deleting), o.factory = ctx.Original<void *>(r.factory);
    o.findOutlet = ctx.Original<void *>(r.findOutlet), o.makeChannel = ctx.Original<void *>(r.makeChannel);
    o.update = ctx.Original<void *>(r.update), o.qi = ctx.Original<void *>(r.qi);
    o.releaseNode = ctx.Original<void *>(0x9f6f40);
    Bodies2 &u = gB2[1];
    u.construct = const_cast<uint8_t *>(Camera ? &nGZSceneDBAnim::AN_cActiveAnimCamera_Constructor
                                               : &nGZSceneDBAnim::AN_cActiveAnimAttribute_Constructor);
    u.destruct = reinterpret_cast<void *>(&A::Destruct), u.deleting = reinterpret_cast<void *>(&A::DeletingDestructor);
    u.factory = reinterpret_cast<void *>(&C::Create);
    u.findOutlet = reinterpret_cast<void *>(&A::FindOutlet), u.makeChannel = reinterpret_cast<void *>(&A::MakeChannel);
    u.update = reinterpret_cast<void *>(&A::Update);
    u.qi = reinterpret_cast<void *>(&A::QueryInterface);
    u.releaseNode = reinterpret_cast<void *>(&cActiveAnimAttributeAdapters::Advance);
}

// The derived object at gObj: filler, then the vtable words of the class's image (its tables are the real ones when
// `real`; else the vbptr leads to the row `rows` laid in gRow[0]).
inline void LayDerived(std::mt19937 &fill)
{
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
}

} // namespace axf
