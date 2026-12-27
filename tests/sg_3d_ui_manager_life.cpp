// Differential tests of nTSSG::c3DUIManager (lane 261127s; src/sg/c3DUIManager.h,
// docs/subsystems/scenegraph/ntssg-3d-ui-manager.md).
//
//   sg_3d_ui_manager_life  one manager's life on each side: made by the director's factory 0x37ab30 (the padding neither
//       writes then set alike) or by the constructor 0x378a70 on a block filled alike, sometimes with message ids in its
//       set (nothing in the class adds one; the test does, so that Init and Shutdown walk them). Then random calls through
//       its two vtables: Init / Shutdown (3, 4: the nodes emptied child by child), ClearProps (5: the shape's part count 0,
//       1 or 2), BeginBuild (6), AddConstRec (7: short and long material names, equal and unequal end heights, zero plan
//       length, sides 0-8, segments 1-6), BuildProps (8: zero to many records), ShowOverlay (9: the neighbourhood's extent
//       exact, odd, a half or fractional, identity and random viewports, radii 0 and up), HideOverlay (10), IsBuilding
//       (11), QueryInterface through each face (iids 1, 0x2c9a6250, the message iid, others; a null out), DoMessage (+4
//       slot 3: null, a message with and without the face), AddRef / Release through each face (the +4 face's
//       QueryInterface, AddRef and Release are the thunks 0x37abf9, 0x1448e9, 0x2928a5). After each call the object is
//       noted word by word (vtables left out), then its records (each word, the material's text and string words). At
//       the end the manager is deleted (slot 12 with flags 1 or 0, or the last Release), then the fakes' counts and the
//       heap.
//
//   sg_3d_ui_manager_geometry  ControlPoints 0x37a3f0, Tube 0x3797a0 and CornerArc 0x37a910 called directly (every
//       corner kind including the default ones, sides 0-9, segments 1-7, straight axis-aligned tubes whose frame normal is
//       zero, NaN and zero-length inputs).
//
// Stood in on both sides: the director getter 0x1ae18d, SetLayerTagInTree 0xaeb070 (verified in sg_utilities_tree;
// noted), the game's operator new / delete / free (to ours, so the original's blocks are counted like ours). Cells: the
// framework 0x10c9378 (GetSystemService hands out the message server) and the message server cache 0x10f519c, the cached
// singleton 0x10cc288 (cTSGlobals), the state service 0x10cc458 and the scene manager 0x10cc460.
#include "sgfx.h"

#include "code_patch.h"

#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "sg/c3DUIManager.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace nTSSG;
using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;

struct At {
    unsigned slot;
    Slot s;
};
// A cIGZUnknown table (slots 0-2 the standard three) with the given slots.
template <size_t N, size_t K> constexpr std::array<Slot, N> Table(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, Ret::Int, true, "AddRef", ""};
    t[2] = {0, Ret::Int, true, "Release", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
template <size_t N> constexpr std::array<Slot, N> Table()
{
    const At none[] = {{0, {2, Ret::Int, true, "QueryInterface", "ua"}}};
    return Table<N>(none);
}
// A table of an interface on a virtual base (no cIGZUnknown slots of its own).
template <size_t N, size_t K> constexpr std::array<Slot, N> BareTable(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}

// cIGZFrameWork: 5 GetSystemService.
constexpr At kFrameworkAt[] = {{5, {3, Ret::Int, true, "GetSystemService", "uua"}}};
constexpr auto kFrameworkSlots = Table<6>(kFrameworkAt);
constexpr drawfx::Iface kFramework{"FrameWork", 6, kFrameworkSlots.data(), false, drawfx::kTestTable};

// cIGZMessageServer2: 5 AddNotification, 6 RemoveNotification.
constexpr At kServerAt[] = {{5, {2, Ret::Int, true, "AddNotification", "au"}},
                            {6, {2, Ret::Int, true, "RemoveNotification", "au"}}};
constexpr auto kServerSlots = Table<9>(kServerAt);
constexpr drawfx::Iface kServer{"MessageServer2", 9, kServerSlots.data(), false, drawfx::kTestTable};

// cIGZCOM: 3 GetClassObject.
constexpr At kDirectorAt[] = {{3, {3, Ret::Int, true, "GetClassObject", "uua"}}};
constexpr auto kDirectorSlots = Table<4>(kDirectorAt);
constexpr drawfx::Iface kDirector{"COM", 4, kDirectorSlots.data(), false, drawfx::kTestTable};

// cIShapeRefNode: 42 GetChildren (hidden out), 46 RemoveChild, 52 HasChildren, 77 AddLayer, 94 AddShape.
constexpr At kNodeAt[] = {{42, {1, Ret::Int, true, "GetChildren", "a"}},
                          {46, {1, Ret::Int, true, "RemoveChild", "a"}},
                          {52, {0, Ret::Int, true, "HasChildren", ""}},
                          {77, {1, Ret::Int, true, "AddLayer", "s"}},
                          {94, {1, Ret::Int, true, "AddShape", "a"}}};
constexpr auto kNodeSlots = Table<95>(kNodeAt);
constexpr drawfx::Iface kNode{"ShapeRefNode", 95, kNodeSlots.data(), false, drawfx::kTestTable};

// cIShape: 34 BindMaterial, 41 AddPart, 42 RemovePart, 52 GetRenderInfo (returns its out).
constexpr At kShapeAt[] = {{34, {2, Ret::Int, true, "BindMaterial", "ss"}},
                           {41, {2, Ret::Int, true, "AddPart", "au"}},
                           {42, {1, Ret::Int, true, "RemovePart", "u"}},
                           {52, {1, Ret::Int, true, "GetRenderInfo", "a"}}};
constexpr auto kShapeSlots = Table<53>(kShapeAt);
constexpr drawfx::Iface kShape{"Shape", 53, kShapeSlots.data(), false, drawfx::kTestTable};

// cIGeometryNode: 32 AddPart.
constexpr At kGeometryAt[] = {{32, {1, Ret::Int, true, "AddPart", "a"}}};
constexpr auto kGeometrySlots = Table<33>(kGeometryAt);
constexpr drawfx::Iface kGeometry{"GeometryNode", 33, kGeometrySlots.data(), false, drawfx::kTestTable};

// cIIndexedMeshBuilder's own face (its cIGeometryBuilder is a virtual base).
constexpr At kBuilderAt[] = {{0, {1, Ret::Int, true, "Reset", "b"}},
                             {1, {0, Ret::Int, true, "Finish", ""}},
                             {3, {2, Ret::Int, true, "AddPositions", "u@0x3"}},
                             {9, {1, Ret::Int, true, "AddPosition", "F3"}},
                             {10, {1, Ret::Int, true, "AddNormal", "F3"}},
                             {11, {2, Ret::Int, true, "AddTexCoord", "F2u"}},
                             {27, {1, Ret::Int, true, "SetGroupName", "s"}},
                             {28, {0, Ret::Int, true, "MarkUnknown", ""}},
                             {29, {0, Ret::Int, true, "CommitGroup", ""}},
                             {35, {1, Ret::Int, true, "AddPositionIndex", "u"}},
                             {37, {2, Ret::Int, true, "AddTexCoordIndex", "uu"}},
                             {39, {2, Ret::Int, true, "AddIndex", "bu"}}};
constexpr auto kBuilderSlots = BareTable<48>(kBuilderAt);
constexpr drawfx::Iface kBuilder{"IndexedMeshBuilder", 48, kBuilderSlots.data(), false, drawfx::kTestTable};
// The virtual base cIGeometryBuilder (18 slots; only Release is reached).
constexpr auto kGeometryBuilderSlots = Table<18>();
constexpr drawfx::Iface kGeometryBuilder{"GeometryBuilder", 18, kGeometryBuilderSlots.data(), false,
                                         drawfx::kTestTable};

// The scene manager: 8 AddNodeToFrame, 18 GetViewer.
constexpr At kSceneAt[] = {{8, {2, Ret::Int, true, "AddNodeToFrame", "au"}},
                           {18, {0, Ret::Int, true, "GetViewer", ""}}};
constexpr auto kSceneSlots = Table<19>(kSceneAt);
constexpr drawfx::Iface kScene{"SceneManager", 19, kSceneSlots.data(), false, drawfx::kTestTable};

// The scene-graph system's scene-manager face: 33 GetSceneManager.
constexpr At kSystemAt[] = {{33, {0, Ret::Int, true, "GetSceneManager", ""}}};
constexpr auto kSystemSlots = Table<34>(kSystemAt);
constexpr drawfx::Iface kSystem{"SystemSceneManager", 34, kSystemSlots.data(), false, drawfx::kTestTable};

// cIViewerRefNode: 141 GetViewport (out, index; returns out).
constexpr At kViewerAt[] = {{141, {2, Ret::Int, true, "GetViewport", "au"}}};
constexpr auto kViewerSlots = Table<142>(kViewerAt);
constexpr drawfx::Iface kViewer{"ViewerRefNode", 142, kViewerSlots.data(), false, drawfx::kTestTable};

// cITSGlobals: 6 GetNeighborhood. cITSNeighborhood: 50 GetTerrainCellSize, 52 GetTerrainWidth, 53 GetTerrainHeight.
constexpr At kGlobalsAt[] = {{6, {0, Ret::Int, true, "GetNeighborhood", ""}}};
constexpr auto kGlobalsSlots = Table<7>(kGlobalsAt);
constexpr drawfx::Iface kGlobals{"TSGlobals", 7, kGlobalsSlots.data(), false, drawfx::kTestTable};
constexpr At kHoodAt[] = {{50, {0, Ret::Float, true, "GetTerrainCellSize", ""}},
                          {52, {0, Ret::Int, true, "GetTerrainWidth", ""}},
                          {53, {0, Ret::Int, true, "GetTerrainHeight", ""}}};
constexpr auto kHoodSlots = Table<54>(kHoodAt);
constexpr drawfx::Iface kHood{"Neighborhood", 54, kHoodSlots.data(), false, drawfx::kTestTable};

// A message (only QueryInterface is reached) and a plain face.
constexpr auto kUnknownSlots = Table<3>();
constexpr drawfx::Iface kUnknown{"Unknown", 3, kUnknownSlots.data(), false, drawfx::kTestTable};

template <unsigned kSlot, class R, class... Args> R Virtual(void *self, Args... args)
{
    using F = R(__thiscall *)(void *, Args...);
    return (*reinterpret_cast<F *const *>(self))[kSlot](self, args...);
}
template <class T> T *Arg(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

constexpr uint32_t kFrameworkCell = 0x10c9378, kServerCell = 0x10f519c, kSingletonCell = 0x10cc288,
                   kSystemCell = 0x10cc458, kSceneCell = 0x10cc460;
constexpr uint32_t kServerId = 0x04fa845b;
constexpr uint32_t kSize = sizeof(c3DUIManager);
constexpr unsigned kNodes = 4, kShapes = 4, kMeshes = 3;

// An indexed-mesh builder as the director hands it out: its own face (table, vbptr: [1] the virtual base's offset
// from the vbptr), then the cIGeometryBuilder base.
struct BuilderBlock {
    void *table;
    const int32_t *vbptr; // +4
    uint32_t pad[2];
    Fake base;
};
const int32_t kBuilderBases[2] = {0, int32_t(offsetof(BuilderBlock, base)) - 4};

struct World {
    Fake framework, server, director, kid, scene, system, viewer, globals, hood, message, standard;
    Fake nodes[kNodes], shapes[kShapes], geometries[kMeshes], builderFaces[kMeshes];
    BuilderBlock builders[kMeshes];
    unsigned nextNode, nextShape, nextGeometry, nextBuilder;
    float viewport[16];
} gw;

uint32_t SystemService(Fake &, const uint32_t *a)
{
    void **const out = Arg<void *>(a[2]);
    Fake *answer = a[0] == kServerId ? &gw.server : nullptr;
    *out = answer;
    if (answer) ++answer->refs;
    return answer != nullptr;
}

uint32_t ClassObject(Fake &, const uint32_t *a)
{
    void *answer = nullptr;
    Fake *counted = nullptr;
    switch (a[0]) {
    case 0x65245517: counted = &gw.nodes[gw.nextNode++ % kNodes]; answer = counted; break;
    case 0xfc6eb1f7: counted = &gw.shapes[gw.nextShape++ % kShapes]; answer = counted; break;
    case 0x7ba3838c: counted = &gw.geometries[gw.nextGeometry++ % kMeshes]; answer = counted; break;
    case 0x9bffc10d: {
        BuilderBlock &b = gw.builders[gw.nextBuilder++ % kMeshes];
        counted = &b.base;
        answer = &b;
        break;
    }
    default: break;
    }
    *Arg<void *>(a[2]) = answer;
    if (!counted) return 0;
    ++counted->refs;
    return 1;
}

// The node's children: value[0] of them; GetChildren's range starts at the kid.
uint32_t NodeChildren(Fake &, const uint32_t *a)
{
    uint32_t *const out = Arg<uint32_t>(a[0]);
    out[0] = drawfx::P(&gw.kid);
    out[1] = drawfx::P(&gw.kid);
    out[2] = 0;
    return a[0];
}
uint32_t NodeRemove(Fake &self, const uint32_t *)
{
    if (self.value[0]) --self.value[0];
    return 0;
}
uint32_t NodeHas(Fake &self, const uint32_t *) { return self.value[0] != 0 ? 0xabcd0001u : 0xabcd0000u; }

// The shape's render info: eight words, the part count (value[0]) at +0x10.
uint32_t ShapeInfo(Fake &self, const uint32_t *a)
{
    uint32_t *const out = Arg<uint32_t>(a[0]);
    for (unsigned i = 0; i < 8; ++i) out[i] = 0x5100 + i;
    out[4] = self.value[0];
    return a[0];
}
uint32_t ShapeAdd(Fake &self, const uint32_t *)
{
    ++self.value[0];
    return 1;
}
uint32_t ShapeRemove(Fake &self, const uint32_t *)
{
    if (self.value[0]) --self.value[0];
    return 1;
}

uint32_t Viewport(Fake &, const uint32_t *a)
{
    std::memcpy(Arg<float>(a[0]), gw.viewport, sizeof gw.viewport);
    return a[0];
}

void *__cdecl StandDirector()
{
    drawfx::Note("director", 0);
    return &gw.director;
}
void __cdecl StandLayerTag(nGZSceneGraph::cICompositionTreeNode *node, uint32_t tag)
{
    drawfx::Note("layer tag", {drawfx::Ptr(node), tag});
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameFree(void *p) { ::operator delete(p); }

struct Stands {
    shape::StandIn director{0x1ae18du, &GZCOM, &StandDirector};
    shape::StandIn layerTag{0xaeb070u, &nGZSceneGraph::SetLayerTagInTree, &StandLayerTag};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameFree{0x82540fu, shape::CodeOf(&GameFree)};
};

// The neighbourhood's cell size and counts: exact products (even and odd), halves, fractions.
void DrawHood(std::mt19937 &rng)
{
    static const float kScales[] = {10.0f, 1.0f, 0.5f, 2.5f, 0.3f, 7.25f, 0.0f};
    const float scale = kScales[rng() % 7];
    gw.hood.ReturnsFloat(50, rng() % 8 == 0 ? float(rng() % 1000) / 7.0f : scale);
    gw.hood.Returns(52, rng() % 6 == 0 ? 0u : 1 + rng() % 256);
    gw.hood.Returns(53, rng() % 6 == 0 ? 1u : 1 + rng() % 256);
}

void DrawViewport(std::mt19937 &rng)
{
    std::uniform_real_distribution<float> d(-2.0f, 2.0f);
    for (unsigned i = 0; i < 16; ++i) gw.viewport[i] = rng() % 3 == 0 ? (i % 5 == 0 ? 1.0f : 0.0f) : d(rng);
    if (rng() % 3 == 0) {
        for (unsigned i = 0; i < 16; ++i) gw.viewport[i] = i % 5 == 0 ? 1.0f : 0.0f;
        gw.viewport[3] = float(int(rng() % 9) - 4);
        gw.viewport[7] = float(int(rng() % 9) - 4);
        gw.viewport[0] = 2.0f / float(1 + rng() % 1024);
        gw.viewport[5] = -2.0f / float(1 + rng() % 768);
    }
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed * 31u + 5u);
    gw.framework.Reset<kFramework>(500);
    gw.framework.On(5, &SystemService);
    gw.server.Reset<kServer>(501);
    gw.director.Reset<kDirector>(502);
    gw.director.On(3, &ClassObject);
    gw.kid.Reset<kUnknown>(503);
    gw.scene.Reset<kScene>(504);
    gw.viewer.Reset<kViewer>(505);
    gw.viewer.On(141, &Viewport);
    gw.scene.Returns(18, static_cast<const void *>(&gw.viewer));
    gw.system.Reset<kSystem>(506);
    gw.system.Returns(33, static_cast<const void *>(&gw.scene));
    gw.globals.Reset<kGlobals>(507);
    gw.hood.Reset<kHood>(508);
    gw.globals.Returns(6, static_cast<const void *>(&gw.hood));
    gw.message.Reset<kUnknown>(509);
    gw.standard.Reset<kUnknown>(510);
    if (seed % 3 != 0) gw.message.AddFace(c3DUIManager::kIidMessage, gw.standard);
    for (unsigned i = 0; i < kNodes; ++i) {
        Fake &n = gw.nodes[i];
        n.Reset<kNode>(600 + i);
        n.On(42, &NodeChildren);
        n.On(46, &NodeRemove);
        n.On(52, &NodeHas);
        n.value[0] = rng() % 4;
    }
    for (unsigned i = 0; i < kShapes; ++i) {
        Fake &s = gw.shapes[i];
        s.Reset<kShape>(610 + i);
        s.On(41, &ShapeAdd);
        s.On(42, &ShapeRemove);
        s.On(52, &ShapeInfo);
        s.value[0] = rng() % 3;
    }
    for (unsigned i = 0; i < kMeshes; ++i) {
        gw.geometries[i].Reset<kGeometry>(620 + i);
        BuilderBlock &b = gw.builders[i];
        gw.builderFaces[i].Reset<kBuilder>(630 + i);
        gw.builderFaces[i].Embed(&b);
        b.vbptr = kBuilderBases;
        b.pad[0] = b.pad[1] = 0;
        b.base.Reset<kGeometryBuilder>(640 + i);
    }
    gw.nextNode = gw.nextShape = gw.nextGeometry = gw.nextBuilder = 0;
    DrawHood(rng);
    DrawViewport(rng);
    cells.Set(kFrameworkCell, &gw.framework);
    cells.Set(kServerCell, &gw.server);
    cells.Set(kSingletonCell, &gw.globals);
    cells.Set(kSystemCell, &gw.system);
    cells.Set(kSceneCell, &gw.scene);
}

void NoteFakes()
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = "fake refs";
    for (Fake *f : {&gw.framework, &gw.server, &gw.director, &gw.kid, &gw.scene, &gw.system, &gw.viewer, &gw.globals,
                    &gw.hood, &gw.message, &gw.standard})
        c.words.push_back(uint32_t(f->refs));
    for (unsigned i = 0; i < kNodes; ++i) c.words.push_back(uint32_t(gw.nodes[i].refs));
    for (unsigned i = 0; i < kShapes; ++i) c.words.push_back(uint32_t(gw.shapes[i].refs));
    for (unsigned i = 0; i < kMeshes; ++i) {
        c.words.push_back(uint32_t(gw.geometries[i].refs));
        c.words.push_back(uint32_t(gw.builders[i].base.refs));
        c.words.push_back(uint32_t(gw.builderFaces[i].refs));
    }
    drawfx::gLog.push_back(std::move(c));
}

// The object word by word (the vtables and the vector's pointers left out: the vector is noted by its counts), then
// the records.
void NoteObject(void *o)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = "object";
    drawfx::Words(c.words, o, 8, "--uauuuu");
    const auto *const records = reinterpret_cast<const std::vector<ConstRec> *>(Bytes(o) + 0x20);
    c.words.push_back(uint32_t(records->size()));
    c.words.push_back(uint32_t(records->capacity()));
    drawfx::Words(c.words, Bytes(o) + 0x2c, 4, "a");
    drawfx::gLog.push_back(std::move(c));
    for (const ConstRec &r : *records) {
        drawfx::Call e;
        e.note = "record";
        drawfx::Words(e.words, &r, 7, "u");
        drawfx::Words(e.words, &r.radius, 4, "u");
        e.words.push_back(uint32_t(r.material.size()));
        e.words.push_back(uint32_t(r.material.capacity()));
        drawfx::gLog.push_back(std::move(e));
        sgfx::NoteText("material", r.material.c_str());
    }
}

const char *const kMaterials[] = {"", "lotview_arrow", "a material name longer than fifteen characters", "x",
                                  "fifteen chars!!", "sixteen chars!!!"};

float RandomCoord(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0.0f;
    case 1: return float(int(rng() % 41) - 20);
    default: return std::uniform_real_distribution<float>(-50.0f, 50.0f)(rng);
    }
}

void AddRecord(void *o, std::mt19937 &rng)
{
    float start[3] = {RandomCoord(rng), RandomCoord(rng), RandomCoord(rng)};
    float end[3] = {RandomCoord(rng), RandomCoord(rng), RandomCoord(rng)};
    switch (rng() % 5) {
    case 0: end[2] = start[2]; break;                          // equal heights
    case 1: end[0] = start[0], end[1] = start[1]; break;       // zero plan length
    case 2: end[1] = start[1], end[2] = start[2]; break;       // straight along x
    default: break;
    }
    static const float kAngles[] = {0.0f, 30.0f, 45.0f, -20.0f, 89.0f, 90.0f};
    const float angle = rng() % 4 ? kAngles[rng() % 6] : std::uniform_real_distribution<float>(-80.0f, 80.0f)(rng);
    const float radius = rng() % 5 ? std::uniform_real_distribution<float>(0.01f, 2.0f)(rng) : 0.0f;
    const uint32_t sides = rng() % 9;
    const uint32_t segments = 1 + rng() % 6;
    const char *material = kMaterials[rng() % 6];
    drawfx::Note("add", {sides, segments});
    Virtual<7, void>(o, static_cast<const float *>(start), end[0], end[1], end[2], material, radius, sides, segments,
                     angle);
}

struct Run {
    void *o;

    void Query(std::mt19937 &rng, unsigned face)
    {
        static const uint32_t kIids[] = {1u, c3DUIManager::kIid, c3DUIManager::kIidMessage, 0u, 0x2c9a6251u};
        const uint32_t iid = kIids[rng() % 5];
        void *out = reinterpret_cast<void *>(uintptr_t(0x13579bdf));
        const bool nullOut = rng() % 6 == 0;
        const uint32_t r = Virtual<0, uint32_t>(Bytes(o) + face, iid, nullOut ? nullptr : &out) & 0xff;
        drawfx::Note("query", {face, iid, r, nullOut ? 0u : (out == reinterpret_cast<void *>(uintptr_t(0x13579bdf))
                                                                ? 1u
                                                                : drawfx::Ptr(out))});
    }

    void Step(std::mt19937 &rng)
    {
        const unsigned what = rng() % 30;
        if (what < 2) {
            drawfx::Note("init", Virtual<3, uint32_t>(o) & 0xff);
        } else if (what < 4) {
            for (Fake &n : gw.nodes) n.value[0] = rng() % 3;
            drawfx::Note("shutdown", Virtual<4, uint32_t>(o) & 0xff);
        } else if (what < 6) {
            for (Fake &s : gw.shapes) s.value[0] = rng() % 3;
            Virtual<5, void>(o);
            drawfx::Note("clear props", 0);
        } else if (what < 8) {
            Virtual<6, void>(o);
            drawfx::Note("begin build", 0);
        } else if (what < 13) {
            const unsigned n = 1 + rng() % 3;
            for (unsigned i = 0; i < n; ++i) AddRecord(o, rng);
        } else if (what < 17) {
            Virtual<8, void>(o);
            drawfx::Note("build props", 0);
        } else if (what < 21) {
            DrawHood(rng);
            DrawViewport(rng);
            const float centre[3] = {RandomCoord(rng), RandomCoord(rng), RandomCoord(rng)};
            const int32_t x = int32_t(rng() % 800) - 20, y = int32_t(rng() % 600) - 20;
            const int32_t w = int32_t(rng() % 300), h = int32_t(rng() % 200);
            const int32_t radius = rng() % 4 == 0 ? 0 : int32_t(rng() % 30);
            const char *material = kMaterials[rng() % 6];
            Virtual<9, void>(o, centre, x, y, w, h, radius, material);
            drawfx::Note("show overlay", {uint32_t(x), uint32_t(y), uint32_t(w), uint32_t(h), uint32_t(radius)});
        } else if (what < 23) {
            Virtual<10, void>(o);
            drawfx::Note("hide overlay", 0);
        } else if (what < 24) {
            drawfx::Note("building", Virtual<11, uint32_t>(o) & 0xff);
        } else if (what < 26) {
            Query(rng, rng() % 2 ? 4 : 0);
        } else if (what < 28) {
            void *const message = rng() % 5 == 0 ? nullptr : &gw.message;
            drawfx::Note("message", Virtual<3, uint32_t>(Bytes(o) + 4, message) & 0xff);
        } else if (rng() % 2) {
            const uint32_t added = Virtual<1, uint32_t>(o);
            const uint32_t released = Virtual<2, uint32_t>(o);
            drawfx::Note("addref, release", {added, released});
        } else {
            // receiver: our cIGZMessageTarget2 face (+4), slots 1 AddRef and 2 Release (the adjustor thunks)
            const uint32_t added = Virtual<1, uint32_t>(Bytes(o) + 4);
            const uint32_t released = Virtual<2, uint32_t>(Bytes(o) + 4);
            drawfx::Note("face addref, release", {added, released});
        }
    }
};

void RunLife(difftest::Context &ctx, uint32_t seed, bool original, std::mt19937 &rng)
{
    difftest::AllocationCounter counter;
    void *o;
    const bool viaFactory = seed % 4 == 0;
    if (viaFactory) {
        o = original ? ctx.Original<void *(__cdecl *)()>(0x37ab30)() : static_cast<void *>(c3DUIManager::Create());
        // The bytes neither constructor writes (the padding after +0x15 and +0x1c), set alike.
        for (uint32_t at : {0x16u, 0x17u, 0x1du, 0x1eu, 0x1fu}) Bytes(o)[at] = uint8_t(rng());
    } else {
        o = ::operator new(kSize);
        for (uint32_t i = 0; i < kSize; ++i) Bytes(o)[i] = uint8_t(rng());
        void *const r = original ? ctx.Original<void *(__thiscall *)(void *)>(0x378a70)(o)
                                 : static_cast<void *>(c3DUIManager::Construct(o, nullptr));
        drawfx::Note("constructed", uint32_t(Bytes(r) - Bytes(o)));
    }
    drawfx::Note("made", drawfx::Ptr(o));
    // Message ids (the class adds none; the test does, so that Init and Shutdown walk them).
    if (seed % 3 == 1) {
        auto *const ids = reinterpret_cast<std::set<uint32_t> *>(Bytes(o) + 0xc);
        const unsigned n = 1 + rng() % 3;
        for (unsigned i = 0; i < n; ++i) ids->insert(0x1000u + rng() % 8);
    }
    Run run{o};
    NoteObject(o);
    Virtual<1, uint32_t>(o);
    const unsigned steps = 4 + rng() % 30;
    for (unsigned i = 0; i < steps; ++i) {
        sgfx::MarkStep(ctx, "step");
        run.Step(rng);
        NoteObject(o);
    }
    sgfx::MarkStep(ctx, "delete");
    const unsigned end = rng() % 3;
    if (end == 0) {
        drawfx::Note("released", Virtual<2, uint32_t>(o));
    } else if (end == 1 || viaFactory) {
        void *const result = Virtual<12, void *>(o, 1u); // receiver: the deleting destructor
        drawfx::Note("deleted", uint32_t(Bytes(result) - Bytes(o)));
    } else {
        void *const result = Virtual<12, void *>(o, 0u); // the destructor alone
        drawfx::Note("destroyed", uint32_t(Bytes(result) - Bytes(o)));
        drawfx::Words(drawfx::gLog.emplace_back().words, o, 1, "-");
        ::operator delete(o);
    }
    NoteFakes();
    counter.Stop();
    drawfx::Note("heap", {uint32_t(counter.Blocks()), uint32_t(counter.Bytes())});
}

} // namespace

// Verifies: the factory 0x37ab30, the constructor 0x378a70, the destructor 0x378b90 with the deleting destructor
// 0x378c80, QueryInterface 0x37abd0, Init 0x37aba0, Shutdown 0x37ac50, ClearProps 0x37a390, BeginBuild 0x379780,
// AddConstRec 0x3795c0 (with ConstRec's copy 0x378960 and the range destroy 0x378610), BuildProps 0x37a610 (with
// ControlPoints 0x37a3f0 and Tube 0x3797a0), ShowOverlay 0x378ca0 (with CornerArc 0x37a910), HideOverlay 0x37ac10,
// DoMessage 0x37a590 and the +4 face's QueryInterface thunk 0x37abf9 (the shared slots reached through both tables).
DIFF_TEST(sg_3d_ui_manager_life, 0x37a610)
{
    Stands stands;
    uint32_t current = 0;
    sgfx::CheckSides(
        ctx, "3d ui manager", 1500,
        [&](uint32_t seed, drawfx::Cells &cells) {
            current = seed;
            Build(seed, cells);
        },
        [&](bool original, std::mt19937 &rng) {
            RunLife(ctx, current, original, rng);
            ++ctx.cases;
        });
}

namespace {

// ControlPoints, Tube and CornerArc called directly.
void RunGeometry(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    const float kNan = std::bit_cast<float>(0x7fc00000u);
    // ControlPoints.
    for (unsigned i = 0; i < 6; ++i) {
        ConstRec r{};
        for (float &v : r.start) v = RandomCoord(rng);
        for (float &v : r.end) v = RandomCoord(rng);
        switch (rng() % 6) {
        case 0: r.end[2] = r.start[2]; break;
        case 1: r.end[0] = r.start[0], r.end[1] = r.start[1]; break;
        case 2: r.end[2] = std::nextafter(r.start[2], 1e9f); break;
        case 3: r.start[rng() % 3] = kNan; break;
        default: break;
        }
        r.angle = rng() % 3 ? float(int(rng() % 181) - 90) : std::uniform_real_distribution<float>(-89.0f, 89.0f)(rng);
        float first[3] = {1.0f, 2.0f, 3.0f}, second[3] = {4.0f, 5.0f, 6.0f};
        if (original)
            ctx.Original<void(__stdcall *)(const ConstRec *, float *, float *)>(0x37a3f0)(&r, first, second);
        else
            c3DUIManager::ControlPoints(&r, first, second);
        drawfx::Call c;
        c.note = "control points";
        drawfx::Words(c.words, first, 3, "u");
        drawfx::Words(c.words, second, 3, "u");
        drawfx::gLog.push_back(std::move(c));
    }
    // Tube.
    for (unsigned i = 0; i < 3; ++i) {
        float p[4][3];
        const unsigned shapeKind = rng() % 4;
        for (auto &q : p)
            for (float &v : q) v = RandomCoord(rng);
        if (shapeKind == 0) {
            // A straight tube along one axis: the frame's normal is zero.
            const unsigned axis = rng() % 3;
            for (unsigned k = 0; k < 4; ++k)
                for (unsigned j = 0; j < 3; ++j) p[k][j] = j == axis ? float(k) * 3.0f : 1.0f;
        } else if (shapeKind == 1) {
            p[3][0] = p[0][0], p[3][1] = p[0][1], p[3][2] = p[0][2];
        }
        alignas(8) uint8_t object[kSize];
        std::memset(object, 0xcd, sizeof object);
        const uint32_t base = rng() % 3 == 0 ? 0u : rng() % 500;
        std::memcpy(object + 0x18, &base, 4);
        const int32_t index = rng() % 4 == 0 ? int32_t(rng()) : int32_t(rng() % 12);
        const float radius = rng() % 5 ? std::uniform_real_distribution<float>(0.01f, 3.0f)(rng) : 0.0f;
        const uint32_t sides = rng() % 10;
        const uint32_t segments = 1 + rng() % 7;
        BuilderBlock &b = gw.builders[0];
        auto *const builder = reinterpret_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(&b);
        if (original)
            ctx.Original<void(__thiscall *)(void *, int32_t, const float *, const float *, const float *, const float *,
                                            float, uint32_t, uint32_t, void *)>(0x3797a0)(
                object, index, p[0], p[1], p[2], p[3], radius, sides, segments, builder);
        else
            reinterpret_cast<c3DUIManager *>(object)->Tube(index, p[0], p[1], p[2], p[3], radius, sides, segments,
                                                           builder);
        drawfx::Call c;
        c.note = "tube";
        drawfx::Words(c.words, object, kSize / 4, "u");
        drawfx::gLog.push_back(std::move(c));
    }
    // CornerArc.
    for (unsigned i = 0; i < 4; ++i) {
        DrawViewport(rng);
        const float corner[3] = {RandomCoord(rng), RandomCoord(rng), 1.0f};
        const float r = rng() % 4 == 0 ? 0.0f : float(rng() % 40) + (rng() % 2 ? 0.5f : 0.0f);
        const uint32_t kind = rng() % 4 == 0 ? rng() % 9 : (rng() % 4 == 3 ? 4u : rng() % 3);
        std::vector<UIVec3> out;
        if (rng() % 2) out.push_back(UIVec3{9.0f, 8.0f, 7.0f});
        if (original)
            ctx.Original<void(__cdecl *)(const float *, float, uint32_t, const float *, std::vector<UIVec3> *)>(
                0x37a910)(corner, r, kind, gw.viewport, &out);
        else
            c3DUIManager::CornerArc(corner, r, kind, gw.viewport, &out);
        drawfx::Call c;
        c.note = "corner arc";
        c.words.push_back(kind);
        c.words.push_back(uint32_t(out.size()));
        drawfx::Words(c.words, out.data(), uint32_t(out.size() * 3), "u");
        drawfx::gLog.push_back(std::move(c));
    }
}

} // namespace

// Verifies: ControlPoints 0x37a3f0, Tube 0x3797a0 and CornerArc 0x37a910 on inputs the life test does not reach.
DIFF_TEST(sg_3d_ui_manager_geometry, 0x3797a0)
{
    Stands stands;
    sgfx::CheckSides(
        ctx, "3d ui geometry", 2000, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
        [&](bool original, std::mt19937 &rng) {
            RunGeometry(ctx, original, rng);
            ++ctx.cases;
        });
}
