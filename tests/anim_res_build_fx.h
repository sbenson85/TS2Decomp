#pragma once
// Fixture of cAnimResourceConst::BuildFromSource's difftests (lane 261120f, rows AN-5g to AN-5i): a scripted source.
//   - the source is a cIAnimResource face of 64 slots (evfx's fakes have 32): every call logged (the slot, its
//     arguments as data), counted against evfx::gThrowAt (throw 7) and followed by evfx::gMutate; each slot answers
//     its handler's word (gSourceHandler) or a fixed word (gSourceRet), floats through st0 like a float getter;
//   - its vbptr (+4) leads to evfx::gFakes[0], the source's cISGResource virtual base (slot 17 logged);
//   - texts the source hands out live in gBuildText (registered, the same addresses on both sides).
#include "anim_res_fixture.h"

#include <utility>

namespace abfx {

using namespace arfx;

constexpr unsigned kSourceSlots = 64;
constexpr uint32_t kSourceId = 0x5000;
constexpr uint32_t kSecondaryFake = 0;

using SourceHandler = uint32_t (*)(unsigned slot, const uint32_t *args);
struct SourceFake {
    void **vt;
    int32_t *vbptr; // +4: word 1 to the secondary (gFakes[kSecondaryFake])
    uint32_t pad[2];
};
inline SourceFake gBuildSource;
inline int32_t gSourceVbt[2];
inline void *gSourceVt[kSourceSlots];
inline SourceHandler gSourceHandler[kSourceSlots];
inline uint32_t gSourceRet[kSourceSlots];
inline unsigned gSourceCalls[kSourceSlots]; // calls per slot in this side's run
alignas(16) inline char gBuildText[0x4000];
inline uint32_t gBuildTextUsed = 0;

inline uint32_t SourceDispatch(unsigned slot, const uint32_t *a, unsigned n)
{
    Ev(evCall), Ev(kSourceId), Ev(slot);
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(Word(probe)));
    for (unsigned i = 0; i < n; ++i) Ev(a[i]);
    ++gSourceCalls[slot];
    if (++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
    const uint32_t r = gSourceHandler[slot] ? gSourceHandler[slot](slot, a) : gSourceRet[slot];
    if (gMutate) gMutate();
    return r;
}

namespace detail {
template <unsigned S> struct SourceGen {
    static uint32_t __fastcall F0(SourceFake *, void *) { return SourceDispatch(S, nullptr, 0); }
    static uint32_t __fastcall F1(SourceFake *, void *, uint32_t a)
    {
        const uint32_t v[] = {a};
        return SourceDispatch(S, v, 1);
    }
    static uint32_t __fastcall F2(SourceFake *, void *, uint32_t a, uint32_t b)
    {
        const uint32_t v[] = {a, b};
        return SourceDispatch(S, v, 2);
    }
    static float __fastcall FF(SourceFake *, void *) { return Float(SourceDispatch(S, nullptr, 0)); }
    static void __fastcall Unexpected(SourceFake *, void *)
    {
        std::fprintf(stderr, "abfx: unexpected call of the source's slot %u\n", S);
        std::abort();
    }
};
inline void *gSourceGen[kSourceSlots][5];
template <size_t... S> void FillSource(std::index_sequence<S...>)
{
    ((gSourceGen[S][0] = reinterpret_cast<void *>(&SourceGen<S>::F0),
      gSourceGen[S][1] = reinterpret_cast<void *>(&SourceGen<S>::F1),
      gSourceGen[S][2] = reinterpret_cast<void *>(&SourceGen<S>::F2),
      gSourceGen[S][3] = reinterpret_cast<void *>(&SourceGen<S>::FF),
      gSourceGen[S][4] = reinterpret_cast<void *>(&SourceGen<S>::Unexpected)),
     ...);
}
} // namespace detail

// A slot of `args` arguments (0-2) answering `ret` (or its handler's word).
inline void SetSource(unsigned slot, unsigned args, uint32_t ret = 0, SourceHandler fn = nullptr)
{
    gSourceVt[slot] = detail::gSourceGen[slot][args];
    gSourceRet[slot] = ret, gSourceHandler[slot] = fn;
}
// A slot of no arguments answering a float in st0 (its bits, or its handler's).
inline void SetSourceFloat(unsigned slot, uint32_t bits, SourceHandler fn = nullptr)
{
    gSourceVt[slot] = detail::gSourceGen[slot][3];
    gSourceRet[slot] = bits, gSourceHandler[slot] = fn;
}

// A text in gBuildText (null for nullopt-like: pass nullptr).
inline const char *PutText(const std::string &s)
{
    if (gBuildTextUsed + s.size() + 1 > sizeof(gBuildText)) std::abort();
    char *const at = gBuildText + gBuildTextUsed;
    std::memcpy(at, s.c_str(), s.size() + 1);
    gBuildTextUsed += uint32_t(s.size() + 1);
    return at;
}

// Both sides: evfx's and arfx's start, then the source with every slot unexpected, its vbptr to the secondary fake.
inline void StartSource()
{
    if (!detail::gSourceGen[0][0]) detail::FillSource(std::make_index_sequence<kSourceSlots>());
    Start();
    for (unsigned i = 0; i < kSourceSlots; ++i)
        gSourceVt[i] = detail::gSourceGen[i][4], gSourceHandler[i] = nullptr, gSourceRet[i] = 0, gSourceCalls[i] = 0;
    gBuildSource.vt = gSourceVt;
    gBuildSource.vbptr = gSourceVbt;
    gBuildSource.pad[0] = gBuildSource.pad[1] = 0;
    gSourceVbt[0] = -4;
    gSourceVbt[1] = int32_t(P(&gFakes[kSecondaryFake]) - P(&gBuildSource.vbptr));
    gFakes[kSecondaryFake].Set(17, "", 0x5ec0017);
    std::memset(gBuildText, 0, sizeof(gBuildText));
    gBuildTextUsed = 0;
    svcfx::AddRange(&gBuildSource, sizeof(gBuildSource), 0x26000000);
    svcfx::AddRange(gSourceVbt, sizeof(gSourceVbt), 0x27000000);
    svcfx::AddRange(gSourceVt, sizeof(gSourceVt), 0x28000000);
    svcfx::AddRange(gBuildText, sizeof(gBuildText), 0x29000000);
}

} // namespace abfx
