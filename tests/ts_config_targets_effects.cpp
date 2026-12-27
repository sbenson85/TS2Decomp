// Differential tests of cTSConfigTargets' settings watch and post-processing shape (lane 261217u;
// src/ts/cTSConfigTargets.h), against the image:
//   StartWatching 0xcd6cf0, AddPostProcessingShape 0xd0a2e0, RemovePostProcessingShape 0xd0a240, SetBloomParams 0xd0a5f0,
//   SetVignetteParams 0xd0a820, SetFilmGrainParam 0xd0a6c0, SetLetterboxParam 0xd0a770.
// Each side runs its body on a block laid out as the object (no virtual call is made on it), with seeded members; the
// framework, the class factory, the scene, shapes, material manager and attributes are logging fakes; every word of the
// object and every reference count is compared afterwards.
//
// Stood in on both sides, each logging its arguments: FindNodeOfKindByName 0xae7820 (finds the planted shape or not),
// MakeBoxMesh 0xaef5b0, GetCachedQueriedObject 0xae8900 (the material manager) and GZCOM 0x1ae18d, each verified on its
// own.
//
// Narrowings (the game always has them): StartWatching with the framework answering the settings, and
// AddPostProcessingShape with the class factory making both objects; the original uses each unchecked (ORIGINAL-BUG in src).
#include "ts_config_fx.h"

#include "misc/UtilitiesE.h"
#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cMaterialManager.h"
#include "sg/cSubsetBindingIterator.h"
#include "ts/cTSConfigTargets.h"

#include <algorithm>

namespace {

using namespace configfx;
using T = cTSConfigTargets;

constexpr auto kManagerSlots = Table<5>({{4, {4, Ret::Int, true, "AddNotification", "auaa"}}});
constexpr drawfx::Iface kManager = MakeIface("cIGZPropertyManagerString", kManagerSlots);
constexpr auto kComSlots = Table<4>({{3, {3, Ret::Int, true, "GetClassObject", "uua"}}});
constexpr drawfx::Iface kCom = MakeIface("cIGZCOM", kComSlots);
constexpr auto kNodeSlots = Table<95>({{7, {3, Ret::Int, true, "SetAttribute", "uua"}},
                                       {19, {1, Ret::Int, true, "SetTag", "s"}},
                                       {34, {0, Ret::Int, true, "GetParent", ""}},
                                       {45, {1, Ret::Int, true, "AddChild", "a"}},
                                       {46, {1, Ret::Int, true, "RemoveChild", "a"}},
                                       {94, {1, Ret::Int, true, "AddShape", "a"}}});
constexpr drawfx::Iface kNode = MakeIface("cIShapeRefNode", kNodeSlots);
constexpr auto kShapeSlots = Table<55>({{34, {2, Ret::Int, true, "BindMaterial", "ss"}},
                                        {41, {2, Ret::Int, true, "AddPart", "au"}},
                                        {54, {2, Ret::Int, true, "GetSubsetBindings", "as"}}});
constexpr drawfx::Iface kShape = MakeIface("cIShape", kShapeSlots);
constexpr auto kIteratorSlots = Table<8>({{4, {1, Ret::Int, true, "IsEqual", "a"}}, {5, {1, Ret::Int, true, "Get", "a"}}});
constexpr drawfx::Iface kIterator = MakeIface("cISubsetBindingIterator", kIteratorSlots);
constexpr auto kMaterialsSlots = Table<34>({{25, {2, Ret::Int, true, "Reset", "su"}}, {33, {2, Ret::Int, true, "GetInfo", "au"}}});
constexpr drawfx::Iface kMaterials = MakeIface("cIMaterialManager", kMaterialsSlots);
constexpr auto kAttributesSlots = Table<13>({{6, {0, Ret::Int, true, "IsEmpty", ""}},
                                             {12, {3, Ret::Int, true, "FindAttribute", "asu"}}});
constexpr drawfx::Iface kAttributes = MakeIface("cIMaterialAttributes", kAttributesSlots);

struct World {
    Fake framework, manager, com, scene, parent, shapeRef, shape, mesh, cursor, begin, end, materials, attributes;
    bool found = false;                           // the shape is in the scene
    bool bound = false;                           // the material is bound: the cursor is not at the end
    bool hasAttributes = false;                   // the bound material has parsed attributes
    nGZSceneGraph::AttributeRef parameters[4] = {}; // by effect, what the attributes answer
};
World w;
constexpr const char *kParameterNames[4] = {"cameraBloom", "cameraVignette", "camerafilmgrain", "cameraletterbox"};
constexpr uint32_t kParameterWidths[4] = {16, 12, 4, 4};

uint32_t AddNotification(Fake &, const uint32_t *a)
{
    NoteKey(a[2]);
    NoteValue("default", a[3]);
    return 1;
}
uint32_t GetClassObject(Fake &, const uint32_t *a)
{
    if (a[0] == 0x65245517 && a[1] == 0xa516cd10) return Answer(w.shapeRef, At(a[2]));
    if (a[0] == 0xfc6eb1f7 && a[1] == 0x3c6eb1f0) return Answer(w.shape, At(a[2]));
    return 0;
}
uint32_t SetAttribute(Fake &, const uint32_t *a)
{
    sgfx::NoteBody("value", At(a[2]));
    return 1;
}
uint32_t GetSubsetBindings(Fake &, const uint32_t *a)
{
    const nGZSceneGraph::SubsetBindingRange range = {reinterpret_cast<nGZSceneGraph::cISubsetBindingIterator *>(&w.cursor),
                                                     reinterpret_cast<nGZSceneGraph::cISubsetBindingIterator *>(&w.begin),
                                                     reinterpret_cast<nGZSceneGraph::cISubsetBindingIterator *>(&w.end)};
    ++w.cursor.refs, ++w.begin.refs, ++w.end.refs;
    std::memcpy(At(a[0]), &range, sizeof(range));
    return 0;
}
uint32_t IsEqual(Fake &, const uint32_t *a) { return At(a[0]) == &w.end && !w.bound; }
uint32_t GetBinding(Fake &, const uint32_t *a)
{
    const nGZSceneGraph::cSubsetBinding binding = {reinterpret_cast<const char *>(uintptr_t(1)), 0x1234567, 2, 3};
    std::memcpy(At(a[0]), &binding, sizeof(binding));
    return a[0];
}
uint32_t GetInfo(Fake &, const uint32_t *a)
{
    const nGZSceneGraph::MaterialInfo info = {"material", &w.mesh, w.hasAttributes ? &w.attributes : nullptr, 5, 6};
    std::memcpy(At(a[0]), &info, sizeof(info));
    return a[0];
}
uint32_t FindAttribute(Fake &, const uint32_t *a)
{
    nGZSceneGraph::AttributeRef found = {};
    for (unsigned i = 0; i < 4; ++i)
        if (!std::strcmp(static_cast<const char *>(At(a[1])), kParameterNames[i])) found = w.parameters[i];
    std::memcpy(At(a[0]), &found, sizeof(found));
    return a[0];
}

bool __cdecl StandFindNode(const char *name, nGZSceneGraph::cICompositionTreeNode *node, int32_t skip, uint32_t iid, void **out)
{
    sgfx::NoteText("find", name);
    drawfx::Note("find in", {drawfx::Ptr(node), uint32_t(skip), iid, uint32_t(*out == nullptr)});
    return w.found && Answer(w.shapeRef, out);
}
nGZSceneGraph::cIGeometryNode **__cdecl StandMakeBox(nGZSceneGraph::cIGeometryNode **out, const float *low, const float *high)
{
    for (const float *corner : {low, high})
        for (unsigned i = 0; i < 3; ++i) drawfx::NoteFloat("box", corner[i]);
    Answer(w.mesh, out);
    return out;
}
void *__cdecl StandMaterials() { return &w.materials; }
void *__cdecl StandCom() { return &w.com; }

void Build(uint32_t, drawfx::Cells &)
{
    MakeFramework(w.framework, 800);
    w.manager.Reset<kManager>(801);
    w.manager.On(4, &AddNotification);
    gServices[{0x0ac1887e, 0x6bb22f38}] = &w.manager;
    w.com.Reset<kCom>(802);
    w.com.On(3, &GetClassObject);
    w.scene.Reset<kNode>(803);
    w.parent.Reset<kNode>(804);
    w.shapeRef.Reset<kNode>(805);
    w.shapeRef.Returns(34, &w.parent);
    w.shapeRef.On(7, &SetAttribute);
    w.shape.Reset<kShape>(806);
    w.shape.On(54, &GetSubsetBindings);
    w.mesh.Reset<kUnknown>(807);
    w.cursor.Reset<kIterator>(808);
    w.cursor.On(4, &IsEqual);
    w.cursor.On(5, &GetBinding);
    w.begin.Reset<kIterator>(809);
    w.end.Reset<kIterator>(810);
    w.materials.Reset<kMaterials>(811);
    w.materials.On(33, &GetInfo);
    w.attributes.Reset<kAttributes>(812);
    w.attributes.On(12, &FindAttribute);
}

struct Scope : GameScope {
    shape::StandIn find{0xae7820, &nGZSceneGraph::FindNodeOfKindByName, &StandFindNode};
    shape::StandIn box{0xaef5b0, &nGZSceneGraph::MakeBoxMesh, &StandMakeBox};
    shape::StandIn materials{0xae8900, &GetCachedQueriedObject, &StandMaterials};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    Scope() : GameScope(w.framework) {}
};

// The object's block: the members seeded, the rest a pattern that must stay.
struct Target {
    alignas(T) uint8_t block[T::kSize];

    explicit Target(std::mt19937 &rng)
    {
        std::memset(block, 0xcd, sizeof(block));
        drawfx::AddRange(block, sizeof(block), 0x7a000000);
        (*this)->mScene = Chance(rng, 6) ? nullptr : reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(&w.scene);
        (*this)->mWatching = Chance(rng, 3) ? uint8_t(1 + rng() % 2) : 0;
        for (int32_t &index : (*this)->mIndices) index = Chance(rng, 4) ? -1 : int32_t(rng() % 5);
        w.found = rng() % 2 != 0;
    }
    T *operator->() { return reinterpret_cast<T *>(block); }
    // Runs the image's body at `rva`, or ours.
    template <class Ours, class... Args> void Run(bool original, uint32_t rva, Ours ours, Args... args)
    {
        if (original) reinterpret_cast<void(__thiscall *)(void *, Args...)>(GameAddress<void>(rva))(block, args...);
        else (reinterpret_cast<T *>(block)->*ours)(args...);
        drawfx::Note("scene", drawfx::Ptr((*this)->mScene));
        std::vector<uint32_t> words;
        drawfx::Words(words, block, T::kSize / 4, "uuu-u");
        for (const uint32_t word : words) drawfx::Note("word", word);
        NoteRefs({&w.framework, &w.manager, &w.com, &w.scene, &w.parent, &w.shapeRef, &w.shape, &w.mesh, &w.cursor,
                  &w.begin, &w.end, &w.materials, &w.attributes});
    }
};

// The low corner of the game's box, which the game's start-up (0x140e70) sets to the high one negated.
struct BoxCorner {
    float *const low = GameAddress<float>(0x1107d1c);
    const std::array<float, 3> before{low[0], low[1], low[2]};
    BoxCorner() { GameAddress<void __cdecl()>(0x140e70)(); }
    ~BoxCorner() { std::copy(before.begin(), before.end(), low); }
    BoxCorner(const BoxCorner &) = delete;
    BoxCorner &operator=(const BoxCorner &) = delete;
};

float RandomFloat(std::mt19937 &rng) { return float(int32_t(rng() % 4001) - 2000) / 128.0f; }

} // namespace

DIFF_TEST(TS_ConfigTargets_StartWatching, 0xcd6cf0)
{
    Scope scope;
    sgfx::CheckSides(ctx, "start watching", 40, &Build, [](bool original, std::mt19937 &rng) {
        Target target(rng);
        target.Run(original, 0xcd6cf0, &T::StartWatching);
        target.Run(original, 0xcd6cf0, &T::StartWatching); // nothing the second time
    });
}

DIFF_TEST(TS_ConfigTargets_AddPostProcessingShape, 0xd0a2e0)
{
    Scope scope;
    const BoxCorner corner;
    sgfx::CheckSides(ctx, "add shape", 600, &Build, [](bool original, std::mt19937 &rng) {
        Target target(rng);
        w.bound = !Chance(rng, 6);
        w.hasAttributes = !Chance(rng, 6);
        w.attributes.Returns(6, Chance(rng, 6) ? 0x101u : 0xffffff00u); // whether it is empty: the low byte
        for (unsigned i = 0; i < 4; ++i)
            w.parameters[i] = {Chance(rng, 4) ? nullptr : "found", rng() % 20,
                               Chance(rng, 4) ? 1u + rng() % 16 : kParameterWidths[i], rng()};
        target.Run(original, 0xd0a2e0, &T::AddPostProcessingShape);
    });
}

DIFF_TEST(TS_ConfigTargets_RemovePostProcessingShape, 0xd0a240)
{
    Scope scope;
    sgfx::CheckSides(ctx, "remove shape", 60, &Build, [](bool original, std::mt19937 &rng) {
        Target target(rng);
        target.Run(original, 0xd0a240, &T::RemovePostProcessingShape);
    });
}

DIFF_TEST(TS_ConfigTargets_SetBloomParams, 0xd0a5f0)
{
    Scope scope;
    sgfx::CheckSides(ctx, "bloom", 120, &Build, [](bool original, std::mt19937 &rng) {
        Target target(rng);
        const float a = RandomFloat(rng), b = RandomFloat(rng), c = RandomFloat(rng), d = RandomFloat(rng);
        target.Run(original, 0xd0a5f0, &T::SetBloomParams, a, b, c, d);
    });
}

DIFF_TEST(TS_ConfigTargets_SetVignetteParams, 0xd0a820)
{
    Scope scope;
    sgfx::CheckSides(ctx, "vignette", 120, &Build, [](bool original, std::mt19937 &rng) {
        Target target(rng);
        const float a = RandomFloat(rng), b = RandomFloat(rng), c = RandomFloat(rng);
        target.Run(original, 0xd0a820, &T::SetVignetteParams, a, b, c);
    });
}

DIFF_TEST(TS_ConfigTargets_SetFilmGrainParam, 0xd0a6c0)
{
    Scope scope;
    sgfx::CheckSides(ctx, "film grain", 120, &Build, [](bool original, std::mt19937 &rng) {
        Target target(rng);
        target.Run(original, 0xd0a6c0, &T::SetFilmGrainParam, RandomFloat(rng));
    });
}

DIFF_TEST(TS_ConfigTargets_SetLetterboxParam, 0xd0a770)
{
    Scope scope;
    sgfx::CheckSides(ctx, "letterbox", 120, &Build, [](bool original, std::mt19937 &rng) {
        Target target(rng);
        target.Run(original, 0xd0a770, &T::SetLetterboxParam, RandomFloat(rng));
    });
}
