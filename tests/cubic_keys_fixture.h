#pragma once
// ckfx: the fixture for nGZSceneDBAnim::cSharedChannelCubicKeys' differential tests (lane 261117h, row AN-1h;
// tests/anim_keys_cubic_keys.cpp, tests/anim_keys_cubic_keys_slots.cpp; src/sg/cSharedChannelCubicKeys.cpp). Built for
// the class's later lanes too (the evaluator, the key copy): add knobs and fakes at the end, keep the old ones.
//
// A side is the 0xa8-byte object built by the image's constructor over seeded garbage, then given its own copies of the
// three vtables (primary 4 slots, face 2 at +0x9c 57 slots, face 1 at +0xa4 29 slots) and its key lists: the list of
// lists at +0x8c and one heap std::vector<CubicKey> per entry, built with the test's own std::vector (the same layout and
// allocation as the image's, the big-block one included). Each test puts the slot under test into the copies (the
// image's entry on side A: the vtordisp thunk, which reaches the body; ours on B) and runs both sides from the same
// shape and knobs:
//   face 1 slots 1, 7, 15, 16, 21, 22, 28 (what cSharedChannel's bodies call) and face 2 slots 15 (the target), 27, 53
//   (the flag bytes), 29 and 30 (Read's reserve and add) are logging fakes; face 2 slots 46-49 and 52 are logging
//   wrappers that forward to the image's entries (they read the real lists);
//   the target (F(kTarget), held through its virtual base F(kTargetUnknown)) answers slot 3 with gK.components;
//   the streams are this file's own objects (slot 11 is a float in st0, which svcfx fakes cannot return): every call
//   is logged and counted, and the call gThrowAt throws int 0x5eed;
//   operator new (the image's and ours, NewPatch) logs each size and throws bad_alloc at allocation gFailAt.
// Per side the record holds: how the call ended (0 returned, 1 a stream throw, 2 bad_alloc), what the call pushed, the
// log, the object's words (but its vtables and the list of lists' words), the lists (sizes, capacities, whether each
// block is the one built, every key's four words), every fake's reference count, the blocks and bytes still allocated
// and the frees' sizes in order. The side is then destroyed by the image's destructor.
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "sg_framework_factory_fakes.h"
#include "ts_services_fixture.h"
#include "rz/cRZString.h"
#include "sg/cSharedChannelCubicKeys.h"

#include <float.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ckfx {

using namespace svcfx;
using Object = nGZSceneDBAnim::cSharedChannelCubicKeys;
using Face = nGZSceneDBAnim::cSharedChannelCubicKeysAdapters;
using nGZSceneDBAnim::CubicKey;
using nGZSceneDBAnim::CubicKeyList;
using nGZSceneDBAnim::SharedChannelTypeName;

template <typename T> void *Addr(T pmf)
{
    static_assert(sizeof(T) == sizeof(void *), "single-inheritance member pointers only");
    void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}

constexpr uint32_t kObjTag = 0x00100000;
constexpr unsigned kTarget = 1, kTargetUnknown = 2, kName = 3, kHeld = 4, kOldTarget = 5, kOldUnknown = 6;
enum : uint32_t { evFace = 0x70, evKeys = 0x71, evIn = 0x72, evOut = 0x73, evNew = 0x74, evRecord = 0x76 };

// ---- the image's tables, constructor and destructor ----
inline void *gImgPrimary[4], *gImgKeys[57], *gImgFace[29];
using CtorFn = void *(__thiscall *)(void *, uint32_t);
using DtorFn = void(__thiscall *)(void *);
inline CtorFn gCtor;
inline DtorFn gDtor;

// ---- shapes ----
struct ListShape {
    uint32_t cap = 0;
    std::vector<CubicKey> keys;
};
struct Shape {
    uint32_t seed = 0;
    uint32_t outerCap = 0;
    std::vector<ListShape> lists;
    float maxTime = 0.0f;
    uint8_t flag88 = 1, flag89 = 0;
    uint32_t target = 0; // the cSharedChannel target word (+0x54)
};

struct Side {
    alignas(16) uint8_t obj[0xa8];
    void *vt0[4], *vt2[57], *vt1[29];
    void *outer = nullptr;              // the list of lists' block as built
    std::vector<CubicKeyList *> lists;  // the lists as built
    std::vector<const void *> keyData;  // their key blocks as built
    std::vector<size_t> keyCap;         // and their capacities (a block freed and allocated again can come back at
                                        // the same address: a kept block is the same address and capacity)
    uint8_t *Face2() { return obj + 0x9c; }
    uint8_t *Face1() { return obj + 0xa4; }
    Object *Obj() { return reinterpret_cast<Object *>(obj); }
    uint32_t *Outer() { return reinterpret_cast<uint32_t *>(obj + 0x8c); }
};
inline Side gSides[2];
inline Side *gCur = nullptr;

// ---- knobs (identical on both sides; Rewind restarts the scripts) ----
struct Knobs {
    uint32_t target;      // face 1 / face 2 slot 15's answer
    int32_t components;   // the target's slot 3
    uint32_t name, typeId, count; // the record stream slot 26 writes first (Read)
    uint32_t held;        // the word it writes after (cSharedChannel's Read)
    uint32_t w16, w21, w22, w28; // face 1 slots (cSharedChannel's Write)
    uint32_t w27, w53;    // face 2 slots 27 and 53 (the flag bytes; junk above the byte)
};
inline Knobs gK;

struct Seq {
    uint32_t w[64];
    unsigned n = 0, at = 0;
    void Clear() { n = at = 0; }
    void Add(uint32_t v) { w[n++] = v; }
    uint32_t Next() { return at < n ? w[at++] : (n ? w[n - 1] : 0); }
};
struct FSeq {
    double w[256];
    unsigned n = 0, at = 0;
    void Clear() { n = at = 0; }
    void Add(double v) { w[n++] = v; }
    double Next() { return at < n ? w[at++] : 0.0; }
};
inline Seq gS4, gS10;
inline FSeq gS11;
inline int gThrowAt = 0, gTick = 0; // the stream call (counted from 1) that throws
inline int gFailAt = 0, gNews = 0;  // the allocation (counted from 1) that throws
inline unsigned gS26Calls = 0;
inline bool gArmed = false;
inline DWORD gThread = 0;
inline uint32_t *gWatch = nullptr; // an out word the face 1 slot 1 fake logs as it stands then

inline void Rewind()
{
    gS4.at = gS10.at = gS11.at = 0;
    gTick = gNews = 0;
    gS26Calls = 0;
}
inline void Tick()
{
    if (++gTick == gThrowAt) throw 0x5eed;
}
inline uint32_t FloatBits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
inline float BitsFloat(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

// ---- operator new (the image's and ours): logs each allocation's size, fails the chosen one ----
inline void *__cdecl NewStub(size_t n)
{
    if (gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted()) {
        ++gNews;
        Ev(evNew);
        Ev(uint32_t(n));
        if (gNews == gFailAt) throw std::bad_alloc();
    }
    void *p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
struct NewPatch {
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&NewStub)};
};

inline uint32_t Hash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

// ---- the streams ----
struct Stream {
    void **vt;
};
inline void *gInVt[30], *gOutVt[30];
inline Stream gIn{gInVt}, gOut{gOutVt};

template <unsigned N> void __fastcall BadSlot(void *, void *)
{
    std::fprintf(stderr, "ckfx: stream slot %u called (no fake)\n", N);
    std::abort();
}
template <size_t... N> void FillBad(void **vt, std::index_sequence<N...>)
{
    ((vt[N] = reinterpret_cast<void *>(&BadSlot<unsigned(N)>)), ...);
}

// Read's input.
inline uint32_t __fastcall InByte(void *, void *)
{
    Ev(evIn), Ev(4);
    const uint32_t w = gS4.Next();
    Tick();
    return w;
}
inline uint32_t __fastcall InWord(void *, void *)
{
    Ev(evIn), Ev(10);
    const uint32_t w = gS10.Next();
    Tick();
    return w;
}
inline double __fastcall InFloat(void *, void *)
{
    Ev(evIn), Ev(11);
    const double d = gS11.Next();
    Tick();
    return d;
}
inline uint32_t __fastcall InString(void *, void *, uint32_t string)
{
    Ev(evIn), Ev(22), Ev(Norm(string));
    Tick();
    return 0x22;
}
inline uint32_t __fastcall InObject(void *, void *, uint32_t iid, uint32_t *out)
{
    Ev(evIn), Ev(24), Ev(iid), Ev(Norm(P(out)));
    *out = 0;
    Tick();
    return 0x24;
}
// The first call (Read's own) fills the 12-byte record; the next (cSharedChannel's) one word.
inline uint32_t __fastcall InRecord(void *, void *, uint32_t *out)
{
    Ev(evIn), Ev(26), Ev(Norm(P(out)));
    if (gS26Calls++ == 0) {
        out[0] = gK.name;
        out[1] = gK.typeId;
        out[2] = gK.count;
    } else {
        out[0] = gK.held;
    }
    Tick();
    return 0x26;
}
// Write's output.
inline uint32_t __fastcall OutByte(void *, void *, uint32_t b)
{
    Ev(evOut), Ev(4), Ev(b & 0xff);
    Tick();
    return 0x4004 ^ ((b & 0xff) << 16); // differs by byte, so a caller returning an earlier call's eax shows
}
inline uint32_t __fastcall OutWord(void *, void *, uint32_t w)
{
    Ev(evOut), Ev(10), Ev(w);
    Tick();
    return 0x4010;
}
inline uint32_t __fastcall OutFloat(void *, void *, float f)
{
    Ev(evOut), Ev(11), Ev(FloatBits(f));
    Tick();
    return 0x4011;
}
inline uint32_t __fastcall OutString(void *, void *, uint32_t string)
{
    Ev(evOut), Ev(24), Ev(Norm(string));
    Tick();
    return 0x4024;
}
inline uint32_t __fastcall OutObject(void *, void *, uint32_t object)
{
    Ev(evOut), Ev(25), Ev(Norm(object));
    Tick();
    return 0x4025;
}
inline uint32_t __fastcall OutRecord(void *, void *, const SharedChannelTypeName *r)
{
    Ev(evRecord);
    const auto *s = static_cast<const uint8_t *>(r->name);
    if (!s) {
        Ev(0);
    } else {
        const void *vt = *reinterpret_cast<const void *const *>(s);
        Ev(vtpair::IsTable(vt, 0xd9b470) ? 1 : vt == ::cRZString::VTable() ? 2 : 3);
        uint32_t refs;
        std::memcpy(&refs, s + 0x1c, 4);
        Ev(refs);
        const auto *text = reinterpret_cast<const std::string *>(s + 4);
        Ev(Hash(text->c_str()));
        Ev(uint32_t(text->size()));
        Ev(uint32_t(text->capacity()));
    }
    Ev(r->typeId);
    Ev(r->count);
    Tick();
    return 0x4028;
}
inline void Streams()
{
    FillBad(gInVt, std::make_index_sequence<30>());
    FillBad(gOutVt, std::make_index_sequence<30>());
    gInVt[4] = reinterpret_cast<void *>(&InByte);
    gInVt[10] = reinterpret_cast<void *>(&InWord);
    gInVt[11] = reinterpret_cast<void *>(&InFloat);
    gInVt[22] = reinterpret_cast<void *>(&InString);
    gInVt[24] = reinterpret_cast<void *>(&InObject);
    gInVt[26] = reinterpret_cast<void *>(&InRecord);
    gOutVt[4] = reinterpret_cast<void *>(&OutByte);
    gOutVt[10] = reinterpret_cast<void *>(&OutWord);
    gOutVt[11] = reinterpret_cast<void *>(&OutFloat);
    gOutVt[24] = reinterpret_cast<void *>(&OutString);
    gOutVt[25] = reinterpret_cast<void *>(&OutObject);
    gOutVt[28] = reinterpret_cast<void *>(&OutRecord);
}

// ---- the object's own vtable slots, as logging fakes ----
// face 1 (cSharedChannel's bodies call these)
inline uint32_t __fastcall V1(uint8_t *self, void *)
{
    Ev(evFace), Ev(1), Ev(Norm(P(self)));
    if (gWatch) Ev(NormOut(*gWatch));
    return 0x7001;
}
inline uint32_t __fastcall V7(uint8_t *self, void *, uint32_t target, uint32_t word)
{
    Ev(evFace), Ev(7), Ev(Norm(P(self))), Ev(Norm(target)), Ev(word);
    return 0x7007;
}
inline uint32_t __fastcall V15(uint8_t *self, void *)
{
    Ev(evFace), Ev(15), Ev(Norm(P(self)));
    return gK.target;
}
inline uint32_t __fastcall V16(uint8_t *self, void *)
{
    Ev(evFace), Ev(16), Ev(Norm(P(self)));
    return gK.w16;
}
inline uint32_t __fastcall V21(uint8_t *self, void *)
{
    Ev(evFace), Ev(21), Ev(Norm(P(self)));
    return gK.w21;
}
inline uint32_t __fastcall V22(uint8_t *self, void *)
{
    Ev(evFace), Ev(22), Ev(Norm(P(self)));
    return gK.w22;
}
inline uint32_t __fastcall V28(uint8_t *self, void *)
{
    Ev(evFace), Ev(28), Ev(Norm(P(self)));
    return gK.w28;
}
// face 2
inline uint32_t __fastcall K15(uint8_t *self, void *)
{
    Ev(evKeys), Ev(15), Ev(Norm(P(self)));
    return gK.target;
}
inline uint32_t __fastcall K27(uint8_t *self, void *)
{
    Ev(evKeys), Ev(27), Ev(Norm(P(self)));
    return gK.w27;
}
inline uint32_t __fastcall K53(uint8_t *self, void *)
{
    Ev(evKeys), Ev(53), Ev(Norm(P(self)));
    return gK.w53;
}
inline uint32_t __fastcall K29(uint8_t *self, void *, uint32_t count, uint32_t channel)
{
    Ev(evKeys), Ev(29), Ev(Norm(P(self))), Ev(count), Ev(channel);
    return 0x8029;
}
inline uint32_t __fastcall K30(uint8_t *self, void *, float time, float value, float in, float out, uint32_t channel,
                               uint32_t replace)
{
    Ev(evKeys), Ev(30), Ev(Norm(P(self))), Ev(FloatBits(time)), Ev(FloatBits(value)), Ev(FloatBits(in)),
        Ev(FloatBits(out)), Ev(channel), Ev(replace & 0xff);
    return 0x8030;
}
inline int32_t __fastcall K52(uint8_t *self, void *, uint32_t channel)
{
    Ev(evKeys), Ev(52), Ev(Norm(P(self))), Ev(channel);
    return reinterpret_cast<int32_t(__thiscall *)(void *, uint32_t)>(gImgKeys[52])(self, channel);
}
template <unsigned Slot> float __fastcall KField(uint8_t *self, void *, uint32_t index, uint32_t channel)
{
    Ev(evKeys), Ev(Slot), Ev(Norm(P(self))), Ev(index), Ev(channel);
    return reinterpret_cast<float(__thiscall *)(void *, uint32_t, uint32_t)>(gImgKeys[Slot])(self, index, channel);
}

// ---- the fakes ----
inline uint32_t RetV0(Obj *self, uint32_t *) { return self->value[0]; }
inline void Fakes()
{
    ResetAll();
    fwfx::VirtualBaseFace(kTarget, kTargetUnknown);
    fwfx::VirtualBaseFace(kOldTarget, kOldUnknown);
    F(kTarget).Set(3, "", 0u, &RetV0);
    F(kTarget).value[0] = uint32_t(gK.components);
    Streams();
}

// ---- keys and shapes ----
inline constexpr uint32_t kQNaN = 0x7fc00000, kSNaN = 0x7fa00001, kNegNaN = 0xffc00123;
// A special float now and then: NaNs (quiet, signalling, negative), infinities, -0, a denormal.
inline float SpecialOr(std::mt19937 &rng, float normal, unsigned oneIn = 24)
{
    if (rng() % oneIn) return normal;
    switch (rng() % 7) {
    case 0: return BitsFloat(kQNaN);
    case 1: return BitsFloat(kSNaN);
    case 2: return BitsFloat(kNegNaN);
    case 3: return std::numeric_limits<float>::infinity();
    case 4: return -std::numeric_limits<float>::infinity();
    case 5: return -0.0f;
    default: return BitsFloat(0x00000123);
    }
}
inline float RandomValue(std::mt19937 &rng) { return SpecialOr(rng, float(int(rng() % 4001) - 2000) / 16.0f); }

// A list: times ascending from a random start with repeats, specials now and then. `big`: 256 keys or more, so the
// block is the vector's big-block allocation.
inline ListShape RandomList(std::mt19937 &rng, uint32_t maxCount, bool big = false)
{
    ListShape l;
    const uint32_t count = big ? 256 + rng() % 40 : rng() % (maxCount + 1);
    l.cap = count + (rng() % 3 == 0 ? 0 : rng() % 4);
    float t = float(int(rng() % 40) - 10) / 4.0f;
    for (uint32_t i = 0; i < count; ++i) {
        if (rng() % 4) t += float(rng() % 20) / 4.0f;
        l.keys.push_back({SpecialOr(rng, t, 30), RandomValue(rng), RandomValue(rng), RandomValue(rng)});
    }
    return l;
}

// The latest key time over the lists' last keys (as the class keeps it), or now and then something else.
inline float LatestOf(const Shape &sh)
{
    float m = 0.0f;
    for (const ListShape &l : sh.lists)
        if (!l.keys.empty() && l.keys.back().time > m) m = l.keys.back().time;
    return m;
}
inline Shape RandomShape(std::mt19937 &rng, uint32_t maxLists, uint32_t maxKeys, unsigned bigOneIn = 0)
{
    Shape sh;
    sh.seed = rng();
    const uint32_t n = rng() % (maxLists + 1);
    sh.outerCap = n + (rng() % 3 == 0 ? 0 : rng() % 3);
    for (uint32_t i = 0; i < n; ++i) sh.lists.push_back(RandomList(rng, maxKeys, bigOneIn && rng() % bigOneIn == 0));
    const uint32_t r = rng() % 6;
    sh.maxTime = r < 4 ? LatestOf(sh) : r == 4 ? 0.0f : RandomValue(rng);
    sh.flag88 = uint8_t(rng() % 3 == 0 ? rng() : rng() % 2);
    sh.flag89 = uint8_t(rng() % 3 == 0 ? rng() : rng() % 2);
    return sh;
}

// ---- building a side ----
inline void Build(Side &sd, const Shape &sh)
{
    std::mt19937 fill(sh.seed);
    for (uint8_t &b : sd.obj) b = uint8_t(fill());
    gCtor(sd.obj, 1);
    std::memcpy(sd.vt0, gImgPrimary, sizeof(sd.vt0));
    std::memcpy(sd.vt2, gImgKeys, sizeof(sd.vt2));
    std::memcpy(sd.vt1, gImgFace, sizeof(sd.vt1));
    sd.vt1[1] = reinterpret_cast<void *>(&V1);
    sd.vt1[7] = reinterpret_cast<void *>(&V7);
    sd.vt1[15] = reinterpret_cast<void *>(&V15);
    sd.vt1[16] = reinterpret_cast<void *>(&V16);
    sd.vt1[21] = reinterpret_cast<void *>(&V21);
    sd.vt1[22] = reinterpret_cast<void *>(&V22);
    sd.vt1[28] = reinterpret_cast<void *>(&V28);
    sd.vt2[15] = reinterpret_cast<void *>(&K15);
    sd.vt2[27] = reinterpret_cast<void *>(&K27);
    sd.vt2[53] = reinterpret_cast<void *>(&K53);
    sd.vt2[29] = reinterpret_cast<void *>(&K29);
    sd.vt2[30] = reinterpret_cast<void *>(&K30);
    sd.vt2[52] = reinterpret_cast<void *>(&K52);
    sd.vt2[46] = reinterpret_cast<void *>(&KField<46>);
    sd.vt2[47] = reinterpret_cast<void *>(&KField<47>);
    sd.vt2[48] = reinterpret_cast<void *>(&KField<48>);
    sd.vt2[49] = reinterpret_cast<void *>(&KField<49>);
    *reinterpret_cast<void **>(sd.obj) = sd.vt0;
    *reinterpret_cast<void **>(sd.Face2()) = sd.vt2;
    *reinterpret_cast<void **>(sd.Face1()) = sd.vt1;
    std::memcpy(sd.obj + 0x84, &sh.maxTime, 4);
    sd.obj[0x88] = sh.flag88;
    sd.obj[0x89] = sh.flag89;
    *reinterpret_cast<uint32_t *>(sd.obj + 0x54) = sh.target;
    if (sh.target) ++F(sh.target == P(&F(kTarget)) ? kTargetUnknown : kOldUnknown).refs; // the reference it holds
    uint32_t *v = sd.Outer();
    v[0] = v[1] = v[2] = 0;
    sd.outer = nullptr;
    sd.lists.clear();
    sd.keyData.clear();
    sd.keyCap.clear();
    for (const ListShape &ls : sh.lists) {
        auto *l = new CubicKeyList();
        l->reserve(ls.cap);
        for (const CubicKey &k : ls.keys) l->push_back(k);
        sd.lists.push_back(l);
        sd.keyData.push_back(l->data());
        sd.keyCap.push_back(l->capacity());
    }
    if (sh.outerCap) {
        auto *e = static_cast<uint32_t *>(::operator new(sh.outerCap * 4));
        std::memset(e, 0, sh.outerCap * 4);
        for (size_t i = 0; i < sd.lists.size(); ++i) e[i] = P(sd.lists[i]);
        v[0] = P(e);
        v[1] = P(e + sd.lists.size());
        v[2] = P(e + sh.outerCap);
        sd.outer = e;
    }
}

// The lists as they stand: the list of lists' size, capacity and whether its block moved; per entry null (0), the list
// built there (1) or another (2), then its size, capacity, whether its block is the one built, and its keys.
inline void Lists(Side &sd, Blob &b)
{
    const uint32_t *v = sd.Outer();
    b.push_back(v[0] != P(sd.outer));
    b.push_back((v[1] - v[0]) / 4);
    b.push_back((v[2] - v[0]) / 4);
    const uint32_t n = (v[1] - v[0]) / 4;
    const auto *e = reinterpret_cast<CubicKeyList *const *>(uintptr_t(v[0]));
    for (uint32_t i = 0; i < n; ++i) {
        const CubicKeyList *l = e[i];
        if (!l) {
            b.push_back(0);
            continue;
        }
        const bool built = i < sd.lists.size() && l == sd.lists[i];
        b.push_back(built ? 1 : 2);
        b.push_back(uint32_t(l->size()));
        b.push_back(uint32_t(l->capacity()));
        b.push_back(built ? l->data() == sd.keyData[i] && l->capacity() == sd.keyCap[i] : l->data() == nullptr);
        for (const CubicKey &k : *l)
            b.push_back(FloatBits(k.time)), b.push_back(FloatBits(k.value)), b.push_back(FloatBits(k.inTangent)),
                b.push_back(FloatBits(k.outTangent));
    }
}

struct FpMode {
    difftest::X87Pc pc;
    unsigned rc;
};
inline const FpMode kModes[] = {{difftest::X87Pc::Bits24, _RC_NEAR}, {difftest::X87Pc::Bits24, _RC_UP},
                                {difftest::X87Pc::Bits24, _RC_DOWN}, {difftest::X87Pc::Bits24, _RC_CHOP},
                                {difftest::X87Pc::Bits53, _RC_NEAR}, {difftest::X87Pc::Bits53, _RC_UP},
                                {difftest::X87Pc::Bits53, _RC_DOWN}, {difftest::X87Pc::Bits53, _RC_CHOP}};
// The rounding mode of both the x87 and the SSE unit, for a scope.
struct Rounding {
    unsigned x87 = 0, sse = 0;
    explicit Rounding(unsigned rc)
    {
        __control87_2(0, 0, &x87, &sse);
        unsigned a, b;
        __control87_2(rc, _MCW_RC, &a, &b);
    }
    ~Rounding()
    {
        unsigned a, b;
        __control87_2(x87, _MCW_RC, &a, nullptr);
        __control87_2(sse, _MCW_RC, nullptr, &b);
    }
};

template <typename Fn> Fn Slot(void *face, unsigned slot)
{
    return reinterpret_cast<Fn>((*static_cast<void ***>(face))[slot]);
}

// Runs one side: builds it, lets `install` put the slot under test into its vtable copies, runs `call` (which pushes
// its results onto the blob) and records the rest. `mode` < 0: the harness's floating-point mode.
template <class Prepare, class Install, class Call>
Blob RunSide(int s, const Shape &sh, int mode, Prepare &&prepare, Install &&install, Call &&call)
{
    Side &sd = gSides[s];
    Fakes();
    prepare();
    Rewind();
    Build(sd, sh);
    install(sd, s);
    AddRange(sd.obj, sizeof(sd.obj), kObjTag);
    gCur = &sd;
    Blob out;
    long long blocks = 0, bytes = 0;
    size_t sizes[64];
    size_t frees = 0;
    uint32_t thrown = 0;
    {
        difftest::FreeRecorder freed;
        difftest::AllocationCounter count;
        gArmed = true;
        try {
            if (mode >= 0) {
                difftest::X87Precision precision(kModes[mode].pc);
                Rounding rounding(kModes[mode].rc);
                call(sd, out);
            } else {
                call(sd, out);
            }
        } catch (int) {
            thrown = 1;
        } catch (const std::bad_alloc &) {
            thrown = 2;
        }
        gArmed = false;
        count.Stop();
        freed.Stop();
        blocks = count.Blocks();
        bytes = count.Bytes();
        frees = freed.Count();
        for (size_t i = 0; i < frees && i < 64; ++i) sizes[i] = freed.Size(i);
    }
    Blob b;
    b.push_back(thrown);
    b.insert(b.end(), out.begin(), out.end());
    b.push_back(0xe0e0e0e0);
    b.insert(b.end(), gEv.begin(), gEv.end());
    b.push_back(0xe1e1e1e1);
    // the object's words but the vtables (each side's own copies) and the list of lists
    const auto *w = reinterpret_cast<const uint32_t *>(sd.obj);
    for (uint32_t off = 4; off < 0xa8; off += 4)
        if (off != 0x9c && off != 0xa4 && (off < 0x8c || off > 0x94)) b.push_back(w[off / 4]);
    b.push_back(w[0] == P(sd.vt0) && w[0x9c / 4] == P(sd.vt2) && w[0xa4 / 4] == P(sd.vt1));
    Lists(sd, b);
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.push_back(uint32_t(blocks));
    b.push_back(uint32_t(bytes));
    b.push_back(uint32_t(frees));
    for (size_t i = 0; i < frees && i < 64; ++i) b.push_back(uint32_t(sizes[i]));
    // the image's destructor frees what is left (it reaches every list: there are no null entries)
    *reinterpret_cast<const void **>(sd.obj) = gImgPrimary;
    gDtor(sd.obj);
    gCur = nullptr;
    return b;
}

inline void Init(difftest::Context &ctx)
{
    std::memcpy(gImgPrimary, ctx.image.At(Object::kVTable), sizeof(gImgPrimary));
    std::memcpy(gImgKeys, ctx.image.At(Object::kKeysVTable), sizeof(gImgKeys));
    std::memcpy(gImgFace, ctx.image.At(Object::kFaceVTable), sizeof(gImgFace));
    gCtor = ctx.Original<CtorFn>(0x9e2fa0);
    gDtor = ctx.Original<DtorFn>(0x9e3050);
    gThread = GetCurrentThreadId();
    gEv.reserve(1 << 18);
    gThrowAt = gFailAt = 0;
    std::memset(&gK, 0, sizeof(gK));
    gS4.Clear(), gS10.Clear(), gS11.Clear();
    gWatch = nullptr;
}

// Path counters: every path must be taken at least 40 times.
template <size_t N>
void CheckPaths(difftest::Context &ctx, const char *test, const char *const (&names)[N], const unsigned (&hits)[N])
{
    for (size_t i = 0; i < N; ++i)
        if (hits[i] < 40) ctx.Fail("%s: path '%s' taken %u times (< 40)", test, names[i], hits[i]);
}

// ---- part 2 (lane 261117k, row AN-1h part 2: the search, the evaluators, the copies; tests/anim_keys_cubic_keys_eval.cpp,
// tests/anim_keys_cubic_keys_copy.cpp) ----
// The handler (the target's slot 4) is F(kHandler); the source of MergeSteps and Optimize is gSrc, this file's own object
// (its slots return floats): a key list read and written by its slots 52, 45, 46, 48, 36 and 38, each call logged.
// Face 2 slots 31, 32, 36-38, 40, 43, 45, 50, 51 and 56 get logging wrappers that forward to the image's entries (LogSlot),
// slot 12 and the primary slots 2 and 3 logging fakes.
constexpr unsigned kHandler = 7;
constexpr uint32_t kSrcTag = 0x00200000;
enum : uint32_t { evSrc = 0x77, evPrimary = 0x78 };
inline uint32_t gW12 = 0; // face 2 slot 12's answer (junk above the byte)

inline uint32_t RetV1(Obj *self, uint32_t *) { return self->value[1]; }
// The handler and the target's slot 4 (value[1]: the handler or null).
inline void HandlerFakes(bool handler)
{
    F(kTarget).Set(4, "", 0u, &RetV1);
    F(kTarget).value[1] = handler ? P(&F(kHandler)) : 0;
    F(kHandler).Set(5, "ddddp", 0x9005);
    F(kHandler).Set(6, "dddp", 0x9006);
    F(kHandler).Set(7, "pdddd", 0x9007);
}

template <class Fn> Fn Img(unsigned slot) { return reinterpret_cast<Fn>(gImgKeys[slot]); }

inline int32_t __fastcall K50(uint8_t *self, void *, uint32_t time, uint32_t start, uint32_t channel)
{
    Ev(evKeys), Ev(50), Ev(Norm(P(self))), Ev(time), Ev(start), Ev(channel);
    const int32_t r = Img<int32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(50)(self, time, start, channel);
    Ev(uint32_t(r));
    return r;
}
inline uint32_t __fastcall K51(uint8_t *self, void *, uint32_t t1, uint32_t t2, uint32_t start, uint32_t channel,
                               int32_t *first, int32_t *last)
{
    Ev(evKeys), Ev(51), Ev(Norm(P(self))), Ev(t1), Ev(t2), Ev(start), Ev(channel), Ev(Norm(P(first))),
        Ev(Norm(P(last)));
    const uint32_t r = Img<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, int32_t *, int32_t *)>(
        51)(self, t1, t2, start, channel, first, last);
    Ev(r & 0xff), Ev(uint32_t(*first)), Ev(uint32_t(*last));
    return r;
}
inline float __fastcall K45(uint8_t *self, void *, uint32_t index, uint32_t channel, uint32_t *a, uint32_t *b,
                            uint32_t *c)
{
    Ev(evKeys), Ev(45), Ev(Norm(P(self))), Ev(index), Ev(channel), Ev(Norm(P(a))), Ev(Norm(P(b))), Ev(Norm(P(c)));
    const float r = Img<float(__thiscall *)(void *, uint32_t, uint32_t, uint32_t *, uint32_t *, uint32_t *)>(45)(
        self, index, channel, a, b, c);
    Ev(FloatBits(r)), Ev(*a), Ev(*b), Ev(*c);
    return r;
}
inline uint32_t __fastcall K56(uint8_t *self, void *, uint32_t time, int32_t *index, uint32_t channel, uint32_t *out)
{
    Ev(evKeys), Ev(56), Ev(Norm(P(self))), Ev(time), Ev(Norm(P(index))), Ev(uint32_t(*index)), Ev(channel),
        Ev(Norm(P(out)));
    const uint32_t r = Img<uint32_t(__thiscall *)(void *, uint32_t, int32_t *, uint32_t, uint32_t *)>(56)(self, time, index,
                                                                                                       channel, out);
    Ev(r & 0xff), Ev(uint32_t(*index)), Ev(*out);
    return r;
}
inline void __fastcall K31(uint8_t *self, void *, uint32_t time, uint32_t value, uint32_t in, uint32_t out,
                           uint32_t channel, uint32_t replace)
{
    Ev(evKeys), Ev(31), Ev(Norm(P(self))), Ev(time), Ev(value), Ev(in), Ev(out), Ev(channel), Ev(replace & 0xff);
    Img<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(31)(self, time, value, in,
                                                                                                   out, channel, replace);
}
template <unsigned Slot> void __fastcall KIndex(uint8_t *self, void *, uint32_t index, uint32_t channel)
{
    Ev(evKeys), Ev(Slot), Ev(Norm(P(self))), Ev(index), Ev(channel);
    Img<void(__thiscall *)(void *, uint32_t, uint32_t)>(Slot)(self, index, channel);
}
template <unsigned Slot> void __fastcall KSet(uint8_t *self, void *, uint32_t value, uint32_t index, uint32_t channel)
{
    Ev(evKeys), Ev(Slot), Ev(Norm(P(self))), Ev(value), Ev(index), Ev(channel);
    Img<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(Slot)(self, value, index, channel);
}
inline void __fastcall K40(uint8_t *self, void *)
{
    Ev(evKeys), Ev(40), Ev(Norm(P(self)));
    Img<void(__thiscall *)(void *)>(40)(self);
}
inline uint32_t __fastcall K12(uint8_t *self, void *)
{
    Ev(evKeys), Ev(12), Ev(Norm(P(self)));
    return gW12;
}
inline uint32_t __fastcall Primary2(uint8_t *self, void *, uint32_t word)
{
    Ev(evPrimary), Ev(2), Ev(Norm(P(self))), Ev(word);
    return 0xa002;
}
inline void __fastcall Primary3(uint8_t *self, void *, uint32_t source, uint32_t channel)
{
    Ev(evPrimary), Ev(3), Ev(Norm(P(self))), Ev(Norm(source)), Ev(channel);
}

// Puts the logging wrapper of face 2 slot `slot` into a side's copy (the image's entries behind it).
inline void LogSlot(Side &sd, unsigned slot)
{
    void *f = nullptr;
    switch (slot) {
    case 12: f = reinterpret_cast<void *>(&K12); break;
    case 31: f = reinterpret_cast<void *>(&K31); break;
    case 32: f = reinterpret_cast<void *>(&KIndex<32>); break;
    case 36: f = reinterpret_cast<void *>(&KSet<36>); break;
    case 37: f = reinterpret_cast<void *>(&KSet<37>); break;
    case 38: f = reinterpret_cast<void *>(&KSet<38>); break;
    case 40: f = reinterpret_cast<void *>(&K40); break;
    case 43: f = reinterpret_cast<void *>(&KIndex<43>); break;
    case 45: f = reinterpret_cast<void *>(&K45); break;
    case 50: f = reinterpret_cast<void *>(&K50); break;
    case 51: f = reinterpret_cast<void *>(&K51); break;
    case 56: f = reinterpret_cast<void *>(&K56); break;
    default: std::abort(); // a test bug
    }
    sd.vt2[slot] = f;
}
inline void LogPrimary(Side &sd)
{
    sd.vt0[2] = reinterpret_cast<void *>(&Primary2);
    sd.vt0[3] = reinterpret_cast<void *>(&Primary3);
}

// ---- the source ----
struct Source {
    void **vt;
    std::vector<CubicKey> keys;
    int32_t countBias = 0; // slot 52's answer less the key count (a source answering more keys than it has: never)
};
inline void *gSrcVt[57];
inline Source gSrc{gSrcVt};
inline CubicKey &SrcKey(uint32_t index) { return gSrc.keys.at(index); }
inline int32_t __fastcall S52(Source *self, void *, uint32_t channel)
{
    Ev(evSrc), Ev(52), Ev(Norm(P(self))), Ev(channel);
    return int32_t(self->keys.size());
}
inline float __fastcall S45(Source *self, void *, uint32_t index, uint32_t channel, uint32_t *a, uint32_t *b, uint32_t *c)
{
    Ev(evSrc), Ev(45), Ev(Norm(P(self))), Ev(index), Ev(channel), Ev(Norm(P(a))), Ev(Norm(P(b))), Ev(Norm(P(c)));
    const CubicKey &k = SrcKey(index);
    std::memcpy(a, &k.value, 4), std::memcpy(b, &k.inTangent, 4), std::memcpy(c, &k.outTangent, 4);
    return k.time;
}
template <unsigned Field> float __fastcall SField(Source *self, void *, uint32_t index, uint32_t channel)
{
    Ev(evSrc), Ev(46 + Field), Ev(Norm(P(self))), Ev(index), Ev(channel);
    return (&SrcKey(index).time)[Field];
}
template <unsigned Field> void __fastcall SSet(Source *self, void *, uint32_t value, uint32_t index, uint32_t channel)
{
    Ev(evSrc), Ev(35 + Field), Ev(Norm(P(self))), Ev(value), Ev(index), Ev(channel);
    std::memcpy(&(&SrcKey(index).time)[Field], &value, 4);
}
// Fills the source (call in RunSide's prepare: it registers the source's range after the fakes' reset).
inline void PrepareSource(const std::vector<CubicKey> &keys)
{
    FillBad(gSrcVt, std::make_index_sequence<30>{});
    for (unsigned i = 30; i < 57; ++i) gSrcVt[i] = gSrcVt[0];
    gSrcVt[52] = reinterpret_cast<void *>(&S52);
    gSrcVt[45] = reinterpret_cast<void *>(&S45);
    gSrcVt[46] = reinterpret_cast<void *>(&SField<0>);
    gSrcVt[48] = reinterpret_cast<void *>(&SField<2>);
    gSrcVt[36] = reinterpret_cast<void *>(&SSet<1>);
    gSrcVt[38] = reinterpret_cast<void *>(&SSet<3>);
    {
        difftest::NotCounted bookkeeping;
        gSrc.keys = keys;
    }
    AddRange(&gSrc, sizeof(gSrc), kSrcTag);
}
// The source's keys as they stand, onto a record.
inline void SourceKeys(Blob &b)
{
    b.push_back(uint32_t(gSrc.keys.size()));
    for (const CubicKey &k : gSrc.keys)
        b.push_back(FloatBits(k.time)), b.push_back(FloatBits(k.value)), b.push_back(FloatBits(k.inTangent)),
            b.push_back(FloatBits(k.outTangent));
}

// A list with ascending finite times (repeats now and then: steps), values and tangents now and then special.
inline ListShape SortedList(std::mt19937 &rng, uint32_t minCount, uint32_t maxCount)
{
    ListShape l;
    const uint32_t count = minCount + rng() % (maxCount - minCount + 1);
    l.cap = count + (rng() % 3 == 0 ? 0 : rng() % 4);
    float t = float(int(rng() % 40) - 10) / 4.0f;
    for (uint32_t i = 0; i < count; ++i) {
        if (i && rng() % 5) t += float(1 + rng() % 20) / 4.0f;
        l.keys.push_back({t, RandomValue(rng), RandomValue(rng), RandomValue(rng)});
    }
    return l;
}

// Slot 50's logging wrapper with its answer replaced when gPick50 is not -2 (the image's search still runs and is
// logged): how an evaluator handles any index a slot 50 may answer, a step's first key (no FindKey answers it) above all.
inline int32_t gPick50 = -2;
inline int32_t __fastcall K50Pick(uint8_t *self, void *, uint32_t time, uint32_t start, uint32_t channel)
{
    const int32_t r = K50(self, nullptr, time, start, channel);
    if (gPick50 == -2) return r;
    Ev(0x50f), Ev(uint32_t(gPick50));
    return gPick50;
}
// An answer for K50Pick now and then (one in `oneIn`): a step's first key when the list has one, else any key but the
// last; -2 (slot 50's own answer) otherwise. Sets `step` when the pick is a step.
inline int32_t PickIndex(std::mt19937 &rng, const std::vector<CubicKey> &keys, unsigned oneIn, bool &step)
{
    step = false;
    if (keys.size() < 2 || rng() % oneIn) return -2;
    std::vector<int32_t> steps;
    for (size_t i = 0; i + 1 < keys.size(); ++i)
        if (keys[i].time == keys[i + 1].time) steps.push_back(int32_t(i));
    if (!steps.empty() && rng() % 4) {
        step = true;
        return steps[rng() % steps.size()];
    }
    return int32_t(rng() % (keys.size() - 1));
}

} // namespace ckfx
