// Differential tests for cActiveAnimLookAt (src/sg/cActiveAnimLookAt.cpp, lane 261123v, row AN-LOOKAT). Fixture:
// tests/anim_active_lookat_fx.h (the scene, the fakes and the stand-ins). Our side calls the hook rows' adapters;
// ActiveAnimLookAt_Slots runs the tests again through our compiler's own tables, and calls the slots the image folds
// with other classes' (the getters, UpdateOrder, the class id) and the ik face's thunks into cActiveAnimIK's bodies against
// the image's table slots.
#include "anim_active_lookat_fx.h"

#include <cstring>
#include <limits>

namespace {

using namespace lookfx;

// ---- the object's life ----
void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa01b50),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cActiveAnimLookAt_Constructor))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"most-derived", "base"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flag = rng() % 2 ? 1 + rng() % 0x7fffffff : 0;
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            StartSide();
            BuildFakes(s);
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill, gVbt);
            if (!flag) PutP(gBuf + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf, flag); })));
            b.push_back(P(result) - P(gBuf));
            MappedWords(b, gBuf, sizeof(gBuf));
            for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(flag ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// Create 0xa04dc0: a new object (most-derived) as its cIGZUnknown; the allocator failing sometimes.
void TestCreate(difftest::Context &ctx)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa04dc0), reinterpret_cast<Fn>(&cActiveAnimLookAt::Create)};
    Scope scope;
    Stands stands;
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
                MappedWords(b, gBlocks[0], cActiveAnimLookAt::kSize);
            } else {
                b.push_back(P(result));
            }
            for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "create", seed)) return;
    }
    paths.Check(ctx, "create", 10);
}

// The destructor's releases: each counted member's Release (the event channel's, the key's, the nodes', the target's
// unknown) may once store a reference into a member again (gStoreOff, an object of the member's kind), as a release that
// runs code can.
uint8_t *gObj;
uint32_t gStoreOff, gStoreWhat;
bool gStored;
uint32_t StoringRelease(svcfx::Obj *self, uint32_t *)
{
    --self->refs;
    if (gStoreOff && !gStored) {
        gStored = true;
        Put(gObj + gStoreOff, gStoreWhat);
    }
    return uint32_t(self->refs);
}

void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    void *const ours = deleting ? Ours(Code(&cActiveAnimLookAtAdapters::DeletingDestructor), kPrimaryTable, 0)
                                : Code(&cActiveAnimLookAtAdapters::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0xa02090 : 0xa01ed0), reinterpret_cast<Fn>(ours)};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"deleted", "kept", "stored again", "all members", "none"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flags = deleting ? rng() % 3 ? rng() % 4 : rng() : 0;
        Scene s = DrawScene(rng);
        const bool none = rng() % 8 == 0;
        if (none) s.count = 0, s.capacity = 0, s.target = -1, s.channel = s.key = s.nodeA = s.nodeB = false;
        uint32_t storeOff = 0;
        unsigned storeWhat = 0;
        if (rng() % 2) {
            static constexpr uint32_t kOffs[] = {0x98, 0x100, 0x104, 0x108, 0x10c};
            static constexpr unsigned kWhat[] = {kTarget, kChannel, kKey, kNodeA, kNodeB};
            const unsigned member = rng() % 5;
            storeOff = kOffs[member];
            storeWhat = kWhat[member] + (member == 0 ? rng() % kTargets : 0);
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            BuildFakes(s);
            static constexpr unsigned kCounted[] = {kChannel, kKey, kNodeA, kNodeB, kTargetUnk, kTargetUnk + 1};
            for (unsigned f : kCounted) F(f).Set(2, "", 0u, &StoringRelease);
            uint8_t *const obj = deleting ? static_cast<uint8_t *>(std::malloc(sizeof(gBuf))) : gBuf;
            svcfx::AddRange(obj, sizeof(gBuf), deleting ? kObjTag : kBufTag);
            FillBuffer(fill, obj, sizeof(gBuf));
            TestLayout(fill, gVbt);
            PutP(obj + 4, gVbt);
            LayMembers(s, obj);
            gObj = obj, gStoreOff = storeOff, gStoreWhat = storeOff ? P(&F(storeWhat)) : 0, gStored = false;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](obj, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(obj);
            })));
            b.push_back(P(result) - P(obj));
            MappedWords(b, obj, sizeof(gBuf));
            b.push_back(gStored);
            for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            const bool freed = deleting && gDeletes->Deleted(obj);
            EndSide(b);
            if (deleting && !freed) FreeBlock(obj);
            gObj = nullptr;
            if (side == 0 && gStored) paths.Hit(2);
        }
        paths.Hit(deleting && flags & 1 ? 0 : 1);
        if (!deleting) paths.Hit(0);
        if (none) paths.Hit(4);
        else if (s.count && s.target >= 0 && s.channel && s.key && s.nodeA && s.nodeB) paths.Hit(3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], deleting ? "deleting" : "destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "deleting" : "destruct", 20);
}

// ---- QueryInterface (the unknown, object + 0x114) ----
void TestQueryInterface(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0xa05ac0),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimLookAtAdapters::QueryInterface), kUnknownTable, 0))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"no out", "the look-at iid", "another iid", "the base answers true"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        const bool noOut = rng() % 6 == 0;
        const bool look = rng() % 2;
        const uint32_t riid = look ? cActiveAnimLookAt::kIid : rng() % 4 == 0 ? cActiveAnimIK::kIid : rng();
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
        paths.Hit(noOut ? 0 : look ? 1 : 2);
        if (!noOut && !look && answer & 1) paths.Hit(3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface", 30);
}

// ---- the cIActiveAnim face (object + 0x11c): AddTime, Update, IsActive ----
void TestAddTime(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa05dc0),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimLookAtAdapters::AddTime), kFaceTable, 1))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"look never", "look moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        const int32_t delta = rng() % 4 ? int32_t(rng() % 200) - 100 : int32_t(rng());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x11c, delta); })));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(s.lookTime == kNever ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "add time", seed)) return;
    }
    paths.Check(ctx, "add time", 30);
}

void TestFaceCall(difftest::Context &ctx, unsigned slot)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const bool update = slot == 10;
    const Fn fns[2] = {ctx.Original<Fn>(update ? 0xa050d0 : 0xa05a70),
                       reinterpret_cast<Fn>(Ours(update ? Code(&cActiveAnimLookAtAdapters::Update)
                                                        : Code(&cActiveAnimLookAtAdapters::IsActive),
                                                 kFaceTable, slot))};
    Scope scope;
    Stands stands;
    const char *const test = update ? "update" : "is active";
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed + slot * 1000);
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x11c); })));
            b.push_back(result); // Update: the primary slot 10's answer passed on (the image's tail jump)
            Outcome(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
}

// ---- the cIActiveAnimLookAt face (object + 0x138) ----
void TestAddRequest(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa020d0),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimLookAtAdapters::AddRequest), kLookTable, 0))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"room", "grown", "from empty", "null"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        const int ik = rng() % 6 == 0 ? -1 : int(rng() % kIKs);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x138, IKPtr(ik)); })));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(s.count < s.capacity ? 0 : 1);
        if (!s.capacity) paths.Hit(2);
        if (ik < 0) paths.Hit(3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "add ik", seed)) return;
    }
    paths.Check(ctx, "add ik", 30);
}

void TestRemoveRequestAt(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa05b40),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimLookAtAdapters::RemoveRequestAt), kLookTable, 1))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"the last", "inside"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        Scene s = DrawScene(rng);
        if (!s.count) s.count = 1 + rng() % 3, s.capacity = s.count + rng() % (5 - s.count);
        if (s.capacity > 4) s.capacity = 4;
        const uint32_t index = rng() % s.count; // an index in the list (what the callers pass)
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x138, index); })));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(index + 1 == s.count ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "remove ik at", seed)) return;
    }
    paths.Check(ctx, "remove ik at", 30);
}

// RequestAt (index in the list), FindRequest, RequestCount, Angles: answers only.
void TestLookGetter(difftest::Context &ctx, unsigned slot)
{
    static constexpr uint32_t kRvas[] = {0xa04af0, 0xa04e70, 0xa05a90, 0xa04b30};
    static void *const kAdapters[] = {Code(&cActiveAnimLookAtAdapters::RequestAt), Code(&cActiveAnimLookAtAdapters::FindRequest),
                                      Code(&cActiveAnimLookAtAdapters::RequestCount), Code(&cActiveAnimLookAtAdapters::Angles)};
    static const char *const tests[] = {"ik at", "find ik", "ik count", "angles"};
    const unsigned k = slot == 11 ? 3 : slot - 4;
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(kRvas[k]), reinterpret_cast<Fn>(Ours(kAdapters[k], kLookTable, slot))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"found", "not found"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed + slot * 1000);
        Scene s = DrawScene(rng);
        if (k == 0 && !s.count) s.count = 1 + rng() % 3, s.capacity = (std::max)(s.capacity, s.count);
        if (s.capacity > 4) s.capacity = 4;
        const int find = rng() % 5 == 0 ? -1 : int(rng() % kIKs);
        const uint32_t arg = k == 0 ? rng() % s.count : k == 1 ? P(IKPtr(find)) : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                // RequestCount and Angles take no argument (the callee pops only what it takes)
                if (k >= 2) result = reinterpret_cast<uint32_t(__thiscall *)(void *)>(fns[side])(gBuf + 0x138);
                else result = fns[side](gBuf + 0x138, arg);
            })));
            b.push_back(k == 3 ? result - P(gBuf) : result);
            Outcome(b);
            EndSide(b);
        }
        if (k == 1) {
            bool found = false;
            for (unsigned i = 0; i < s.count; ++i) found |= s.ik[i] == find;
            paths.Hit(found ? 0 : 1);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], tests[k], seed)) return;
    }
    if (k == 1) paths.Check(ctx, tests[k], 30);
}

// SetTarget: the target (never null: see the narrowing below), the angles as a rotation, the state, time and weight.
alignas(16) float gAngles[4];
void TestSetTarget(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *, const float *, int32_t, int32_t, float);
    const Fn fns[2] = {ctx.Original<Fn>(0xa04ec0),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimLookAtAdapters::SetTarget), kLookTable, 3))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"the same target", "another target", "from none", "a node", "no node",
                                        "looking", "not looking"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        // Narrowing (written down in the status entry): the target is never null. The image asks the target's face for
        // its node without a check (ORIGINAL-BUG in src: a null target crashes), and its callers pass the sim or object
        // to look at.
        const int target = int(rng() % kTargets);
        float angles[3];
        for (float &a : angles) a = rng() % 10 ? float(int32_t(rng() % 12001) - 6000) / 1000.0f : SomeFloat(rng);
        const int32_t state = rng() % 4 ? cActiveAnimLookAt::kIdleState + int32_t(rng() % 4) : int32_t(rng());
        const int32_t time = DrawTime(rng);
        const float weight = rng() % 4 ? float(rng() % 101) / 100.0f : SomeFloat(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            svcfx::AddRange(gAngles, sizeof(gAngles), kAnglesTag);
            std::memcpy(gAngles, angles, 12);
            gAngles[3] = 0.0f;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x138, TargetPtr(target), gAngles, state, time, weight); })));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(s.target == target ? 0 : s.target < 0 ? 2 : 1);
        paths.Hit(s.targetNode[target] ? 3 : 4);
        paths.Hit(state > cActiveAnimLookAt::kLookingState ? 5 : 6);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "set target", seed)) return;
    }
    paths.Check(ctx, "set target", 30);
}

// SetState 0xa05e00 (lane 261124b): the fixture's TestSetStateOf (shared with cActiveAnimLookAtDog's copy). Ours is
// called through our vtable's look-at slot 2, the compiler's vtordisp thunk standing for the image's 0xa05df0.
void TestSetState(difftest::Context &ctx)
{
    TestSetStateOf(ctx, 0xa05e00, Ours(Code(&cActiveAnimLookAtAdapters::SetState), kLookTable, 2), "set state");
}

// ---- the primary slots (this the object) ----
void TestPrimary(difftest::Context &ctx, unsigned slot)
{
    static constexpr uint32_t kRvas[] = {0xa05ce0, 0xa05c20, 0xa04aa0, 0xa04b80, 0xa05a60};
    static void *const kAdapters[] = {Code(&cActiveAnimLookAtAdapters::ResetLook), Code(&cActiveAnimLookAtAdapters::DetachNodes),
                                      Code(&cActiveAnimLookAtAdapters::ChainRootJoint),
                                      Code(&cActiveAnimLookAtAdapters::ChainEndJoint),
                                      Code(&cActiveAnimLookAtAdapters::EndJointName)};
    static const char *const tests[] = {"reset look", "detach nodes", "chain root joint", "chain end joint", "end joint name"};
    const unsigned k = slot - 18;
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(kRvas[k]), reinterpret_cast<Fn>(Ours(kAdapters[k], kPrimaryTable, slot))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"head", "neck", "another", "a parent", "no parent", "no node"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + slot * 1000);
        const Scene s = DrawScene(rng);
        const unsigned pick = rng() % 3;
        const uint32_t chain = pick == 0 ? kHeadChain : pick == 1 ? kNeckChain : rng() % 2 ? rng() : kHeadChain ^ 1;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                // ResetLook, DetachNodes and EndJointName take no argument (the callee pops only what it takes)
                if (k == 2 || k == 3) result = fns[side](gBuf, chain);
                else result = reinterpret_cast<uint32_t(__thiscall *)(void *)>(fns[side])(gBuf);
            })));
            if (k == 4) { // the name's characters (the string is each side's own)
                char name[8] = {};
                std::strncpy(name, reinterpret_cast<const char *>(uintptr_t(result)), sizeof(name) - 1);
                Words(b, name, sizeof(name));
            } else if (k >= 2) {
                b.push_back(result);
            }
            Outcome(b);
            EndSide(b);
        }
        if (k == 2 || k == 3) paths.Hit(pick);
        if (k <= 1) {
            for (bool node : {s.nodeA, s.nodeB}) paths.Hit(!node ? 5 : 3);
            if (s.nodeA) paths.Hit(s.parentA ? 3 : 4);
            if (s.nodeB) paths.Hit(s.parentB ? 3 : 4);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], tests[k], seed)) return;
    }
    if (k == 2 || k == 3) {
        for (unsigned i = 0; i < 3; ++i)
            if (paths.hits[i] < 30) ctx.Fail("%s: path %s hit %u times", tests[k], names[i], paths.hits[i]);
    }
    if (k <= 1) {
        for (unsigned i = 3; i < 6; ++i)
            if (paths.hits[i] < 30) ctx.Fail("%s: path %s hit %u times", tests[k], names[i], paths.hits[i]);
    }
}

// ---- the slots the image folds with other classes' or thunks into cActiveAnimIK's bodies (ActiveAnimLookAt_Slots):
// the image's table slot against ours, `this` the face, on the same object ----
uint8_t *FaceOf(uint32_t tableRva)
{
    switch (tableRva) {
    case kPrimaryTable: return gBuf;
    case kUnknownTable: return gBuf + 0x114;
    case kFaceTable: return gBuf + 0x11c;
    case kIkTable: return gBuf + 0x12c;
    case kLookTable: return gBuf + 0x138;
    }
    std::abort(); // a test bug
}
uint32_t CallTable(uint32_t tableRva, bool own, void *face, unsigned slot, unsigned args, const uint32_t *a)
{
    PutP(face, own ? OwnTable(tableRva) : GameAddress<void>(tableRva));
    return vtfaces::CallSlot(face, slot, args, a);
}
enum Answer : unsigned { kNone, kWord, kByte, kFloat };
// `arg`: -1 a drawn word; -2 null; else the word at gBuf + arg (Solve's / AlignEnd's cached time, so both answers are reached).
void TestFolded(difftest::Context &ctx, uint32_t tableRva, unsigned slot, unsigned args, Answer answer, const char *test,
                int arg = -1)
{
    Scope scope;
    Stands stands;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed + slot * 100 + tableRva);
        const Scene s = DrawScene(rng);
        const bool cached = rng() % 2;
        uint32_t a[1] = {rng() % 2 ? rng() % 8 : rng()};
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            if (arg >= 0 && cached) std::memcpy(a, gBuf + arg, 4);
            if (arg == -2) a[0] = 0;
            uint8_t *const face = FaceOf(tableRva);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (answer == kFloat) {
                    PutP(face, side ? OwnTable(tableRva) : GameAddress<void>(tableRva));
                    using Getter = float(__fastcall *)(void *, void *);
                    result = Bits((*reinterpret_cast<Getter *const *>(face))[slot](face, nullptr));
                } else {
                    result = CallTable(tableRva, side == 1, face, slot, args, a);
                }
            })));
            PutP(face, nullptr); // the table word itself: each side's own
            b.push_back(answer == kNone ? 0 : answer == kByte ? result & 0xff : result);
            Outcome(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
}

} // namespace

// The image's vtordisp thunks in front of the bodies (QueryInterface 0xa05aae, AddTime 0xa05dad, Update 0xa050ba,
// IsActive 0xa05a66, AddRequest 0xa020c1, RemoveRequestAt 0xa05b2e, SetTarget 0xa04eb1, RequestAt 0xa04ae3, FindRequest 0xa04e62, RequestCount
// 0xa05a87, Angles 0xa04b1c) and the ik face's thunks into cActiveAnimIK's bodies (0xa04b0e, 0xa04b00, 0xa05d4b,
// 0xa05d83, 0xa05d75, 0xa05d91, 0xa05d59, 0xa05cce, 0xa04e46, 0xa04a87, 0xa04b63, 0xa05de2, 0xa05d21, 0xa060ec, 0xa04e54,
// 0xa04b55, 0xa04b47) are not hooked: the bodies are, and our compiler makes its own thunks, which ActiveAnimLookAt_Slots
// calls through our tables against the image's.
DIFF_TEST(ActiveAnimLookAt_Construct, 0xa01b50) { TestConstruct(ctx); }
DIFF_TEST(ActiveAnimLookAt_Create, 0xa04dc0) { TestCreate(ctx); }
DIFF_TEST(ActiveAnimLookAt_Destruct, 0xa01ed0) { TestDestruct(ctx, false); }
DIFF_TEST(ActiveAnimLookAt_DeletingDestructor, 0xa02090) { TestDestruct(ctx, true); }
DIFF_TEST(ActiveAnimLookAt_QueryInterface, 0xa05ac0) { TestQueryInterface(ctx); }
DIFF_TEST(ActiveAnimLookAt_AddTime, 0xa05dc0) { TestAddTime(ctx); }
DIFF_TEST(ActiveAnimLookAt_Update, 0xa050d0) { TestFaceCall(ctx, 10); }
DIFF_TEST(ActiveAnimLookAt_IsActive, 0xa05a70) { TestFaceCall(ctx, 14); }
DIFF_TEST(ActiveAnimLookAt_AddRequest, 0xa020d0) { TestAddRequest(ctx); }
DIFF_TEST(ActiveAnimLookAt_RemoveRequestAt, 0xa05b40) { TestRemoveRequestAt(ctx); }
DIFF_TEST(ActiveAnimLookAt_SetTarget, 0xa04ec0) { TestSetTarget(ctx); }
DIFF_TEST(ActiveAnimLookAt_SetState, 0xa05e00) { TestSetState(ctx); }
DIFF_TEST(ActiveAnimLookAt_RequestAt, 0xa04af0) { TestLookGetter(ctx, 4); }
DIFF_TEST(ActiveAnimLookAt_FindRequest, 0xa04e70) { TestLookGetter(ctx, 5); }
DIFF_TEST(ActiveAnimLookAt_RequestCount, 0xa05a90) { TestLookGetter(ctx, 6); }
DIFF_TEST(ActiveAnimLookAt_Angles, 0xa04b30) { TestLookGetter(ctx, 11); }
DIFF_TEST(ActiveAnimLookAt_ResetLook, 0xa05ce0) { TestPrimary(ctx, 18); }
DIFF_TEST(ActiveAnimLookAt_DetachNodes, 0xa05c20) { TestPrimary(ctx, 19); }
DIFF_TEST(ActiveAnimLookAt_ChainRootJoint, 0xa04aa0) { TestPrimary(ctx, 20); }
DIFF_TEST(ActiveAnimLookAt_ChainEndJoint, 0xa04b80) { TestPrimary(ctx, 21); }
DIFF_TEST(ActiveAnimLookAt_EndJointName, 0xa05a60) { TestPrimary(ctx, 22); }

// Our side through our compiler's own tables: every test above but the constructor, Create and the plain destructor (the
// deleting destructor through primary slot 0); then, against the image's table slots: the ik face's slots (thunks into
// cActiveAnimIK's bodies: Solve and AlignEnd with the cached time or another, the setters with null, SetSolvedJoints,
// ResetTimes, the getters), the folded getters (look time, target, weight, state), the face's UpdateOrder and the class id.
DIFF_TEST(ActiveAnimLookAt_Slots, 0xa01b50)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_ActiveAnimLookAt_DeletingDestructor(ctx);
    DiffTest_ActiveAnimLookAt_QueryInterface(ctx);
    DiffTest_ActiveAnimLookAt_AddTime(ctx);
    DiffTest_ActiveAnimLookAt_Update(ctx);
    DiffTest_ActiveAnimLookAt_IsActive(ctx);
    DiffTest_ActiveAnimLookAt_AddRequest(ctx);
    DiffTest_ActiveAnimLookAt_RemoveRequestAt(ctx);
    DiffTest_ActiveAnimLookAt_SetTarget(ctx);
    DiffTest_ActiveAnimLookAt_SetState(ctx);
    DiffTest_ActiveAnimLookAt_RequestAt(ctx);
    DiffTest_ActiveAnimLookAt_FindRequest(ctx);
    DiffTest_ActiveAnimLookAt_RequestCount(ctx);
    DiffTest_ActiveAnimLookAt_Angles(ctx);
    DiffTest_ActiveAnimLookAt_ResetLook(ctx);
    DiffTest_ActiveAnimLookAt_DetachNodes(ctx);
    DiffTest_ActiveAnimLookAt_ChainRootJoint(ctx);
    DiffTest_ActiveAnimLookAt_ChainEndJoint(ctx);
    DiffTest_ActiveAnimLookAt_EndJointName(ctx);
    TestFolded(ctx, kIkTable, 0, 1, kByte, "ik solve", 0x7c);
    TestFolded(ctx, kIkTable, 1, 1, kByte, "ik align end", 0x80);
    static const char *const setters[] = {"ik set chain", "ik set position target", "ik set orientation target",
                                          "ik set pole target"};
    for (unsigned slot = 2; slot <= 5; ++slot) {
        TestFolded(ctx, kIkTable, slot, 1, kNone, setters[slot - 2], -2); // null (a channel would be cActiveAnimIK's test)
    }
    TestFolded(ctx, kIkTable, 6, 1, kNone, "ik set solved joints");
    TestFolded(ctx, kIkTable, 7, 0, kNone, "ik reset times");
    static const char *const getters[] = {"ik chain", "ik root joint", "ik end joint", "ik position target",
                                          "ik orientation target", "ik pole target", "ik solved joints", "ik solve time",
                                          "ik align time"};
    for (unsigned slot = 8; slot <= 16; ++slot) TestFolded(ctx, kIkTable, slot, 0, kWord, getters[slot - 8]);
    TestFolded(ctx, kLookTable, 7, 0, kWord, "look time");
    TestFolded(ctx, kLookTable, 8, 0, kWord, "target");
    TestFolded(ctx, kLookTable, 9, 0, kFloat, "weight");
    TestFolded(ctx, kLookTable, 10, 0, kWord, "state");
    TestFolded(ctx, kFaceTable, 17, 0, kWord, "slot 17");
    TestFolded(ctx, kPrimaryTable, 23, 0, kWord, "strategy class id");
}
