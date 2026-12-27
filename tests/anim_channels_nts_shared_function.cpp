// Differential tests for nTSSG::cSharedChannelFunction (lane 261124t), the shared half of the clock-hand and
// turning-platform function channel: the lifetime (the constructor, destructor, deleting destructor, factory and the
// function face's id), the cISharedChannel face slots it overrides (QueryInterface, Read, GetTypeName, Write,
// IsConstant) and, at the end, every slot of its four tables through each side's own tables. src/sg/nTSSGChannelFunction.cpp.
// The shape is tests/anim_channels_function_hair.cpp's (the sibling class on the same base): the streams, the face fakes
// and the allocation patch are tests/cubic_keys_fixture.h's (ckfx); the side is the 0xa8-byte object built by the
// image's constructor over seeded garbage, given its own copies of the four vtables (primary 3 slots, the
// cISharedChannel face at +0x8c 29, the function face at +0x94 1, the nTSSG face at +0xa0 2). The face copy's slots 1,
// 7, 15, 16, 21, 22 and 28 (what cSharedChannel's bodies call) are ckfx's logging fakes, the primary's slot 2 too; each
// test puts the slot under test into the copies (the image's vtordisp thunk on side A, our adapter on B). Read and
// Write throw from each of their own stream calls in turn (cSharedChannel's own, 3..9, are left out as in the
// FunctionHair tests: its held object has no unwind in our base); Write and GetTypeName fail each allocation in turn.
// Our compiler's tables are mapped back to the image's (tests/anim_channels_nts_function_tables.h) wherever our
// constructor or destructors leave them.
#include "cubic_keys_fixture.h"
#include "vt_pairs.h"
#include "anim_channels_nts_function_tables.h"
#include "sg/nTSSGChannelFunction.h"

#include <windows.h>

using namespace ckfx;

namespace {

using Shared = nTSSG::cSharedChannelFunction;
using Adapters = nTSSG::cSharedChannelFunctionAdapters;
template <class F> void *AdapterAddr(F f) { return reinterpret_cast<void *>(f); }

constexpr uint32_t kCtorRva = 0x2bcdb0, kDtorRva = 0x2bceb0, kDeletingRva = 0x2bcf20, kCreateRva = 0x2bcfc0;
constexpr uint32_t kObjSize = Shared::kSize;
constexpr uint32_t kFace = 0x8c, kFace2 = 0x94, kKindFace = 0xa0;

void *gNPrimary[3], *gNFace[29], *gNFace2[1], *gNKind[2];
CtorFn gNCtor;
DtorFn gNDtor;

struct NShape {
    uint32_t seed = 0;
    uint32_t target = 0; // cSharedChannel's target word (+0x54)
    uint32_t kind = 0;   // +0x84
};
struct NSide {
    alignas(16) uint8_t obj[kObjSize];
    void *vt0[3], *vtf[29], *vt2[1], *vtk[2];
    uint8_t *Face() { return obj + kFace; }
};
NSide gN[2];

// The stream's slot 9 (the signed word each way), which ckfx's streams leave out.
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

void NInit(difftest::Context &ctx)
{
    Init(ctx);
    std::memcpy(gNPrimary, ctx.image.At(Shared::kVTable), sizeof(gNPrimary));
    std::memcpy(gNFace, ctx.image.At(Shared::kFaceVTable), sizeof(gNFace));
    std::memcpy(gNFace2, ctx.image.At(Shared::kFace2VTable), sizeof(gNFace2));
    std::memcpy(gNKind, ctx.image.At(Shared::kKindVTable), sizeof(gNKind));
    gNCtor = ctx.Original<CtorFn>(kCtorRva);
    gNDtor = ctx.Original<DtorFn>(kDtorRva);
    gS9.Clear();
}

void NFakes()
{
    Fakes();
    gInVt[9] = reinterpret_cast<void *>(&InWord9);
    gOutVt[9] = reinterpret_cast<void *>(&OutWord9);
    gS9.at = 0;
}

// The kinds the game uses (0..3) most of the time, else any word.
uint32_t RandomKind(std::mt19937 &rng) { return rng() % 3 == 0 ? rng() : rng() % 5; }

NShape RandomNShape(std::mt19937 &rng)
{
    NShape sh;
    sh.seed = rng();
    sh.kind = RandomKind(rng);
    return sh;
}

void NBuild(NSide &sd, const NShape &sh)
{
    std::mt19937 fill(sh.seed);
    for (uint8_t &b : sd.obj) b = uint8_t(fill());
    gNCtor(sd.obj, 1);
    std::memcpy(sd.vt0, gNPrimary, sizeof(sd.vt0));
    std::memcpy(sd.vtf, gNFace, sizeof(sd.vtf));
    std::memcpy(sd.vt2, gNFace2, sizeof(sd.vt2));
    std::memcpy(sd.vtk, gNKind, sizeof(sd.vtk));
    sd.vt0[2] = reinterpret_cast<void *>(&Primary2);
    sd.vtf[1] = reinterpret_cast<void *>(&V1);
    sd.vtf[7] = reinterpret_cast<void *>(&V7);
    sd.vtf[15] = reinterpret_cast<void *>(&V15);
    sd.vtf[16] = reinterpret_cast<void *>(&V16);
    sd.vtf[21] = reinterpret_cast<void *>(&V21);
    sd.vtf[22] = reinterpret_cast<void *>(&V22);
    sd.vtf[28] = reinterpret_cast<void *>(&V28);
    *reinterpret_cast<void **>(sd.obj) = sd.vt0;
    *reinterpret_cast<void **>(sd.obj + kFace) = sd.vtf;
    *reinterpret_cast<void **>(sd.obj + kFace2) = sd.vt2;
    *reinterpret_cast<void **>(sd.obj + kKindFace) = sd.vtk;
    std::memcpy(sd.obj + 0x84, &sh.kind, 4);
    *reinterpret_cast<uint32_t *>(sd.obj + 0x54) = sh.target;
    if (sh.target) ++F(sh.target == P(&F(kTarget)) ? kTargetUnknown : kOldUnknown).refs; // the reference it holds
}

// Runs one side (as ckfx::RunSide): builds it, `install` puts the slot under test into its copies, `call` pushes its
// results; then the log, the object's words but the vtables, the fakes' references, the allocations and frees.
template <class Prepare, class Install, class Call>
Blob NRunSide(int s, const NShape &sh, Prepare &&prepare, Install &&install, Call &&call)
{
    NSide &sd = gN[s];
    NFakes();
    prepare();
    Rewind();
    gS9.at = 0;
    NBuild(sd, sh);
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
            call(sd, out);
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
        if (off != kFace && off != kFace2 && off != kKindFace) b.push_back(w[off / 4]);
    b.push_back(w[0] == P(sd.vt0) && w[kFace / 4] == P(sd.vtf) && w[kFace2 / 4] == P(sd.vt2) &&
                w[kKindFace / 4] == P(sd.vtk));
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.push_back(uint32_t(blocks));
    b.push_back(uint32_t(bytes));
    b.push_back(uint32_t(frees));
    for (size_t i = 0; i < frees && i < 64; ++i) b.push_back(uint32_t(sizes[i]));
    gNDtor(sd.obj); // (it puts the image's vtables back first)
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
void BuildForDestruct(NSide &sd, const NShape &sh, const std::string (&texts)[3], uint8_t *at)
{
    Fakes();
    F(kOldUnknown).Set(2, "", 0u, &ReleaseLogged);
    F(kTargetUnknown).Set(2, "", 0u, &ReleaseLogged);
    NBuild(sd, sh);
    for (int k = 0; k < 3; ++k) StringOf(sd.obj + kStringOffsets[k])->assign(texts[k]);
    for (uint32_t off : {0x00u, 0x88u, 0x8cu, 0x90u, 0x94u, 0x9cu, 0xa0u})
        *reinterpret_cast<uint32_t *>(sd.obj + off) = 0x11111111u * (off / 4 % 15 + 1);
    if (at) std::memcpy(at, sd.obj, sizeof(sd.obj));
}
struct Labels {
    void *strings[3] = {};
    void *object = nullptr;
};
Labels LabelsOf(NSide &sd, void *object)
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
// The object after a destructor: every word but the strings (their buffers are freed); the tables as image offsets
// (ours and our base's recorded as the image's first, so a table at the wrong face still differs).
void AfterDestruct(difftest::Context &ctx, const uint8_t *obj, Blob &b)
{
    const auto *w = reinterpret_cast<const uint32_t *>(obj);
    const uint32_t base = P(ctx.image.At(0));
    for (uint32_t off = 0; off < kObjSize; off += 4) {
        bool skip = false;
        for (uint32_t s : kStringOffsets) skip |= off >= s && off < s + 0x20;
        if (skip) continue;
        const uint32_t v = nts_function_tables::VtWord(w[off / 4]);
        b.push_back(v >= base && v - base < 0x1000000 ? 0xa0000000u + (v - base) : v);
    }
}
NShape DestructShape(std::mt19937 &rng)
{
    NShape sh = RandomNShape(rng);
    const uint32_t r = rng() % 3;
    sh.target = r == 0 ? 0 : P(&F(r == 1 ? kOldTarget : kTarget));
    return sh;
}

} // namespace

DIFF_TEST(AnimChannels_NtsSharedFunction_Construct, 0x2bcdb0)
{
    NInit(ctx);
    std::mt19937 rng(0xc2bcdb0);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kCtorRva);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(
        const_cast<uint8_t *>(&nTSSG::AN_nTSSG_cSharedChannelFunction_Constructor));
    constexpr uint32_t kBuf = 0x100, kAt = 0x20;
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
        static const int32_t kTableCopy[4] = {-4, 0x88, 0x90, 0x9c};
        static const int32_t kOtherTable[4] = {-4, 0x84, 0x94, 0x98};
        const void *vb = flag ? ctx.image.At(Shared::kVbTable) : t % 6 == 0 ? kTableCopy : kOtherTable;
        *reinterpret_cast<const void **>(a + kAt + 4) = vb;
        *reinterpret_cast<const void **>(b + kAt + 4) = vb;
        void *ra = orig(a + kAt, flag);
        void *rb = ours(b + kAt, flag);
        ++ctx.cases;
        ++hits[flag == 0 ? (vb == kTableCopy ? 0 : 3) : flag & 1 ? 1 : 2];
        if (ra != a + kAt || rb != b + kAt) ctx.Fail("Construct: return value");
        // our compiler's tables as the image's (at the places our vbtable, or the one handed in, gives)
        nts_function_tables::MapSharedTables(b + kAt);
        if (const size_t first = vtpair::FirstDiffBytes(a, b, kBuf); first != kBuf) {
            ctx.Fail("Construct: flag %#x: buffers differ first at object +0x%x", flag, int(first) - int(kAt));
        }
    }
    static const char *const kNames[] = {"flag 0", "odd flag", "even flag", "flag 0, faces elsewhere"};
    CheckPaths(ctx, "Construct", kNames, hits);
}

DIFF_TEST(AnimChannels_NtsSharedFunction_Destruct, 0x2bceb0)
{
    NInit(ctx);
    shape::DeleteRecorder deletes;
    gDel = &deletes;
    std::mt19937 rng(0xc2bceb0);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(kDtorRva);
    auto ours = reinterpret_cast<void(__thiscall *)(void *)>(AdapterAddr(&Adapters::Destruct));
    static const char *const kNames[] = {"target", "no target", "long string"};
    unsigned hits[3] = {};
    for (int t = 0; t < 400; ++t) {
        const NShape sh = DestructShape(rng);
        std::string texts[3];
        for (int k = 0; k < 3; ++k) texts[k] = RandomText(rng, char('a' + k));
        Blob r[2];
        for (int s = 0; s < 2; ++s) {
            NSide &sd = gN[s];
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

DIFF_TEST(AnimChannels_NtsSharedFunction_DeletingDestructor, 0x2bcf20)
{
    NInit(ctx);
    shape::DeleteRecorder deletes;
    gDel = &deletes;
    std::mt19937 rng(0xc2bcf20);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kDeletingRva);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(AdapterAddr(&Adapters::DeletingDestructor));
    static const char *const kNames[] = {"kept", "freed"};
    unsigned hits[2] = {};
    for (int t = 0; t < 300; ++t) {
        const NShape sh = DestructShape(rng);
        std::string texts[3];
        for (int k = 0; k < 3; ++k) texts[k] = RandomText(rng, char('k' + k));
        const uint32_t flags = t % 4 == 0 ? 0 : t % 4 == 1 ? 1 : rng() % 2 ? rng() | 1 : rng() & ~1u;
        Blob r[2];
        for (int s = 0; s < 2; ++s) {
            NSide &sd = gN[s];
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

DIFF_TEST(AnimChannels_NtsSharedFunction_Create, 0x2bcfc0)
{
    NInit(ctx);
    NewPatch patch;
    auto orig = ctx.Original<void *(__cdecl *)()>(kCreateRva);
    auto ours = reinterpret_cast<void *(__cdecl *)()>(&Shared::Create);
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
                uint8_t *o = static_cast<uint8_t *>(face) - kFace;
                objs[s] = o;
                const auto *w = reinterpret_cast<const uint32_t *>(o);
                const uint32_t base = P(ctx.image.At(0));
                // every word the constructor sets: the tables (as image offsets), the kind and the vtordisps;
                // cSharedChannel's words but its strings' buffers (each side's own blocks)
                for (uint32_t off = 0; off < kObjSize; off += 4) {
                    bool skip = false;
                    for (uint32_t s2 : kStringOffsets) skip |= off >= s2 && off < s2 + 0x20;
                    if (skip) continue;
                    const uint32_t v = nts_function_tables::VtWord(w[off / 4]);
                    // (+0x80 is cSharedChannel's bool: the padding after it is never set)
                    r[s].push_back(off == 0x80                        ? v & 0xff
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

DIFF_TEST(AnimChannels_NtsSharedFunction_FunctionId, 0x2bcb80)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0x2bcb80);
    auto ours = reinterpret_cast<uint32_t(__thiscall *)(void *)>(AdapterAddr(&Adapters::FunctionId));
    uint32_t dummy[4] = {};
    for (int t = 0; t < 4; ++t) {
        ++ctx.cases;
        const uint32_t a = orig(dummy), b = ours(dummy);
        if (a != b) ctx.Fail("FunctionId: %#x, ours %#x", a, b);
    }
}

DIFF_TEST(AnimChannels_NtsSharedFunction_QueryInterface, 0x2bd0c0)
{
    NInit(ctx);
    std::mt19937 rng(0xc2bd0c0);
    static const uint32_t kIids[] = {0xac3504d7, 0xac1eb603, 1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0xac3504d6, 0};
    static const char *const kNames[] = {"no ppv", "the nTSSG face", "the function face", "cSharedChannel's iids",
                                         "unknown iid"};
    unsigned hits[5] = {};
    for (int t = 0; t < 900; ++t) {
        const NShape sh = RandomNShape(rng);
        const uint32_t iid = rng() % 4 == 0 ? rng() : kIids[rng() % 8];
        const bool none = rng() % 6 == 0;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = NRunSide(s, sh, [] {},
                            [](NSide &sd, int side) { sd.vtf[0] = side ? AdapterAddr(&Adapters::QueryInterface) : gNFace[0]; },
                            [&](NSide &sd, Blob &out) {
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
        else if (iid == 0xac3504d7) ++hits[1];
        else if (iid == 0xac1eb603) ++hits[2];
        else if (iid == 1 || iid == 0x5b0aaa74 || iid == 0xbb11a53e || iid == 0xfb01a840) ++hits[3];
        else ++hits[4];
    }
    CheckPaths(ctx, "QueryInterface", kNames, hits);
}

DIFF_TEST(AnimChannels_NtsSharedFunction_Read, 0x2bd150)
{
    NInit(ctx);
    std::mt19937 rng(0xc2bd150);
    static const char *const kNames[] = {"a name", "no name", "held", "throws at ours's record", "throws at the kind",
                                         "throws at the base's held read", "kind 0..3"};
    unsigned hits[7] = {};
    for (int t = 0; t < 1600; ++t) {
        const NShape sh = RandomNShape(rng);
        gK.name = rng() % 4 == 0 ? 0 : P(&F(kName));
        gK.typeId = rng() % 2 ? Shared::kTypeId : rng();
        const uint32_t rc = rng() % 5;
        gK.count = rc == 0 ? 0 : rc == 1 ? 1 : rc == 2 ? 2 + rng() % 4 : rc == 3 ? rng() | 0x80000000 : rng();
        gK.held = rng() % 3 == 0 ? 0 : P(&F(kHeld));
        gS10.Clear(), gS4.Clear(), gS11.Clear(), gS9.Clear();
        for (int i = 0; i < 4; ++i) gS10.Add(rng() % 3 == 0 ? rng() % 2 : rng()); // cSharedChannel's words
        const uint32_t kind = RandomKind(rng);
        gS9.Add(kind);
        // the stream call that throws: 1 (ours's record), 10 (the kind); 2, the base's held read, throws before either
        // holds anything
        gThrowAt = 0;
        const uint32_t pick = rng() % 6;
        if (pick == 0) gThrowAt = 1;
        else if (pick == 1) gThrowAt = 10;
        else if (pick == 2 && rng() % 3 == 0) gThrowAt = 2;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = NRunSide(s, sh, [] {},
                            [](NSide &sd, int side) { sd.vtf[3] = side ? AdapterAddr(&Adapters::Read) : gNFace[3]; },
                            [&](NSide &sd, Blob &out) {
                                const uint32_t ret =
                                    Slot<uint32_t(__thiscall *)(void *, void *)>(sd.Face(), 3)(sd.Face(), &gIn);
                                out.push_back(ret);
                            });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Read", uint32_t(t));
        ++hits[gK.name ? 0 : 1];
        if (gK.held) ++hits[2];
        if (r[0][0] == 1) {
            if (gThrowAt == 1) ++hits[3];
            if (gThrowAt == 10) ++hits[4];
            if (gThrowAt == 2) ++hits[5];
        }
        if (kind < 4 && !gThrowAt) ++hits[6];
    }
    gThrowAt = 0;
    CheckPaths(ctx, "Read", kNames, hits);
}

DIFF_TEST(AnimChannels_NtsSharedFunction_GetTypeName, 0x2bd210)
{
    NInit(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc2bd210);
    static const char *const kNames[] = {"made", "the string's block fails", "the text's block fails"};
    unsigned hits[3] = {};
    for (int t = 0; t < 300; ++t) {
        const NShape sh = RandomNShape(rng);
        gFailAt = int(t % 3);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = NRunSide(s, sh, [] {},
                            [](NSide &sd, int side) { sd.vtf[4] = side ? AdapterAddr(&Adapters::GetTypeName) : gNFace[4]; },
                            [&](NSide &sd, Blob &out) {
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

DIFF_TEST(AnimChannels_NtsSharedFunction_Write, 0x2bd2f0)
{
    NInit(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc2bd2f0);
    static const char *const kNames[] = {"no throw", "stream throws at ours's record", "stream throws in the base",
                                         "stream throws at the kind", "our type name's allocation fails",
                                         "the base's allocation fails"};
    unsigned hits[6] = {};
    for (int t = 0; t < 1600; ++t) {
        const NShape sh = RandomNShape(rng);
        gK.w16 = rng(), gK.w21 = rng(), gK.w22 = rng();
        gK.w28 = rng() % 2 ? rng() : rng() & ~0xffu;
        // the stream call that throws: 1 (ours's record), 3..9 (cSharedChannel's but its own record, 2, which our base
        // does not unwind), 10 the kind. The allocation that fails: 1, 2 ours's type name; 3, 4 cSharedChannel's.
        gThrowAt = gFailAt = 0;
        const uint32_t r4 = rng() % 4;
        if (r4 == 1 || r4 == 3) {
            const uint32_t which = rng() % 3;
            gThrowAt = which == 0 ? 1 : which == 1 ? 10 : int(3 + rng() % 7);
        } else if (r4 == 2) {
            gFailAt = int(1 + rng() % 4);
        }
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = NRunSide(s, sh, [] {},
                            [](NSide &sd, int side) { sd.vtf[5] = side ? AdapterAddr(&Adapters::Write) : gNFace[5]; },
                            [&](NSide &sd, Blob &out) {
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
        }
        if (r[0][0] == 2) ++hits[gFailAt <= 2 ? 4 : 5];
    }
    gThrowAt = gFailAt = 0;
    CheckPaths(ctx, "Write", kNames, hits);
}

DIFF_TEST(AnimChannels_NtsSharedFunction_IsConstant, 0x2bcf90)
{
    NInit(ctx);
    std::mt19937 rng(0xc2bcf90);
    for (int t = 0; t < 60; ++t) {
        const NShape sh = RandomNShape(rng);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = NRunSide(s, sh, [] {},
                            [](NSide &sd, int side) { sd.vtf[12] = side ? AdapterAddr(&Adapters::IsConstant) : gNFace[12]; },
                            [&](NSide &sd, Blob &out) {
                                const uint32_t ret = Slot<uint32_t(__thiscall *)(void *)>(sd.Face(), 12)(sd.Face());
                                out.push_back(ret & 0xff);
                            });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "IsConstant", uint32_t(t));
    }
}

// ---- The vtable route ----
// Every slot of the object's four vtables (primary 3, the cISharedChannel face 29, the function face 1, the nTSSG face
// 2), called through the tables the object carries: the image's (0xdb5258, 0xdb5268, 0xdb52e0, 0xdb52e8 and the
// vbtables 0xdb52f0 at +4, 0xdb5300 at +0x98, 0xdb5308 at +0xa4, as the image's constructor stores them) on the
// original side, ours (the compiler's: tests/anim_channels_nts_function_tables.h) on our side, `this` the face the slot
// belongs to. The bodies' calls through the object's own tables reach the real bodies on each side: a slot-order
// mistake, a dropped override, a wrong thunk or a body calling the wrong slot shows here. This covers the slots with no
// hook of their own (the bodies shared with other classes: face slots 13, 14, 17, 18, 26, 27, the nTSSG face's SetKind
// and Kind, cSharedChannel's folded ones). Primary slot 0 is the compiler's scalar deleting destructor (flags 0: the
// object stays in the buffer; the image's constructor builds it again after the record). The target, the owner and the
// streams are the fixture's fakes (tests/cubic_keys_fixture.h); the texts given to slots 9 and 10 fit the strings' own
// buffers (the side records the object's words raw).
namespace {

// A slot and its stack words, by kind:
//   q an iid, o an out word (0x5e5e5e5e), r the reader, W the writer, t the target, w a word, f a float, b a bool,
//   T a text, Z a string fake (the target of CopySwappedNameTo), 0 the flags 0.
// What it answers: v nothing, d a word, b a bool (al), p a pointer, f a float (st0), R the type record, D destroys.
struct NCase {
    uint8_t face, slot;
    const char *args;
    char ret;
};
// face 0 the primary (+0), 1 the cISharedChannel face (+0x8c), 2 the function face (+0x94), 3 the nTSSG face (+0xa0)
constexpr const char *kNChannelArgs[29] = {"qo", "",  "",   "r",   "",  "W", "", "tw", "w", "T",
                                           "T",  "w", "",   "",    "fffw", "",  "", "fwww", "fww", "",
                                           "Z",  "",  "",   "",    "",     "",  "", "",   ""};
// Slots 3 and 5 return nothing through the interface (the per-slot tests compare the image's eax through the
// adapters); slot 7's eax is not its answer; slots 13 and 14 leave eax as it was. Slots 17, 18 and 27 set al only.
constexpr char kNChannelRet[29] = {'b', 'd', 'd', 'v', 'R', 'v', 'd', 'v', 'v', 'd', 'p', 'v', 'b', 'v', 'v',
                                   'p', 'd', 'b', 'b', 'p', 'd', 'd', 'd', 'p', 'd', 'p', 'f', 'b', 'b'};
constexpr NCase kNOther[] = {
    {3, 0, "w", 'v'}, {3, 1, "", 'd'}, {2, 0, "", 'd'}, {0, 0, "0", 'D'}, {0, 1, "", 'p'}, {0, 2, "b", 'v'},
};
constexpr unsigned kNOtherCases = sizeof(kNOther) / sizeof(kNOther[0]);
constexpr unsigned kNCount = kNOtherCases + 29;

NCase NCaseAt(unsigned c)
{
    if (c < kNOtherCases) return kNOther[c];
    c -= kNOtherCases;
    return {1, uint8_t(c), kNChannelArgs[c], kNChannelRet[c]};
}

template <class R, size_t... I> R NCallWords(void *fn, void *self, const uint32_t *a, std::index_sequence<I...>)
{
    using Fn = R(__fastcall *)(void *, void *, decltype((void)I, uint32_t())...);
    return reinterpret_cast<Fn>(fn)(self, nullptr, a[I]...);
}
// Slot `slot` of `self`'s own vtable with `n` stack words (thiscall through __fastcall).
template <class R> R NCallSlot(void *self, unsigned slot, unsigned n, const uint32_t *a)
{
    void *const fn = (*static_cast<void *const *const *>(self))[slot];
    switch (n) {
    case 0: return NCallWords<R>(fn, self, a, std::make_index_sequence<0>());
    case 1: return NCallWords<R>(fn, self, a, std::make_index_sequence<1>());
    case 2: return NCallWords<R>(fn, self, a, std::make_index_sequence<2>());
    case 3: return NCallWords<R>(fn, self, a, std::make_index_sequence<3>());
    default: return NCallWords<R>(fn, self, a, std::make_index_sequence<4>());
    }
}

constexpr uint32_t kNOutTag = 0x00400000;

} // namespace

DIFF_TEST(AnimChannels_NtsSharedFunction_Slots, 0x2bcdb0)
{
    NInit(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc2bcdb1);
    static const uint32_t kIids[] = {0xac3504d7, 0xac1eb603, 1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0xac3504d6, 0};
    static const char *const kTexts[] = {"", "ArmL", "spine_twist_up", "l_hand_a"};
    const void *const tables[2][7] = {
        {ctx.image.At(0xdb5258), ctx.image.At(0xdb5268), ctx.image.At(0xdb52e0), ctx.image.At(0xdb52e8),
         ctx.image.At(0xdb52f0), ctx.image.At(0xdb5300), ctx.image.At(0xdb5308)},
        {&nts_function_tables::VTF_NtsShVt, &nts_function_tables::VTF_NtsShFaceVt,
         &nts_function_tables::VTF_NtsShFunctionVt, &nts_function_tables::VTF_NtsShKindVt,
         &nts_function_tables::VTF_NtsShVb, &nts_function_tables::VTF_NtsShFunctionVb,
         &nts_function_tables::VTF_NtsShKindVb}};
    static constexpr uint32_t kPlaces[7] = {0, kFace, kFace2, kKindFace, 4, 0x98, 0xa4};
    static constexpr uint32_t kFaces[4] = {0, kFace, kFace2, kKindFace};
    unsigned hits[kNCount] = {};
    for (int t = 0; t < 40 * int(kNCount); ++t) {
        const unsigned c = unsigned(t) % kNCount;
        const NCase k = NCaseAt(c);
        NShape sh = RandomNShape(rng);
        sh.target = P(&F(kTarget));
        // Read's stream (as the Read test's, no throws): the record, cSharedChannel's four words, the kind
        gK = Knobs{};
        gK.name = rng() % 4 == 0 ? 0 : P(&F(kName));
        gK.typeId = Shared::kTypeId;
        gK.count = rng() % 3;
        gK.held = rng() % 3 == 0 ? 0 : P(&F(kHeld));
        gK.w16 = rng(), gK.w21 = rng(), gK.w22 = rng(), gK.w28 = rng();
        gS10.Clear(), gS4.Clear(), gS11.Clear(), gS9.Clear();
        for (int i = 0; i < 4; ++i) gS10.Add(rng() % 3 == 0 ? rng() % 2 : rng());
        gS9.Add(RandomKind(rng));
        const uint32_t ownerInfo = rng();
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
            case 'w': w = rng() % 3 == 0 ? rng() % 4 : rng(); break;
            case 'f': w = FloatBits(float(int(rng() % 160) - 40) / 4.0f); break;
            case 'b': w = rng() % 2; break;
            case 'T': w = P(kTexts[rng() % 4]); break;
            case 'Z': w = P(&F(kName)); break;
            case '0': w = 0; break;
            default: std::abort(); // a test bug
            }
        }
        const bool destroys = k.ret == 'D';
        static uint32_t outBuf[2][4];
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = NRunSide(
                s, sh,
                [&] {
                    F(kHeld).Set(6, "", 0u, &RetV0);
                    F(kHeld).value[0] = ownerInfo;
                    F(kName).Set(16, "p", 0x1616u);
                },
                [&](NSide &sd, int side) {
                    uint8_t *o = sd.obj;
                    for (int i = 0; i < 7; ++i) *reinterpret_cast<const void **>(o + kPlaces[i]) = tables[side][i];
                    const uint32_t refs = 3, owner = P(&F(kHeld));
                    std::memcpy(o + 8, &refs, 4);
                    std::memcpy(o + 0x58, &owner, 4);
                    outBuf[side][0] = 0x5e5e5e5e;
                    AddRange(outBuf[side], sizeof(outBuf[side]), kNOutTag);
                },
                [&](NSide &sd, Blob &out) {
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
                    case 'f': out.push_back(FloatBits(NCallSlot<float>(self, k.slot, n, words))); break;
                    case 'b': out.push_back(NCallSlot<uint32_t>(self, k.slot, n, words) & 0xff); break;
                    case 'd': out.push_back(NCallSlot<uint32_t>(self, k.slot, n, words)); break;
                    case 'p': out.push_back(Norm(NCallSlot<uint32_t>(self, k.slot, n, words))); break;
                    case 'R': {
                        out.push_back(Norm(NCallSlot<uint32_t>(self, k.slot, 1, words)));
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
                        NCallSlot<uint32_t>(self, k.slot, n, words);
                        AfterDestruct(ctx, o, out);
                        gNCtor(o, 1); // built again (the image's tables) for the side's record and destructor
                        break;
                    default: NCallSlot<uint32_t>(self, k.slot, n, words); break;
                    }
                    if (outs) out.push_back(NormOut(outWords[0]));
                    if (s == 1 && !destroys) nts_function_tables::MapSharedTables(o);
                });
        ++ctx.cases;
        ++hits[c];
        char what[48];
        std::snprintf(what, sizeof(what), "Slots: face %u slot %u", k.face, k.slot);
        Same(ctx, r[0], r[1], what, uint32_t(t));
    }
    for (unsigned c = 0; c < kNCount; ++c)
        if (hits[c] < 40) ctx.Fail("Slots: face %u slot %u ran %u times", NCaseAt(c).face, NCaseAt(c).slot, hits[c]);
}
