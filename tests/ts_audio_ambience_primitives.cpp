// Differential tests for the ambience's small classes: the primitives made of others and the scene node, each as a whole
// class through its own vtable (src/audio/cTSAudioAmbiencePrimitiveAggregate.h, cTSAudioAmbienceSceneNode.h), the name
// list (cTSAudioAmbienceNames.h) and the ambience manager's getter (cTSAudioAmbienceServices.h).
//
// AudioAmbienceAggregate_Run: the constructor 0x243a7f, Add 0x243add, Clear 0x243b66, Invalidate 0x243b6e, the slots
// Shutdown 0x243b73, Update 0x243b7e and GetValue 0x243bb4, the folded ones, and the last Release (the deleting destructor
// 0x243abe, the destructor 0x243ab0). AudioAmbienceTuning_Run: 0x243c31, SetSource 0x243cef, LoadCurve 0x243d13, the slots
// 0x243ce0, 0x243d1b, 0x243cd1, 0x243d3d and 0x243d4c, and 0x243cb2 / 0x243c67. AudioAmbienceSceneNode_Run: 0x23e579,
// 0x23e5c0, 0x23e5c4, 0x23e597 and 0x23e590. AudioAmbienceSplitNames 0x222468. AudioAmbienceManagerGetter 0x236608 and
// 0x23654f. Compared: every answer, the calls the held primitives get, the fields (the never-written bytes too) and the
// references held.
//
// 0x243d4c: a tuning primitive's GetValue is only asked with a source (0x243d4f reads it unchecked).
#include "difftest.h"
#include "ts_audio_ambience_fixture.h"

#include "audio/cTSAudioAmbienceNames.h"
#include "audio/cTSAudioAmbiencePrimitiveAggregate.h"
#include "audio/cTSAudioAmbienceSceneNode.h"
#include "audio/cTSAudioAmbienceServices.h"

#include <new>
#include <random>

namespace {

using namespace ambfx;
using Aggregate = cTSAudioAmbiencePrimitiveAggregate;
using Tuning = cTSAudioAmbienceGlobalTuningPrimitive;
using Node = cTSAudioAmbienceSceneNode;

template <class T, class... A> const void *TableOf(A... a)
{
    const T sample(a...);
    const void *table;
    std::memcpy(&table, &sample, sizeof(table));
    return table;
}
const void *AggregateTable() { return TableOf<Aggregate>(1.0f); }
const void *TuningTable() { return TableOf<Tuning>(); }
const void *NodeTable() { return TableOf<Node>(); }
const vtpair::Entry kPairs[] = {
    {"cTSAudioAmbiencePrimitiveAggregate", Aggregate::kVTable, &AggregateTable},
    {"cTSAudioAmbienceGlobalTuningPrimitive", Tuning::kVTable, &TuningTable},
    {"cTSAudioAmbienceSceneNode", Node::kVTable, &NodeTable},
};
REGISTER_VT_PAIRS(kPairs);

constexpr unsigned kPrimitives = 5;
FakeGlobal gPrimitives[kPrimitives];

void ResetPrimitives(std::mt19937 rng)
{
    static const float kValues[] = {0.0f, 1.0f, 0.5f, 2.0f, -0.25f, 0.1f, 1e30f};
    for (unsigned i = 0; i < kPrimitives; ++i) {
        gPrimitives[i].mId = i;
        gPrimitives[i].mRefs = 1000;
        gPrimitives[i].mValue = kValues[rng() % 7];
        gPrimitives[i].mWorks = rng() % 3 != 0;
    }
    svcfx::ResetAll();
}
uint32_t IndexOf(const cITSAudioAmbienceGlobalPrimitive *primitive)
{
    for (unsigned i = 0; i < kPrimitives; ++i)
        if (primitive == &gPrimitives[i]) return i;
    return primitive ? 0xbad : 0xff;
}
void Refs(Blob &b)
{
    for (const FakeGlobal &p : gPrimitives) b.push_back(uint32_t(p.mRefs));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
}
uint32_t Word(const void *object, uint32_t offset) { return shape::Word(object, offset); }

// QueryInterface through the vtable: the answer, and whether the object handed itself out.
void Query(Blob &b, cIGZUnknown *object, uint32_t iid)
{
    void *out = reinterpret_cast<void *>(0x5e5e5e5eu);
    const bool ok = object->QueryInterface(iid, &out);
    b.push_back(ok);
    b.push_back(out == object ? 1 : P(out));
    if (ok) b.push_back(object->Release());
}
constexpr uint32_t kIids[] = {1, cITSAudioAmbiencePrimitive::kIID, cITSAudioAmbienceGlobalPrimitive::kIID,
                              cITSAudioAmbiencePartitionPrimitive::kIID, 0};

void *Memory(size_t size, uint8_t fill)
{
    void *const memory = ::operator new(size);
    std::memset(memory, fill, size);
    return memory;
}

bool Compare(difftest::Context &ctx, const std::vector<Blob> (&results)[2], const char *what, uint32_t seed)
{
    for (size_t i = 0; i < results[0].size(); ++i) {
        if (!svcfx::Same(ctx, results[0][i], results[1][i], what, seed)) return ctx.Fail("  at step %u", unsigned(i)), false;
    }
    return true;
}

std::vector<Blob> RunAggregate(difftest::Context &ctx, bool ours, uint32_t seed)
{
    std::mt19937 rng(seed);
    ResetPrimitives(rng);
    const float empty = float(rng() % 4) * 0.5f;
    void *const memory = Memory(sizeof(Aggregate), 0xc5);
    if (ours) new (memory) Aggregate(empty);
    else ctx.Original<void *(__thiscall *)(void *, float)>(0x243a7f)(memory, empty);
    auto *const object = static_cast<Aggregate *>(memory);
    std::vector<Blob> results;
    const auto dump = [&](Blob b) {
        b.push_back(vtpair::IsTableOf(Word(object, 0), ours ? vtpair::Side::Ours : vtpair::Side::Original, Aggregate::kVTable));
        for (uint32_t offset = 4; offset < 0x14; offset += 4) b.push_back(Word(object, offset));
        b.push_back(uint32_t(object->mPrimitives.size()));
        b.push_back(uint32_t(object->mPrimitives.capacity()));
        for (const auto &p : object->mPrimitives) b.push_back(IndexOf(p.Get()));
        Refs(b);
        results.push_back(b);
    };
    object->AddRef();
    dump({});
    for (unsigned step = 0, steps = 4 + rng() % 24; step < steps; ++step) {
        Blob b;
        const uint32_t roll = rng(), arg = rng();
        switch (roll % 11) {
        case 0:
        case 1:
        case 2: {
            FakeGlobal *const primitive = &gPrimitives[arg % kPrimitives];
            b.push_back(ours ? object->Add(primitive) : ctx.Original<bool(__thiscall *)(void *, void *)>(0x243add)(object, primitive));
            break;
        }
        case 3:
            if (ours) object->Clear();
            else ctx.Original<void(__thiscall *)(void *)>(0x243b66)(object);
            break;
        case 4:
            if (ours) object->Invalidate();
            else ctx.Original<void(__thiscall *)(void *)>(0x243b6e)(object);
            break;
        case 5: object->Update(arg); break;
        case 6: b.push_back(object->Init()), b.push_back(object->GetId()); break;
        case 7: b.push_back(object->Shutdown()); break;
        case 8: Query(b, object, kIids[arg % 5]); break;
        default: b.push_back(Bits(object->GetValue())); break;
        }
        dump(b);
    }
    Blob last{object->Release()};
    Refs(last);
    results.push_back(last);
    return results;
}

std::vector<Blob> RunTuning(difftest::Context &ctx, bool ours, uint32_t seed)
{
    std::mt19937 rng(seed);
    ResetPrimitives(rng);
    static const char *const kCurves[] = {"0,0,1,1", "0,1,0.5,0.25,2,4", "1", "", "0,2", "-1,-3,3,0"};
    static_assert(offsetof(Tuning, mCurve) == 8);
    void *const memory = Memory(sizeof(Tuning), 0xc5);
    if (ours) new (memory) Tuning;
    else ctx.Original<void *(__thiscall *)(void *)>(0x243c31)(memory);
    auto *const object = static_cast<Tuning *>(memory);
    std::vector<Blob> results;
    const auto dump = [&](Blob b) {
        b.push_back(vtpair::IsTableOf(Word(object, 0), ours ? vtpair::Side::Ours : vtpair::Side::Original, Tuning::kVTable));
        b.push_back(object->mRefCount);
        b.push_back(uint32_t(object->mCurve.v.count));
        for (const auto &item : object->mCurve.v.items)
            for (float f : {item.key, item.value, item.origin, item.offset, item.slope}) b.push_back(Bits(f));
        b.push_back(IndexOf(object->mSource.Get()));
        Refs(b);
        results.push_back(b);
    };
    object->AddRef();
    dump({});
    for (unsigned step = 0, steps = 4 + rng() % 20; step < steps; ++step) {
        Blob b;
        const uint32_t roll = rng(), arg = rng();
        switch (roll % 10) {
        case 0:
        case 1: {
            FakeGlobal *const primitive = &gPrimitives[arg % kPrimitives];
            if (ours) object->SetSource(primitive);
            else ctx.Original<void(__thiscall *)(void *, void *)>(0x243cef)(object, primitive);
            break;
        }
        case 2: {
            const cRZString points(kCurves[arg % 6]);
            if (ours) object->LoadCurve(points);
            else ctx.Original<void(__thiscall *)(void *, const void *)>(0x243d13)(object, &points);
            break;
        }
        case 3: b.push_back(object->Init()); break;
        case 4: b.push_back(object->Shutdown()); break;
        case 5: b.push_back(object->GetId()); break;
        case 6: object->Update(arg); break;
        case 7: Query(b, object, kIids[arg % 5]); break;
        default:
            if (object->mSource && object->mCurve.v.count) b.push_back(Bits(object->GetValue()));
            break;
        }
        dump(b);
    }
    Blob last{object->Release()};
    Refs(last);
    results.push_back(last);
    return results;
}

std::vector<Blob> RunNode(difftest::Context &ctx, bool ours, uint32_t seed)
{
    std::mt19937 rng(seed);
    void *const memory = Memory(sizeof(Node), uint8_t(seed));
    if (ours) new (memory) Node;
    else ctx.Original<void *(__thiscall *)(void *)>(0x23e579)(memory);
    auto *const object = static_cast<Node *>(memory);
    Blob b;
    const auto dump = [&] {
        b.push_back(vtpair::IsTableOf(Word(object, 0), ours ? vtpair::Side::Ours : vtpair::Side::Original, Node::kVTable));
        for (uint32_t offset = 4; offset < sizeof(Node); offset += 4) b.push_back(Word(object, offset));
    };
    b.push_back(object->AddRef());
    dump();
    const nGZCompGeom::Vec3 position{float(rng() % 100), float(rng() % 100), float(rng() % 100)};
    object->SetPosition(&position);
    object->SetTypeId(rng());
    object->SetFlags(rng());
    object->mUnidentified10 = rng();
    dump();
    for (uint32_t word : {object->GetTypeId(), object->GetFlags(), object->GetUnidentified10(), P(object->GetPosition()) - P(object)})
        b.push_back(word);
    for (uint32_t iid : kIids) Query(b, object, iid);
    b.push_back(object->Release());
    return {b};
}

} // namespace

DIFF_TEST(AudioAmbienceAggregate_Run, 0x243a7f)
{
    svcfx::AllocatorScope allocator;
    Heap heap;
    for (uint32_t seed = 1; seed <= 1000; ++seed) {
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) results[side] = RunAggregate(ctx, side == 1, seed);
        if (!Compare(ctx, results, "AudioAmbienceAggregate_Run", seed)) return;
    }
}

DIFF_TEST(AudioAmbienceTuning_Run, 0x243c31)
{
    svcfx::AllocatorScope allocator;
    Heap heap;
    for (uint32_t seed = 1; seed <= 1000; ++seed) {
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) results[side] = RunTuning(ctx, side == 1, seed);
        if (!Compare(ctx, results, "AudioAmbienceTuning_Run", seed)) return;
    }
}

DIFF_TEST(AudioAmbienceSceneNode_Run, 0x23e579)
{
    svcfx::AllocatorScope allocator;
    Heap heap;
    for (uint32_t seed = 1; seed <= 50; ++seed) {
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) results[side] = RunNode(ctx, side == 1, seed);
        if (!Compare(ctx, results, "AudioAmbienceSceneNode_Run", seed)) return;
    }
}

DIFF_TEST(AudioAmbienceSplitNames, 0x222468)
{
    svcfx::AllocatorScope allocator;
    Heap heap;
    const auto original = ctx.Original<bool(__cdecl *)(std::vector<cRZString> *, const cRZString *)>(0x222468);
    std::mt19937 rng(0x222468);
    static const char kLetters[] = "ab ,,\tZ";
    for (uint32_t round = 0; round < 3000; ++round) {
        std::string text;
        for (uint32_t i = 0, n = rng() % 40; i < n; ++i) text += kLetters[rng() % (sizeof(kLetters) - 1)];
        const cRZString list(text.c_str());
        std::vector<cRZString> expected;
        const bool ok = original(&expected, &list);
        const std::vector<cRZString> names = audioambience::SplitNames(list);
        ++ctx.cases;
        bool same = ok && names.size() == expected.size() && list.mString == text.c_str();
        for (size_t i = 0; same && i < names.size(); ++i) same = names[i].mString == expected[i].mString;
        if (!same) return ctx.Fail("\"%s\": %u names, ours %u", text.c_str(), unsigned(expected.size()), unsigned(names.size()));
    }
}

namespace {

bool gHasService;
uint32_t GetSystemService(svcfx::Obj *, uint32_t *a)
{
    if (!gHasService) return 0x100;
    ++svcfx::F(1).refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2]))) = &svcfx::F(1);
    return 1;
}

} // namespace

DIFF_TEST(AudioAmbienceManagerGetter, 0x236608)
{
    svcfx::Globals globals;
    constexpr uint32_t kCell = 0x10cc64c, kFramework = 0x10c9378;
    globals.SetWord(kCell, 0);
    globals.SetWord(kFramework, 0);
    for (uint32_t world = 0; world < 8; ++world) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            svcfx::F(0).Set(5, "ddp", 0, &GetSystemService);
            gHasService = world & 1;
            *GameAddress<void *>(kFramework) = world & 2 ? &svcfx::F(0) : nullptr;
            *GameAddress<void *>(kCell) = world & 4 ? &svcfx::F(2) : nullptr;
            void *const answer = side ? GetCachedAudioAmbienceManager() : ctx.Original<void *(__cdecl *)()>(0x236608)();
            Blob &b = results[side];
            b.push_back(svcfx::Norm(P(answer)));
            b.push_back(svcfx::Norm(*GameAddress<uint32_t>(kCell)));
            ScopedRef held;
            held.mObject = &svcfx::F(3);
            ScopedRef *const holder =
                side ? AcquireAudioAmbienceManager(&held) : ctx.Original<ScopedRef *(__thiscall *)(ScopedRef *)>(0x23654f)(&held);
            b.push_back(holder == &held);
            b.push_back(svcfx::Norm(P(held.mObject)));
            held.mObject = nullptr;
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            svcfx::CaptureFakes(b, nullptr, 0);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "AudioAmbienceManagerGetter", world)) return;
    }
}
