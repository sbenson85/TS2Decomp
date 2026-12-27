// Differential tests for nGZSceneDBAnim::cSharedChannelFunctionHair (lane 261118a, row AN-2e): the lifetime (the
// constructor, destructor, deleting destructor, factory, type id and word 2's face id), the cISharedChannel face slots it
// overrides (QueryInterface, Read, GetTypeName, Write, ClearFlag) and the hair face's setters.
// src/sg/cSharedChannelFunctionHair.cpp. The streams, the face fakes and the allocation patch are tests/cubic_keys_fixture.h's
// (ckfx); the side is this file's own: the 0x108-byte object built by the image's constructor over seeded garbage, given its
// own copies of the four vtables (primary 3 slots, the cISharedChannel face at +0xec 29, word 2's face at +0xf4 1, the hair
// face at +0x100 20). The face copy's slots 1, 7, 15, 16, 21, 22 and 28 (what cSharedChannel's bodies call) are ckfx's logging
// fakes, the primary's slot 2 too; each test puts the slot under test into the copies (the image's vtordisp thunk on side A,
// ours on B). Read and Write throw from each of their own stream calls in turn (cSharedChannel's own, 3..9, are left out
// as in the CubicKeys tests: its held object has no unwind in our base); Write and GetTypeName fail each allocation in turn;
// Read runs in all eight x87 modes (it rounds the stream's doubles to float).
//
// Real C++ inheritance since lane 261122r: the hooks reach our overrides through cSharedChannelFunctionHairAdapters (the
// slots below install those), the constructor through its /alternatename alias; our compiler's tables are mapped back
// to the image's (tests/anim_channels_function_hair_tables.h) wherever our constructor or destructors leave them.
// AnimChannels_FunctionHair_Slots (at the end) calls every slot through each side's own tables.
#include "cubic_keys_fixture.h"
#include "vt_pairs.h"
#include "anim_channels_function_hair_tables.h"
#include "sg/cSharedChannelFunctionHair.h"

#include <windows.h>

using namespace ckfx;

namespace {

using Hair = nGZSceneDBAnim::cSharedChannelFunctionHair;
using Adapters = nGZSceneDBAnim::cSharedChannelFunctionHairAdapters;
template <class F> void *AdapterAddr(F f) { return reinterpret_cast<void *>(f); }

constexpr uint32_t kCtorRva = 0x9e6a20, kDtorRva = 0x9e6c10, kDeletingRva = 0x9e6c80;
constexpr uint32_t kFace2VTable = Hair::kFace2VTable, kHairVTable = Hair::kHairVTable;
constexpr uint32_t kSettingsWords = 25; // +0x84..+0xe7: the word, 23 floats, the flag bytes and the two after them

void *gHPrimary[3], *gHFace[29], *gHFace2[1], *gHHair[20];
CtorFn gHCtor;
DtorFn gHDtor;

struct HShape {
    uint32_t seed = 0;
    uint32_t target = 0; // cSharedChannel's target word (+0x54)
    uint32_t settings[kSettingsWords] = {};
};
struct HSide {
    alignas(16) uint8_t obj[0x108];
    void *vt0[3], *vtf[29], *vt2[1], *vth[20];
    uint8_t *Face() { return obj + 0xec; }
    uint8_t *HairFace() { return obj + 0x100; }
};
HSide gH[2];

// The stream's slot 9 (a word each way), which ckfx's streams leave out.
Seq gS9;
uint32_t __fastcall InWord9(void *, void *)
{
    Ev(evIn), Ev(9);
    const uint32_t w = gS9.Next();
    Tick();
    return w;
}
uint32_t __fastcall OutWord9(void *, void *, uint32_t w)
{
    Ev(evOut), Ev(9), Ev(w);
    Tick();
    return 0x4009;
}

void HInit(difftest::Context &ctx)
{
    Init(ctx);
    std::memcpy(gHPrimary, ctx.image.At(Hair::kVTable), sizeof(gHPrimary));
    std::memcpy(gHFace, ctx.image.At(Hair::kFaceVTable), sizeof(gHFace));
    std::memcpy(gHFace2, ctx.image.At(kFace2VTable), sizeof(gHFace2));
    std::memcpy(gHHair, ctx.image.At(kHairVTable), sizeof(gHHair));
    gHCtor = ctx.Original<CtorFn>(kCtorRva);
    gHDtor = ctx.Original<DtorFn>(kDtorRva);
    gS9.Clear();
}

void HFakes()
{
    Fakes();
    gInVt[9] = reinterpret_cast<void *>(&InWord9);
    gOutVt[9] = reinterpret_cast<void *>(&OutWord9);
    gS9.at = 0;
}

// A float now and then special (NaNs, infinities, -0, a denormal), else a small value with an exact float.
uint32_t RandomSetting(std::mt19937 &rng) { return FloatBits(SpecialOr(rng, float(int(rng() % 4001) - 2000) / 16.0f, 6)); }

HShape RandomHShape(std::mt19937 &rng)
{
    HShape sh;
    sh.seed = rng();
    sh.settings[0] = rng() % 3 == 0 ? rng() % 2 : rng();
    for (uint32_t i = 1; i < 24; ++i) sh.settings[i] = RandomSetting(rng);
    sh.settings[24] = rng() % 3 == 0 ? rng() : rng() & 0xffff0101u;
    return sh;
}

void HBuild(HSide &sd, const HShape &sh)
{
    std::mt19937 fill(sh.seed);
    for (uint8_t &b : sd.obj) b = uint8_t(fill());
    gHCtor(sd.obj, 1);
    std::memcpy(sd.vt0, gHPrimary, sizeof(sd.vt0));
    std::memcpy(sd.vtf, gHFace, sizeof(sd.vtf));
    std::memcpy(sd.vt2, gHFace2, sizeof(sd.vt2));
    std::memcpy(sd.vth, gHHair, sizeof(sd.vth));
    sd.vt0[2] = reinterpret_cast<void *>(&Primary2);
    sd.vtf[1] = reinterpret_cast<void *>(&V1);
    sd.vtf[7] = reinterpret_cast<void *>(&V7);
    sd.vtf[15] = reinterpret_cast<void *>(&V15);
    sd.vtf[16] = reinterpret_cast<void *>(&V16);
    sd.vtf[21] = reinterpret_cast<void *>(&V21);
    sd.vtf[22] = reinterpret_cast<void *>(&V22);
    sd.vtf[28] = reinterpret_cast<void *>(&V28);
    *reinterpret_cast<void **>(sd.obj) = sd.vt0;
    *reinterpret_cast<void **>(sd.obj + 0xec) = sd.vtf;
    *reinterpret_cast<void **>(sd.obj + 0xf4) = sd.vt2;
    *reinterpret_cast<void **>(sd.obj + 0x100) = sd.vth;
    std::memcpy(sd.obj + 0x84, sh.settings, sizeof(sh.settings));
    *reinterpret_cast<uint32_t *>(sd.obj + 0x54) = sh.target;
    if (sh.target) ++F(sh.target == P(&F(kTarget)) ? kTargetUnknown : kOldUnknown).refs; // the reference it holds
}

// Runs one side (as ckfx::RunSide): builds it, `install` puts the slot under test into its copies, `call` pushes its
// results; then the log, the object's words but the vtables, the fakes' references, the allocations and frees.
template <class Prepare, class Install, class Call>
Blob HRunSide(int s, const HShape &sh, int mode, Prepare &&prepare, Install &&install, Call &&call)
{
    HSide &sd = gH[s];
    HFakes();
    prepare();
    Rewind();
    gS9.at = 0;
    HBuild(sd, sh);
    install(sd, s);
    AddRange(sd.obj, sizeof(sd.obj), kObjTag);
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
    const auto *w = reinterpret_cast<const uint32_t *>(sd.obj);
    for (uint32_t off = 4; off < sizeof(sd.obj); off += 4)
        if (off != 0xec && off != 0xf4 && off != 0x100) b.push_back(w[off / 4]);
    b.push_back(w[0] == P(sd.vt0) && w[0xec / 4] == P(sd.vtf) && w[0xf4 / 4] == P(sd.vt2) && w[0x100 / 4] == P(sd.vth));
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.push_back(uint32_t(blocks));
    b.push_back(uint32_t(bytes));
    b.push_back(uint32_t(frees));
    for (size_t i = 0; i < frees && i < 64; ++i) b.push_back(uint32_t(sizes[i]));
    gHDtor(sd.obj); // (it puts the image's vtables back first)
    return b;
}

// ---- the destructors' records ----
constexpr uint32_t kStringOffsets[3] = {0x0c, 0x2c, 0x60};
std::string *StringOf(uint8_t *rz) { return reinterpret_cast<std::string *>(rz + 4); }
shape::DeleteRecorder *gDel = nullptr;
uint32_t ReleaseLogged(Obj *self, uint32_t *)
{
    Ev(0x7e1e), Ev(self->id), Ev(uint32_t(gDel ? gDel->Count() : 0));
    return uint32_t(--self->refs);
}
std::string RandomText(std::mt19937 &rng, char c)
{
    switch (rng() % 4) {
    case 0: return "";
    case 1: return std::string(1 + rng() % 14, c);
    case 2: return std::string(16 + rng() % 40, c);
    default: return std::string(0x1000 + rng() % 40, c);
    }
}
// A side for the destructors: the object with long strings and a target (or none) whose Release is logged, then junk where
// the destructor must put its own vtables and vtordisps back.
void BuildForDestruct(HSide &sd, const HShape &sh, const std::string (&texts)[3], uint8_t *at)
{
    Fakes();
    F(kOldUnknown).Set(2, "", 0u, &ReleaseLogged);
    F(kTargetUnknown).Set(2, "", 0u, &ReleaseLogged);
    HBuild(sd, sh);
    for (int k = 0; k < 3; ++k) StringOf(sd.obj + kStringOffsets[k])->assign(texts[k]);
    for (uint32_t off : {0x00u, 0xe8u, 0xecu, 0xf0u, 0xf4u, 0xfcu, 0x100u})
        *reinterpret_cast<uint32_t *>(sd.obj + off) = 0x11111111u * (off / 4 % 15 + 1);
    if (at) std::memcpy(at, sd.obj, sizeof(sd.obj));
}
struct Labels {
    void *strings[3] = {};
    void *object = nullptr;
};
Labels LabelsOf(HSide &sd, void *object)
{
    Labels l;
    for (int k = 0; k < 3; ++k) l.strings[k] = *reinterpret_cast<void **>(sd.obj + kStringOffsets[k] + 4);
    l.object = object;
    return l;
}
template <class Call> Blob RunDestruct(const Labels &l, Call &&call)
{
    gEv.clear();
    gDel->Begin();
    call();
    gDel->End();
    Blob b = gEv;
    b.push_back(0xe0e0e0e0);
    for (int i = 0; i < gDel->Count(); ++i) {
        const void *p = gDel->At(i).block;
        uint32_t label = 9;
        for (int k = 0; k < 3; ++k)
            if (p && p == l.strings[k]) label = 1 + k;
        if (p && p == l.object) label = 5;
        b.push_back(label);
        b.push_back(gDel->At(i).size);
    }
    b.push_back(gDel->Overflowed());
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    gDel->Release();
    return b;
}
// The object after a destructor: every word but the strings (their buffers are freed); the vtables as image offsets.
void AfterDestruct(difftest::Context &ctx, const uint8_t *obj, Blob &b)
{
    const auto *w = reinterpret_cast<const uint32_t *>(obj);
    const uint32_t base = P(ctx.image.At(0));
    for (uint32_t off = 0; off < 0x108; off += 4) {
        bool skip = false;
        for (uint32_t s : kStringOffsets) skip |= off >= s && off < s + 0x20;
        if (skip) continue;
        // The base destructor (real C++ since lane 261122l) leaves our compiler's cSharedChannel tables on our side:
        // recorded as the image's (tests/anim_keys_shared_channel_tables.h), so a table at the wrong face still differs.
        // Our class's own tables (real C++ since lane 261122r) map the same way (tests/anim_channels_function_hair_tables.h).
        const uint32_t v = function_hair_tables::VtWord(w[off / 4]);
        b.push_back(v >= base && v - base < 0x1000000 ? 0xa0000000u + (v - base) : v);
    }
}
HShape DestructShape(std::mt19937 &rng)
{
    HShape sh = RandomHShape(rng);
    const uint32_t r = rng() % 3;
    sh.target = r == 0 ? 0 : P(&F(r == 1 ? kOldTarget : kTarget));
    return sh;
}

} // namespace

DIFF_TEST(AnimChannels_FunctionHair_Construct, 0x9e6a20)
{
    HInit(ctx);
    std::mt19937 rng(0xc9e6a20);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kCtorRva);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(
        const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelFunctionHair_Constructor));
    constexpr uint32_t kBuf = 0x160, kAt = 0x20;
    unsigned hits[4] = {};
    for (int t = 0; t < 800; ++t) {
        alignas(16) uint8_t a[kBuf], b[kBuf];
        const uint32_t seed = rng();
        std::mt19937 fa(seed), fb(seed);
        for (uint8_t &x : a) x = uint8_t(fa());
        for (uint8_t &x : b) x = uint8_t(fb());
        const uint32_t flag = t % 3 == 0 ? 0 : t % 3 == 1 ? 1 : (rng() % 2 ? rng() | 1 : (rng() | 2) & ~1u);
        // flag 0: the virtual-base pointer is the most-derived constructor's (a copy of the table at another address, so
        // a constructor that stores the image's table, or reads the image's words, shows; or the faces placed elsewhere,
        // 4 bytes lower: the canaries around the object show any stray write)
        static const int32_t kTableCopy[4] = {-4, 0xe8, 0xf0, 0xfc};
        static const int32_t kOtherTable[4] = {-4, 0xe4, 0xf4, 0xf8};
        const void *vb = flag ? ctx.image.At(Hair::kVbTable) : t % 6 == 0 ? kTableCopy : kOtherTable;
        *reinterpret_cast<const void **>(a + kAt + 4) = vb;
        *reinterpret_cast<const void **>(b + kAt + 4) = vb;
        void *ra = orig(a + kAt, flag);
        void *rb = ours(b + kAt, flag);
        ++ctx.cases;
        ++hits[flag == 0 ? (vb == kTableCopy ? 0 : 3) : flag & 1 ? 1 : 2];
        if (ra != a + kAt || rb != b + kAt) ctx.Fail("Construct: return value");
        // our compiler's tables as the image's (at the places our vbtable, or the one handed in, gives)
        function_hair_tables::MapTables(b + kAt);
        if (const size_t first = vtpair::FirstDiffBytes(a, b, kBuf); first != kBuf) {
            ctx.Fail("Construct: flag %#x: buffers differ first at object +0x%x", flag, int(first) - int(kAt));
        }
    }
    static const char *const kNames[] = {"flag 0", "odd flag", "even flag", "flag 0, faces elsewhere"};
    CheckPaths(ctx, "Construct", kNames, hits);
}

DIFF_TEST(AnimChannels_FunctionHair_Destruct, 0x9e6c10)
{
    HInit(ctx);
    shape::DeleteRecorder deletes;
    gDel = &deletes;
    std::mt19937 rng(0xc9e6c10);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(kDtorRva);
    auto ours = reinterpret_cast<void(__thiscall *)(void *)>(AdapterAddr(&Adapters::Destruct));
    static const char *const kNames[] = {"target", "no target", "long string"};
    unsigned hits[3] = {};
    for (int t = 0; t < 400; ++t) {
        const HShape sh = DestructShape(rng);
        std::string texts[3];
        for (int k = 0; k < 3; ++k) texts[k] = RandomText(rng, char('a' + k));
        Blob r[2];
        for (int s = 0; s < 2; ++s) {
            HSide &sd = gH[s];
            BuildForDestruct(sd, sh, texts, nullptr);
            const Labels l = LabelsOf(sd, nullptr);
            r[s] = RunDestruct(l, [&] { (s ? ours : orig)(sd.obj); });
            AfterDestruct(ctx, sd.obj, r[s]);
        }
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Destruct", uint32_t(t));
        ++hits[sh.target ? 0 : 1];
        if (texts[0].size() > 15 || texts[1].size() > 15 || texts[2].size() > 15) ++hits[2];
    }
    gDel = nullptr;
    CheckPaths(ctx, "Destruct", kNames, hits);
}

DIFF_TEST(AnimChannels_FunctionHair_DeletingDestructor, 0x9e6c80)
{
    HInit(ctx);
    shape::DeleteRecorder deletes;
    gDel = &deletes;
    std::mt19937 rng(0xc9e6c80);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kDeletingRva);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(AdapterAddr(&Adapters::DeletingDestructor));
    static const char *const kNames[] = {"kept", "freed"};
    unsigned hits[2] = {};
    for (int t = 0; t < 300; ++t) {
        const HShape sh = DestructShape(rng);
        std::string texts[3];
        for (int k = 0; k < 3; ++k) texts[k] = RandomText(rng, char('k' + k));
        const uint32_t flags = t % 4 == 0 ? 0 : t % 4 == 1 ? 1 : rng() % 2 ? rng() | 1 : rng() & ~1u;
        Blob r[2];
        for (int s = 0; s < 2; ++s) {
            HSide &sd = gH[s];
            auto *block = static_cast<uint8_t *>(::operator new(sizeof(sd.obj)));
            BuildForDestruct(sd, sh, texts, block);
            const Labels l = LabelsOf(sd, block);
            void *ret = nullptr;
            Blob after;
            r[s] = RunDestruct(l, [&] {
                ret = (s ? ours : orig)(block, flags);
                if (!(flags & 1)) AfterDestruct(ctx, block, after);
            });
            r[s].insert(r[s].end(), after.begin(), after.end());
            r[s].push_back(ret == block);
            if (!(flags & 1)) ::operator delete(block);
        }
        ++ctx.cases;
        Same(ctx, r[0], r[1], "DeletingDestructor", uint32_t(t));
        ++hits[flags & 1];
    }
    gDel = nullptr;
    CheckPaths(ctx, "DeletingDestructor", kNames, hits);
}

DIFF_TEST(AnimChannels_FunctionHair_Create, 0x9e6d20)
{
    HInit(ctx);
    NewPatch patch;
    auto orig = ctx.Original<void *(__cdecl *)()>(0x9e6d20);
    auto ours = reinterpret_cast<void *(__cdecl *)()>(&Hair::Create);
    auto del = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kDeletingRva);
    static const char *const kNames[] = {"made", "the allocation fails"};
    unsigned hits[2] = {};
    for (int t = 0; t < 120; ++t) {
        gFailAt = t % 3 == 0 ? 1 : 0;
        Blob r[2];
        uint8_t *objs[2] = {};
        for (int s = 0; s < 2; ++s) {
            ResetAll();
            Rewind();
            void *face = nullptr;
            uint32_t thrown = 0;
            long long blocks = 0;
            {
                difftest::AllocationCounter count;
                gArmed = true;
                try {
                    face = (s ? ours : orig)();
                } catch (const std::bad_alloc &) {
                    thrown = 1;
                }
                gArmed = false;
                count.Stop();
                blocks = count.Blocks();
            }
            r[s] = gEv;
            r[s].push_back(thrown);
            r[s].push_back(uint32_t(blocks));
            if (face) {
                uint8_t *o = static_cast<uint8_t *>(face) - 0xec;
                objs[s] = o;
                const auto *w = reinterpret_cast<const uint32_t *>(o);
                const uint32_t base = P(ctx.image.At(0));
                // every word the constructor sets: the vtables and virtual-base pointers (as image offsets), the
                // settings and vtordisps; cSharedChannel's words but its strings' buffers (each side's own blocks)
                for (uint32_t off = 0; off < 0x108; off += 4) {
                    bool skip = false;
                    for (uint32_t s2 : kStringOffsets) skip |= off >= s2 && off < s2 + 0x20;
                    if (skip) continue;
                    const uint32_t v = function_hair_tables::VtWord(w[off / 4]);
                    // (+0x80 is cSharedChannel's bool and +0xe4 the two flag bytes: the padding after them is never set)
                    r[s].push_back(off == 0x80                    ? v & 0xff
                                   : off == 0xe4                  ? v & 0xffff
                                   : v >= base && v - base < 0x1000000 ? 0xa0000000u + (v - base)
                                                                  : v);
                }
            } else {
                r[s].push_back(0xface0000);
            }
        }
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Create", uint32_t(t));
        for (uint8_t *o : objs)
            if (o) del(o, 1);
        ++hits[gFailAt == 1];
    }
    gFailAt = 0;
    CheckPaths(ctx, "Create", kNames, hits);
}

DIFF_TEST(AnimChannels_FunctionHair_TypeId, 0x9e6d90)
{
    auto orig = ctx.Original<uint32_t(__cdecl *)()>(0x9e6d90);
    auto origFace2 = ctx.Original<uint32_t(__thiscall *)(void *)>(0x9e6ce0);
    auto oursFace2 = reinterpret_cast<uint32_t(__thiscall *)(void *)>(AdapterAddr(&Adapters::FunctionId));
    uint32_t dummy[4] = {};
    for (int t = 0; t < 4; ++t) {
        ++ctx.cases;
        const uint32_t a = orig(), b = nGZSceneDBAnim::FunctionHairTypeId();
        if (a != b) ctx.Fail("TypeId: %#x, ours %#x", a, b);
        const uint32_t c = origFace2(dummy), d = oursFace2(dummy);
        if (c != d) ctx.Fail("Face2Id: %#x, ours %#x", c, d);
    }
}

DIFF_TEST(AnimChannels_FunctionHair_QueryInterface, 0x9e6e50)
{
    HInit(ctx);
    std::mt19937 rng(0xc9e6e50);
    static const uint32_t kIids[] = {0x8c1eb8e1, 0xac1eb603, 1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0x8c1eb8e0, 0};
    static const char *const kNames[] = {"no ppv", "the hair face", "word 2's face", "cSharedChannel's iids", "unknown iid"};
    unsigned hits[5] = {};
    for (int t = 0; t < 900; ++t) {
        const HShape sh = RandomHShape(rng);
        const uint32_t iid = rng() % 4 == 0 ? rng() : kIids[rng() % 8];
        const bool none = rng() % 6 == 0;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = HRunSide(s, sh, -1, [] {},
                            [](HSide &sd, int side) { sd.vtf[0] = side ? AdapterAddr(&Adapters::QueryInterface) : gHFace[0]; },
                            [&](HSide &sd, Blob &out) {
                                uint32_t word = 0x5e5e5e5e;
                                gWatch = none ? nullptr : &word;
                                const uint32_t ret = Slot<uint32_t(__thiscall *)(void *, uint32_t, void *)>(sd.Face(), 0)(
                                    sd.Face(), iid, none ? nullptr : &word);
                                gWatch = nullptr;
                                out.push_back(ret & 0xff);
                                out.push_back(NormOut(word));
                            });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "QueryInterface", uint32_t(t));
        if (none) ++hits[0];
        else if (iid == 0x8c1eb8e1) ++hits[1];
        else if (iid == 0xac1eb603) ++hits[2];
        else if (iid == 1 || iid == 0x5b0aaa74 || iid == 0xbb11a53e || iid == 0xfb01a840) ++hits[3];
        else ++hits[4];
    }
    CheckPaths(ctx, "QueryInterface", kNames, hits);
}

namespace {
// A double the stream hands back for a float: exact floats, doubles between floats (the store rounds them), values past
// the float range, tiny ones, NaNs, infinities.
double RandomStreamDouble(std::mt19937 &rng)
{
    switch (rng() % 12) {
    case 0: return std::numeric_limits<double>::quiet_NaN();
    case 1: return rng() % 2 ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();
    case 2: return (rng() % 2 ? 1 : -1) * 3.5e38 * (1.0 + double(rng() % 100) / 50.0);
    case 3: return (rng() % 2 ? 1 : -1) * 1.0e-42 * double(1 + rng() % 1000);
    case 4: return -0.0;
    case 5:
    case 6: return double(int(rng() % 4001) - 2000) / 16.0;
    default: return (double(int(rng())) / 3.0) / double(1 + rng() % 1000);
    }
}
} // namespace

DIFF_TEST(AnimChannels_FunctionHair_Read, 0x9e6ee0)
{
    HInit(ctx);
    std::mt19937 rng(0xc9e6ee0);
    static const char *const kNames[] = {"short record (no second flag)", "record count 2 or more", "a name", "no name",
                                         "held", "throws at ours's record", "throws at the word",
                                         "throws in the floats", "throws at a flag", "throws at the base's held read",
                                         "count with the top bit (unsigned compare)"};
    unsigned hits[11] = {};
    for (int t = 0; t < 2400; ++t) {
        const HShape sh = RandomHShape(rng);
        gK.name = rng() % 4 == 0 ? 0 : P(&F(kName));
        gK.typeId = rng() % 2 ? 0x8c1eb8dc : rng();
        const uint32_t rc = rng() % 6;
        gK.count = rc == 0 ? 0 : rc == 1 ? 1 : rc == 2 ? 2 : rc == 3 ? 3 + rng() % 4 : rc == 4 ? rng() | 0x80000000 : rng();
        gK.held = rng() % 3 == 0 ? 0 : P(&F(kHeld));
        gS10.Clear(), gS4.Clear(), gS11.Clear(), gS9.Clear();
        for (int i = 0; i < 4; ++i) gS10.Add(rng() % 3 == 0 ? rng() % 2 : rng()); // cSharedChannel's words
        gS9.Add(rng() % 3 == 0 ? rng() % 3 : rng());
        for (int i = 0; i < 23; ++i) gS11.Add(RandomStreamDouble(rng));
        gS4.Add(rng() % 3 == 0 ? rng() : rng() % 2);
        gS4.Add(rng() % 3 == 0 ? rng() : rng() % 2);
        const bool second = gK.count >= 2;
        const uint32_t calls = 9 + 1 + 23 + 1 + second;
        // the stream call that throws: 1 (ours's record), 10 on (the word, the floats, the flags); 2, the base's held
        // read, throws before either base holds anything
        gThrowAt = 0;
        if (rng() % 3 == 0) {
            // (the record, the word and a flag: a fifth each)
            const uint32_t pick = rng() % (calls - 8), which = rng() % 5, flag = rng() % (1 + second);
            gThrowAt = which == 0 ? 1 : which == 1 ? 10 : which == 2 ? int(calls - flag) : pick == 0 ? 1 : int(9 + pick);
        } else if (rng() % 12 == 0) {
            gThrowAt = 2;
        }
        const int mode = int(t % 8);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = HRunSide(s, sh, mode, [] {},
                            [](HSide &sd, int side) { sd.vtf[3] = side ? AdapterAddr(&Adapters::Read) : gHFace[3]; },
                            [&](HSide &sd, Blob &out) {
                                const uint32_t ret =
                                    Slot<uint32_t(__thiscall *)(void *, void *)>(sd.Face(), 3)(sd.Face(), &gIn);
                                // Read returns void on cISharedChannel; without a record name ours returns
                                // reader->GetBool() (bool byte, upper 24 bits zeroed).
                                out.push_back(gK.name ? ret : (ret & 0xffu));
                            });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Read", uint32_t(t));
        ++hits[second ? 1 : 0];
        ++hits[gK.name ? 2 : 3];
        if (gK.held) ++hits[4];
        if (r[0][0] == 1) {
            if (gThrowAt == 1) ++hits[5];
            if (gThrowAt == 10) ++hits[6];
            if (gThrowAt > 10 && gThrowAt <= 33) ++hits[7];
            if (gThrowAt > 33) ++hits[8];
            if (gThrowAt == 2) ++hits[9];
        }
        if (gK.count & 0x80000000) ++hits[10];
    }
    gThrowAt = 0;
    CheckPaths(ctx, "Read", kNames, hits);
}

DIFF_TEST(AnimChannels_FunctionHair_GetTypeName, 0x9e7230)
{
    HInit(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc9e7230);
    static const char *const kNames[] = {"made", "the string's block fails", "the text's block fails"};
    unsigned hits[3] = {};
    for (int t = 0; t < 300; ++t) {
        const HShape sh = RandomHShape(rng);
        gFailAt = int(t % 3);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = HRunSide(s, sh, -1, [] {},
                            [](HSide &sd, int side) { sd.vtf[4] = side ? AdapterAddr(&Adapters::GetTypeName) : gHFace[4]; },
                            [&](HSide &sd, Blob &out) {
                                SharedChannelTypeName rec = {reinterpret_cast<void *>(0x11111111), 0x22222222, 0x33333333};
                                auto *ret = Slot<SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *)>(
                                    sd.Face(), 4)(sd.Face(), &rec);
                                out.push_back(ret == &rec);
                                out.push_back(rec.typeId);
                                out.push_back(rec.count);
                                const auto *str = static_cast<const uint8_t *>(rec.name);
                                const void *vt = *reinterpret_cast<const void *const *>(str);
                                out.push_back(vtpair::IsTable(vt, 0xd9b470));
                                const auto *text = reinterpret_cast<const std::string *>(str + 4);
                                out.push_back(Hash(text->c_str()));
                                out.push_back(uint32_t(text->size()));
                                out.push_back(uint32_t(text->capacity()));
                                uint32_t refs;
                                std::memcpy(&refs, str + 0x1c, 4);
                                out.push_back(refs);
                                out.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, str)));
                                gArmed = false;
                                reinterpret_cast<uint32_t(__thiscall *)(const void *)>(
                                    (*reinterpret_cast<void *const *const *>(str))[2])(str);
                            });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "GetTypeName", uint32_t(t));
        ++hits[t % 3];
    }
    gFailAt = 0;
    CheckPaths(ctx, "GetTypeName", kNames, hits);
}

DIFF_TEST(AnimChannels_FunctionHair_Write, 0x9e7310)
{
    HInit(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc9e7310);
    static const char *const kNames[] = {"no throw", "stream throws at ours's record", "stream throws in the base",
                                         "stream throws at the word", "stream throws in the floats",
                                         "stream throws at a flag", "our type name's allocation fails",
                                         "the base's allocation fails"};
    unsigned hits[8] = {};
    for (int t = 0; t < 2400; ++t) {
        const HShape sh = RandomHShape(rng);
        gK.w16 = rng(), gK.w21 = rng(), gK.w22 = rng();
        gK.w28 = rng() % 2 ? rng() : rng() & ~0xffu;
        constexpr uint32_t kCalls = 1 + 8 + 1 + 23 + 2;
        // the stream call that throws: 1 (ours's record), 3..9 (cSharedChannel's but its own record, 2, which our base
        // does not unwind), 10 the word, 11..33 the floats, 34 and 35 the flag bytes. The allocation that fails: 1, 2
        // ours's type name; 3, 4 cSharedChannel's.
        gThrowAt = gFailAt = 0;
        const uint32_t r4 = rng() % 4;
        if (r4 == 1 || r4 == 3) {
            // (the record, the word and a flag: a fifth each)
            const uint32_t pick = rng() % (kCalls - 1), which = rng() % 5, flag = rng() % 2;
            gThrowAt = which == 0 ? 1 : which == 1 ? 10 : which == 2 ? int(34 + flag) : pick == 0 ? 1 : int(2 + pick);
        } else if (r4 == 2) {
            gFailAt = int(1 + rng() % 4);
        }
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = HRunSide(s, sh, -1, [] {},
                            [](HSide &sd, int side) { sd.vtf[5] = side ? AdapterAddr(&Adapters::Write) : gHFace[5]; },
                            [&](HSide &sd, Blob &out) {
                                const uint32_t ret =
                                    Slot<uint32_t(__thiscall *)(void *, void *)>(sd.Face(), 5)(sd.Face(), &gOut);
                                out.push_back(ret);
                            });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Write", uint32_t(t));
        if (r[0][0] == 0) ++hits[0];
        if (r[0][0] == 1) {
            if (gThrowAt == 1) ++hits[1];
            if (gThrowAt >= 3 && gThrowAt <= 9) ++hits[2];
            if (gThrowAt == 10) ++hits[3];
            if (gThrowAt > 10 && gThrowAt <= 33) ++hits[4];
            if (gThrowAt > 33) ++hits[5];
        }
        if (r[0][0] == 2) ++hits[gFailAt <= 2 ? 6 : 7];
    }
    gThrowAt = gFailAt = 0;
    CheckPaths(ctx, "Write", kNames, hits);
}

DIFF_TEST(AnimChannels_FunctionHair_ClearFlag, 0x9e6d00)
{
    HInit(ctx);
    std::mt19937 rng(0xc9e6d00);
    for (int t = 0; t < 60; ++t) {
        const HShape sh = RandomHShape(rng);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = HRunSide(s, sh, -1, [] {},
                            [](HSide &sd, int side) { sd.vtf[12] = side ? AdapterAddr(&Adapters::IsConstant) : gHFace[12]; },
                            [&](HSide &sd, Blob &out) {
                                const uint32_t ret = Slot<uint32_t(__thiscall *)(void *)>(sd.Face(), 12)(sd.Face());
                                out.push_back(ret & 0xff);
                            });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "ClearFlag", uint32_t(t));
    }
}

namespace {
// The hair face's setters: slot, our body, and how many floats it takes (0: the byte); `rva` is the original body the
// image's slot points at (checked).
struct Setter {
    unsigned slot;
    void *ours;
    uint32_t floats;
    const char *name;
    uint32_t rva;
};
} // namespace

DIFF_TEST(AnimChannels_FunctionHair_Setters, 0x9e71e0)
{
    HInit(ctx);
    std::mt19937 rng(0xc9e71e0);
    const Setter kSetters[] = {{2, AdapterAddr(&Adapters::SetPlacement), 7, "SetPlacement", 0x9e71e0},
                               {3, AdapterAddr(&Adapters::SetMin), 3, "SetMin", 0x9e7190},
                               {4, AdapterAddr(&Adapters::SetMax), 3, "SetMax", 0x9e7170},
                               {5, AdapterAddr(&Adapters::SetVecC0), 3, "SetVecC0", 0x9e7110},
                               {6, AdapterAddr(&Adapters::SetVecCC), 3, "SetVecCC", 0x9e7210},
                               {7, AdapterAddr(&Adapters::SetVecD8), 3, "SetVecD8", 0x9e7130},
                               {9, AdapterAddr(&Adapters::SetFlagE5), 0, "SetFlagE5", 0x9e71c0}};
    // The slots hold vtordisp thunks: the body is the target of the thunk's jmp rel32.
    for (const Setter &set : kSetters) {
        const uint8_t *thunk = static_cast<const uint8_t *>(gHHair[set.slot]);
        const uint8_t *target = nullptr;
        for (int i = 0; i < 12 && !target; ++i)
            if (thunk[i] == 0xe9) {
                int32_t rel;
                std::memcpy(&rel, thunk + i + 1, 4);
                target = thunk + i + 5 + rel;
            }
        if (target != ctx.Original<const uint8_t *>(set.rva))
            ctx.Fail("Setters: the image's slot %u does not reach %#x (%s)", set.slot, set.rva, set.name);
    }
    unsigned hits[7] = {};
    for (int t = 0; t < 7 * 60; ++t) {
        const unsigned k = unsigned(t % 7);
        const Setter &set = kSetters[k];
        const HShape sh = RandomHShape(rng);
        uint32_t values[8];
        for (uint32_t &v : values) v = rng() % 2 ? RandomSetting(rng) : rng();
        const uint32_t byte = rng() % 3 == 0 ? rng() : rng() % 256;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = HRunSide(s, sh, -1, [] {},
                            [&](HSide &sd, int side) { sd.vth[set.slot] = side ? set.ours : gHHair[set.slot]; },
                            [&](HSide &sd, Blob &out) {
                                uint32_t copy[8];
                                std::memcpy(copy, values, sizeof(copy));
                                if (set.floats)
                                    Slot<void(__thiscall *)(void *, const void *)>(sd.HairFace(), set.slot)(sd.HairFace(), copy);
                                else
                                    Slot<void(__thiscall *)(void *, uint32_t)>(sd.HairFace(), set.slot)(sd.HairFace(), byte);
                                out.insert(out.end(), copy, copy + 8); // (the values are not touched)
                            });
        ++ctx.cases;
        Same(ctx, r[0], r[1], set.name, uint32_t(t));
        ++hits[k];
    }
    static const char *const kNames[] = {"SetPlacement", "SetMin", "SetMax", "SetVecC0", "SetVecCC", "SetVecD8", "SetFlagE5"};
    CheckPaths(ctx, "Setters", kNames, hits);
}

// ---- The vtable route (lane 261122r: real C++ inheritance) ----
// Every slot of the object's four vtables (primary 3, the cISharedChannel face 29, the cISharedChannelFunction face 1,
// the hair face 20), called through the tables the object carries: the image's (0xe63560, 0xe63570, 0xe635e8,
// 0xe635f0 and the vbtables 0xe63640 at +4, 0xe63650 at +0xf8, 0xe63658 at +0x104, as the image's constructor stores
// them) on the original side, ours (the compiler's: tests/anim_channels_function_hair_tables.h) on our side, `this` the
// face the slot belongs to. Unlike the per-slot tests above (one slot's adapter in a copy of the image's table, its
// sibling slots logging fakes), the bodies' calls through the object's own tables reach the real bodies on each side:
// a slot-order mistake, a dropped override, a wrong thunk or a body calling the wrong slot shows here. This covers the
// slots with no hook of their own too (the folded or tiny bodies: face slots 13, 14, 17, 18, 26, 27 and the hair
// face's getters, pointer returns and the setters under 5 bytes). Primary slot 0 is the compiler's scalar deleting
// destructor (flags 0: the object stays in the buffer; the image's constructor builds it again after the record). The
// target, the owner and the streams are the fixture's fakes (tests/cubic_keys_fixture.h); the texts given to slots 9
// and 10 fit the strings' own buffers (the side records the object's words raw).
namespace {

// A slot and its stack words, by kind:
//   q an iid, o an out word (0x5e5e5e5e), r the reader, W the writer, t the target, w a word, f a float, b a bool,
//   T a text, Z a string fake (the target of CopySwappedNameTo), V a pointer to seven floats, 0 the flags 0.
// What it answers: v nothing, d a word, b a bool (al), p a pointer, f a float (st0), R the type record, D destroys.
struct FhCase {
    uint8_t face, slot;
    const char *args;
    char ret;
};
// face 0 the primary (+0), 1 the cISharedChannel face (+0xec), 2 the cISharedChannelFunction face (+0xf4), 3 the hair
// face (+0x100)
constexpr const char *kFhChannelArgs[29] = {"qo", "",  "",   "r",   "",  "W", "", "tw", "w", "T",
                                            "T",  "w", "",   "",    "fffw", "",  "", "fwww", "fww", "",
                                            "Z",  "",  "",   "",    "",     "",  "", "",   ""};
// Slots 3 and 5 return nothing through the interface (the per-slot tests compare the image's eax through the
// adapters); slot 7's eax is not its answer (what the loop left); slot 14 leaves eax as it was (`ret 0x10`).
constexpr char kFhChannelRet[29] = {'b', 'd', 'd', 'v', 'R', 'v', 'd', 'v', 'v', 'd', 'p', 'v', 'b', 'v', 'v',
                                    'p', 'd', 'b', 'b', 'p', 'd', 'd', 'd', 'p', 'd', 'p', 'f', 'b', 'b'};
constexpr FhCase kFhOther[] = {
    {3, 0, "w", 'v'},  {3, 1, "f", 'v'},  {3, 2, "V", 'v'},  {3, 3, "V", 'v'},  {3, 4, "V", 'v'},
    {3, 5, "V", 'v'},  {3, 6, "V", 'v'},  {3, 7, "V", 'v'},  {3, 8, "w", 'v'},  {3, 9, "w", 'v'},
    {3, 10, "", 'd'},  {3, 11, "", 'f'},  {3, 12, "", 'p'},  {3, 13, "", 'p'},  {3, 14, "", 'p'},
    {3, 15, "", 'p'},  {3, 16, "", 'p'},  {3, 17, "", 'p'},  {3, 18, "", 'b'},  {3, 19, "", 'b'},
    {2, 0, "", 'd'},
    {0, 0, "0", 'D'},  {0, 1, "", 'p'},   {0, 2, "b", 'v'},
};
constexpr unsigned kFhOtherCases = sizeof(kFhOther) / sizeof(kFhOther[0]);
constexpr unsigned kFhCount = kFhOtherCases + 29;

FhCase FhCaseAt(unsigned c)
{
    if (c < kFhOtherCases) return kFhOther[c];
    c -= kFhOtherCases;
    return {1, uint8_t(c), kFhChannelArgs[c], kFhChannelRet[c]};
}

template <class R, size_t... I> R FhCallWords(void *fn, void *self, const uint32_t *a, std::index_sequence<I...>)
{
    using Fn = R(__fastcall *)(void *, void *, decltype((void)I, uint32_t())...);
    return reinterpret_cast<Fn>(fn)(self, nullptr, a[I]...);
}
// Slot `slot` of `self`'s own vtable with `n` stack words (thiscall through __fastcall).
template <class R> R FhCallSlot(void *self, unsigned slot, unsigned n, const uint32_t *a)
{
    void *const fn = (*static_cast<void *const *const *>(self))[slot];
    switch (n) {
    case 0: return FhCallWords<R>(fn, self, a, std::make_index_sequence<0>());
    case 1: return FhCallWords<R>(fn, self, a, std::make_index_sequence<1>());
    case 2: return FhCallWords<R>(fn, self, a, std::make_index_sequence<2>());
    case 3: return FhCallWords<R>(fn, self, a, std::make_index_sequence<3>());
    default: return FhCallWords<R>(fn, self, a, std::make_index_sequence<4>());
    }
}

constexpr uint32_t kFhOutTag = 0x00400000;

} // namespace

DIFF_TEST(AnimChannels_FunctionHair_Slots, 0x9e6a20)
{
    HInit(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc9e6a21);
    static const uint32_t kIids[] = {0x8c1eb8e1, 0xac1eb603, 1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0x8c1eb8e0, 0};
    static const char *const kTexts[] = {"", "ArmL", "spine_twist_up", "l_hand_a"};
    const void *const tables[2][7] = {
        {ctx.image.At(0xe63560), ctx.image.At(0xe63570), ctx.image.At(0xe635e8), ctx.image.At(0xe635f0),
         ctx.image.At(0xe63640), ctx.image.At(0xe63650), ctx.image.At(0xe63658)},
        {&function_hair_tables::VTF_FhVt, &function_hair_tables::VTF_FhFaceVt, &function_hair_tables::VTF_FhFunctionVt,
         &function_hair_tables::VTF_FhHairVt, &function_hair_tables::VTF_FhVb, &function_hair_tables::VTF_FhFunctionVb,
         &function_hair_tables::VTF_FhHairVb}};
    static constexpr uint32_t kPlaces[7] = {0, 0xec, 0xf4, 0x100, 4, 0xf8, 0x104};
    static constexpr uint32_t kFaces[4] = {0, 0xec, 0xf4, 0x100};
    unsigned hits[kFhCount] = {};
    for (int t = 0; t < 40 * int(kFhCount); ++t) {
        const unsigned c = unsigned(t) % kFhCount;
        const FhCase k = FhCaseAt(c);
        HShape sh = RandomHShape(rng);
        sh.target = P(&F(kTarget));
        // Read's stream (as the Read test's, no throws): the record, cSharedChannel's four words, the word, 23 floats,
        // the flags
        gK = Knobs{};
        gK.name = rng() % 4 == 0 ? 0 : P(&F(kName));
        gK.typeId = 0x8c1eb8dc;
        gK.count = rng() % 3;
        gK.held = rng() % 3 == 0 ? 0 : P(&F(kHeld));
        gK.w16 = rng(), gK.w21 = rng(), gK.w22 = rng(), gK.w28 = rng();
        gS10.Clear(), gS4.Clear(), gS11.Clear(), gS9.Clear();
        for (int i = 0; i < 4; ++i) gS10.Add(rng() % 3 == 0 ? rng() % 2 : rng());
        gS9.Add(rng() % 3 == 0 ? rng() % 3 : rng());
        for (int i = 0; i < 23; ++i) gS11.Add(RandomStreamDouble(rng));
        gS4.Add(rng() % 3 == 0 ? rng() : rng() % 2), gS4.Add(rng() % 3 == 0 ? rng() : rng() % 2);
        const uint32_t ownerInfo = rng();
        // the values the hair setters read (the same buffer on both sides; seven floats)
        static uint32_t values[8];
        for (uint32_t &v : values) v = rng() % 2 ? RandomSetting(rng) : rng();
        // the arguments, the same on both sides
        uint32_t a[4] = {};
        unsigned n = 0, outs = 0;
        for (const char *p = k.args; *p; ++p, ++n) {
            uint32_t &w = a[n];
            switch (*p) {
            case 'q': w = rng() % 4 == 0 ? rng() : kIids[rng() % 8]; break;
            case 'o': ++outs, w = 0; break;
            case 'r': w = P(&gIn); break;
            case 'W': w = P(&gOut); break;
            case 't': w = rng() % 4 == 0 ? 0 : P(&F(kTarget)); break;
            case 'w': w = rng() % 3 == 0 ? rng() % 2 : rng(); break;
            case 'f': w = rng() % 2 ? RandomSetting(rng) : FloatBits(float(int(rng() % 160) - 40) / 4.0f); break;
            case 'b': w = rng() % 2; break;
            case 'T': w = P(kTexts[rng() % 4]); break;
            case 'Z': w = P(&F(kName)); break;
            case 'V': w = P(values); break;
            case '0': w = 0; break;
            default: std::abort(); // a test bug
            }
        }
        const bool destroys = k.ret == 'D';
        static uint32_t outBuf[2][4];
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = HRunSide(
                s, sh, -1,
                [&] {
                    F(kHeld).Set(6, "", 0u, &RetV0);
                    F(kHeld).value[0] = ownerInfo;
                    F(kName).Set(16, "p", 0x1616u);
                },
                [&](HSide &sd, int side) {
                    uint8_t *o = sd.obj;
                    for (int i = 0; i < 7; ++i) *reinterpret_cast<const void **>(o + kPlaces[i]) = tables[side][i];
                    const uint32_t refs = 3, owner = P(&F(kHeld));
                    std::memcpy(o + 8, &refs, 4);
                    std::memcpy(o + 0x58, &owner, 4);
                    outBuf[side][0] = 0x5e5e5e5e;
                    AddRange(outBuf[side], sizeof(outBuf[side]), kFhOutTag);
                },
                [&](HSide &sd, Blob &out) {
                    uint8_t *o = sd.obj;
                    uint32_t words[4];
                    std::memcpy(words, a, sizeof(words));
                    uint32_t *const outWords = outBuf[s];
                    for (unsigned i = 0; k.args[i]; ++i)
                        if (k.args[i] == 'o') words[i] = P(outWords);
                    if (k.ret == 'R') // the type record {name, id, count}
                        words[0] = P(outWords), outWords[0] = 0x11111111, outWords[1] = 0x22222222,
                        outWords[2] = 0x33333333;
                    void *self = o + kFaces[k.face];
                    switch (k.ret) {
                    case 'f': out.push_back(FloatBits(FhCallSlot<float>(self, k.slot, n, words))); break;
                    case 'b': out.push_back(FhCallSlot<uint32_t>(self, k.slot, n, words) & 0xff); break;
                    case 'd': out.push_back(FhCallSlot<uint32_t>(self, k.slot, n, words)); break;
                    case 'p': out.push_back(Norm(FhCallSlot<uint32_t>(self, k.slot, n, words))); break;
                    case 'R': {
                        out.push_back(Norm(FhCallSlot<uint32_t>(self, k.slot, 1, words)));
                        const auto *str = reinterpret_cast<const uint8_t *>(uintptr_t(outWords[0]));
                        out.push_back(outWords[1]);
                        out.push_back(outWords[2]);
                        out.push_back(vtpair::IsTable(vtpair::WordAt(str), 0xd9b470));
                        out.push_back(Hash(reinterpret_cast<const std::string *>(str + 4)->c_str()));
                        uint32_t refs;
                        std::memcpy(&refs, str + 0x1c, 4);
                        out.push_back(refs);
                        // released through its own vtable (refs 1 to 0 frees both blocks)
                        gArmed = false;
                        reinterpret_cast<uint32_t(__thiscall *)(const void *)>(
                            (*reinterpret_cast<void *const *const *>(str))[2])(str);
                        outWords[0] = 0;
                        break;
                    }
                    case 'D':
                        FhCallSlot<uint32_t>(self, k.slot, n, words);
                        AfterDestruct(ctx, o, out);
                        gHCtor(o, 1); // built again (the image's tables) for the side's record and destructor
                        break;
                    default: FhCallSlot<uint32_t>(self, k.slot, n, words); break;
                    }
                    if (outs) out.push_back(NormOut(outWords[0]));
                    if (s == 1 && !destroys) function_hair_tables::MapTables(o);
                });
        ++ctx.cases;
        ++hits[c];
        char what[48];
        std::snprintf(what, sizeof(what), "Slots: face %u slot %u", k.face, k.slot);
        Same(ctx, r[0], r[1], what, uint32_t(t));
    }
    for (unsigned c = 0; c < kFhCount; ++c)
        if (hits[c] < 40) ctx.Fail("Slots: face %u slot %u ran %u times", FhCaseAt(c).face, FhCaseAt(c).slot, hits[c]);
}
