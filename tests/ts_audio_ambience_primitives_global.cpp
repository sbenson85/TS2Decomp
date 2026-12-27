// Differential tests for the ambience's global primitives (src/audio/cTSAudioAmbienceGlobalPrimitives.h), each as a whole class
// made by its own factory: the original's through the game's tables, ours through ours.
//
// AudioAmbienceGlobalPrimitives_Life: the 32 factories (0x2351e1..0x235a47; the outdoors one's constructor 0x234cb5), the slots
// all of them share, the last Release and the deleting destructors (0x234d47..0x2351bc). AudioAmbienceGlobalPrimitiveBase_Destroy:
// the base's own deleting destructor 0x2439fb. AudioAmbienceGlobalPrimitives_Value: slot 7 of each but the outdoors one
// (0x235dd0..0x2364a8) over a faked game: its mode, clock, weather, light and camera. AudioAmbienceGlobalPrimitiveOutside_Run:
// 0x235b4d, 0x236299 and the destructor 0x234cf5 (through 0x23512e), in worlds that lack something it loads.
// Compared: every answer's bits, the calls the game's objects get, the log lines, the references held and the deletes.
//
// Only what the original checks is ever missing: the simulator for the time of day alone, the weather for all but
// NoPrecipitation (0x236286 reads through the null pointer; ours answers 1, checked by itself), the neighbourhood, the scene
// graph system for the light alone. The outdoors primitive is only asked for its value once its Init has worked: 0xc0a6a1 reads
// an empty curve's first point. 0x235b4d: where the zoom primitive is handed out to is not compared (0x235b8f: a local, then
// moved into the member; ours the member at once).
#include "difftest.h"
#include "fuzz_helpers.h"
#include "ts_audio_ambience_primitives_fx.h"

#include "audio/cTSAudioAmbienceGlobalPrimitives.h"
#include "audio/cTSAudioAmbienceSystem.h"

#include <list>
#include <random>
#include <string>

namespace {

using namespace ambfx;
using nGZCompGeom::Vec3;
using svcfx::F;
using svcfx::Obj;
using Base = cTSAudioAmbienceGlobalPrimitiveBase;
using Outside = cTSAudioAmbienceGlobalPrimitiveOutside;
using Primitive = cITSAudioAmbienceGlobalPrimitive;

const vtpair::Entry kPairs[] = { // the base's is in tests/vt_pairs.cpp
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveTimeOfDay),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveLightOfDay),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveInNeighborhood),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveInLot),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveInCAS),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsLiveMode),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveZoom),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveOutside),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsRainingLight),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsHailingLight),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsSnowingLight),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveNoPrecipitation),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsWinter),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsSpring),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsSummer),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsFall),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsNotWinter),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsNotSpring),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsNotSummer),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsNotFall),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitivePondFrozen),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitivePondNotFrozen),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD),
    PRIMITIVE_PAIR(cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD),
};
REGISTER_VT_PAIRS(kPairs);

// All but the outdoors one, whose value has its own test: the factory, slot 7 and the deleting destructor of each.
const primfx::Kind kKinds[] = {
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveTimeOfDay>("TimeOfDay", 0x235a01, 0x23644f, 0x235197),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveLightOfDay>("LightOfDay", 0x2358b7, 0x236217, 0x2350e4),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveInNeighborhood>("InNeighborhood", 0x23526d, 0x235e2a, 0x234d91),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveInLot>("InLot", 0x235227, 0x235df1, 0x234d6c),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveInCAS>("InCAS", 0x2351e1, 0x235dd0, 0x234d47),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsLiveMode>("IsLiveMode", 0x235385, 0x235ee4, 0x234e25),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveZoom>("Zoom", 0x235a47, 0x2364a8, 0x2351bc),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused>("IsSimSpeedPaused", 0x2356cd, 0x2360ef, 0x234fe1),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1>("IsSimSpeed1", 0x2355fb, 0x236068, 0x234f72),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2>("IsSimSpeed2", 0x235641, 0x236095, 0x234f97),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3>("IsSimSpeed3", 0x235687, 0x2360c2, 0x234fbc),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsRainingLight>("IsRainingLight", 0x23556f, 0x235ffc, 0x234f28),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy>("IsRainingHeavy", 0x235529, 0x235fc6, 0x234f03),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential>("IsRainingTorrential", 0x2355b5, 0x236032, 0x234f4d),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsHailingLight>("IsHailingLight", 0x23533f, 0x235eae, 0x234e00),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy>("IsHailingHeavy", 0x2352f9, 0x235e78, 0x234ddb),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsSnowingLight>("IsSnowingLight", 0x235759, 0x236151, 0x23502b),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy>("IsSnowingHeavy", 0x235713, 0x23611b, 0x235006),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveNoPrecipitation>("NoPrecipitation", 0x2358fd, 0x236265, 0x235109),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsWinter>("IsWinter", 0x235871, 0x2361f2, 0x2350bf),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsSpring>("IsSpring", 0x23579f, 0x236187, 0x235050),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsSummer>("IsSummer", 0x2357e5, 0x2361ab, 0x235075),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsFall>("IsFall", 0x2352b3, 0x235e53, 0x234db6),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsNotWinter>("IsNotWinter", 0x2354e3, 0x235fa1, 0x234ede),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsNotSpring>("IsNotSpring", 0x235411, 0x235f36, 0x234e6f),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsNotSummer>("IsNotSummer", 0x235457, 0x235f5a, 0x234e94),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsNotFall>("IsNotFall", 0x2353cb, 0x235f11, 0x234e4a),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitivePondFrozen>("PondFrozen", 0x235975, 0x2363ff, 0x23514d),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitivePondNotFrozen>("PondNotFrozen", 0x2359bb, 0x236427, 0x235172),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD>("IsTropicalNHD", 0x23582b, 0x2361d0, 0x23509a),
    primfx::KindOf<cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD>("IsNotTropicalNHD", 0x23549d, 0x235f7f, 0x234eb9),
};
const primfx::Kind kOutside = primfx::KindOf<Outside>("Outside", 0x235943, 0x236299, 0x23512e);

// ---- the game ----

enum : unsigned {
    kGlobals, kGameState, kSimulator, kWeather, kNeighborhood, kSceneSystem, kLighting, kControllers,
    kRegistry, kFramework, kResources, kSystem, kPartition0, kPartitions = 6,
};
constexpr uint32_t kGameStateCell = 0x10cc2a8, kSceneSystemCell = 0x10cc458, kAmbienceSystemCell = 0x10cc650;
constexpr uint32_t kFrameworkCell = 0x10c9378, kFrameworkCache = 0x10f5194, kResourcesCell = 0x10f51a8;
constexpr uint32_t kLogChannelCell = 0xff5f14;

// ---- the camera: two tables, its own and its virtual cIGZUnknown's ----

struct FakeCamera {
    void **table;
    const int32_t *vbtable;
    void **unknownTable;
};
const int32_t kVbtable[] = {-4, 4}; // the base is right after the vbtable's pointer

struct Camera {
    float zoom = 0.0f;
    bool works = false, handedOut = false; // QueryInterface's answer, and whether it gives a camera (a failed one may)
    int32_t refs = 1000;
} gCamera;

float __fastcall CameraZoom(void *, void *)
{
    Ev(0xca2000);
    return gCamera.zoom;
}
uint32_t __fastcall CameraRelease(void *, void *)
{
    Ev(0xca0002);
    return uint32_t(--gCamera.refs);
}
void *gCameraTable[19], *gCameraUnknown[3], *gActiveTable[19], *gActiveUnknown[3];
FakeCamera gSmoothCamera{gCameraTable, kVbtable, gCameraUnknown}, gActiveCamera{gActiveTable, kVbtable, gActiveUnknown};
uint32_t __fastcall ActiveQuery(void *self, void *, uint32_t iid, void **out)
{
    Ev(0xca1000);
    Ev(iid);
    Ev(self == &gActiveCamera.unknownTable);
    if (gCamera.handedOut) *out = &gSmoothCamera, ++gCamera.refs;
    return 0xca00u | gCamera.works;
}
void BuildCamera()
{
    gCameraTable[18] = reinterpret_cast<void *>(&CameraZoom);
    gCameraUnknown[2] = reinterpret_cast<void *>(&CameraRelease);
    gActiveUnknown[0] = reinterpret_cast<void *>(&ActiveQuery);
}

// ---- one state of the game ----

// The yes/no and 16-bit answers come with junk above them.
void Game(std::mt19937 rng, uint32_t classId)
{
    const auto oneOf = [&](std::initializer_list<uint32_t> values) { return values.begin()[rng() % values.size()]; };
    svcfx::ResetAll();
    F(kGlobals).Set(3, "", &F(kSimulator));
    F(kGlobals).Set(33, "", &F(kWeather));
    F(kGameState).Set(5, "", oneOf({0xabea28c7, 0x0bea28c2, 0xabea28c2, 0}));
    F(kGameState).Set(6, "", &F(kNeighborhood));
    F(kGameState).Set(19, "", 0xab00 | rng() % 2);
    F(kNeighborhood).Set(18, "", oneOf({7, 7, 6, 8, 0, 0x107}));

    static uint32_t hour, minute;
    hour = oneOf({0, 5, 12, 23, 24, 0xffff}), minute = rng() % 60;
    F(kSimulator).Set(15, "d", 0, [](Obj *, uint32_t *a) { return a[0] == 0 ? 0x5a5a0000u | hour : a[0] == 5 ? 0x7b7b0000u | minute : 0xbadu; });
    F(kSimulator).Set(21, "", rng() % 7);
    F(kSimulator).Set(26, "", 0xcd00 | rng() % 2);
    F(kSimulator).Set(27, "", oneOf({0, 0, 1, 2, 0x100}));

    F(kWeather).Set(17, "", oneOf({0, 1, 2, 3, 4, 0x100}));
    F(kWeather).Set(25, "", oneOf({0, 1, 2, 3, 1, 2, 3, 4, 0x100}));
    F(kWeather).Set(27, "", oneOf({0, 1, 2, 3, 1, 2, 3, 4, 0x100}));
    F(kWeather).Set(37, "", oneOf({0, 1, 1, 2, 0x101}));

    F(kSceneSystem).Set(49, "", &F(kLighting));
    F(kSceneSystem).Set(53, "", &F(kControllers));
    F(kLighting).Set(24, "", rng() % 6);
    gCamera = {std::uniform_real_distribution<float>(0.0f, 1.0f)(rng), rng() % 3 != 0, false, 1000};
    gCamera.handedOut = gCamera.works || rng() % 2;
    F(kControllers).Set(37, "", rng() % 5 ? &gActiveCamera : nullptr);
    svcfx::AddRange(&gActiveCamera, sizeof(gActiveCamera), 0x73000000);

    const bool missing = rng() % 8 == 0;
    if (missing) {
        if (classId == cTSAudioAmbienceGlobalPrimitiveTimeOfDay::kClassId) F(kGlobals).Set(3, "");
        if (classId != cTSAudioAmbienceGlobalPrimitiveNoPrecipitation::kClassId) F(kGlobals).Set(33, "");
        F(kGameState).Set(6, "");
    }
    *GameAddress<void *>(kSceneSystemCell) =
        missing && classId == cTSAudioAmbienceGlobalPrimitiveLightOfDay::kClassId ? nullptr : &F(kSceneSystem);
}

} // namespace

DIFF_TEST(AudioAmbienceGlobalPrimitives_Life, 0x235a01)
{
    Heap heap;
    for (size_t i = 0; i <= std::size(kKinds); ++i) {
        const primfx::Kind &kind = i < std::size(kKinds) ? kKinds[i] : kOutside;
        Blob results[2];
        for (const bool ours : {false, true}) results[ours] = primfx::Life<Primitive>(ctx, kind, ours, Base::kVTable);
        if (!svcfx::Same(ctx, results[0], results[1], kind.name, 0)) return;
    }
}

DIFF_TEST(AudioAmbienceGlobalPrimitiveBase_Destroy, 0x2439fb)
{
    primfx::DestroyBase(ctx, Base::kVTable, Base::OwnVTable());
}

DIFF_TEST(AudioAmbienceGlobalPrimitives_Value, 0x23644f)
{
    Heap heap;
    BuildCamera();
    svcfx::Globals globals;
    globals.Set(svcfx::kAppCell, &F(kGlobals));
    globals.Set(kGameStateCell, &F(kGameState));
    globals.Set(kSceneSystemCell, &F(kSceneSystem));
    for (const primfx::Kind &kind : kKinds) {
        Primitive *primitives[] = {primfx::Make<Primitive>(ctx, kind, false), primfx::Make<Primitive>(ctx, kind, true)};
        for (Primitive *p : primitives) p->AddRef();
        uint32_t some = 0, none = 0;
        for (const uint32_t seed : fuzz::Seeds(1000)) {
            Blob results[2];
            for (const bool ours : {false, true}) {
                Game(std::mt19937(seed), kind.classId);
                const float value = primitives[ours]->GetValue();
                results[ours].push_back(Bits(value));
                results[ours].push_back(uint32_t(gCamera.refs));
                results[ours].insert(results[ours].end(), svcfx::gEv.begin(), svcfx::gEv.end());
                if (ours) ++(value != 0.0f ? some : none);
            }
            if (!svcfx::Same(ctx, results[0], results[1], kind.name, seed)) return;
        }
        if (kind.classId == cTSAudioAmbienceGlobalPrimitiveNoPrecipitation::kClassId) {
            F(kGlobals).Set(33, "");
            if (primitives[1]->GetValue() != 1.0f) return ctx.Fail("%s: rain without weather", kind.name);
        }
        for (Primitive *p : primitives) p->Release();
        if (!fuzz::RequireOccurred(ctx, kind.name, some, 10) || !fuzz::RequireOccurred(ctx, kind.name, none, 10)) return;
    }
}

// ---- the outdoors primitive ----

namespace {

struct World {
    FakeGlobal zoom;
    FakeProperties configuration;
    FakePersist resource;
    bool makesZoom, hasConfiguration, hasManager;
    AudioAmbienceState state;
    Vec3 positions[kPartitions];
    std::list<void *> partitions;
};
World *gWorld;

void HandOut(uint32_t out, void *object) { std::memcpy(reinterpret_cast<void *>(out), &object, sizeof(object)); }

uint32_t MakeZoom(Obj *, uint32_t *a)
{
    if (!gWorld->makesZoom) return 0;
    ++gWorld->zoom.mRefs;
    HandOut(a[2], &gWorld->zoom);
    return 1;
}
uint32_t GetConfiguration(Obj *, uint32_t *a)
{
    const auto *const key = reinterpret_cast<const uint32_t *>(a[0]);
    for (int i = 0; i < 4; ++i) Ev(key[i]);
    if (!gWorld->hasConfiguration) return 0;
    ++gWorld->configuration.mRefs;
    HandOut(a[2], &gWorld->configuration);
    return 1;
}
uint32_t LogKey(Obj *, uint32_t *a)
{
    const auto *const key = reinterpret_cast<const uint32_t *>(a[0]);
    for (int i = 0; i < 4; ++i) Ev(key[i]);
    return 1;
}
uint32_t GetManager(Obj *, uint32_t *a)
{
    if (a[0] != 0x056b906e || a[1] != 0x656b8efc || !gWorld->hasManager) return 0;
    ++F(kResources).refs;
    HandOut(a[2], &F(kResources));
    return 1;
}

void Build(World &world, std::mt19937 &rng)
{
    static const char *const kCurves[] = {"0,10,1,50", "0.5,5", "0,5,0.5,13,1,100", "0,0,1,20"};
    svcfx::ResetAll();
    world.makesZoom = rng() % 8 != 0;
    world.hasConfiguration = rng() % 8 != 0;
    world.hasManager = rng() % 6 != 0;
    if (rng() % 6) world.configuration.mPersist = &world.resource;
    world.resource.mKey = {0xebfee33f, 0x4c1940c5, uint32_t(rng()), uint32_t(rng())};
    if (rng() % 6) world.configuration.Text("InsideAmbienceZoomRadiusCurve", kCurves[rng() % 4]);
    else if (rng() % 2) world.configuration.Float("InsideAmbienceZoomRadiusCurve", 3.0f);
    world.configuration.Text("OutsideAmbienceZoomRadiusCurve", "0,1");

    F(kRegistry).Set(3, "ddx", 0, &MakeZoom); // x: the original's out pointer is a local's (0x235b8f), ours the member's
    F(kFramework).Set(5, "ddp", 0, &GetManager);
    F(kResources).Set(3, "pdpdd", 0, &GetConfiguration);
    F(kResources).Set(10, "p", 0, &LogKey);
    F(kSystem).Set(5, "", &world.partitions);
    F(kSystem).Set(6, "", &world.state);
}

// Partitions around the listener: some exactly as far as a curve's radius (5, 13).
void Surround(World &world, std::mt19937 &rng)
{
    static constexpr Vec3 kOffsets[] = {{0, 0, 0}, {3, 4, 0}, {0, -3, 4}, {4, 0, 3}, {12, 3, 4}, {3.1f, 4, 0}, {30, 1, 2}, {0, 9, 0}, {200, 0, 0}, {0, 0, -15}};
    static constexpr float kZooms[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 2.0f};
    world.zoom.mValue = kZooms[rng() % 6];
    world.state.position = {float(rng() % 5) * 8, float(rng() % 3) * -16, float(rng() % 4)};
    world.partitions.clear();
    const Vec3 at = world.state.position;
    for (unsigned i = 0, count = rng() % (kPartitions + 1); i < count; ++i) {
        const Vec3 offset = kOffsets[rng() % 10];
        world.positions[i] = {at.x + offset.x, at.y + offset.y, at.z + offset.z};
        F(kPartition0 + i).Set(5, "d", 0x4400 | rng() % 2);
        F(kPartition0 + i).Set(9, "", &world.positions[i]);
        world.partitions.push_back(&F(kPartition0 + i));
    }
}

} // namespace

DIFF_TEST(AudioAmbienceGlobalPrimitiveOutside_Run, 0x235b4d)
{
    Heap heap;
    LogCapture log;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(kFrameworkCell, &F(kFramework));
    globals.Set(kFrameworkCache, &F(kFramework));
    globals.Set(kResourcesCell, &F(kResources));
    globals.Set(kAmbienceSystemCell, &F(kSystem));
    globals.SetWord(kLogChannelCell, 0x10f6);
    svcfx::gFrameworkIndex = kRegistry;
    uint32_t ready = 0, failed = 0, mixed = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        Blob results[2];
        for (const bool ours : {false, true}) {
            std::mt19937 rng(seed);
            World world;
            gWorld = &world;
            Build(world, rng);
            Blob &b = results[ours];
            Primitive *const object = primfx::Make<Primitive>(ctx, kOutside, ours);
            object->AddRef();
            const bool works = object->Init();
            b.push_back(works);
            b.push_back(shape::Word(object, 0x1c) == P(&world.zoom));
            b.push_back((shape::Word(object, 0x10) - shape::Word(object, 0xc)) / sizeof(startupobj::Element20));
            b.push_back(shape::Word(object, 0x18));
            if (ours) ++(works ? ready : failed);
            for (int i = 0; works && i < 6; ++i) {
                Surround(world, rng);
                const float value = object->GetValue();
                b.push_back(Bits(value));
                if (ours && value > 0.0f && value < 1.0f) ++mixed;
            }
            if (works && rng() % 4 == 0) b.push_back(object->Init()); // again: the old zoom goes, the curve is replaced
            shape::DeleteRecorder deletes;
            deletes.Begin();
            b.push_back(object->Release());
            deletes.End();
            b.push_back(uint32_t(deletes.Count())); // the curve's points and the object
            b.push_back(deletes.Is(deletes.Count() - 1, object, sizeof(Outside)));
            deletes.Release();
            b.insert(b.end(), {uint32_t(world.zoom.mRefs), uint32_t(world.configuration.mRefs), uint32_t(world.resource.mRefs),
                               uint32_t(F(kResources).refs)});
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, results[0], results[1], "outside", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "it was ready", ready, 100);
    fuzz::RequireOccurred(ctx, "something was missing", failed, 60);
    fuzz::RequireOccurred(ctx, "partly outdoors", mixed, 60);
}
