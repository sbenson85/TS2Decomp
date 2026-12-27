#pragma once
// Fixture of cAnimResourceConst::BuildFromSource's difftests, the targets part (lane 261120g, rows AN-5g to AN-5i):
// scripted objects of 64 slots (the source's targets, their channels, IK chains and IK targets: evfx's fakes have 32).
//   - every call logged like evfx's fakes (evCall, the object's id, the slot, gProbe's words, the arguments by kind:
//     'p' a pointer as its record, 't' a C string's text, else data), counted against evfx::gThrowAt (throw 7; slots
//     1 / 2 are the counts and never throw) and followed by evfx::gMutate;
//   - each slot answers its handler's word or a fixed word; floats through st0;
//   - the object's primary vtable (gObj + 0) is a table whose slot 13 (IsDetailChannel) logs and answers the case's
//     word for the channel; every other slot aborts;
//   - cRZString::Sprintf (0x1ad6f7 and ours) is stood in by BuildSprintf: its text logged, then set (the image's own
//     reaches CRT imports).
#include "anim_res_build_fx.h"
#include "rz/cRZString.h"

#include <cstdarg>
#include <cstdio>

namespace abfx {

constexpr unsigned kObjSlots = 64;
constexpr unsigned kTargets = 3, kChannels = 8, kChains = 4, kIKTargets = 4;
constexpr unsigned kFirstTarget = 0, kFirstChannel = kFirstTarget + kTargets, kFirstChain = kFirstChannel + kChannels,
                   kFirstIKTarget = kFirstChain + kChains, kObjs = kFirstIKTarget + kIKTargets;
enum : uint32_t { evSprintf = 0x5b1, evPrimary = 0x5b2 };

struct Obj;
using ObjHandler = uint32_t (*)(Obj *self, unsigned slot, const uint32_t *args);
struct Obj {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t pad;
    void *table[kObjSlots];
    ObjHandler handler[kObjSlots];
    uint32_t ret[kObjSlots];
    char kinds[kObjSlots][4];
    bool noThrow[kObjSlots];
    unsigned calls[kObjSlots]; // this side's calls per slot
    template <size_t N> void Set(unsigned slot, const char (&argKinds)[N], uint32_t result = 0, ObjHandler fn = nullptr);
    void SetFloat(unsigned slot, uint32_t bits, ObjHandler fn = nullptr);
};
inline Obj gObjs[kObjs];
inline unsigned ObjIndex(const Obj *o) { return unsigned(o - gObjs); }

inline uint32_t ObjDispatch(Obj *self, unsigned slot, const uint32_t *a, unsigned n)
{
    Ev(evCall), Ev(self->id), Ev(slot);
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(Word(probe)));
    for (unsigned i = 0; i < n; ++i) {
        const char k = self->kinds[slot][i];
        if (k == 't') LogText(static_cast<const char *>(Ptr(a[i])));
        else Ev(k == 'p' ? Rec(a[i]) : a[i]);
    }
    ++self->calls[slot];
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
template <unsigned S> struct ObjGen {
    static uint32_t __fastcall F0(Obj *s, void *) { return ObjDispatch(s, S, nullptr, 0); }
    static uint32_t __fastcall F1(Obj *s, void *, uint32_t a)
    {
        const uint32_t v[] = {a};
        return ObjDispatch(s, S, v, 1);
    }
    static uint32_t __fastcall F2(Obj *s, void *, uint32_t a, uint32_t b)
    {
        const uint32_t v[] = {a, b};
        return ObjDispatch(s, S, v, 2);
    }
    static uint32_t __fastcall F3(Obj *s, void *, uint32_t a, uint32_t b, uint32_t c)
    {
        const uint32_t v[] = {a, b, c};
        return ObjDispatch(s, S, v, 3);
    }
    static float __fastcall FF(Obj *s, void *) { return Float(ObjDispatch(s, S, nullptr, 0)); }
    static void __fastcall Unexpected(Obj *s, void *)
    {
        std::fprintf(stderr, "abfx: unexpected call of object %#x slot %u\n", s->id, S);
        std::abort();
    }
};
inline void *gObjGen[kObjSlots][6];
template <size_t... S> void FillObj(std::index_sequence<S...>)
{
    ((gObjGen[S][0] = reinterpret_cast<void *>(&ObjGen<S>::F0),
      gObjGen[S][1] = reinterpret_cast<void *>(&ObjGen<S>::F1),
      gObjGen[S][2] = reinterpret_cast<void *>(&ObjGen<S>::F2),
      gObjGen[S][3] = reinterpret_cast<void *>(&ObjGen<S>::F3),
      gObjGen[S][4] = reinterpret_cast<void *>(&ObjGen<S>::FF),
      gObjGen[S][5] = reinterpret_cast<void *>(&ObjGen<S>::Unexpected)),
     ...);
}
} // namespace detail

template <size_t N> void Obj::Set(unsigned slot, const char (&argKinds)[N], uint32_t result, ObjHandler fn)
{
    static_assert(N - 1 <= 3, "at most 3 arguments");
    table[slot] = detail::gObjGen[slot][N - 1];
    ret[slot] = result;
    handler[slot] = fn;
    std::memset(kinds[slot], 0, 4);
    for (size_t i = 0; i + 1 < N; ++i) kinds[slot][i] = argKinds[i];
}
inline void Obj::SetFloat(unsigned slot, uint32_t bits, ObjHandler fn)
{
    table[slot] = detail::gObjGen[slot][4];
    ret[slot] = bits;
    handler[slot] = fn;
}

// ---- the object's primary vtable: slot 13 answers gKeepWord[channel] (only al counts) ----
inline void *gPrimaryVt[16];
inline uint32_t gKeepWord[kObjs];
inline unsigned gKeepAsked[kObjs]; // this side's asks per object
inline uint32_t __fastcall PrimaryKeep(void *self, void *, uint32_t channel)
{
    Ev(evPrimary), Ev(Rec(P(self))), Ev(Rec(channel));
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(Word(probe)));
    if (++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
    const Obj *const o = static_cast<const Obj *>(Ptr(channel));
    if (o < gObjs || o >= gObjs + kObjs) return 0x0badc0deu;
    ++gKeepAsked[ObjIndex(o)];
    return gKeepWord[ObjIndex(o)];
}
inline void __fastcall PrimaryUnexpected(void *, void *)
{
    std::fprintf(stderr, "abfx: unexpected call of the object's primary vtable\n");
    std::abort();
}

// ---- cRZString::Sprintf's stand-in ----
inline unsigned gSprintfs = 0; // this side's calls
inline cRZString *__cdecl BuildSprintf(cRZString *self, const char *fmt, ...)
{
    char text[160];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    ++gSprintfs;
    Ev(evSprintf);
    LogText(text);
    self->mString = text;
    return self;
}

// Both sides, after StartSource: every object with only its counts, ids 0x6100 + index; the primary vtable at gObj.
inline void StartObjs()
{
    if (!detail::gObjGen[0][0]) detail::FillObj(std::make_index_sequence<kObjSlots>());
    for (unsigned i = 0; i < kObjs; ++i) {
        Obj &o = gObjs[i];
        o.vt = o.table;
        o.id = 0x6100 + i;
        o.refs = 1000;
        o.pad = 0;
        for (unsigned s = 0; s < kObjSlots; ++s)
            o.table[s] = detail::gObjGen[s][5], o.handler[s] = nullptr, o.ret[s] = 0, o.noThrow[s] = false,
            o.calls[s] = 0;
        std::memset(o.kinds, 0, sizeof(o.kinds));
        o.Set(1, "");
        o.Set(2, "");
        o.noThrow[1] = o.noThrow[2] = true;
    }
    for (void *&slot : gPrimaryVt) slot = reinterpret_cast<void *>(&PrimaryUnexpected);
    gPrimaryVt[13] = reinterpret_cast<void *>(&PrimaryKeep);
    std::memset(gKeepWord, 0, sizeof(gKeepWord));
    std::memset(gKeepAsked, 0, sizeof(gKeepAsked));
    gSprintfs = 0;
    svcfx::AddRange(gObjs, sizeof(gObjs), 0x2a000000);
    svcfx::AddRange(gPrimaryVt, sizeof(gPrimaryVt), 0x2b000000);
}

} // namespace abfx
