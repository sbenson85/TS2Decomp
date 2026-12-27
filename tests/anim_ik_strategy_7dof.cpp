// Differential tests for cIKStrategy7DOF (src/sg/cIKStrategy7DOF.cpp, lane 261123f, row AN-IKSTRAT). Fixture:
// tests/anim_ik_strategy_fx.h (the IK animation, its joints and the skeleton owner's node as fakes).
//
// The object's constructor and destructors run on gBuf (or a malloc'd block for the deleting destructor) with a test
// vbtable (faces at random slots) or the image's; the face slots are called on gBuf's faces (the persist face +0x10, the
// strategy face +0x18), their vbptr at +4 pointed at fakes where they reach other faces. Our side calls the hook rows'
// adapters; IKStrategy7DOF_Slots runs the tests again through our compiler's own tables, with the folded AddRef, Release
// and Read against the image's table slots.
#include "anim_ik_strategy_fx.h"
#include "sg/cIKStrategy.h"
#include "vtable_faces.h"

#include <cstring>

#define IK7_TABLES(X)                                                                                                      \
    X(Ik7Vt, "??_7cIKStrategy7DOF@nGZSceneDBAnim@@6B@", 0xe639e4)                                                          \
    X(Ik7VtPersist, "??_7cIKStrategy7DOF@nGZSceneDBAnim@@6BcIGZPersistSerializable2@@@", 0xe639ec)                         \
    X(Ik7VtFace, "??_7cIKStrategy7DOF@nGZSceneDBAnim@@6BcIIKStrategy@1@@", 0xe63a08)                                       \
    X(Ik7Vbt, "??_8cIKStrategy7DOF@nGZSceneDBAnim@@7B@", 0xe63a14)                                                         \
    X(Ik7VbtFace, "??_8cIKStrategy7DOF@nGZSceneDBAnim@@7BcIIKStrategy@1@@", 0xe63a24)                                      \
    X(Ik7VbtType, "??_8cIKStrategy7DOF@nGZSceneDBAnim@@7BcIIKStrategy7DOF@1@@", 0xe63a2c)
VTFACES_TABLES(IK7_TABLES);

namespace {

using namespace nGZSceneDBAnim;
using namespace ikstratfx;

constexpr uint32_t kPersistTable = 0xe639ec, kFaceTable = 0xe63a08, kPrimaryTable = 0xe639e4;
alignas(16) uint8_t gBuf[0x60];
constexpr uint32_t kBufTag = 0x0c000000, kObjTag = 0x0d000000;
constexpr uint32_t evRecord = 0xe7, evText = 0xe8;

void MappedWords(Blob &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(VTFACES_MAP(IK7_TABLES, w, w));
    }
}

bool gOwnTables;
void *OwnSlot(uint32_t tableRva, unsigned slot)
{
    const void *table = nullptr;
    switch (tableRva) {
    case kPrimaryTable: table = &VTF_Ik7Vt; break;
    case kPersistTable: table = &VTF_Ik7VtPersist; break;
    case kFaceTable: table = &VTF_Ik7VtFace; break;
    }
    return static_cast<void *const *>(table)[slot];
}
void *Ours(void *adapter, uint32_t tableRva, unsigned slot) { return gOwnTables ? OwnSlot(tableRva, slot) : adapter; }

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// ---- the object's life: most-derived with the image's vbtables, as a base with a test vbtable ----
int32_t gVbt[4];
void TestLayout(std::mt19937 &rng)
{
    gVbt[0] = -4;
    for (int w = 1; w < 4; ++w) {
        bool again;
        do {
            gVbt[w] = int32_t((5 + rng() % 6) * 8);
            again = false;
            for (int v = 1; v < w; ++v) again |= gVbt[v] == gVbt[w];
        } while (again);
    }
}

void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e97e0), reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cIKStrategy7DOF_Constructor))};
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

void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    void *const ours = deleting ? Ours(reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::DeletingDestructor), kPrimaryTable, 0)
                                : reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0x9e98c0 : 0x9e9880), reinterpret_cast<Fn>(ours)};
    Scope scope;
    static const char *const names[] = {"deleted", "kept"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flags = deleting ? rng() % 3 ? rng() % 4 : rng() : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            uint8_t *const obj = deleting ? static_cast<uint8_t *>(std::malloc(sizeof(gBuf))) : gBuf;
            if (deleting) svcfx::AddRange(obj, sizeof(gBuf), kObjTag);
            FillBuffer(fill, obj, sizeof(gBuf));
            TestLayout(fill);
            PutP(obj + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](obj, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(obj);
            })));
            b.push_back(P(result) - P(obj));
            MappedWords(b, obj, sizeof(gBuf));
            const bool freed = deleting && gDeletes->Deleted(obj);
            EndSide(b);
            if (deleting && !freed) FreeBlock(obj);
        }
        paths.Hit(deleting && flags & 1 ? 0 : 1);
        if (!deleting) paths.Hit(0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], deleting ? "deleting" : "destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "deleting" : "destruct");
}

// Create: a new object (operator new; bad_alloc).
void TestCreate(difftest::Context &ctx)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9ea7f0), reinterpret_cast<Fn>(&cIKStrategy7DOF::Create)};
    Scope scope;
    static const char *const names[] = {"made", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const bool fail = rng() % 3 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            gFailAt = fail ? 1 : 0;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](); })));
            b.push_back(Norm(P(result)));
            for (unsigned i = 0; i < gBlockCount; ++i) MappedWords(b, gBlocks[i], cIKStrategy7DOF::kSize);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "create", seed)) return;
    }
    paths.Check(ctx, "create", 30);
}

void TestClassId(difftest::Context &ctx)
{
    using Fn = uint32_t(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9ea830), &cIKStrategy7DOF::ClassId};
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        if (fns[0]() != fns[1]()) return ctx.Fail("class id %08x ours %08x", fns[0](), fns[1]());
    }
}

// ---- QueryInterface: the persist face (+0x10), the vbptr's words at the unknown (fake 0), the strategy (1) and the
// 7DOF part (2) ----
void FakeLayout()
{
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(&F(0)) - P(gBuf + 4));
    gVbt[2] = int32_t(P(&F(1)) - P(gBuf + 4));
    gVbt[3] = int32_t(P(&F(2)) - P(gBuf + 4));
    PutP(gBuf + 4, gVbt);
}
void TestQueryInterface(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0x9ea840),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::QueryInterface), kPersistTable, 0))};
    Scope scope;
    static const char *const names[] = {"no out", "unknown", "serializable", "7dof", "strategy", "other"};
    Paths<std::size(names)> paths{names};
    constexpr uint32_t kIids[] = {1, 0x5b0aaa74, 0x48ee7a3c, 0xc8ee76bf};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const bool noOut = rng() % 8 == 0;
        const unsigned pick = rng() % 5;
        const uint32_t riid = pick < 4 ? kIids[pick] : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 11);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout();
            if (gOwnTables) Put(gBuf + 0xc, 0u); // the vtordisp our compiler's slot reads: 0, as the constructor writes it
            static void *out;
            out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x10, riid, noOut ? nullptr : &out); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(out)));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned f = 0; f < 3; ++f) b.push_back(uint32_t(F(f).refs));
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : 1 + pick);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface", 30);
}

// ---- the type record: GetTypeInfo's {name, word 4, version} (the name's text through its slots 6 and 7, then
// released), and Write's record to the writer (slot 28) ----
void NoteName(Blob &b, void *name)
{
    b.push_back(name != nullptr);
    if (!name) return;
    using DataFn = const char *(__thiscall *)(void *);
    using LenFn = uint32_t(__thiscall *)(void *);
    void **const vt = *static_cast<void ***>(name);
    const char *const data = reinterpret_cast<DataFn>(vt[6])(name);
    const uint32_t length = reinterpret_cast<LenFn>(vt[7])(name);
    b.push_back(length);
    for (uint32_t i = 0; i < length && data; ++i) b.push_back(uint8_t(data[i]));
}
uint32_t gWriteAnswer;
uint32_t WriteRecord(svcfx::Obj *, uint32_t *a)
{
    // As anim_channels_data.cpp's WriteRecord: the record's words, the name's first 0x20 bytes.
    const uint32_t *const record = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evRecord), Ev(Norm(record[0])), Ev(record[1]), Ev(record[2]);
    if (record[0]) Words(svcfx::gEv, reinterpret_cast<const void *>(uintptr_t(record[0])), 0x20);
    return gWriteAnswer;
}

void TestGetTypeInfo(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, cPersistTypeInfo *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9ea9e0),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::GetTypeInfo), kPersistTable, 4))};
    Scope scope;
    static const char *const names[] = {"built", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool fail = rng() % 3 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Put(gBuf + 0xc, 0u);
            gFailAt = fail ? 1 : 0;
            static cPersistTypeInfo out;
            std::memset(&out, 0x5e, sizeof(out));
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x10, &out); })));
            b.push_back(result == &out);
            const bool made = b[0] == 0;
            b.push_back(made ? out.mTypeId : 0), b.push_back(made ? out.mVersion : 0);
            if (made) {
                NoteName(b, out.mName);
                uint32_t left = 0;
                b.push_back(uint32_t(Ended([&] { left = out.mName ? out.mName->Release() : 0xdead; })));
                b.push_back(left);
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "type info", seed)) return;
    }
    paths.Check(ctx, "type info");
}

void TestWrite(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9eaaa0),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::Write), kPersistTable, 5))};
    Scope scope;
    static const char *const names[] = {"written", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool fail = rng() % 4 == 0;
        const uint32_t answer = rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 9);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Put(gBuf + 0xc, 0u);
            F(kSpare).Set(28, "x", 0u, &WriteRecord); // the record: logged by WriteRecord
            gWriteAnswer = answer;
            gFailAt = fail ? 1 : 0;
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x10, &F(kSpare)); })));
            // The Write slot's result: the name's Release's answer (Write is void to its callers; the image's eax).
            if (!gOwnTables) b.push_back(result);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "write", seed)) return;
    }
    paths.Check(ctx, "write", 30);
}

// ---- the strategy face (+0x18): SetupJoints, AlignEnd, Solve on the fixture's animation ----
void *Face()
{
    Put(gBuf + 0x14, 0u); // the vtordisp our compiler's slot reads
    return gBuf + 0x18;
}

void TestSetupJoints(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9ea8d0),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::SetupJoints), kFaceTable, 2))};
    Scope scope;
    static const char *const names[] = {"owner", "three", "longer", "none"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const World w = Draw(rng, false);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Apply(w);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](Face(), &F(kIk)); })));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(w.animOwner ? 0 : w.count == 3 ? 1 : w.count ? 2 : 3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "setup joints", seed)) return;
    }
    paths.Check(ctx, "setup joints", 30);
}

// Whether the chain from the animation reaches a transform node.
bool Reaches(const World &w) { return !w.noList && !w.noSkeleton && !w.noOwner && (w.qiAnswer & 0xff); }

void TestAlignEnd(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, const float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e98f0),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::AlignEnd), kFaceTable, 1))};
    Scope scope;
    static const char *const names[] = {"no list", "no skeleton", "no owner", "not a node", "no end joint", "null joint",
                                        "wrist3", "wrist", "parent", "no parent"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed);
        World w = Draw(rng, rng() % 4 == 0);
        if (w.solved < w.count && rng() % 10 == 0) w.nullJoint = w.solved;
        if (rng() % 2 && w.solved < w.count) w.kind[w.solved] = rng() % 2 ? kJointWrist3 : kJointForearmTwist;
        float rotation[4];
        for (float &r : rotation) r = rng() % 16 ? float(int32_t(rng() % 2001) - 1000) / 1000.0f : SomeFloat(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Apply(w);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](Face(), &F(kIk), rotation); })));
            b.push_back(result & 0xff);
            Outcome(b);
            EndSide(b);
        }
        if (w.noList) paths.Hit(0);
        else if (w.noSkeleton) paths.Hit(1);
        else if (w.noOwner) paths.Hit(2);
        else if (!Reaches(w)) paths.Hit(3);
        else if (w.solved >= w.count) paths.Hit(4);
        else if (w.nullJoint >= 0) paths.Hit(5);
        else {
            paths.Hit(w.kind[w.solved] == kJointWrist3 ? 6 : 7);
            paths.Hit(w.parent[w.jointNode[w.solved]] >= 0 ? 8 : 9);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "align end", seed)) return;
    }
    paths.Check(ctx, "align end", 30);
}

void TestSolve(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, const float *, const float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e9cb0),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::Solve), kFaceTable, 0))};
    Scope scope;
    static const char *const names[] = {"no owner", "few joints", "no elbow", "solved", "in line", "shoulder3",
                                        "shoulder", "root parent", "no root parent"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed);
        const bool clean = rng() % 3 == 0;
        const World w = Draw(rng, clean);
        float target[3], pole[3];
        TargetPole(rng, clean, target, pole);
        uint32_t results[2] = {};
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Apply(w);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { results[side] = fns[side](Face(), &F(kIk), target, pole) & 0xff; })));
            b.push_back(results[side]);
            Outcome(b);
            EndSide(b);
        }
        bool elbow = false;
        for (int32_t i = 1; i < w.count; ++i) elbow |= w.kind[i] == kJointElbow;
        if (!Reaches(w)) paths.Hit(0);
        else if (w.count < 3) paths.Hit(1);
        else if (!elbow) paths.Hit(2);
        else {
            paths.Hit(results[0] ? 3 : 4);
            if (results[0]) paths.Hit(w.kind[0] == kJointShoulder3 ? 5 : 6);
            paths.Hit(w.parent[w.root] >= 0 ? 7 : 8);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "solve", seed)) return;
    }
    paths.Check(ctx, "solve", 30);
}

// ---- the folded slots, through the persist face's table: the image's slot against our compiler's ----
// AddRef: the count at face - 8 (the vtordisp at face - 4 is 0 on both sides).
void TestAddRef(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(ctx.Original<void *const *>(kPersistTable)[1]), reinterpret_cast<Fn>(OwnSlot(kPersistTable, 1))};
    Scope scope;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t count = rng() % 4 == 0 ? 0xffffffffu : rng() % 2 ? rng() % 6 : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Put(gBuf + 0xc, 0u);
            Put(gBuf + 8, count);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x10); })));
            b.push_back(result);
            Words(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "add ref", seed)) return;
    }
}

// Release: the object is the fake kSpare (its count at +8 is the fake's refs; value[0] the vtordisp, 0; the face at
// +0x10; slot 0 the deleting destructor, logged).
void TestRelease(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(ctx.Original<void *const *>(kPersistTable)[2]), reinterpret_cast<Fn>(OwnSlot(kPersistTable, 2))};
    Scope scope;
    static const char *const names[] = {"left", "deleted"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t count = rng() % 3 == 0 ? 1 : rng() % 2 ? 2 + rng() % 5 : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            svcfx::Obj &obj = F(kSpare);
            obj.Set(0, "d", 0x77u);
            obj.refs = int32_t(count);
            obj.value[0] = 0;
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](reinterpret_cast<uint8_t *>(&obj) + 0x10); })));
            b.push_back(result);
            b.push_back(uint32_t(obj.refs)), b.push_back(obj.value[0]);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(count == 1 ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "release", seed)) return;
    }
    paths.Check(ctx, "release", 30);
}

// Read: the reader's ReadTypeInfo (slot 26) fills the record (a name fake, counted, or none); the name is released.
uint32_t gReadName, gReadAnswer;
uint32_t ReadInfo(svcfx::Obj *, uint32_t *a)
{
    uint32_t *const info = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    info[0] = gReadName, info[1] = 0x48ee7a41, info[2] = 1;
    return gReadAnswer;
}
void TestRead(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(ctx.Original<void *const *>(kPersistTable)[3]), reinterpret_cast<Fn>(OwnSlot(kPersistTable, 3))};
    Scope scope;
    static const char *const names[] = {"name", "no name"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const bool name = rng() % 3 != 0;
        const uint32_t answer = rng() % 2 ? rng() : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 1);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Put(gBuf + 0xc, 0u);
            F(kSpare).Set(26, "x", 0u, &ReadInfo); // the record out: filled by ReadInfo
            gReadName = name ? P(&F(kOwner)) : 0;
            gReadAnswer = answer;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x10, &F(kSpare)); })));
            Words(b, gBuf, sizeof(gBuf));
            b.push_back(uint32_t(F(kOwner).refs));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(name ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "read", seed)) return;
    }
    paths.Check(ctx, "read", 20);
}

} // namespace

// Status entries at thunk starts (verification.md row 27): Solve 0x9e9ca2, QueryInterface 0x9ea836 and SetupJoints
// 0x9ea8bd are one db function with the bodies tested below (0x9e9cb0, 0x9ea840, 0x9ea8d0); the separate 8-byte
// vtordisp thunks AlignEnd 0x9e98e0, GetTypeInfo 0x9ea9cc and Write 0x9eaa96 jump to the bodies tested below. None
// is hooked: our compiler makes its own vtordisp thunks, which IKStrategy7DOF_Slots calls through our own tables
// against these bodies.
DIFF_TEST(IKStrategy7DOF_Construct, 0x9e97e0) { TestConstruct(ctx); }
DIFF_TEST(IKStrategy7DOF_Destruct, 0x9e9880) { TestDestruct(ctx, false); }
DIFF_TEST(IKStrategy7DOF_DeletingDestructor, 0x9e98c0) { TestDestruct(ctx, true); }
DIFF_TEST(IKStrategy7DOF_Create, 0x9ea7f0) { TestCreate(ctx); }
DIFF_TEST(IKStrategy7DOF_ClassId, 0x9ea830) { TestClassId(ctx); }
DIFF_TEST(IKStrategy7DOF_QueryInterface, 0x9ea840) { TestQueryInterface(ctx); }
DIFF_TEST(IKStrategy7DOF_GetTypeInfo, 0x9ea9e0) { TestGetTypeInfo(ctx); }
DIFF_TEST(IKStrategy7DOF_Write, 0x9eaaa0) { TestWrite(ctx); }
DIFF_TEST(IKStrategy7DOF_SetupJoints, 0x9ea8d0) { TestSetupJoints(ctx); }
DIFF_TEST(IKStrategy7DOF_AlignEnd, 0x9e98f0) { TestAlignEnd(ctx); }
DIFF_TEST(IKStrategy7DOF_Solve, 0x9e9cb0) { TestSolve(ctx); }

// Our side through our compiler's own tables: the strategy face's three slots, the persist face's QueryInterface,
// GetTypeInfo and Write, the deleting destructor (primary slot 0); and the persist face's AddRef, Release and Read
// against the image's own table slots (bodies the image folds with other classes' and has no row for).
DIFF_TEST(IKStrategy7DOF_Slots, 0x9e97e0)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_IKStrategy7DOF_DeletingDestructor(ctx);
    DiffTest_IKStrategy7DOF_QueryInterface(ctx);
    DiffTest_IKStrategy7DOF_GetTypeInfo(ctx);
    DiffTest_IKStrategy7DOF_Write(ctx);
    DiffTest_IKStrategy7DOF_SetupJoints(ctx);
    DiffTest_IKStrategy7DOF_AlignEnd(ctx);
    DiffTest_IKStrategy7DOF_Solve(ctx);
    TestAddRef(ctx);
    TestRelease(ctx);
    TestRead(ctx);
}
