// Differential tests for cChannelFunction (src/sg/cChannelFunction.{h,cpp}, lane 261118a, row AN-2d). Fixture:
// tests/anim_channels_fixture.h (operator new and the deletes recorded).
//
// The object is gBuf (or a malloc'd block for the deleting destructor), seeded with garbage. Its vbptr (+4) is the
// image's vbtable for the most-derived constructor, else a test vbtable: for the lifetime tests with words inside the
// buffer (the class's vtables land there), for the face bodies with word 1 at the unknown fake (kUnk) and word 2 at the
// function face fake (kFace), so what the bodies hand out logs as those fakes. The owner (+0x10) is a fake answering
// slot 21 (Init's registration), 62 (the face's index: -1 or an index) and 22 (removal). The link (+0x18) is gLink,
// whose +0x14 is null or the link face fake (a vbptr to its unknown fake, fwfx::VirtualBaseFace): Detach drops it
// through the image's 0xa26750 on both sides, which calls the face's slot 6 and Releases it through its unknown.
//
// Since lane 261123c the class is real C++: our side calls the hook rows' adapters (the face as `this`) and our
// compiler's constructor, and a dumped word that is one of our compiler's tables is recorded as the image's table of the
// same face (tests/anim_channels_function_tables.h). AnimChannels_Function_Slots runs the tests again with our side
// calling through our compiler's own tables, and checks the slots the image folds with other classes' bodies.
#include "anim_channels_fixture.h"
#include "anim_channels_function_tables.h"
#include "sg/cChannelFunction.h"

#include <utility>

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;
using chfnfx::MappedWords;
using chfnfx::Ours;

enum : unsigned { kOwner = 0, kLinkFace = 1, kLinkUnk = 2, kUnk = 3, kFace = 4 };

alignas(16) uint8_t gBuf[0x60];
alignas(16) uint8_t gLink[0x20];
constexpr uint32_t kBufTag = 0x0c000000, kObjTag = 0x0d000000, kLinkTag = 0x0b000000;
constexpr uint32_t kNoTime = 0x80000100;

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// ---- the owner and the link ----
struct Links {
    unsigned owner;     // 0 none, 1 index -1, 2 an index
    unsigned link;      // 0 none, 1 link with no face, 2 link with a face
    uint32_t index;
    uint32_t ownerRet;  // slot 21's (ignored) answer
};
Links DrawLinks(std::mt19937 &rng)
{
    Links l{};
    l.owner = rng() % 3;
    l.link = rng() % 3;
    l.index = rng() % 4 ? rng() % 16 : rng();
    if (l.index == 0xffffffffu) l.index = 0;
    l.ownerRet = rng();
    return l;
}
// The object the fakes below watch: each logs its owner, argument and link words as they stand when it is called, so the
// order of the body's stores and calls shows.
const uint8_t *gWatched = nullptr;
void LogWatched(uint32_t tag)
{
    svcfx::gEv.push_back(tag);
    for (uint32_t off : {0x10u, 0x14u, 0x18u}) { // (raw: the object, fakes and link sit at the same addresses on both sides)
        uint32_t w;
        std::memcpy(&w, gWatched + off, 4);
        svcfx::gEv.push_back(w);
    }
}
// The owner's slot 62 also logs the vtable word the face holds then (the destructor puts the class's back first; one of
// our tables logged as the image's).
uint32_t OwnerIndex(svcfx::Obj *self, uint32_t *args)
{
    svcfx::gEv.push_back(0x62f0);
    svcfx::gEv.push_back(chfnfx::MapWord(*reinterpret_cast<const uint32_t *>(uintptr_t(args[0]))));
    LogWatched(0x62f1);
    return self->value[0];
}
uint32_t OwnerRegister(svcfx::Obj *self, uint32_t *)
{
    LogWatched(0x21f0);
    return self->value[1];
}
uint32_t LinkSlot6(svcfx::Obj *self, uint32_t *)
{
    LogWatched(0x06f0);
    return self->value[0];
}
// The fakes (after StartSide), and the owner / link words of the object at `obj`.
void SetupLinks(std::mt19937 &fill, uint8_t *obj, const Links &l)
{
    svcfx::AddRange(gLink, sizeof(gLink), kLinkTag);
    FillBuffer(fill, gLink, sizeof(gLink));
    gWatched = obj;
    F(kOwner).Set(21, "p", 0u, &OwnerRegister);
    F(kOwner).value[1] = l.ownerRet;
    F(kOwner).Set(62, "p", 0u, &OwnerIndex);
    F(kOwner).value[0] = l.owner == 1 ? 0xffffffffu : l.index;
    F(kOwner).Set(22, "d", fill());
    fwfx::VirtualBaseFace(kLinkFace, kLinkUnk);
    F(kLinkFace).Set(6, "p", 0u, &LinkSlot6);
    F(kLinkFace).value[0] = fill();
    PutP(gLink + 0x14, l.link == 2 ? &F(kLinkFace) : nullptr);
    PutP(obj + 0x10, l.owner ? &F(kOwner) : nullptr);
    PutP(obj + 0x18, l.link ? gLink : nullptr);
}
void Outcome(Blob &b, const uint8_t *obj, size_t bytes)
{
    MappedWords(b, obj, bytes);
    Words(b, gLink, sizeof(gLink));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    for (unsigned f : {kOwner, kLinkFace, kLinkUnk, kUnk, kFace}) b.push_back(uint32_t(F(f).refs));
}

// ---- the object's layouts ----
int32_t gVbt[3];
// Two distinct words inside the buffer (a face at +4 + word, its vtordisp at + word).
void TestLayout(std::mt19937 &rng)
{
    gVbt[0] = -4;
    gVbt[1] = int32_t((4 + rng() % 7) * 8);
    do gVbt[2] = int32_t((4 + rng() % 7) * 8);
    while (gVbt[2] == gVbt[1]);
}
void FakeLayout(uint8_t *obj)
{
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(&F(kUnk)) - P(obj + 4));
    gVbt[2] = int32_t(P(&F(kFace)) - P(obj + 4));
    PutP(obj + 4, gVbt);
}

void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9d8cf0),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cChannelFunction_Constructor))};
    Scope scope;
    static const char *const names[] = {"most-derived", "base"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flag = rng() % 2 ? 1 + rng() % 0x7fffffff : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill);
            if (!flag) PutP(gBuf + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf, flag); })));
            b.push_back(P(result) - P(gBuf));
            MappedWords(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(flag ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// Destruct on gBuf; the deleting destructor on a malloc'd block (recorded by the delete recorder, so freed by it). Both
// detach: every owner and link case. In the slots test our side is primary slot 0 of our compiler's table, which reads
// flag 2 as an array delete (the image's body only tests flag 1): it is called with flags 0 and 1 only.
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    void *const ours = deleting ? Ours(reinterpret_cast<void *>(&cChannelFunctionAdapters::DeletingDestructor), 0xe6237c, 0)
                                : reinterpret_cast<void *>(&cChannelFunctionAdapters::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0x9d8de0 : 0x9d8d90), reinterpret_cast<Fn>(ours)};
    Scope scope;
    static const char *const names[] = {"deleted", "kept", "no owner", "owner, no index", "owner, index", "no link",
                                        "link, no face", "link, face"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        uint32_t flags = deleting ? rng() % 3 ? rng() % 4 : rng() : 0;
        if (chfnfx::gOwnTables) flags &= 1;
        const Links links = DrawLinks(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            uint8_t *const obj = deleting ? static_cast<uint8_t *>(std::malloc(sizeof(gBuf))) : gBuf;
            svcfx::AddRange(obj, sizeof(gBuf), deleting ? kObjTag : kBufTag);
            FillBuffer(fill, obj, sizeof(gBuf));
            TestLayout(fill);
            PutP(obj + 4, gVbt);
            SetupLinks(fill, obj, links);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](obj, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(obj);
            })));
            b.push_back(P(result) - P(obj));
            Outcome(b, obj, sizeof(gBuf));
            const bool freed = deleting && gDeletes->Deleted(obj);
            EndSide(b);
            if (deleting && !freed) anfx::FreeBlock(obj);
        }
        paths.Hit(deleting && flags & 1 ? 0 : 1);
        if (!deleting) paths.Hit(0);
        paths.Hit(2 + links.owner);
        paths.Hit(5 + links.link);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], deleting ? "deleting" : "destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "deleting" : "destruct");
}

// ---- QueryInterface: the face at gBuf + 0x20 ----
// The out word as the AddRef sees it (the out pointer is written before the AddRef).
void *gQiOut;
uint32_t QiAddRef(svcfx::Obj *self, uint32_t *)
{
    svcfx::gEv.push_back(0x01f0);
    svcfx::gEv.push_back(svcfx::NormOut(P(gQiOut)));
    return uint32_t(++self->refs);
}
void TestQueryInterface(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0x9d8e80),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionAdapters::QueryInterface), 0xe62384, 0))};
    Scope scope;
    static const char *const names[] = {"no out", "unknown", "function", "other"};
    Paths<std::size(names)> paths{names};
    constexpr uint32_t kIids[] = {1, 0x4c1e66e9};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const bool noOut = rng() % 8 == 0;
        const unsigned pick = rng() % 3;
        uint32_t riid = pick < 2 ? kIids[pick] : rng() % 2 ? rng() : kIids[rng() % 2] ^ 1u << rng() % 32;
        if (pick == 2 && (riid == kIids[0] || riid == kIids[1])) riid = 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 11);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout(gBuf);
            // Our compiler's slot is a vtordisp thunk that reads the word before the face: in the slots test it is 0
            // (as the constructor leaves it) on both sides.
            if (chfnfx::gOwnTables) Put(gBuf + 0x1c, 0u);
            F(kUnk).Set(1, "", 0u, &QiAddRef);
            gQiOut = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x20, riid, noOut ? nullptr : &gQiOut); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(gQiOut)));
            Outcome(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : 1 + pick);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// ---- Init / Detach / Advance: the face at gBuf + 0x28 ----
void TestInit(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9d8e30),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionAdapters::Init), 0xe62394, 0))};
    Scope scope;
    static const char *const names[] = {"init"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t argument = rng();
        const Links links = DrawLinks(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 5);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout(gBuf);
            if (chfnfx::gOwnTables) Put(gBuf + 0x24, 0u); // the function face's vtordisp (QueryInterface's note)
            SetupLinks(fill, gBuf, links);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                result = fns[side](gBuf + 0x28, &F(kOwner), reinterpret_cast<void *>(uintptr_t(argument)));
            })));
            b.push_back(result & 0xff);
            Outcome(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "init", seed)) return;
    }
    paths.Check(ctx, "init");
}

void TestDetach(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9d8f30),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionAdapters::Detach), 0xe62394, 1))};
    Scope scope;
    static const char *const names[] = {"no owner", "owner, no index", "owner, index", "no link", "link, no face",
                                        "link, face"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const Links links = DrawLinks(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 7);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout(gBuf);
            if (chfnfx::gOwnTables) Put(gBuf + 0x24, 0u); // the function face's vtordisp (QueryInterface's note)
            SetupLinks(fill, gBuf, links);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x28); })));
            Outcome(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(links.owner);
        paths.Hit(3 + links.link);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "detach", seed)) return;
    }
    paths.Check(ctx, "detach");
}

void TestAdvance(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9d8fa0),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionAdapters::Advance), 0xe62394, 3))};
    Scope scope;
    static const char *const names[] = {"not started", "started", "wraps"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t time = pick == 0 ? kNoTime : pick == 1 ? 0x7fffff00u + rng() % 0x100 : pick == 2 ? kNoTime ^ 1u << rng() % 32 : rng();
        const int32_t delta = rng() % 3 ? int32_t(rng() % 2000) - 1000 : int32_t(rng());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 9);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Put(gBuf + 0xc, time);
            if (chfnfx::gOwnTables) Put(gBuf + 0x24, 0u); // the function face's vtordisp (QueryInterface's note)
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x28, delta); })));
            Words(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        const bool started = time != kNoTime;
        paths.Hit(started ? 1 : 0);
        if (started && int64_t(int32_t(time)) + delta != int64_t(int32_t(time + uint32_t(delta)))) paths.Hit(2);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "advance", seed)) return;
    }
    paths.Check(ctx, "advance");
}

} // namespace

DIFF_TEST(AnimChannels_Function_Construct, 0x9d8cf0) { TestConstruct(ctx); }
DIFF_TEST(AnimChannels_Function_Destruct, 0x9d8d90) { TestDestruct(ctx, false); }
DIFF_TEST(AnimChannels_Function_DeletingDestructor, 0x9d8de0) { TestDestruct(ctx, true); }
DIFF_TEST(AnimChannels_Function_QueryInterface, 0x9d8e80) { TestQueryInterface(ctx); }
DIFF_TEST(AnimChannels_Function_Init, 0x9d8e30) { TestInit(ctx); }
DIFF_TEST(AnimChannels_Function_Detach, 0x9d8f30) { TestDetach(ctx); }
DIFF_TEST(AnimChannels_Function_Advance, 0x9d8fa0) { TestAdvance(ctx); }

// Our side through our compiler's own tables: the deleting destructor (primary slot 0), QueryInterface (unknown slot 0),
// Init, Detach and Advance (function slots 0, 1, 3); then the slots whose image bodies are folded with other classes'
// and have no rows, the image's table slot against ours: AddRef and Release (unknown slots 1, 2), Update (function slot
// 2, the time stored), the owner (4, 5), SetLink (6), the time (7), the argument (8) and the link (9).
DIFF_TEST(AnimChannels_Function_Slots, 0x9d8cf0)
{
    const chfnfx::OwnTables own;
    DiffTest_AnimChannels_Function_DeletingDestructor(ctx);
    DiffTest_AnimChannels_Function_QueryInterface(ctx);
    DiffTest_AnimChannels_Function_Init(ctx);
    DiffTest_AnimChannels_Function_Detach(ctx);
    DiffTest_AnimChannels_Function_Advance(ctx);
    chfnfx::TestFoldedRefCount(ctx, "add ref", gBuf, cChannelFunction::kSize, 0xe62384, 0x20, false);
    chfnfx::TestFoldedRefCount(ctx, "release", gBuf, cChannelFunction::kSize, 0xe62384, 0x20, true);
    static const struct {
        const char *what;
        unsigned slot, args;
        char ret;
    } kFolded[] = {{"update", 2, 1, 'v'}, {"owner", 4, 0, 'd'},    {"owner 2", 5, 0, 'd'}, {"set link", 6, 1, 'v'},
                   {"time", 7, 0, 'd'},   {"argument", 8, 0, 'd'}, {"link", 9, 0, 'd'}};
    for (const auto &f : kFolded)
        chfnfx::TestFoldedSlot(ctx, f.what, gBuf, cChannelFunction::kSize, 0xe62394, 0x28, f.slot, f.args, f.ret);
}
