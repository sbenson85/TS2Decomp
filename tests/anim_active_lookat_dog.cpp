// Differential tests for cActiveAnimLookAtDog (src/sg/cActiveAnimLookAtDog.cpp, lane 261124h). Fixture:
// tests/anim_active_lookat_fx.h (its dog section: the dog's tables, DogStands, DogLayout). Our side calls the hook rows'
// adapters; ActiveAnimLookAtDog_Slots runs the tests again through our compiler's own tables (every own slot: the
// deleting destructor, slots 20-23, the unknown's QueryInterface, the look-at face's SetState).
#include "anim_active_lookat_fx.h"

#include <cstring>

namespace {

using namespace lookfx;
using nGZSceneDBAnim::cActiveAnimLookAtDog;
using nGZSceneDBAnim::cActiveAnimLookAtDogAdapters;
using Dog = cActiveAnimLookAtDogAdapters;

// ---- the object's life ----
// The constructor 0xa06110: most-derived (the vbptrs and the virtual bases' tables, then the rest) or as a base (the
// dog's vbtable layout from DogLayout); cActiveAnimLookAt's constructor a stand-in (logged with its flag).
void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa06110),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimLookAtDog_Constructor))};
    Scope scope;
    DogStands stands;
    static const char *const names[] = {"most-derived", "base", "base, moved bases"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flag = rng() % 2 ? 1 + rng() % 0x7fffffff : 0;
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        bool moved = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            StartSide();
            BuildFakes(s);
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            DogLayout(fill, gVbt);
            moved = gVbt[1] != 0x110;
            if (!flag) PutP(gBuf + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf, flag); })));
            b.push_back(P(result) - P(gBuf));
            DogWords(b, gBuf, sizeof(gBuf));
            for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(flag ? 0 : moved ? 2 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "dog construct", seed)) return;
    }
    paths.Check(ctx, "dog construct", 40);
}

// Create 0xa08c30: a new object (most-derived) as its cIGZUnknown, reached through the cIActiveAnimLookAtDog face; the
// allocator failing sometimes.
void TestCreate(difftest::Context &ctx)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa08c30), reinterpret_cast<Fn>(&cActiveAnimLookAtDog::Create)};
    Scope scope;
    DogStands stands;
    static const char *const names[] = {"made", "no memory"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 60; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        const bool fail = rng() % 4 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            BuildFakes(s);
            gFailAt = fail ? 1 : 0;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](); })));
            b.push_back(gBlockCount);
            if (gBlockCount && !fail) {
                b.push_back(P(result) - P(gBlocks[0]));
                DogWords(b, gBlocks[0], cActiveAnimLookAtDog::kSize);
            } else {
                b.push_back(P(result));
            }
            for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "dog create", seed)) return;
    }
    paths.Check(ctx, "dog create", 10);
}

// The destructor 0xa06300 (the dog's tables and vtordisps back, then cActiveAnimLookAt's destructor, a stand-in) and the
// deleting destructor 0xa06390 (then the flag's low bit frees 0x144 bytes).
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    void *const ours = deleting ? DogOurs(Code(&Dog::DeletingDestructor), kDogPrimaryTable, 0) : Code(&Dog::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0xa06390 : 0xa06300), reinterpret_cast<Fn>(ours)};
    Scope scope;
    DogStands stands;
    static const char *const names[] = {"deleted", "kept", "moved bases"};
    Paths<std::size(names)> paths{names};
    const char *const test = deleting ? "dog deleting" : "dog destruct";
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flags = deleting ? rng() % 3 ? rng() % 4 : rng() : 0;
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        bool moved = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            BuildFakes(s);
            uint8_t *const obj = deleting ? static_cast<uint8_t *>(std::malloc(sizeof(gBuf))) : gBuf;
            svcfx::AddRange(obj, sizeof(gBuf), deleting ? kObjTag : kBufTag);
            FillBuffer(fill, obj, sizeof(gBuf));
            DogLayout(fill, gVbt);
            moved = gVbt[1] != 0x110;
            PutP(obj + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](obj, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(obj);
            })));
            b.push_back(P(result) - P(obj));
            DogWords(b, obj, sizeof(gBuf));
            for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            const bool freed = deleting && gDeletes->Deleted(obj);
            b.push_back(freed);
            EndSide(b);
            if (deleting && !freed) FreeBlock(obj);
        }
        paths.Hit(deleting && flags & 1 ? 0 : 1);
        if (!deleting) paths.Hit(0);
        if (moved) paths.Hit(2);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, 30);
}

// ---- QueryInterface (the unknown, object + 0x114): the dog's iid answered, others cActiveAnimLookAt's (a stand-in) ----
void TestQueryInterface(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0xa08cd0),
                       reinterpret_cast<Fn>(DogOurs(Code(&Dog::QueryInterface), kDogUnknownTable, 0))};
    Scope scope;
    DogStands stands;
    static const char *const names[] = {"no out", "the dog iid", "another iid", "the base answers true",
                                        "no out, the dog iid"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        const bool noOut = rng() % 6 == 0;
        const unsigned pick = rng() % 4;
        const uint32_t riid = pick < 2 ? cActiveAnimLookAtDog::kIid
                              : pick == 2 ? (rng() % 2 ? cActiveAnimLookAt::kIid : cActiveAnimLookAtDog::kIid ^ 1)
                                          : rng();
        const bool dog = riid == cActiveAnimLookAtDog::kIid;
        const uint32_t answer = rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            gQueryAnswer = answer;
            static void *out;
            svcfx::AddRange(&out, sizeof(out), kOutTag);
            out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x114, riid, noOut ? nullptr : &out); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(out)));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : dog ? 1 : 2);
        if (noOut && dog) paths.Hit(4);
        if (!noOut && !dog && answer & 1) paths.Hit(3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "dog query interface", seed)) return;
    }
    paths.Check(ctx, "dog query interface", 25);
}

// ---- SetState (the look-at face, object + 0x138): the image's copy 0xa08d40 against ours (cActiveAnimLookAt's) ----
void TestSetState(difftest::Context &ctx)
{
    TestSetStateOf(ctx, 0xa08d40, DogOurs(Code(&Dog::SetState), kDogLookTable, 2), "dog set state");
}

// ---- the primary slots 20-23 (this the object): answers only ----
void TestPrimary(difftest::Context &ctx, unsigned slot)
{
    static constexpr uint32_t kRvas[] = {0xa08b70, 0xa08ba0, 0xa08cc0, 0x9ec1b0};
    static void *const kAdapters[] = {Code(&Dog::ChainRootJoint), Code(&Dog::ChainEndJoint), Code(&Dog::EndJointName),
                                      Code(&Dog::StrategyClassId)};
    static const char *const tests[] = {"dog chain root joint", "dog chain end joint", "dog end joint name",
                                        "dog strategy class id"};
    const unsigned k = slot - 20;
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(kRvas[k]), reinterpret_cast<Fn>(DogOurs(kAdapters[k], kDogPrimaryTable, slot))};
    Scope scope;
    DogStands stands;
    static const char *const names[] = {"head", "neck", "another"};
    Paths<std::size(names)> paths{names};
    const bool chain = k <= 1;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + slot * 1000);
        const Scene s = DrawScene(rng);
        const unsigned pick = rng() % 3;
        const uint32_t which = pick == 0 ? kHeadChain : pick == 1 ? kNeckChain
                                                     : rng() % 2 ? rng() : (rng() % 2 ? kHeadChain : kNeckChain) ^ (1u << (rng() % 32));
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                // EndJointName and StrategyClassId take no argument (the callee pops only what it takes)
                if (chain) result = fns[side](gBuf, which);
                else result = reinterpret_cast<uint32_t(__thiscall *)(void *)>(fns[side])(gBuf);
            })));
            if (k == 2) { // the name's characters (the string is each side's own)
                char name[8] = {};
                std::strncpy(name, reinterpret_cast<const char *>(uintptr_t(result)), sizeof(name) - 1);
                Words(b, name, sizeof(name));
            } else {
                b.push_back(result);
            }
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], tests[k], seed)) return;
    }
    if (chain) paths.Check(ctx, tests[k], 60);
}

// ---- the limits' frame helpers 0xa08bd0 (out of place) and 0xa08c00 (in place): plain cdecl on three floats ----
// Narrowing: ToLimitFrame's two buffers are distinct (its one caller, Advance, passes its own locals or members to a
// local); aliased, the image's store order would show.
using ToLimits = void(__cdecl *)(const float *, float *);
using FromLimits = void(__cdecl *)(float *);
// One of the two originals (the other null): the image's helper under test.
void TestLimitFrame(difftest::Context &ctx, ToLimits originalTo, FromLimits originalFrom)
{
    const bool from = originalFrom != nullptr;
    const ToLimits to[2] = {originalTo, &cActiveAnimLookAtDog::ToLimitFrame};
    const FromLimits back[2] = {originalFrom, &cActiveAnimLookAtDog::FromLimitFrame};
    static const uint32_t kOdd[] = {0x7fc00000, 0xffc00000, 0x7fc12345, 0x7f800000, 0xff800000, 0x80000000, 0, 0x00000001};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed + (from ? 9000 : 8000));
        uint32_t in[4], sentinel = rng();
        for (uint32_t &v : in) {
            const float f = float(int32_t(rng() % 20001) - 10000) * 0.000314f;
            std::memcpy(&v, &f, 4);
            if (rng() % 5 == 0) v = kOdd[rng() % std::size(kOdd)];
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            uint32_t a[4], out[4] = {sentinel, sentinel ^ 1, sentinel ^ 2, sentinel ^ 3};
            std::memcpy(a, in, sizeof a);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (from) back[side](reinterpret_cast<float *>(a));
                else to[side](reinterpret_cast<const float *>(a), reinterpret_cast<float *>(out));
            })));
            Words(b, a, sizeof a);
            Words(b, out, sizeof out);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], from ? "from limit frame" : "to limit frame", seed)) return;
    }
}

} // namespace

// The image's thunks in front of the unknown's QueryInterface (0xa08cc6) and the look-at face's SetState (0xa08d2a) are
// not hooked: the bodies are, and ActiveAnimLookAtDog_Slots calls our compiler's own thunks through our tables.
DIFF_TEST(ActiveAnimLookAtDog_Construct, 0xa06110) { TestConstruct(ctx); }
DIFF_TEST(ActiveAnimLookAtDog_Create, 0xa08c30) { TestCreate(ctx); }
DIFF_TEST(ActiveAnimLookAtDog_Destruct, 0xa06300) { TestDestruct(ctx, false); }
DIFF_TEST(ActiveAnimLookAtDog_DeletingDestructor, 0xa06390) { TestDestruct(ctx, true); }
DIFF_TEST(ActiveAnimLookAtDog_QueryInterface, 0xa08cd0) { TestQueryInterface(ctx); }
DIFF_TEST(ActiveAnimLookAtDog_SetState, 0xa08d40) { TestSetState(ctx); }
DIFF_TEST(ActiveAnimLookAtDog_ChainRootJoint, 0xa08b70) { TestPrimary(ctx, 20); }
DIFF_TEST(ActiveAnimLookAtDog_ChainEndJoint, 0xa08ba0) { TestPrimary(ctx, 21); }
DIFF_TEST(ActiveAnimLookAtDog_EndJointName, 0xa08cc0) { TestPrimary(ctx, 22); }
DIFF_TEST(ActiveAnimLookAtDog_StrategyClassId, 0x9ec1b0) { TestPrimary(ctx, 23); }
DIFF_TEST(ActiveAnimLookAtDog_ToLimitFrame, 0xa08bd0) { TestLimitFrame(ctx, ctx.Original<ToLimits>(0xa08bd0), nullptr); }
DIFF_TEST(ActiveAnimLookAtDog_FromLimitFrame, 0xa08c00) { TestLimitFrame(ctx, nullptr, ctx.Original<FromLimits>(0xa08c00)); }

// Our side through our compiler's own dog tables: every own slot (primary 0 the deleting destructor and 20-23, the
// unknown's 0, the look-at face's 2).
DIFF_TEST(ActiveAnimLookAtDog_Slots, 0xa06110)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_ActiveAnimLookAtDog_DeletingDestructor(ctx);
    DiffTest_ActiveAnimLookAtDog_QueryInterface(ctx);
    DiffTest_ActiveAnimLookAtDog_SetState(ctx);
    DiffTest_ActiveAnimLookAtDog_ChainRootJoint(ctx);
    DiffTest_ActiveAnimLookAtDog_ChainEndJoint(ctx);
    DiffTest_ActiveAnimLookAtDog_EndJointName(ctx);
    DiffTest_ActiveAnimLookAtDog_StrategyClassId(ctx);
}
