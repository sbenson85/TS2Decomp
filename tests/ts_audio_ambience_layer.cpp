// Differential tests for cTSAudioAmbienceLayer (src/audio/cTSAudioAmbienceLayer.h), the whole class in its standalone
// shape.
//
// AudioAmbienceLayer_Run: a layer the original's constructor 0x23b70c builds against one ours builds, each driven through
// its own three tables by the same random operations and destroyed by its last Release (0x23d140, the deleting destructor
// 0x23baf1, the destructor 0x23ba0a). The operations: Init 0x23c0c1 (Load 0x23c5ae of the default property set and the
// layer's own, LoadGlobalPrimitives 0x23c155, LoadPartitionPrimitives 0x23bb81, ParseSpatialMode 0x23dd36), Shutdown
// 0x23d830, OnSeconds, BeginPass 0x23bb13, VisitPartition 0x23e094, EndPass 0x23be6d (StartScore 0x23d959, StopScore
// 0x23dc3b, StartLoop 0x23da9f, StopLoop 0x23dcc0, SendScorePoints 0x23e271 / 0x23e19b, AverageLoopPosition 0x23e51e /
// 0x23e287, the flag tests 0x23c13f, 0x23c14a and 0x23e550), SetActive 0x23d447, Update 0x23ded1 (0x23d555, 0x23d4d9,
// 0x23d45d, 0x23d7d3, 0x23d699, 0x23d632, 0x23d5cb), HandleEvent 0x23bd8a (SetTargets 0x23d165) with the events the layer
// posted and made-up ones, and QueryInterface 0x23c565, AddRef and Release on every face (0x23c59e, 0x23c5a6, 0x1f4daf,
// 0x1f4db7, 0x23d155, 0x23d15d). AudioAmbienceLayer_Primitives: what a list with a primitive the system does not give does
// (ours only, see below).
//
// Every object the layer reaches is a fake (tests/ts_audio_ambience_fixture.h); the events are real cTSAudioEvents, logged
// by content when the sound manager receives them. Compared after every operation: the answer, every field (the
// never-written bytes too: both blocks start as 0xc5), the calls the fakes got in order, and every reference count.
//
// Narrowings:
// 0x23c5ae: the property reads are not logged (tests/ts_audio_ambience_fixture.h), and neither are the lookups of
// a primitive's id by name (the call through slot 7 at 0x23c2bd), which have no side effect either.
// 0x23c155: a global primitive the system does not give is left out: after 0x23c348 the original calls its Init through
// a null pointer.
// 0x23bd8a and 0x23d165: a loop's volume or start always comes with its position, as the layer's own events have it; the
// original reads its stack without one (0x23be03, 0x23d2d7).
// testselect: src/audio/cTSAudioAmbienceProperties.size.cpp, src/audio/cTSAudioAmbienceServices.size.cpp
#include "difftest.h"
#include "ts_audio_ambience_fixture.h"

#include "audio/cTSAudioAmbienceLayer.h"
#include "rz/StringKeyParser.h"

#include <algorithm>
#include <new>
#include <random>

namespace {

using namespace ambfx;
using nGZCompGeom::Vec3;
using svcfx::F;
using svcfx::Norm;
using svcfx::Obj;
using Layer = cTSAudioAmbienceLayer;

constexpr uint32_t kTag = 0x7d000000;
constexpr uint32_t kFrameworkCell = 0x10c9378, kFrameworkCache = 0x10f5194, kDefaultKeyCell = 0x10cc690;
constexpr uint32_t kTables[3] = {0xdacfd4, 0xdad004, 0xdad018};
constexpr uint32_t kTargets = 0x8c71676b, kLoopStarted = 0xac716b80, kLoopVolume = 0x6c71674d, kLoopPosition = 0x6c716750;

template <uint32_t Offset> const void *TableAt()
{
    const Layer sample{cGZPersistResourceKey{}};
    return reinterpret_cast<const void *>(uintptr_t(shape::Word(&sample, Offset)));
}
const vtpair::Entry kPairs[] = {
    {"cTSAudioAmbienceLayer", kTables[0], &TableAt<0>},
    {"cTSAudioAmbienceLayer+4", kTables[1], &TableAt<4>},
    {"cTSAudioAmbienceLayer+8", kTables[2], &TableAt<8>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the world ----
enum : unsigned { kService, kResources, kSystem, kManager, kSounds, kRenderer, kListener, kNotEvent, kPartition0 };
constexpr unsigned kGlobals = 4, kPartitionPrimitives = 3, kPartitions = 3;

struct World {
    bool hasResources, hasDefault, hasOwn;
    FakeProperties defaults, own;
    FakePersist persist;
    FakeGlobal globals[kGlobals];
    FakePartitionPrimitive partitionPrimitives[kPartitionPrimitives];
    uint32_t rolls; // the managers' answers, by the number of the call
    Vec3 listener, camera, forward;
};
std::unique_ptr<World> gWorld;
Layer *gLayer;
std::deque<cITSAudioEvent *> gQueue;

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

void DropQueue()
{
    for (cITSAudioEvent *event : gQueue) event->Release();
    gQueue.clear();
}

uint32_t GetSystemService(Obj *, uint32_t *a)
{
    if (a[0] != 0x056b906e || a[1] != 0x656b8efc || !gWorld->hasResources) return 0x100;
    ++F(kResources).refs;
    *At<void *>(a[2]) = &F(kResources);
    return 1;
}
void LogKey(uint32_t word)
{
    for (unsigned i = 0; i < 4; ++i) Ev(At<uint32_t>(word)[i]);
}
uint32_t GetResource(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    const auto &key = *At<cGZPersistResourceKey>(a[0]);
    const bool isDefault = key.instance == 0xdef;
    if (isDefault ? !gWorld->hasDefault : !gWorld->hasOwn) return 0x7700;
    FakeProperties &set = isDefault ? gWorld->defaults : gWorld->own;
    set.AddRef();
    *At<cIGZPropertySetString *>(a[2]) = &set;
    return 0x7701;
}
uint32_t Forget(Obj *, uint32_t *a) { return LogKey(a[0]), 1; }

uint32_t IdOf(const std::string &name)
{
    if (name.size() == 2 && name[0] == 'g') return 0x200 + uint32_t(name[1] - '0');
    if (name.size() == 2 && name[0] == 'p') return 0x300 + uint32_t(name[1] - '0');
    return name == "bad" ? 0x999 : 0;
}
uint32_t __fastcall GetPrimitiveId(Obj *, void *, const cRZString *name) { return IdOf(name->mString); }
uint32_t GetPrimitive(Obj *, uint32_t *a)
{
    for (FakeGlobal &primitive : gWorld->globals)
        if (primitive.GetId() == a[0]) return primitive.QueryInterface(a[1], At<void *>(a[2]));
    for (FakePartitionPrimitive &primitive : gWorld->partitionPrimitives)
        if (primitive.GetId() == a[0]) return primitive.QueryInterface(a[1], At<void *>(a[2]));
    return 0x100;
}
uint32_t Roll(Obj *, uint32_t *) { return 0x100 | ((gWorld->rolls = gWorld->rolls * 1103515245 + 12345) >> 16 & 7 ? 1 : 0); }
uint32_t Play(Obj *self, uint32_t *a) { return Ev(a[2] & 0xff), Roll(self, a); } // a bool: its byte
uint32_t GridPoints(Obj *, uint32_t *a)
{
    if (!a[3]) Ev(a[2] != 0);
    for (uint32_t i = 0; i < a[3]; ++i) LogPoint(At<Vec3>(a[2])[i]);
    return 0;
}
uint32_t PostEvent(Obj *, uint32_t *a)
{
    auto *const event = At<cITSAudioEvent>(a[0]);
    LogEvent(event);
    Ev(Norm(event->GetUserWord()));
    event->AddRef();
    gQueue.push_back(event);
    if (gQueue.size() > 5) gQueue.front()->Release(), gQueue.pop_front();
    return 0;
}
uint32_t LoopPosition(Obj *, uint32_t *a) { return LogPoint(*At<Vec3>(a[1])), 0; }
uint32_t GetPrimary(Obj *, uint32_t *a) { return *At<Vec3>(a[0]) = gWorld->listener, 1; }
uint32_t GetCamera(Obj *, uint32_t *a) { return *At<Vec3>(a[0]) = gWorld->camera, *At<Vec3>(a[1]) = gWorld->forward, 1; }
uint32_t NoInterface(Obj *, uint32_t *) { return 0x100; }

float Pick(std::mt19937 &rng, std::initializer_list<float> values) { return values.begin()[rng() % values.size()]; }
Vec3 RandomPoint(std::mt19937 &rng) { return {1.0f + rng() % 400 * 0.25f, 1.0f + rng() % 400 * 0.25f, 1.0f + rng() % 64 * 0.5f}; }

std::string Names(std::mt19937 &rng, std::initializer_list<const char *> names)
{
    std::string list;
    for (uint32_t i = 0, n = rng() % 5; i < n; ++i) list += std::string(i ? "," : "") + names.begin()[rng() % names.size()];
    return list;
}

void FillProperties(FakeProperties &set, std::mt19937 &rng)
{
    const auto maybe = [&](unsigned chance, const auto &add) { if (rng() % 8 < chance) add(); };
    maybe(6, [&] { set.Text("Name", "layer" + std::to_string(rng() % 100)); });
    for (const char *name : {"FreshnessVolumePrimitives", "LoopVolumePrimitives", "FreshnessLowPassFilter",
                             "FreshnessHighPassFilter", "LoopLowPassFilter", "LoopHighPassFilter"})
        maybe(4, [&] { set.Text(name, Names(rng, {"g0", "g1", "g2", "g3", "curveA", "curveB", "curveBad", "zz"})); });
    maybe(7, [&] { set.Text("EnabledPrimitiveIds", rng() % 4 ? "g0" : Names(rng, {"g0", "g1", "curveA", "zz"})); });
    maybe(1, [&] { set.Uint("EnabledPrimitiveIds", 5); });
    for (const char *name : {"ANDPartitionPrimitiveIds", "NOTPartitionPrimitiveIds"})
        maybe(4, [&] { set.Text(name, Names(rng, {"p0", "p1", "p2", "p0", "g0", "zz", "bad"})); });
    set.Text("curveA", "0,0,1,1");
    set.Text("curveB", "0,1,0.5,0.25,2,4");
    set.Float("curveBad", 1.0f);
    maybe(4, [&] { set.Uint("FreshnessGroupId", rng()); });
    for (const char *name : {"FreshnessScoreName", "AmbientLoopName"})
        maybe(5, [&] { set.Text(name, rng() % 5 ? "Sound" + std::to_string(rng() % 100) : ""); });
    for (const char *name : {"FreshnessSpatialMode", "LoopSpatialMode"})
        maybe(5, [&] {
            static const char *const kModes[] = {"3D", "Dynamic", "2d", "NONE", "foo", "", "3d"};
            set.Text(name, kModes[rng() % 7]);
        });
    for (const char *name : {"FreshnessMinDistance", "LoopMinDistance", "LoopMaxLagDistance", "FreshnessMasterVolume"})
        maybe(4, [&] { set.Float(name, Pick(rng, {0.0f, 0.5f, 3.0f, 20.0f, 1000.0f})); });
    maybe(4, [&] { set.Float("AverageWeightInfluence", Pick(rng, {0.0f, 1.0f, 1.5f, 3.0f, 1.0000001f})); });
    for (const char *name : {"FreshnessVolumeLerpSteps", "LoopPositionLerpSteps", "LoopVolumeLerpSteps"})
        maybe(4, [&] { set.Float(name, Pick(rng, {1.0f, 3.9f, 20.0f, 7.0f})); });
    for (const char *name : {"FreshnessVolumeLerpMinChange", "LoopPositionLerpMinChange", "LoopVolumeLerpMinChange"})
        maybe(4, [&] { set.Float(name, Pick(rng, {0.01f, 0.25f, 0.0f, 2.0f})); });
}

void BuildWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 7919 + 1);
    DropQueue();
    svcfx::ResetAll();
    gWorld = std::make_unique<World>();
    World &world = *gWorld;
    world.hasResources = rng() % 16 != 0;
    world.hasDefault = rng() % 16 != 0;
    world.hasOwn = rng() % 16 != 0;
    FillProperties(world.defaults, rng);
    FillProperties(world.own, rng);
    world.persist.mKey = {rng(), rng(), rng(), rng()};
    if (rng() % 4) world.own.mPersist = &world.persist;
    for (unsigned i = 0; i < kGlobals; ++i) {
        world.globals[i].mId = i;
        world.globals[i].mWorks = rng() % 6 != 0;
        world.globals[i].mValue = Pick(rng, {0.0f, 1.0f, 0.5f, 0.75f, 1.0f, 2.0f});
    }
    for (unsigned i = 0; i < kPartitionPrimitives; ++i) {
        FakePartitionPrimitive &primitive = world.partitionPrimitives[i];
        primitive.mId = i;
        primitive.mAlways = rng() % 4 == 0;
        for (uint32_t n = rng() % 3 ? rng() % 8 : 0; n > 0; --n) primitive.mPoints.push_back(RandomPoint(rng));
    }
    world.rolls = rng();
    world.listener = RandomPoint(rng);
    world.camera = {-float(rng() % 50), -float(rng() % 50), -1.0f};
    world.forward = rng() % 3 ? Vec3{0.6f, 0.0f, 0.8f} : Vec3{-0.6f, 0.0f, -0.8f}; // the points ahead, or behind

    F(kService).Set(5, "ddx", 0, &GetSystemService); // the out pointer
    F(kResources).Set(3, "xdx--", 0, &GetResource);  // the key is logged by content; the out pointer
    F(kResources).Set(10, "x", 0, &Forget);          // the key is logged by content
    F(kSystem).Set(7, "x", 0u);
    F(kSystem).table[7] = reinterpret_cast<void *>(&GetPrimitiveId);
    F(kSystem).Set(8, "ddx", 0, &GetPrimitive); // the out pointer
    Obj &manager = F(kManager);
    manager.Set(5, "ddd", 0, &Roll);
    manager.Set(8, "ddx", 0, &Play); // logs the flag's byte
    manager.Set(9, "dd", 0x900u);
    manager.Set(12, "ddd");
    manager.Set(13, "ddxd", 0, &GridPoints); // logs the points
    manager.Set(14, "dddd");
    manager.Set(15, "ddd");
    manager.Set(16, "ddd");
    Obj &sounds = F(kSounds);
    sounds.Set(17, "x", 0, &PostEvent); // logs the event
    sounds.Set(25, "ddpddd");
    sounds.Set(27, "pd");
    sounds.Set(34, "px", 0, &LoopPosition); // logs the position
    sounds.Set(36, "pdd");
    sounds.Set(45, "pdd");
    sounds.Set(46, "pd");
    sounds.Set(47, "pd");
    for (unsigned slot : {15u, 16u, 31u}) F(kRenderer).Set(slot, "p", 1);
    F(kRenderer).Set(30, "pd", 1);
    F(kListener).Set(6, "x", 0, &GetPrimary);  // the out pointer
    F(kListener).Set(11, "xx", 0, &GetCamera); // the out pointers
    F(kNotEvent).Set(0, "dx", 0, &NoInterface);
}

// ---- a run ----
void DumpText(Blob &b, const cRZString &text)
{
    b.push_back(uint32_t(text.mString.size()));
    for (char c : text.mString) b.push_back(uint8_t(c));
}
void DumpAggregate(Blob &b, const cTSAudioAmbiencePrimitiveAggregate &aggregate, bool ours)
{
    b.push_back(vtpair::IsTableOf(shape::Word(&aggregate, 0), ours ? vtpair::Side::Ours : vtpair::Side::Original,
                                  cTSAudioAmbiencePrimitiveAggregate::kVTable));
    for (uint32_t offset = 4; offset < 0x14; offset += 4) b.push_back(shape::Word(&aggregate, offset));
    b.push_back(uint32_t(aggregate.mPrimitives.size()));
    for (const auto &primitive : aggregate.mPrimitives) b.push_back(primitive->GetId());
}
Blob Dump(Layer *layer, Blob b, bool ours)
{
    for (unsigned face = 0; face < 3; ++face)
        b.push_back(vtpair::IsTableOf(shape::Word(layer, face * 4), ours ? vtpair::Side::Ours : vtpair::Side::Original, kTables[face]));
    for (uint32_t offset : {0x0cu, 0x30u, 0x34u, 0x38u, 0x3cu, 0x40u, 0x68u, 0x14cu, 0x170u, 0x174u}) b.push_back(shape::Word(layer, offset));
    for (const cRZString *text : {&layer->mName, &layer->mScoreName, &layer->mLoopName}) DumpText(b, *text);
    cIGZPropertySetString *const set = layer->mProperties.Get();
    b.push_back(!set ? 0 : set == &gWorld->defaults ? 1 : set == &gWorld->own ? 2 : 0xbad);
    for (const auto *primitives : {&layer->mRequired, &layer->mExcluded}) {
        b.push_back(uint32_t(primitives->size()));
        for (const auto &primitive : *primitives) b.push_back(primitive->GetId());
    }
    b.push_back(uint32_t(layer->mPoints.size()));
    for (const Vec3 &point : layer->mPoints)
        for (float f : {point.x, point.y, point.z}) b.push_back(Bits(f));
    for (const auto *aggregate : {&layer->mEnabled, &layer->mScoreVolume, &layer->mLoopVolume, &layer->mScoreLowPass,
                                  &layer->mScoreHighPass, &layer->mLoopLowPass, &layer->mLoopHighPass})
        DumpAggregate(b, *aggregate, ours);
    for (uint32_t offset = 0x198; offset < Layer::kSize; offset += 4)
        b.push_back(offset == 0x1a8 ? Norm(shape::Word(layer, offset)) : shape::Word(layer, offset));
    return b;
}
void DumpWorld(Blob &b)
{
    b.push_back(uint32_t(gWorld->defaults.mRefs)), b.push_back(uint32_t(gWorld->own.mRefs)), b.push_back(uint32_t(gWorld->persist.mRefs));
    for (const FakeGlobal &primitive : gWorld->globals) b.push_back(uint32_t(primitive.mRefs));
    for (const FakePartitionPrimitive &primitive : gWorld->partitionPrimitives) b.push_back(uint32_t(primitive.mRefs));
    for (unsigned i = 0; i <= kNotEvent; ++i) b.push_back(uint32_t(F(i).refs));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
}

cITSAudioEvent *MakeEvent(std::mt19937 &rng, const Layer *layer)
{
    static const uint32_t kIds[] = {kTargets, kTargets, kLoopStarted, 0x12345678};
    auto *const event = new cTSAudioEvent(kIds[rng() % 4]);
    event->AddRef();
    event->SetUserWord(rng() % 6 ? P(layer) : 0x77);
    for (uint32_t key : {0x6c716739u, 0x6c71673eu, 0x6c716745u, 0x6c716748u, 0x6c71674au, kLoopVolume})
        if (rng() % 2) event->SetFloat(key, Pick(rng, {0.0f, 0.3f, 1.0f, 0.75f, 5.0f}));
    const Vec3 position = RandomPoint(rng);
    event->SetVector3(kLoopPosition, &position.x);
    return event;
}

// The layer's faces, each through its own table.
cIGZUnknown *Face(Layer *layer, uint32_t which)
{
    switch (which % 3) {
    case 0: return static_cast<cITSAudioAmbienceLayer *>(layer);
    case 1: return static_cast<cIGZSndUpdateTarget *>(layer);
    default: return static_cast<cIGZSndEventHandler *>(layer);
    }
}

std::vector<Blob> Run(difftest::Context &ctx, bool ours, uint32_t seed)
{
    BuildWorld(seed);
    std::mt19937 rng(seed);
    const cGZPersistResourceKey key{0xebfee33f, 0x4c1940c5, rng(), rng()};
    void *const memory = ::operator new(Layer::kSize);
    std::memset(memory, 0xc5, Layer::kSize);
    svcfx::AddRange(memory, Layer::kSize, kTag);
    gHidden = memory;
    if (ours) new (memory) Layer(key);
    else ctx.Original<void *(__thiscall *)(void *, const cGZPersistResourceKey *)>(0x23b70c)(memory, &key);
    auto *const layer = static_cast<Layer *>(memory);
    std::vector<Blob> results;
    layer->AddRef();
    results.push_back(Dump(layer, {}, ours));

    const auto pass = [&](bool finish) {
        const Vec3 position = RandomPoint(rng);
        const AudioAmbienceState state{position, 1.0f, 2.0f, 3};
        layer->BeginPass(&state);
        for (uint32_t n = rng() % 4; n > 0; --n)
            layer->VisitPartition(reinterpret_cast<cITSAudioAmbienceScenePartition *>(&F(kPartition0 + rng() % kPartitions)));
        if (finish) layer->EndPass();
    };
    for (unsigned step = 0, steps = 6 + rng() % 30; step < steps; ++step) {
        Blob b;
        const uint32_t roll = step == 0 && rng() % 8 ? 0 : step == 1 && rng() % 8 ? 1 : 2 + rng() % 20, arg = rng();
        switch (roll) {
        case 0: b.push_back(static_cast<cITSAudioAmbienceLayer *>(layer)->Init()); break;
        case 1: layer->SetActive(true); break;
        case 2: layer->SetActive(arg % 3 != 0); break;
        case 3: b.push_back(layer->Shutdown()); break;
        case 4: layer->OnSeconds(arg); break;
        case 5: {
            void *out = At<void>(0x5e5e5e5e);
            static const uint32_t kIids[] = {1, cITSAudioAmbienceLayer::kIid, 0x0c1e612a, 0};
            cIGZUnknown *const face = Face(layer, arg);
            const bool ok = face->QueryInterface(kIids[arg / 3 % 4], &out);
            b.push_back(ok);
            b.push_back(svcfx::NormOut(P(out)));
            b.push_back(face->AddRef());
            if (ok) b.push_back(face->Release());
            b.push_back(Face(layer, arg / 16)->Release());
            break;
        }
        case 6:
        case 7: gWorld->globals[arg % kGlobals].mValue = Pick(rng, {0.0f, 1.0f, 0.5f, 1.0f, 1.0f, 2.0f}); break;
        case 8:
        case 9:
        case 10:
        case 11: pass(true); break;
        case 12: pass(false); break;
        case 13: {
            cITSAudioEvent *const event = MakeEvent(rng, layer);
            b.push_back(layer->HandleEvent(event));
            b.push_back(event->Release());
            break;
        }
        case 14: b.push_back(layer->HandleEvent(arg % 2 ? nullptr : reinterpret_cast<cIGZUnknown *>(&F(kNotEvent)))); break;
        case 15:
        case 16:
        case 17:
            if (!gQueue.empty()) {
                cITSAudioEvent *const event = gQueue.front();
                gQueue.pop_front();
                b.push_back(layer->HandleEvent(event));
                b.push_back(event->Release());
            }
            break;
        default: layer->Update(Pick(rng, {1.0f, 20.0f, 21.0f, 100.0f}) > 20.0f ? 20 + arg % 80 : arg % 20); break;
        }
        b = Dump(layer, std::move(b), ours);
        DumpWorld(b);
        results.push_back(std::move(b));
    }
    Blob last;
    last.push_back(Face(layer, rng())->Release());
    DropQueue();
    DumpWorld(last);
    results.push_back(std::move(last));
    gHidden = nullptr;
    return results;
}

struct Cells {
    svcfx::Globals globals;
    Cells()
    {
        globals.Set(kFrameworkCell, &F(kService));
        globals.Set(kFrameworkCache, &F(kService));
        globals.Set(0x10cc644, &F(kListener));
        globals.Set(0x10cc648, &F(kSounds));
        globals.Set(0x10cc64c, &F(kManager));
        globals.Set(0x10cc650, &F(kSystem));
        globals.Set(0x10f51b4, &F(kRenderer));
        globals.SetWord(kDefaultKeyCell, 0xdef);
        globals.SetWord(kDefaultKeyCell + 4, 0x1def);
    }
};

} // namespace

DIFF_TEST(AudioAmbienceLayer_Run, 0x23b70c)
{
    svcfx::AllocatorScope allocator;
    Heap heap;
    Cells cells;
    Events events(cells.globals);
    LogCapture log;
    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) {
            events.Reset();
            results[side] = Run(ctx, side == 1, seed);
        }
        for (size_t i = 0; i < results[0].size(); ++i)
            if (!svcfx::Same(ctx, results[0][i], results[1][i], "AudioAmbienceLayer_Run", seed)) return ctx.Fail("  at step %u", unsigned(i));
    }
    gWorld.reset();
}

DIFF_TEST(AudioAmbienceLayer_Primitives, 0x23c155)
{
    svcfx::AllocatorScope allocator;
    Heap heap;
    Cells cells;
    LogCapture log;
    BuildWorld(1);
    for (FakeGlobal &primitive : gWorld->globals) primitive.mWorks = true;
    {
        Layer layer{cGZPersistResourceKey{}};
        layer.mProperties = audioambience::PropertySetRef(&gWorld->own);
        const cRZString names("bad,g1,bad,curveA,g2,curveA");
        layer.LoadGlobalPrimitives(names, layer.mEnabled);
        const auto &primitives = layer.mEnabled.mPrimitives;
        if (primitives.size() != 2 || primitives[0].Get() != &gWorld->globals[1] || primitives[1]->GetId() != 0x202)
            ctx.Fail("%u primitives", unsigned(primitives.size()));
        // A line for each of the two that the system does not give, with its id.
        const Blob logged = svcfx::gEv;
        svcfx::gEv.clear();
        LogText("Failed in GetPrimitive() : Primitive Id 00000999 is either invalid, or not a global primitive.\n");
        const Blob line = svcfx::gEv;
        unsigned lines = 0;
        for (auto at = logged.begin(); (at = std::search(at, logged.end(), line.begin(), line.end())) != logged.end(); ++at) ++lines;
        if (lines != 2) ctx.Fail("%u lines about a primitive not given", lines);
        ++ctx.cases;
    }
    gWorld.reset();
}
