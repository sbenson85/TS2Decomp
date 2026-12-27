#pragma once
// Fixture of cAnimResourceConst::BuildFromSource's difftests, the channel keys part (lane 261120i, rows AN-5g to
// AN-5i; P5-P8): stand-ins for what a kept channel's keys step reaches.
//   - a channel's uniform frames (cISharedChannelUniformFrames): a face with a vbptr at +4 to its virtual base (slots 2
//     Release and 16 the type word), slots 1 (frame i), 5 (the count), 7 (the step, st0); each frame answers slots 5
//     (its target), 6 (component i's value, st0) and 8 (a flag word); a target answers slot 3 (its components);
//   - cubic keys (cISharedChannelCubicKeys): a key list per component kept here (AddKey appends, EraseKey removes,
//     the tangent setters write, the getters read; an index out of range reads a marked NaN), slot 0 its
//     QueryInterface for itself, slots 7 / 15 its target, 53 a flag word. They are the director's answer (class
//     0x5d35d710: one of the pool, laid fresh) and a channel's own keys face (one per channel, laid by the case);
//   - every call logged (evKeys, the object's id, the slot, gProbe's words, the arguments) and counted against
//     evfx::gThrowAt (AddRef / Release never throw); gNoKeyCount: slot 52 (P6's first call) throws, every side
//     (the cases that do not draw key lists);
//   - P6 (lane 261120j): slot 28 a flag word (the made keys standing for the channel), 45 key i of component c (its
//     value and tangents out, its time in st0), 56 a sample at a time: the value of key `*hint % n` (marked NaN for
//     none), the hint then advanced (the stack pointers are not logged: their values are).
#include "anim_res_build_tgt_fx.h"

namespace abfx {
namespace kx {

constexpr unsigned kComps = 5, kMaxK = 48, kMaxFrames = 10, kTargetsK = 13, kPool = 12;
enum : uint32_t { evKeys = 0x5c1, evFrames = 0x5c2, evFrame = 0x5c3, evTarget = 0x5c4, evBase = 0x5c5, evMade = 0x5c6 };
constexpr uint32_t kIIDFrames = 0x5b1aa57c, kIIDKeys = 0x7d35d70a, kQuat = 0x9b5b3506;
constexpr uint32_t kOutOfRange = 0x7fc0dead; // a key read out of range
constexpr uint32_t kNoKeys = 0x40200000;      // 2.5: a frame sampled from no keys

inline uint32_t FB(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
inline float BF(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
inline void Log(uint32_t ev, uint32_t id, unsigned slot)
{
    Ev(ev), Ev(id), Ev(slot);
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(Word(probe)));
}
// What this side went through (the test's paths), reset by StartKeys.
enum Hit : unsigned {
    hFramesYes, hFramesNo, hQuat, hOther, hNoFrames, hErase, hKeysNo, hKeyCount, hCompsNegative, hCompsZero, hMade,
    hThrew, hTangent, hKeysYes, hCopy, hResample, hWord28, hHits
};
inline unsigned gHit[hHits];
inline uint32_t gKeysCalls = 0, gKeysThrowAt = 0; // this fixture's own count, its own throw (0: never)
inline void Count()
{
    const bool keysThrow = ++gKeysCalls == gKeysThrowAt;
    if (++gCalls == gThrowAt || keysThrow) {
        ++gHit[hThrew];
        Ev(evThrow);
        throw 7;
    }
}
// Cases without key lists end at the components' array, every side: slot 52 (a component's key count) throws, and so
// does the components' ask right after the keys' target (slot 15) when it answers 0.
inline bool gNoKeyCount = true, gAfterKeysTarget = false;

template <unsigned N> void __fastcall Bad(void *, void *)
{
    std::fprintf(stderr, "kx: unexpected slot %u\n", N);
    std::abort();
}
template <size_t... N> void FillBad(void **vt, std::index_sequence<N...>)
{
    ((vt[N] = reinterpret_cast<void *>(&Bad<unsigned(N)>)), ...);
}

// ---- targets ----
struct Target {
    void **vt;
    uint32_t id;
    int32_t comps;
};
inline void *gTargetVt[4];
inline Target gTargetsK[kTargetsK];
inline int32_t __fastcall TargetComps(Target *self, void *)
{
    Log(evTarget, self->id, 3);
    Count();
    if (gAfterKeysTarget) {
        gAfterKeysTarget = false;
        if (self->comps < 0) ++gHit[hCompsNegative];
        if (self->comps == 0) ++gHit[hCompsZero];
        if (self->comps == 0 && gNoKeyCount) {
            Ev(evThrow);
            throw 7;
        }
    }
    return self->comps;
}

// ---- cubic keys ----
struct Row {
    uint32_t t, v, in, out;
};
struct Keys {
    void **vt;
    uint32_t id;
    int32_t refs;
    void *target;
    uint32_t type, flag39, word53, word28;
    bool answers; // its QueryInterface for the keys face
    int32_t n[kComps];
    Row k[kComps][kMaxK];
};
inline void *gKeysVt[57];
inline Keys gChannelKeys[kChannels], gPool[kPool];
inline unsigned gMade = 0;
inline bool InRange(const Keys *s, uint32_t i, uint32_t c) { return c < kComps && i < uint32_t(s->n[c]) && i < kMaxK; }

inline uint32_t __fastcall KQuery(Keys *self, void *, uint32_t iid, void **out)
{
    Log(evKeys, self->id, 0), Ev(iid), Ev(Rec(P(out)));
    Count();
    if (iid == kIIDKeys && self->answers) {
        ++gHit[hKeysYes];
        *out = self;
        ++self->refs;
        return 0x3a5c01;
    }
    ++gHit[hKeysNo];
    return 0x3a5c00;
}
inline uint32_t __fastcall KAddRef(Keys *self, void *)
{
    Log(evKeys, self->id, 1);
    return uint32_t(++self->refs);
}
inline uint32_t __fastcall KRelease(Keys *self, void *)
{
    Log(evKeys, self->id, 2);
    return uint32_t(--self->refs);
}
inline void __fastcall KSetTarget(Keys *self, void *, void *target, uint32_t type)
{
    Log(evKeys, self->id, 7), Ev(Rec(P(target))), Ev(type);
    Count();
    self->target = target, self->type = type;
}
inline void *__fastcall KTarget(Keys *self, void *)
{
    Log(evKeys, self->id, 15);
    gAfterKeysTarget = true;
    Count();
    return self->target;
}
inline void __fastcall KReserve(Keys *self, void *, uint32_t count, uint32_t c)
{
    Log(evKeys, self->id, 29), Ev(count), Ev(c);
    Count();
}
inline void __fastcall KAdd(Keys *self, void *, uint32_t t, uint32_t v, uint32_t in, uint32_t out, uint32_t c,
                            uint32_t replace)
{
    Log(evKeys, self->id, 30), Ev(t), Ev(v), Ev(in), Ev(out), Ev(c), Ev(replace);
    Count();
    if (c < kComps && self->n[c] < int32_t(kMaxK)) self->k[c][self->n[c]++] = {t, v, in, out};
}
inline void __fastcall KErase(Keys *self, void *, uint32_t i, uint32_t c)
{
    Log(evKeys, self->id, 32), Ev(i), Ev(c);
    ++gHit[hErase];
    Count();
    if (!InRange(self, i, c)) return;
    for (int32_t j = int32_t(i); j + 1 < self->n[c] && j + 1 < int32_t(kMaxK); ++j) self->k[c][j] = self->k[c][j + 1];
    --self->n[c];
}
template <unsigned Slot> void __fastcall KSetTangent(Keys *self, void *, uint32_t value, uint32_t i, uint32_t c)
{
    Log(evKeys, self->id, Slot), Ev(value), Ev(i), Ev(c);
    ++gHit[hTangent];
    Count();
    if (InRange(self, i, c)) (Slot == 37 ? self->k[c][i].in : self->k[c][i].out) = value;
}
inline void __fastcall KFlag(Keys *self, void *, uint32_t b)
{
    Log(evKeys, self->id, 39), Ev(b & 0xff); // a byte pushed as a dword: only its low byte is set
    Count();
    self->flag39 = b & 0xff;
}
inline float __fastcall KValue(Keys *self, void *, uint32_t i, uint32_t c)
{
    Log(evKeys, self->id, 47), Ev(i), Ev(c);
    Count();
    return BF(InRange(self, i, c) ? self->k[c][i].v : kOutOfRange);
}
inline int32_t __fastcall KCount(Keys *self, void *, uint32_t c)
{
    Log(evKeys, self->id, 52), Ev(c);
    ++gHit[hKeyCount];
    if (gNoKeyCount) {
        Ev(evThrow);
        throw 7;
    }
    Count();
    return c < kComps ? self->n[c] : 0;
}
inline uint32_t __fastcall KWord53(Keys *self, void *)
{
    Log(evKeys, self->id, 53);
    Count();
    return self->word53;
}
inline uint32_t __fastcall KWord28(Keys *self, void *)
{
    Log(evKeys, self->id, 28);
    ++gHit[hWord28];
    Count();
    return self->word28;
}
inline float __fastcall KKey(Keys *self, void *, uint32_t i, uint32_t c, uint32_t *v, uint32_t *in, uint32_t *out)
{
    Log(evKeys, self->id, 45), Ev(i), Ev(c);
    ++gHit[hCopy];
    Count();
    const bool in_ = InRange(self, i, c);
    const Row row = in_ ? self->k[c][i] : Row{kOutOfRange, kOutOfRange, kOutOfRange, kOutOfRange};
    *v = row.v, *in = row.in, *out = row.out;
    return BF(row.t);
}
inline void __fastcall KSample(Keys *self, void *, float t, uint32_t *hint, uint32_t c, uint32_t *v)
{
    Log(evKeys, self->id, 56), Ev(FB(t)), Ev(*hint), Ev(c);
    ++gHit[hResample];
    Count();
    const int32_t n = c < kComps ? self->n[c] : 0;
    // (kNoKeys not a NaN: such a list can be cut; a directed count over kMaxK reads the rest out of range)
    *v = n <= 0 ? kNoKeys : *hint % uint32_t(n) < kMaxK ? self->k[c][*hint % uint32_t(n)].v : kOutOfRange;
    ++*hint;
}

// ---- uniform frames ----
struct FramesBase {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t type;
};
struct Frame {
    void **vt;
    uint32_t id;
    void *target;
    uint32_t flag;
    uint32_t value[kComps];
};
struct Frames {
    void **vt;
    const int32_t *vbptr;
    uint32_t id;
    int32_t count;
    uint32_t step;
    int32_t vbtable[2];
    FramesBase base;
    Frame frame[kMaxFrames];
};
inline void *gFramesVt[8], *gBaseVt[17], *gFrameVt[9];
inline Frames gFrames[kChannels];

inline Frame *__fastcall FFrame(Frames *self, void *, int32_t i)
{
    Log(evFrames, self->id, 1), Ev(uint32_t(i));
    Count();
    return &self->frame[uint32_t(i) % kMaxFrames];
}
inline int32_t __fastcall FCount(Frames *self, void *)
{
    Log(evFrames, self->id, 5);
    Count();
    if (self->count <= 0) ++gHit[hNoFrames];
    return self->count;
}
inline float __fastcall FStep(Frames *self, void *)
{
    Log(evFrames, self->id, 7);
    Count();
    return BF(self->step);
}
inline uint32_t __fastcall BRelease(FramesBase *self, void *)
{
    Log(evBase, self->id, 2);
    return uint32_t(--self->refs);
}
inline uint32_t __fastcall BType(FramesBase *self, void *)
{
    Log(evBase, self->id, 16);
    Count();
    ++gHit[self->type == kQuat ? hQuat : hOther];
    return self->type;
}
inline void *__fastcall FrTarget(Frame *self, void *)
{
    Log(evFrame, self->id, 5);
    Count();
    return self->target;
}
inline float __fastcall FrValue(Frame *self, void *, uint32_t i)
{
    Log(evFrame, self->id, 6), Ev(i);
    Count();
    return BF(i < kComps ? self->value[i] : kOutOfRange);
}
inline uint32_t __fastcall FrFlag(Frame *self, void *)
{
    Log(evFrame, self->id, 8);
    Count();
    return self->flag;
}

// ---- the director (svcfx::gObjs[0] slot 3): the next keys of the pool, fresh, its target `gMadeTarget` ----
inline Target *gMadeTarget = nullptr;
inline uint32_t MadeKeys(svcfx::Obj *, uint32_t *a)
{
    Ev(evMade), Ev(a[0]), Ev(a[1]), Ev(Rec(Word(Ptr(a[2]))));
    Count();
    ++gHit[hMade];
    Keys &k = gPool[gMade++ % kPool];
    k.refs = 1;
    k.target = gMadeTarget;
    PutP(Ptr(a[2]), &k);
    return 0x80004002u + gMade;
}

// Both sides, after StartObjs: the tables, every object empty with its id and range.
inline void StartKeys()
{
    FillBad(gTargetVt, std::make_index_sequence<4>());
    gTargetVt[3] = reinterpret_cast<void *>(&TargetComps);
    FillBad(gKeysVt, std::make_index_sequence<57>());
    gKeysVt[0] = reinterpret_cast<void *>(&KQuery);
    gKeysVt[1] = reinterpret_cast<void *>(&KAddRef);
    gKeysVt[2] = reinterpret_cast<void *>(&KRelease);
    gKeysVt[7] = reinterpret_cast<void *>(&KSetTarget);
    gKeysVt[15] = reinterpret_cast<void *>(&KTarget);
    gKeysVt[29] = reinterpret_cast<void *>(&KReserve);
    gKeysVt[30] = reinterpret_cast<void *>(&KAdd);
    gKeysVt[32] = reinterpret_cast<void *>(&KErase);
    gKeysVt[37] = reinterpret_cast<void *>(&KSetTangent<37>);
    gKeysVt[38] = reinterpret_cast<void *>(&KSetTangent<38>);
    gKeysVt[39] = reinterpret_cast<void *>(&KFlag);
    gKeysVt[47] = reinterpret_cast<void *>(&KValue);
    gKeysVt[52] = reinterpret_cast<void *>(&KCount);
    gKeysVt[53] = reinterpret_cast<void *>(&KWord53);
    gKeysVt[28] = reinterpret_cast<void *>(&KWord28);
    gKeysVt[45] = reinterpret_cast<void *>(&KKey);
    gKeysVt[56] = reinterpret_cast<void *>(&KSample);
    FillBad(gFramesVt, std::make_index_sequence<8>());
    gFramesVt[1] = reinterpret_cast<void *>(&FFrame);
    gFramesVt[5] = reinterpret_cast<void *>(&FCount);
    gFramesVt[7] = reinterpret_cast<void *>(&FStep);
    FillBad(gBaseVt, std::make_index_sequence<17>());
    gBaseVt[2] = reinterpret_cast<void *>(&BRelease);
    gBaseVt[16] = reinterpret_cast<void *>(&BType);
    FillBad(gFrameVt, std::make_index_sequence<9>());
    gFrameVt[5] = reinterpret_cast<void *>(&FrTarget);
    gFrameVt[6] = reinterpret_cast<void *>(&FrValue);
    gFrameVt[8] = reinterpret_cast<void *>(&FrFlag);
    for (unsigned i = 0; i < kTargetsK; ++i) gTargetsK[i] = {gTargetVt, 0x6300 + i, 0};
    const auto clear = [](Keys &k, uint32_t id) {
        std::memset(&k, 0, sizeof(k));
        k.vt = gKeysVt, k.id = id, k.refs = 1000, k.answers = true;
    };
    for (unsigned i = 0; i < kChannels; ++i) clear(gChannelKeys[i], 0x6400 + i);
    for (unsigned i = 0; i < kPool; ++i) clear(gPool[i], 0x6500 + i);
    for (unsigned i = 0; i < kChannels; ++i) {
        Frames &f = gFrames[i];
        std::memset(&f, 0, sizeof(f));
        f.vt = gFramesVt, f.vbptr = f.vbtable, f.id = 0x6600 + i;
        f.vbtable[1] = int32_t(reinterpret_cast<uint8_t *>(&f.base) - reinterpret_cast<uint8_t *>(&f.vbptr));
        f.base = {gBaseVt, 0x6680 + i, 1000, 0};
        for (unsigned j = 0; j < kMaxFrames; ++j) f.frame[j].vt = gFrameVt, f.frame[j].id = 0x6700 + 16 * i + j;
    }
    gMade = 0;
    std::memset(gHit, 0, sizeof(gHit));
    gKeysCalls = 0, gKeysThrowAt = 0;
    gAfterKeysTarget = false;
    gMadeTarget = &gTargetsK[kTargetsK - 1];
    svcfx::AddRange(gTargetsK, sizeof(gTargetsK), 0x2c000000);
    svcfx::AddRange(gChannelKeys, sizeof(gChannelKeys), 0x2d000000);
    svcfx::AddRange(gPool, sizeof(gPool), 0x2e000000);
    svcfx::AddRange(gFrames, sizeof(gFrames), 0x2f000000);
}

// The stand-ins as they stand: counts, targets, words and every key.
inline void DumpKeys(Blob &b)
{
    for (const Target &t : gTargetsK) b.push_back(uint32_t(t.comps));
    const auto keys = [&b](const Keys &k) {
        b.push_back(uint32_t(k.refs)), b.push_back(Rec(P(k.target))), b.push_back(k.type), b.push_back(k.flag39);
        for (unsigned c = 0; c < kComps; ++c) {
            b.push_back(uint32_t(k.n[c]));
            for (int32_t i = 0; i < k.n[c] && i < int32_t(kMaxK); ++i)
                b.push_back(k.k[c][i].t), b.push_back(k.k[c][i].v), b.push_back(k.k[c][i].in), b.push_back(k.k[c][i].out);
        }
    };
    for (const Keys &k : gChannelKeys) keys(k);
    for (const Keys &k : gPool) keys(k);
    b.push_back(gMade);
    for (const Frames &f : gFrames) b.push_back(uint32_t(f.base.refs));
}

} // namespace kx
} // namespace abfx
