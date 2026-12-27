// Differential test for the free function 0x9de9b0 (src/sg/cChannelEvaluate.cpp, lane 261118c, row AN-2y), the cubic
// keys curve cut to zero over a time range that cChannelStrategy::Evaluate forwards to.
//
// The keys face is a fake holding up to four components' key lists, answering its slots the way
// cSharedChannelCubicKeys does (find, insert, erase, the key fields; sg/cSharedChannelCubicKeys.h) and logging every
// call with its arguments. Hermite's value, slope and index are drawn per call. A "chaos" case also answers some key
// times, key searches and key counts with drawn values (NaN, signed zeros, denormals, indices out of range), so a
// caller that passes on the wrong answer shows. Times are either on a coarse grid (equal times, runs of keys at one
// time) or spread over many exponents (differences that round). Each case draws an x87 control word (24, 53 or 64-bit
// precision, any rounding) and an SSE rounding mode, and keeps the control word and MXCSR the call leaves.
#include "anim_channels_fixture.h"
#include "sg/cChannelStrategy.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include <xmmintrin.h>

namespace {

using namespace nGZSceneDBAnim;
using anfx::Bits;
using anfx::Blob;
using anfx::Float;
using anfx::Paths;
using anfx::SomeFloat;

std::vector<uint32_t> gLog;

struct Key {
    float t, v, in, out;
};

struct Target {
    void *const *vt;
    uint32_t count;
};

struct Keys {
    void *const *vt;
    Target *target;
    std::vector<Key> lists[4];
    bool chaos;
    std::mt19937 draw; // the drawn answers (chaos, Hermite, indices out of range)
};

void Log(uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0)
{
    gLog.push_back(a), gLog.push_back(b), gLog.push_back(c), gLog.push_back(d);
}

std::vector<Key> *List(Keys *k, uint32_t ch) { return ch < 4 ? &k->lists[ch] : nullptr; }
bool In(Keys *k, uint32_t ch, int32_t i)
{
    const std::vector<Key> *const l = List(k, ch);
    return l && i >= 0 && size_t(i) < l->size();
}
// A drawn float: SomeFloat, or a time near the list's.
float Drawn(Keys *k) { return k->draw() % 2 ? SomeFloat(k->draw) : float(k->draw() % 13) * 0.5f; }

uint32_t __fastcall TgCount(Target *t, void *)
{
    Log(0x103, t->count);
    return t->count;
}
Target *__fastcall KTarget(Keys *k, void *)
{
    Log(0x10f);
    return k->target;
}
void __fastcall KReserve(Keys *, void *, uint32_t count, uint32_t ch) { Log(0x11d, count, ch); }
void __fastcall KAdd(Keys *k, void *, float t, float v, float in, float out, uint32_t ch, uint32_t replace)
{
    Log(0x11e, Bits(t), Bits(v), Bits(in)), Log(0x11e0, Bits(out), ch, replace);
    if (std::vector<Key> *const l = List(k, ch)) l->push_back({t, v, in, out});
}
void __fastcall KInsert(Keys *k, void *, float t, float v, float in, float out, uint32_t ch, uint32_t replace)
{
    Log(0x11f, Bits(t), Bits(v), Bits(in)), Log(0x11f0, Bits(out), ch, replace);
    std::vector<Key> *const l = List(k, ch);
    if (!l) return;
    auto at = l->begin();
    while (at != l->end() && !(t < at->t)) ++at; // after the keys at or before the time
    l->insert(at, {t, v, in, out});
}
void __fastcall KErase(Keys *k, void *, int32_t i, uint32_t ch)
{
    Log(0x120, uint32_t(i), ch);
    if (In(k, ch, i)) List(k, ch)->erase(List(k, ch)->begin() + i);
}
void __fastcall KClear(Keys *k, void *, uint32_t ch)
{
    Log(0x121, ch);
    if (std::vector<Key> *const l = List(k, ch)) l->clear();
}
template <int S> void __fastcall KSet(Keys *k, void *, float v, int32_t i, uint32_t ch)
{
    Log(0x100 + S, Bits(v), uint32_t(i), ch);
    if (!In(k, ch, i)) return;
    Key &key = (*List(k, ch))[size_t(i)];
    (S == 37 ? key.in : key.out) = v;
}
void __fastcall KFlag(Keys *, void *) { Log(0x128); }
float __fastcall KGet(Keys *k, void *, int32_t i, uint32_t ch, float *v, float *in, float *out)
{
    Log(0x12d, uint32_t(i), ch);
    if (In(k, ch, i)) {
        const Key &key = (*List(k, ch))[size_t(i)];
        *v = key.v, *in = key.in, *out = key.out;
        return key.t;
    }
    *v = Drawn(k), *in = Drawn(k), *out = Drawn(k);
    return Drawn(k);
}
template <int S> float __fastcall KField(Keys *k, void *, int32_t i, uint32_t ch)
{
    Log(0x100 + S, uint32_t(i), ch);
    if (!In(k, ch, i) || (k->chaos && k->draw() % 6 == 0)) return Drawn(k);
    const Key &key = (*List(k, ch))[size_t(i)];
    return S == 46 ? key.t : S == 47 ? key.v : key.in;
}
int32_t FindIn(const std::vector<Key> &l, float t, uint32_t start)
{
    if (l.empty()) return -1;
    int32_t found = -1;
    for (size_t i = std::min<size_t>(start, l.size() - 1); i < l.size() && !(t < l[i].t); ++i) found = int32_t(i);
    return found;
}
int32_t __fastcall KFind(Keys *k, void *, float t, uint32_t start, uint32_t ch)
{
    Log(0x132, Bits(t), start, ch);
    if (k->chaos && k->draw() % 5 == 0) return int32_t(k->draw() % 8) - 2;
    const std::vector<Key> *const l = List(k, ch);
    return l ? FindIn(*l, t, start) : -1;
}
int32_t __fastcall KCount(Keys *k, void *, uint32_t ch)
{
    Log(0x134, ch);
    const std::vector<Key> *const l = List(k, ch);
    const int32_t n = l ? int32_t(l->size()) : 0;
    return k->chaos && k->draw() % 6 == 0 ? n + int32_t(k->draw() % 3) - 1 : n;
}
uint32_t __fastcall KHermite(Keys *k, void *, float t, int32_t *hint, uint32_t ch, float *v, float *s)
{
    Log(0x137, Bits(t), uint32_t(*hint), ch);
    *v = Drawn(k), *s = Drawn(k);
    *hint = int32_t(k->draw() % 5);
    return 0xabcd0000u | (k->draw() & 1); // al only
}

void *const *TargetVTable()
{
    static void *vt[4] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&TgCount)};
    return vt;
}
void *const *KeysVTable()
{
    static void *vt[60] = {};
    vt[15] = reinterpret_cast<void *>(&KTarget);
    vt[29] = reinterpret_cast<void *>(&KReserve);
    vt[30] = reinterpret_cast<void *>(&KAdd);
    vt[31] = reinterpret_cast<void *>(&KInsert);
    vt[32] = reinterpret_cast<void *>(&KErase);
    vt[33] = reinterpret_cast<void *>(&KClear);
    vt[37] = reinterpret_cast<void *>(&KSet<37>);
    vt[38] = reinterpret_cast<void *>(&KSet<38>);
    vt[40] = reinterpret_cast<void *>(&KFlag);
    vt[45] = reinterpret_cast<void *>(&KGet);
    vt[46] = reinterpret_cast<void *>(&KField<46>);
    vt[47] = reinterpret_cast<void *>(&KField<47>);
    vt[48] = reinterpret_cast<void *>(&KField<48>);
    vt[50] = reinterpret_cast<void *>(&KFind);
    vt[52] = reinterpret_cast<void *>(&KCount);
    vt[55] = reinterpret_cast<void *>(&KHermite);
    return vt;
}

// ---- the cases ----
struct Case {
    uint32_t count;
    bool chaos, spread;
    std::vector<Key> lists[4];
    float t1, t2, end;
    uint32_t refuseEmpty;
};

// A time: on the grid (halves from 0 to 6) or spread over exponents, now and then a special value.
float SomeTime(std::mt19937 &rng, bool spread)
{
    if (rng() % 16 == 0) return SomeFloat(rng);
    if (!spread) return float(rng() % 13) * 0.5f;
    return std::ldexp(float(1 + rng() % 0xffffff) / float(0x1000000), int(rng() % 24) - 8);
}
float SomeTangent(std::mt19937 &rng) { return rng() % 4 ? float(int32_t(rng() % 2001) - 1000) / 64.0f : SomeFloat(rng); }

Case Draw(std::mt19937 &rng)
{
    Case c{};
    c.count = rng() % 8 == 0 ? 0 : 1 + rng() % 3;
    c.chaos = rng() % 4 == 0;
    c.spread = rng() % 3 == 0;
    for (std::vector<Key> &l : c.lists) {
        const uint32_t n = rng() % 3 == 0 ? rng() % 3 : rng() % 9;
        for (uint32_t i = 0; i < n; ++i) l.push_back({SomeTime(rng, c.spread), SomeFloat(rng), SomeTangent(rng), SomeTangent(rng)});
        // Mostly in time order (as the class keeps them), now and then as drawn.
        if (rng() % 8) std::stable_sort(l.begin(), l.end(), [](const Key &a, const Key &b) { return a.t < b.t; });
        if (!l.empty() && rng() % 3 == 0) l[rng() % l.size()].t = 0.0f;
    }
    // The range: from times of the first list, zero, or drawn; mostly in order.
    auto pick = [&]() {
        const std::vector<Key> &l = c.lists[0];
        switch (rng() % 5) {
        case 0: return 0.0f;
        case 1:
        case 2: return l.empty() ? SomeTime(rng, c.spread) : l[rng() % l.size()].t;
        default: return SomeTime(rng, c.spread);
        }
    };
    c.t1 = pick(), c.t2 = pick();
    if (rng() % 6 == 0) c.t2 = c.t1;
    if (rng() % 5 && c.t1 > c.t2) std::swap(c.t1, c.t2);
    if (rng() % 64 == 0) (rng() % 2 ? c.t1 : c.t2) = Float(0x7fc00000u | rng() % 0x400000u); // a NaN end of the range
    switch (rng() % 4) {
    case 0: c.end = c.t2; break;
    case 1: c.end = c.t2 + 1.0f; break;
    default: c.end = SomeTime(rng, c.spread); break;
    }
    c.refuseEmpty = rng() % 3 == 0 ? rng() | 1 : rng() & 0xffffff00u;
    return c;
}

uint16_t GetCw()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}
void SetCw(uint16_t cw)
{
    __asm fldcw cw
}
constexpr uint16_t kDefaultCw = 0x027f;

enum PathId {
    pOrder, pEmptyRefused, pNotEmpty, pNoComponents, pWhole, pNoKeyAtT1, pOnKey, pOnKeyAfterFirst, pRun, pBetween,
    pAfterLast, pNoKeyAtT2, pT2Span, pT2Last, pErase, pNoErase, pT1Zero, pT1Value, pTail, pNoTail, pIn, pOut,
    pChaos, pSpread, pNaNTime, pPc24, pPc53, pPc64, pRc0, pRc1, pRc2, pRc3
};
const char *const kPathNames[] = {
    "t1 after t2", "empty range refused", "flag, range not empty", "no components", "whole curve", "no key at t1", "t1 on a key",
    "t1 on a key after the first", "a run of keys at t1", "t1 between keys", "t1 after the last key", "no key at t2",
    "t2 in a span", "t2 at the last key", "keys erased", "nothing erased", "t1 zero", "t1 not zero", "tail keys",
    "no tail keys", "in-tangent scaled", "out-tangent scaled", "chaos", "spread times", "NaN time", "24-bit",
    "53-bit", "64-bit", "x87 nearest", "x87 down", "x87 up", "x87 toward zero"};
static_assert(std::size(kPathNames) == pRc3 + 1);

// The paths of the first component of a case without chaos, from the list as drawn (the part before the edits reads it
// unchanged); the log shows the edits. Counted only; the comparison checks them.
void Count(Paths<std::size(kPathNames)> &paths, const Case &c, unsigned pc, unsigned rc, const std::vector<uint32_t> &log)
{
    paths.Hit(pc == 0 ? pPc24 : pc == 2 ? pPc53 : pPc64);
    paths.Hit(pRc0 + rc);
    if (c.chaos) paths.Hit(pChaos);
    if (c.spread) paths.Hit(pSpread);
    if (std::isnan(c.t1) || std::isnan(c.t2)) paths.Hit(pNaNTime);
    for (size_t i = 0; i < log.size(); i += 4) {
        if (log[i] == 0x125) paths.Hit(pIn);
        if (log[i] == 0x126) paths.Hit(pOut);
        if (log[i] == 0x120) paths.Hit(pErase);
    }
    if (c.t1 > c.t2) return paths.Hit(pOrder);
    if (uint8_t(c.refuseEmpty) != 0) {
        if (c.t1 == c.t2) return paths.Hit(pEmptyRefused);
        paths.Hit(pNotEmpty);
    }
    if (c.count == 0) return paths.Hit(pNoComponents);
    if (c.t1 == 0.0f && c.t2 == c.end) return paths.Hit(pWhole);
    paths.Hit(c.t1 == 0.0f ? pT1Zero : pT1Value);
    paths.Hit(c.end > c.t2 ? pTail : pNoTail);
    if (c.chaos) return;
    const std::vector<Key> &l = c.lists[0];
    const int32_t n = int32_t(l.size());
    int32_t first = FindIn(l, c.t1, 0);
    if (first == -1) {
        paths.Hit(pNoKeyAtT1);
    } else if (l[size_t(first)].t == c.t1) {
        paths.Hit(pOnKey);
        if (first > 0 && l[size_t(first) - 1].t == c.t1) paths.Hit(pRun);
        while (first > 0 && l[size_t(first) - 1].t == c.t1) --first;
        if (first > 0) paths.Hit(pOnKeyAfterFirst);
    } else {
        paths.Hit(first < n - 1 ? pBetween : pAfterLast);
    }
    const int32_t last = FindIn(l, c.t2, uint32_t(first < 0 ? 0 : first));
    paths.Hit(last == -1 ? pNoKeyAtT2 : last < n - 1 ? pT2Span : pT2Last);
    bool erased = false;
    for (size_t i = 0; i < log.size(); i += 4) erased |= log[i] == 0x120 && log[i + 2] == 0;
    if (!erased) paths.Hit(pNoErase);
}

void Build(Keys &keys, Target &target, const Case &c, uint32_t seed)
{
    target.vt = TargetVTable();
    target.count = c.count;
    keys.vt = KeysVTable();
    keys.target = &target;
    for (int i = 0; i < 4; ++i) keys.lists[i] = c.lists[i];
    keys.chaos = c.chaos;
    keys.draw.seed(seed * 11 + 7);
}

void Outcome(Blob &b, const Keys &keys)
{
    for (const std::vector<Key> &l : keys.lists) {
        b.push_back(uint32_t(l.size()));
        for (const Key &k : l) b.push_back(Bits(k.t)), b.push_back(Bits(k.v)), b.push_back(Bits(k.in)), b.push_back(Bits(k.out));
    }
    b.insert(b.end(), gLog.begin(), gLog.end());
}

void TestKeyRange(difftest::Context &ctx)
{
    using Fn = uint32_t(__cdecl *)(cISharedChannelCubicKeys *, float, float, float, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9de9b0), &ZeroKeyRange};
    static const uint16_t kPrecision[] = {0, 2, 3};
    Paths<std::size(kPathNames)> paths{kPathNames};
    Keys keys{};
    Target target{};
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 rng(seed * 3 + 1);
        const Case c = Draw(rng);
        const unsigned pc = kPrecision[rng() % 3], rc = rng() % 4;
        const uint16_t cw = uint16_t(0x7f | pc << 8 | rc << 10);
        const unsigned sseRc = (rng() % 4) << 13;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Build(keys, target, c, seed);
            gLog.clear();
            Blob &b = outcome[side];
            const unsigned csr = _mm_getcsr();
            _mm_setcsr((csr & ~0x6000u) | sseRc);
            SetCw(cw);
            fns[side](reinterpret_cast<cISharedChannelCubicKeys *>(&keys), c.t1, c.t2, c.end, c.refuseEmpty); // eax-ignored: the original's eax is its last call's
            const uint16_t cwAfter = GetCw();
            const unsigned csrAfter = _mm_getcsr();
            SetCw(kDefaultCw);
            _mm_setcsr(csr);
            b.push_back(cwAfter);
            b.push_back(csrAfter & ~0x3fu);
            Outcome(b, keys);
        }
        Count(paths, c, pc, rc, gLog);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "key range", seed)) return;
    }
    paths.Check(ctx, "key range");
}

} // namespace

DIFF_TEST(AnimChannels_ZeroKeyRange, 0x9de9b0) { TestKeyRange(ctx); }
