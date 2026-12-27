// The floor's reflection camera helpers (0x3adb80 attach, 0x3ade70 detach) against the originals, over fake floor,
// state service, scene manager, scene, camera and parent objects whose calls are logged. In the attach test the camera
// setup 0x3adc60 (tested below) and nGZSceneGraph::SetNodeTag (0xae78f0, ours tested elsewhere) are recorders. The state service cell 0x10cc458 is preloaded or filled by a fake framework.

#include "sg/FloorReflection.h"
#include "code_patch.h"
#include "difftest.h"
#include "worldfx.h"

#include "sg/SGUtilities.h"

#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace {

struct Fake {
    void *const *vt;
    const char *name;
};

std::vector<std::string> gLog;
void *gSlots[64];
Fake gFloor{gSlots, "floor"}, gService{gSlots, "service"}, gScenes{gSlots, "scenes"}, gScene{gSlots, "scene"},
    gCamera{gSlots, "camera"}, gParent{gSlots, "parent"}, gFramework{gSlots, "framework"};
bool gHasScene, gHasCamera, gHasParent;

void Log(const char *what, const Fake *on, const Fake *arg = nullptr)
{
    gLog.push_back(std::string(what) + " " + on->name + (arg ? std::string(" ") + arg->name : std::string()));
}
void *__fastcall GetSceneManager(Fake *self, void *) { return Log("GetSceneManager", self), &gScenes; }
void *__fastcall GetScene(Fake *self, void *) { return Log("GetScene", self), gHasScene ? &gScene : nullptr; }
void *__fastcall GetReflectionCamera(Fake *self, void *) { return Log("GetReflectionCamera", self), gHasCamera ? &gCamera : nullptr; }
uint32_t __fastcall AddRef(Fake *self, void *) { return Log("AddRef", self), 2; }
uint32_t __fastcall Release(Fake *self, void *) { return Log("Release", self), 1; }
bool __fastcall AddChild(Fake *self, void *, Fake *child) { return Log("AddChild", self, child), true; }
void *__fastcall GetParent(Fake *self, void *) { return Log("GetParent", self), gHasParent ? &gParent : nullptr; }
bool __fastcall RemoveChild(Fake *self, void *, Fake *child) { return Log("RemoveChild", self, child), true; }
bool __fastcall GetSystemService(Fake *self, void *, uint32_t id, uint32_t iid, void **out)
{
    Log("GetSystemService", self);
    gLog.push_back(std::to_string(id) + " " + std::to_string(iid));
    *out = &gService;
    return true;
}
void __cdecl StandFilter(Fake *floor) { Log("filter", floor); }
void __cdecl StandTag(Fake *node, const char *tag)
{
    Log("tag", node);
    gLog.push_back(tag);
}

void Program()
{
    gSlots[1] = reinterpret_cast<void *>(&AddRef);
    gSlots[2] = reinterpret_cast<void *>(&Release);
    gSlots[5] = reinterpret_cast<void *>(&GetSystemService);
    gSlots[17] = reinterpret_cast<void *>(&GetScene);
    gSlots[24] = reinterpret_cast<void *>(&GetReflectionCamera);
    gSlots[33] = reinterpret_cast<void *>(&GetSceneManager);
    gSlots[34] = reinterpret_cast<void *>(&GetParent);
    gSlots[45] = reinterpret_cast<void *>(&AddChild);
    gSlots[46] = reinterpret_cast<void *>(&RemoveChild);
}

} // namespace

DIFF_TEST(FloorReflection_Attach, 0x3adb80)
{
    Program();
    worldfx::Scope scope;
    scope.Set(0x10c9378, &gFramework);
    shape::StandIn setup{0x3adc60u, &nTSSG::SetUpReflectionCamera, &StandFilter};
    shape::StandIn tag{0xae78f0u, &nGZSceneGraph::SetNodeTag, &StandTag};
    auto original = ctx.Original<void(__cdecl *)(void *)>(0x3adb80);
    for (int mask = 0; mask < 8; ++mask) {
        gHasScene = (mask & 1) != 0, gHasCamera = (mask & 2) != 0;
        const bool cached = (mask & 4) != 0;
        scope.Set(0x10cc458, cached ? &gService : nullptr);
        gLog.clear();
        original(&gFloor);
        const std::vector<std::string> a = gLog;
        void *const cellA = *ctx.image.At<void *>(0x10cc458);
        scope.Set(0x10cc458, cached ? &gService : nullptr);
        gLog.clear();
        nTSSG::AttachReflectionCamera(reinterpret_cast<nTSSG::cIFloor *>(&gFloor));
        ++ctx.cases;
        if (a != gLog || cellA != *ctx.image.At<void *>(0x10cc458))
            ctx.Fail("attach mask %d: %u vs %u calls", mask, unsigned(a.size()), unsigned(gLog.size()));
    }
}

DIFF_TEST(FloorReflection_Detach, 0x3ade70)
{
    Program();
    auto original = ctx.Original<void(__cdecl *)(void *)>(0x3ade70);
    for (int mask = 0; mask < 4; ++mask) {
        gHasCamera = (mask & 1) != 0, gHasParent = (mask & 2) != 0;
        gLog.clear();
        original(&gFloor);
        const std::vector<std::string> a = gLog;
        gLog.clear();
        nTSSG::DetachReflectionCamera(reinterpret_cast<nTSSG::cIFloor *>(&gFloor));
        ++ctx.cases;
        if (a != gLog) ctx.Fail("detach mask %d: %u vs %u calls", mask, unsigned(a.size()), unsigned(gLog.size()));
    }
}

namespace {

// The setup and the filter: a fake world database with settable bounds and level elevations, and a fake camera that
// records what it is handed. The order of the four bound getters is not recorded (pure getters whose order the original
// varies between its two copies).
float gBounds[4]; // min x, min y, max x, max y
float gElevations[8];
int32_t gMaxLevel, gLevel;
bool gHasNode, gHasShape;
float gZ;
Fake gWorld{gSlots, "world"}, gNode{gSlots, "node"}, gShape{gSlots, "shape"};
void *gWorldSlots[101], *gCameraSlots[147], *gFloorSlots[26], *gNodeSlots[80];
Fake gSetupFloor{gFloorSlots, "floor"}, gSetupCamera{gCameraSlots, "camera"}, gBounded{gNodeSlots, "bounded"};

void LogBits(const char *what, const void *data, size_t words)
{
    std::string line = what;
    for (size_t i = 0; i < words; ++i) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t *>(data) + 4 * i, 4);
        line += " " + std::to_string(word);
    }
    gLog.push_back(line);
}
float __fastcall MinX(void *, void *) { return gBounds[0]; }
float __fastcall MinY(void *, void *) { return gBounds[1]; }
float __fastcall MaxX(void *, void *) { return gBounds[2]; }
float __fastcall MaxY(void *, void *) { return gBounds[3]; }
float __fastcall GetElevation(void *, void *, const int32_t *tile)
{
    LogBits("elevation", tile, 3);
    return gElevations[tile[2] & 7];
}
int32_t __fastcall GetMaxLevel(void *, void *) { return gMaxLevel; }
int32_t __fastcall GetLevel(Fake *, void *) { return gLevel; }
Fake *__fastcall GetFloorNode(Fake *, void *) { return gHasNode ? &gNode : nullptr; }
Fake *__fastcall GetCamera(Fake *, void *) { return &gSetupCamera; }
Fake *__cdecl StandShape(Fake *node)
{
    Log("ShapeRef", node);
    return gHasShape ? &gShape : nullptr;
}
void __fastcall SetBoundFlag(Fake *, void *, bool flag) { gLog.push_back("flag " + std::to_string(flag)); }
void __fastcall SetFilter(Fake *, void *, cIGZUnknown *filter)
{
    // The new filter: its words after the vtable, then what it answers.
    LogBits("filter", reinterpret_cast<const uint32_t *>(filter) + 1, 2);
    void *face = nullptr;
    const bool known = filter->QueryInterface(0x0c3a3060, &face);
    gLog.push_back("query " + std::to_string(known) + std::to_string(face == filter));
    gLog.push_back("release " + std::to_string((filter->AddRef(), filter->Release())));
    gLog.push_back("release " + std::to_string(filter->Release()));
}
void __fastcall SetBoundAndPlane(Fake *, void *, Fake *bound, const float *plane, uint32_t flags)
{
    Log("bound", bound);
    LogBits("plane", plane, 4);
    gLog.push_back("flags " + std::to_string(flags));
}
void __fastcall SetRenderType(Fake *, void *, uint32_t type) { gLog.push_back("type " + std::to_string(type)); }
float *__fastcall GetWorldTransform(Fake *, void *, float *out)
{
    const float values[7] = {1.0f, 2.0f, gZ, 4.0f, 5.0f, 6.0f, 7.0f};
    std::memcpy(out, values, sizeof values);
    return out;
}

void ProgramSetup()
{
    gWorldSlots[62] = reinterpret_cast<void *>(&GetElevation);
    gWorldSlots[75] = reinterpret_cast<void *>(&MinX);
    gWorldSlots[76] = reinterpret_cast<void *>(&MinY);
    gWorldSlots[77] = reinterpret_cast<void *>(&MaxX);
    gWorldSlots[78] = reinterpret_cast<void *>(&MaxY);
    gWorldSlots[89] = reinterpret_cast<void *>(&GetMaxLevel);
    gWorld.vt = gWorldSlots;
    gFloorSlots[20] = reinterpret_cast<void *>(&GetLevel);
    gFloorSlots[21] = reinterpret_cast<void *>(&GetFloorNode);
    gFloorSlots[24] = reinterpret_cast<void *>(&GetCamera);
    gCameraSlots[1] = reinterpret_cast<void *>(&AddRef);
    gCameraSlots[2] = reinterpret_cast<void *>(&Release);
    gCameraSlots[66] = reinterpret_cast<void *>(&SetBoundFlag);
    gCameraSlots[97] = reinterpret_cast<void *>(&SetRenderType);
    gCameraSlots[101] = reinterpret_cast<void *>(&SetBoundAndPlane);
    gCameraSlots[103] = reinterpret_cast<void *>(&SetFilter);
    gNodeSlots[54] = reinterpret_cast<void *>(&GetWorldTransform);
}

void RandomWorld(std::mt19937 &rng)
{
    for (float &bound : gBounds) bound = static_cast<float>(rng() % 4000) * 0.25f - 300.0f;
    for (float &elevation : gElevations) elevation = static_cast<float>(rng() % 64) * 0.75f - 12.0f;
    gMaxLevel = int32_t(rng() % 6);
    gLevel = int32_t(rng() % 6);
}

} // namespace

DIFF_TEST(FloorReflection_SetUp, 0x3adc60)
{
    ProgramSetup();
    worldfx::Scope scope;
    scope.Set(0x10cc45c, &gWorld);
    shape::StandIn shapeRef{0xaeba70u, &nGZSceneGraph::ShapeRefOfNodeOrSubtree, &StandShape};
    auto original = ctx.Original<void(__cdecl *)(void *)>(0x3adc60);
    std::mt19937 rng(1);
    for (int i = 0; i < 400; ++i) {
        RandomWorld(rng);
        gHasNode = (i & 1) != 0, gHasShape = (i & 2) != 0;
        gLog.clear();
        original(&gSetupFloor);
        const std::vector<std::string> a = gLog;
        gLog.clear();
        nTSSG::SetUpReflectionCamera(reinterpret_cast<nTSSG::cIFloor *>(&gSetupFloor));
        ++ctx.cases;
        if (a != gLog) ctx.Fail("setup %d: %u vs %u calls", i, unsigned(a.size()), unsigned(gLog.size()));
    }
}

DIFF_TEST(FloorReflection_FilterAccept, 0x3ae1f0)
{
    ProgramSetup();
    worldfx::Scope scope;
    scope.Set(0x10cc45c, &gWorld);
    auto construct = ctx.Original<void *(__thiscall *)(void *, int32_t)>(0x3adb60);
    auto original = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(0x3ae1f0);
    int accepted = 0;
    std::mt19937 rng(2);
    for (int i = 0; i < 2000; ++i) {
        RandomWorld(rng);
        // Heights near the two elevations, equal to them, anywhere, above the stand-in top and NaN.
        const float at[] = {gElevations[gLevel & 7], gElevations[(gLevel + 1) & 7], gElevations[gLevel & 7] + 0.5f,
                            static_cast<float>(rng() % 64) * 0.5f - 16.0f, 100000.0f, 99999.0f,
                            std::numeric_limits<float>::quiet_NaN()};
        gZ = at[rng() % 7];
        void *theirs[3];
        construct(theirs, gLevel);
        nTSSG::cFloorReflectionVisibilityQueryFilter ours(gLevel);
        gLog.clear();
        const bool a = original(theirs, &gBounded, nullptr);
        const std::vector<std::string> calls = gLog;
        gLog.clear();
        const bool b = ours.Accept(reinterpret_cast<nGZSceneGraph::cIBoundedNode *>(&gBounded), nullptr);
        ++ctx.cases;
        accepted += a;
        if (a != b || calls != gLog) ctx.Fail("accept %d: %d vs %d", i, a, b);
    }
    if (accepted == 0 || accepted == 2000) ctx.Fail("accept: one answer only");
}

DIFF_TEST(FloorReflection_FilterUnknown, 0x3adef0)
{
    auto construct = ctx.Original<void *(__fastcall *)(void *, void *, int32_t)>(0x3adb60);
    auto query = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x3adef0);
    auto release = ctx.Original<uint32_t(__thiscall *)(void *)>(0x3adf20);
    uint32_t theirs[3], mine[3];
    construct(theirs, nullptr, 3);
    nTSSG::cFloorReflectionVisibilityQueryFilterAdapters::Construct(mine, nullptr, 3);
    ++ctx.cases;
    if (theirs[1] != mine[1] || theirs[2] != mine[2]) ctx.Fail("filter construct");
    auto *const ours = reinterpret_cast<nTSSG::cFloorReflectionVisibilityQueryFilter *>(mine);
    for (uint32_t iid : {0x0c3a3060u, 0x8a67504eu, 1u, 0u}) {
        for (bool withOut : {true, false}) {
            theirs[2] = mine[2] = 5;
            void *a = &gNode, *b = &gNode;
            const bool x = query(theirs, iid, withOut ? &a : nullptr);
            const bool y = ours->QueryInterface(iid, withOut ? &b : nullptr);
            ++ctx.cases;
            if (x != y || theirs[2] != mine[2] || (a == theirs) != (b == mine) || (a == &gNode) != (b == &gNode))
                ctx.Fail("query %u %d", iid, withOut);
        }
    }
    theirs[2] = mine[2] = 4; // short of zero: nothing is freed
    for (int i = 0; i < 3; ++i) {
        const uint32_t x = release(theirs), y = ours->Release();
        ++ctx.cases;
        if (x != y || theirs[2] != mine[2]) ctx.Fail("release %d: %u vs %u", i, x, y);
    }
}
