// Differential tests for cTSUIThumbnailFactorySceneBased (src/ui/cTSUIThumbnailFactorySceneBased.h), lane 261222zz. Its base
// class and the picture records: ui_thumbnail_factory.cpp.
//
// The class is abstract, so each side's constructor builds one on raw memory, and the functions run through copies of its
// vtables on three routes: the original's constructor and tables, ours (the constructor and the compiler's tables), and the
// game's tables with the hook rows in (tests/hooked_table.h: the adapters). In the copies AddSubject (slot 12, pure) and the
// slots a test names are the test's fake, so a slot that calls others is compared by those calls. The outside is recording
// fakes (tests/drawfx_core.h) answering from a script seeded with the case; a byte answer has junk in its high bytes. A log
// holds what the calls asked of the outside, the object's fields, and each fake's reference count after the object is gone.
//
// Stood in for on both sides (each verified by its own tests): GZCOM 0x1ae18d, GrowByShapeBounds 0xae7d00, ForEachShapeBind
// 0xaed420, AttachAnimation 0xae1f50, ParseKey 0xae6e60, FindGeometryWithSubset 0x3ab2b0, SlaveSubsets 0x3aafa0,
// FindObjectDesignMode 0x3ab990, GetPixelFormatForColorType 0x18a7f0.
//
// Narrowings (what the callers and the engine's classes guarantee, and what no caller can see):
// - 0x7cb6eb ApplyContextMaterials, 0x7cba31 UpdateAnimation, 0x7cbd67 ReadBackPixels, 0x7cc088 SetUpScene, 0x7cc350
//   LoadViewer, 0x7cc8a3 RenderFrame, 0x7cc98a UpdateViewport: constant getters that change nothing are not compared one by
//   one because the original asks again where ours caches the answer. The texture manager's GetTexture (slot 23), the
//   target's GetDeviceTexture (8) and its size (17, 18), the viewer's GetTargetSize (110), the anim manager's Timer (14), a
//   list's name, item names and count (12, 22, 26), the context's materials (3, 4) and a material's names. 0x7cc088
//   SetUpScene asks for the target's size once without using it, 0x7cc8a3 RenderFrame for the device texture; ours do not.
// - 0x7cc350 LoadViewer: kQuietCounts omits all AddRef/Release call ordering in LoadViewer (old and new viewer as well as
//   the list, the scene resource and its copy), comparing only that every final refcount comes out the same (ours releases
//   each where its scope ends). Item names are not null.
// - 0x7cbd67 ReadBackPixels: the buffer class (0xc470d325) always makes a buffer, and the picture's size is not negative.
// - 0x7ccab9 PlaceModel: with a model to place there is a transform node (SetUpScene made both), as the original assumes.
//   0x7cc350 likewise with a viewer found.
// - 0x7cc98a UpdateViewport, 0x7cc350: neither the target nor the picture is empty: SetUpScene, their only source, gets the
//   sizes of a created texture and a size from the context or the defaults (128).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "hooked_table.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "cas/cTSModelMaterialEntry.h"
#include "gz/GraphicServices.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cMemBlock.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cChoreoHandler.h"
#include "sg/cDataListExtension.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cShapeRefNode.h"
#include "sg/cViewerRefNodeImpl.h"
#include "ui/cTSUIThumbnailFactorySceneBased.h"

#include <array>
#include <bit>
#include <cfloat>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using Scene = cTSUIThumbnailFactorySceneBased;
using nGZSceneGraph::cICompositionTreeNode;
using U = uint32_t;

const vtpair::Entry kPairs[] = {
    {"cTSUIThumbnailFactorySceneBased", Scene::kVTable, &Scene::OwnVTable},
    {"cTSUIThumbnailFactorySceneBased_factory", Scene::kFactoryVTable, &Scene::OwnFactoryVTable},
};
REGISTER_VT_PAIRS(kPairs);

// The class with its fields in reach.
struct Peek : Scene {
    bool AddSubject(uint32_t, uint32_t) override { return false; }
    using Scene::mAnimManager;
    using Scene::mAnimTimer;
    using Scene::mAppliedMaterials;
    using Scene::mChoreoQueue;
    using Scene::mContext;
    using Scene::mDefaultHeight;
    using Scene::mDefaultWidth;
    using Scene::mLightNodes;
    using Scene::mModel;
    using Scene::mModelSize;
    using Scene::mPictureRect;
    using Scene::mScene;
    using Scene::mTarget;
    using Scene::mTransform;
    using Scene::mViewer;
};
static_assert(sizeof(Peek) == sizeof(Scene));

// ---- the fakes' interfaces ----

struct Used {
    unsigned slot;
    const char *name;
    const char *kinds;
};
constexpr unsigned CountWords(const char *kinds)
{
    unsigned n = 0;
    for (; *kinds; ++kinds)
        if (*kinds < '0' || *kinds > '9') ++n;
    return n;
}
template <size_t N> constexpr std::array<Slot, N> Slots(std::initializer_list<Used> used, bool unknown)
{
    std::array<Slot, N> out{};
    for (Slot &s : out) s = Slot{0, Ret::Int, false, "", ""};
    if (unknown) {
        out[0] = Slot{2, Ret::Int, true, "QueryInterface", "ua"};
        out[1] = Slot{0, Ret::Int, true, "AddRef", ""};
        out[2] = Slot{0, Ret::Int, true, "Release", ""};
    }
    for (const Used &u : used) out[u.slot] = Slot{uint8_t(CountWords(u.kinds)), Ret::Int, true, u.name, u.kinds};
    return out;
}
#define FAKE_IFACE_OF(id, count, unknown, ...)                                                                       \
    constexpr auto id##Slots = Slots<count>({__VA_ARGS__}, unknown);                                                 \
    constexpr Iface id = {#id, count, id##Slots.data(), false, drawfx::kTestTable}
#define FAKE_IFACE(id, count, ...) FAKE_IFACE_OF(id, count, true, __VA_ARGS__)
// An interface whose cIGZUnknown is a virtual base: its first slots are its own.
#define FAKE_VB_IFACE(id, count, ...) FAKE_IFACE_OF(id, count, false, __VA_ARGS__)

// Every node of the scene: composition, transform, scene, viewer and shape reference nodes (no slot means two things here).
FAKE_IFACE(kNode, 147, {15, "Clone", "uuaa"}, {21, "GetFirstExtension", ""}, {22, "AddExtension", "a"}, {34, "GetParent", ""},
           {38, "GetNextSibling", ""}, {42, "GetChildren", "a"}, {45, "AddChild", "a"}, {46, "RemoveChild", "a"},
           {49, "GetFlags", ""}, {53, "GetLocalTransform", "a"}, {64, "SetTranslation", "F3"}, {65, "SetRotation", "F4"},
           {91, "SetClearInfo", "W7"}, {93, "GetShapes", "a"}, {94, "SetTexture", "u"}, {95, "SetTextureByName", "aa"},
           {97, "SetRenderType", "u"}, {109, "GetHandleTexture", ""}, {110, "GetTargetSize", "a"}, {123, "Render", ""},
           {124, "ResizeEntries", "u"}, {125, "SetEntryPlacement", "uF7"}, {128, "SetViewport", "uffff"},
           {130, "SetFixedAspect", "ub"}, {131, "SetPixelAspect", "uf"}, {132, "SetPerspective", "uf"},
           {134, "SetNearFar", "uff"}, {139, "GetEntry", "u"});
FAKE_IFACE(kCom, 13, {3, "GetClassObject", "uua"});
FAKE_IFACE(kTextures, 30, {17, "FindOrLoad", "s"}, {18, "AddRefId", "u"}, {19, "ReleaseId", "u"}, {23, "GetTexture", "u"},
           {25, "Has", "s"});
FAKE_IFACE(kTarget, 16, {6, "IsCreated", ""}, {8, "GetDeviceTexture", "u"}, {13, "Clear", "aF4fu"});
FAKE_IFACE(kDeviceTexture, 20, {17, "GetWidth", "u"}, {18, "GetHeight", "u"});
FAKE_IFACE(kContext, 21, {3, "GetMaterialCount", ""}, {4, "GetMaterialAt", "u"}, {19, "GetWidth", ""}, {20, "GetHeight", ""});
FAKE_IFACE(kSystem, 104, {26, "FindAnimation", "sab"}, {47, "GetLightRigManager", ""}, {49, "GetLightingManager", ""},
           {75, "CapturePostEffects", "rar"});
FAKE_IFACE(kRigs, 20, {8, "LoadRig", "s"}, {13, "GetRigRoot", "s"});
FAKE_IFACE(kLighting, 46, {25, "LightSettings", ""});
FAKE_IFACE(kLightSettings, 11, {9, "Apply", "a"});
FAKE_IFACE(kBound, 40, {39, "GetBoundBox", "a"});
FAKE_IFACE(kManager, 54, {3, "GetResource", "W4uauu"});
FAKE_IFACE(kExtension, 27, {20, "GetNext", ""});
FAKE_IFACE(kShape, 60, {53, "MaterialNameOf", "s"});
FAKE_IFACE(kBuffer, 40, {3, "Init", "uuuu"}, {6, "Lock", "u"}, {7, "Unlock", "u"}, {34, "GetColorSurfaceBits", ""},
           {35, "GetColorSurfaceStride", ""});
FAKE_IFACE(kMaterial, 14, {3, "GetMaterialBase", ""}, {6, "GetSubsetName", "a"});
FAKE_IFACE(kMaterialBase, 20, {13, "GetName", ""});
FAKE_IFACE(kUnknownBase, 3, {0, "QueryInterface", "ua"});
FAKE_VB_IFACE(kList, 27, {12, "GetListName", ""}, {22, "GetItemName", "u"}, {26, "GetCount", ""});
FAKE_VB_IFACE(kAnimManager, 19, {0, "SetTimer", "a"}, {2, "Update", "bb"}, {6, "AddQueue", "a"}, {14, "Timer", ""});
FAKE_VB_IFACE(kAnimTimer, 19, {0, "Start", ""}, {4, "Update", ""}, {11, "GetTicks", ""});
FAKE_VB_IFACE(kQueue, 85, {0, "Stop", "b"}, {11, "DeactivateAll", ""}, {17, "AddHandler", "a"}, {30, "SetSkipFlag", "u"},
              {40, "CollectIKTargets", "b"});
FAKE_VB_IFACE(kOpaque, 1, {0, "none", ""}); // a handler, an animation: only handed on
// The object's own slots a test puts fakes in.
FAKE_IFACE(kSelf, 35, {12, "AddSubject", "uu"}, {13, "RemoveSubject", "uu"}, {14, "SetUpScene", ""}, {15, "CleanUpScene", ""},
           {16, "RenderFrame", "ua"}, {17, "ReadBackPixels", "ua"}, {18, "UpdateViewport", ""}, {19, "SetModel", "aa"},
           {20, "PlaceModel", "aa"}, {28, "UpdateAnimation", ""}, {29, "ApplyMaterial", "aSS"}, {31, "RestoreMaterials", ""},
           {34, "GetRenderType", ""});

// The getters the header comment lists.
bool IsQuiet(const drawfx::Call &c)
{
    const auto is = [&](const Iface &iface, std::initializer_list<unsigned> slots) {
        if (c.iface != &iface) return false;
        for (const unsigned slot : slots)
            if (c.slot == slot) return true;
        return false;
    };
    return is(kTextures, {23}) || is(kTarget, {8}) || is(kDeviceTexture, {17, 18}) || is(kNode, {110}) ||
           is(kAnimManager, {14}) || is(kList, {12, 22, 26}) || is(kContext, {3, 4}) || is(kMaterial, {3, 6}) ||
           is(kMaterialBase, {13});
}

// ---- the world ----

constexpr uint32_t kTextureManagerCell = 0x10f8f94, kStateServiceCell = 0x10cc458, kSgSystemCell = 0x10cc29c,
                   kManagerCell = 0x10cc2d8;
constexpr uint32_t kTargetId = 0x77;
constexpr uint32_t kOtherIid = 0x1234;
constexpr unsigned kNodes = 7, kShapes = 4, kLists = 3, kItems = 4;

const int32_t kVirtualBases[2] = {0, 0xc}; // the virtual base is 0xc from the vbptr

// An object of an interface with cIGZUnknown (or cIExtension) as a virtual base: two faces, a fake each.
struct VbFake {
    Fake face, unknown;
    struct {
        const void *table;
        const int32_t *bases;
        uint32_t pad[2];
        const void *unknownTable;
    } object;

    template <const Iface &I> void Reset(uint32_t id)
    {
        face.Reset<I>(id);
        unknown.Reset<kUnknownBase>(id + 1);
        object.bases = kVirtualBases;
        object.pad[0] = object.pad[1] = 0;
        face.Embed(&object.table);
        unknown.Embed(&object.unknownTable);
        drawfx::AddRange(&object, sizeof(object), 0x60000000 | id << 8);
    }
    template <class T> T *As() { return reinterpret_cast<T *>(&object); }
};

struct World {
    std::mt19937 args;   // the call's arguments and the state
    std::mt19937 script; // the fakes' answers, in call order

    Fake self, com, textures, target, deviceTexture, context, state, system, rigs, lighting, lightSettings, bound, manager, format,
        extension[kLists], shape[kShapes], buffer, material[3], materialBase[3];
    Fake scene, transform, viewer, loadedViewer, model, otherModel, rig, rigCopy, resource, resourceCopy, parent, geometry,
        node[kNodes]; // kNode
    VbFake list[kLists], animManager, animTimer, queue, handler[2], animation, instance;

    void *shapes[kShapes + 1];
    uint32_t nodeShapes[kNodes + 1][2]; // which of `shapes` a node has: from, to
    uint8_t entry[2][0xd0];
    uint32_t targetSize[3];
    float box[6], transformWords[7];
    uint32_t deviceSize[2];
    uint8_t pixels[64];
    const char *listName[kLists];
    const char *itemName[kLists][kItems];
    uint32_t itemCount[kLists];
    const char *shapeSubset[kShapes], *shapeMaterial[kShapes];
    const char *subsetName[3], *materialName[3];
    std::vector<const char *> slaves;

    alignas(8) uint8_t object[sizeof(Scene)];
    void *primary[35], *face[10];
    void *out;

    Peek *peek() { return reinterpret_cast<Peek *>(object); }

    uint32_t Below(uint32_t n) { return args() % n; }
    bool Chance(uint32_t percent) { return args() % 100 < percent; }
    template <class T, size_t N> T Of(const T (&list_)[N]) { return list_[args() % N]; }
    Fake *Or(Fake &fake, uint32_t percentNull) { return Chance(percentNull) ? nullptr : &fake; }
    float Real(float low, float high) { return low + (high - low) * float(args() % 100001) / 100000.0f; }
    // A byte answer with junk above it.
    uint32_t Truth(uint32_t percent)
    {
        static const uint32_t yes[] = {1, 0x101, 0xab01}, no[] = {0, 0x100, 0xcafe0000};
        const bool answer = script() % 100 < percent;
        const uint32_t junk = script() % 3;
        return answer ? yes[junk] : no[junk];
    }
};
World gW;

cICompositionTreeNode *Node(Fake *fake) { return reinterpret_cast<cICompositionTreeNode *>(fake); }
template <class T> T *To(Fake *fake) { return reinterpret_cast<T *>(fake); }
template <class T> T &At(uint32_t address) { return *reinterpret_cast<T *>(uintptr_t(address)); }

bool Yes(uint32_t answer) { return (answer & 0xff) != 0; }
void Give(uint32_t out, Fake &fake)
{
    ++fake.refs;
    At<void *>(out) = &fake;
}
void Give(uint32_t out, VbFake &fake)
{
    ++fake.unknown.refs;
    At<void *>(out) = &fake.object;
}
template <class F> uint32_t GiveIf(uint32_t percent, uint32_t out, F &fake)
{
    const uint32_t answer = gW.Truth(percent);
    if (Yes(answer)) Give(out, fake);
    return answer;
}
uint32_t Hash(const char *text)
{
    if (text == nullptr) return 0;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 16777619u;
    return h | 1;
}

// A node's own state: value[0] its first child, [1] the next sibling, [2] its flags, [3] its number for nodeShapes, [4] its
// first extension.
void ResetNode(Fake &n, uint32_t id)
{
    n.Reset<kNode>(id);
    n.value[3] = kNodes;
    n.Returns(34, &gW.parent);
    n.On(21, [](Fake &self, const uint32_t *) { return self.value[4]; });
    n.On(38, [](Fake &self, const uint32_t *) { return self.value[1]; });
    n.On(42, [](Fake &self, const uint32_t *a) {
        const uint32_t range[3] = {self.value[0], self.value[0], 0};
        std::memcpy(&At<uint32_t>(a[0]), range, sizeof(range));
        return a[0];
    });
    n.On(49, [](Fake &self, const uint32_t *) { return self.value[2]; });
    n.On(53, [](Fake &, const uint32_t *a) {
        std::memcpy(&At<float>(a[0]), gW.transformWords, sizeof(gW.transformWords));
        return a[0];
    });
    n.On(93, [](Fake &self, const uint32_t *a) {
        const uint32_t *const s = gW.nodeShapes[self.value[3]];
        void *const range[3] = {gW.shapes + s[0], gW.shapes + s[0], gW.shapes + s[1]};
        std::memcpy(&At<void *>(a[0]), range, sizeof(range));
        return a[0];
    });
}
void ResetViewer(Fake &v, uint32_t id)
{
    ResetNode(v, id);
    v.AddFace(nGZSceneGraph::cViewerRefNodeImpl::kIid, v);
    v.Returns(109, gW.Or(gW.target, 10));
    v.On(110, [](Fake &, const uint32_t *a) {
        std::memcpy(&At<uint32_t>(a[0]), gW.targetSize, sizeof(gW.targetSize));
        return a[0];
    });
    v.On(139, [](Fake &self, const uint32_t *) { return shape::P(gW.entry[&self == &gW.viewer ? 0 : 1]); });
}

const char *const kSubsets[] = {"body", "trim", "a subset name longer than fifteen"};
const char *const kMaterialNames[] = {"chair_body_red", "a##b_trim_blue_x", "plain", "", "null_trim", "a_NuLl_material_of_a_shape",
                                      "one_two_three_four_five_six"};

void BuildNodes()
{
    ResetNode(gW.scene, 300);
    ResetNode(gW.transform, 301);
    ResetViewer(gW.viewer, 302);
    ResetViewer(gW.loadedViewer, 303);
    ResetNode(gW.model, 304);
    ResetNode(gW.otherModel, 305);
    ResetNode(gW.rig, 306);
    ResetNode(gW.rigCopy, 307);
    ResetNode(gW.resource, 308);
    ResetNode(gW.resourceCopy, 309);
    ResetNode(gW.parent, 310);
    ResetNode(gW.geometry, 311);
    for (unsigned i = 0; i < kNodes; ++i) {
        ResetNode(gW.node[i], 320 + i);
        gW.node[i].value[2] = gW.Chance(40) ? 0xf4 : gW.args() & ~4u;
        gW.node[i].value[3] = i;
        const uint32_t from = gW.Below(kShapes + 1);
        gW.nodeShapes[i][0] = from;
        gW.nodeShapes[i][1] = from + gW.Below(kShapes + 1 - from);
        if (gW.Chance(50)) gW.node[i].AddFace(nGZSceneGraph::cIShapeRefNode::kIid, gW.node[i]);
    }
    // A tree under node 0: each other node is the last child of an earlier one.
    for (unsigned i = 1; i < kNodes; ++i) {
        Fake *parent = &gW.node[gW.Below(i)];
        uint32_t *link = &parent->value[0];
        while (*link != 0) link = &At<Fake>(*link).value[1];
        *link = shape::P(&gW.node[i]);
    }
    gW.rigCopy.value[0] = gW.Chance(80) ? shape::P(&gW.node[0]) : 0;
    gW.rigCopy.value[2] = gW.Chance(30) ? 4 : 0xfb;
    gW.resourceCopy.value[0] = gW.Chance(90) ? shape::P(&gW.loadedViewer) : 0;
    if (gW.Chance(10)) gW.loadedViewer.faceCount = 0;
    gW.rig.On(15, [](Fake &, const uint32_t *a) { return GiveIf(85, a[2], gW.rigCopy); });
    gW.resource.On(15, [](Fake &, const uint32_t *a) { return GiveIf(90, a[2], gW.resourceCopy); });
    for (float &w : gW.transformWords) w = gW.Real(-10, 10);
    for (uint8_t(&entry)[0xd0] : gW.entry) {
        for (uint8_t &b : entry) b = 0x5c;
        const float fov = gW.Real(0.1f, 2.5f);
        std::memcpy(entry + 0x3c, &fov, 4);
        for (unsigned i = 0; i < 7; ++i) {
            const float w = gW.Real(-1, 1);
            std::memcpy(entry + 0x58 + 4 * i, &w, 4);
        }
    }

    for (unsigned i = 0; i < kShapes; ++i) {
        gW.shape[i].Reset<kShape>(340 + i);
        gW.shapes[i] = &gW.shape[i];
        gW.shapeSubset[i] = gW.Of(kSubsets);
        gW.shapeMaterial[i] = gW.Of(kMaterialNames);
        gW.shape[i].On(53, [](Fake &self, const uint32_t *a) {
            const uint32_t k = self.id - 340;
            const char *const subset = &At<const char>(a[0]);
            return std::strcmp(subset, gW.shapeSubset[k]) == 0 ? shape::P(gW.shapeMaterial[k]) : 0u;
        });
    }
}

void BuildLists()
{
    static const char *const names[] = {"thumbnailExtension", "thumbnailExtension", "thumbnailExtension", "ThumbnailExtension",
                                        "thumbnail", nullptr};
    static const char *const items[] = {"front_cres", "a_FRONT_view_cres", "side", "SIDE_of_a_long_name_CRES", "back_cres",
                                        "a_cres_not_at_the_end", ""};
    for (unsigned i = 0; i < kLists; ++i) {
        gW.extension[i].Reset<kExtension>(350 + i);
        gW.extension[i].value[0] = i;
        gW.extension[i].Returns(20, i + 1 < kLists ? &gW.extension[i + 1] : nullptr);
        gW.extension[i].On(0, [](Fake &self, const uint32_t *a) {
            return a[0] == nGZSceneGraph::cIDataListExtension::kIid ? GiveIf(85, a[1], gW.list[self.value[0]]) : 0u;
        });
        gW.list[i].Reset<kList>(360 + 2 * i);
        gW.list[i].face.value[0] = i;
        gW.listName[i] = gW.Of(names);
        gW.itemCount[i] = gW.Below(kItems + 1);
        for (const char *&item : gW.itemName[i]) item = gW.Of(items);
        gW.list[i].face.On(12, [](Fake &self, const uint32_t *) { return shape::P(gW.listName[self.value[0]]); });
        gW.list[i].face.On(22, [](Fake &self, const uint32_t *a) {
            const uint32_t k = self.value[0];
            return a[0] < gW.itemCount[k] ? shape::P(gW.itemName[k][a[0]]) : 0u;
        });
        gW.list[i].face.On(26, [](Fake &self, const uint32_t *) { return gW.itemCount[self.value[0]]; });
    }
}

void BuildWorld(uint32_t seed)
{
    gW.args.seed(seed);
    gW.script.seed(seed * 7919 + 1);
    gW.out = nullptr;
    drawfx::AddRange(gW.object, sizeof(gW.object), 0x71000000);
    drawfx::AddRange(&gW.out, 4, 0x72000000);
    drawfx::AddRange(gW.pixels, sizeof(gW.pixels), 0x74000000);

    static const uint32_t targetSizes[] = {64, 128, 256, 512, 1024, 100, 1};
    gW.deviceSize[0] = gW.Of(targetSizes);
    gW.deviceSize[1] = gW.Of(targetSizes);
    for (uint32_t &w : gW.targetSize) w = 1 + gW.Below(2048);
    if (gW.Chance(5)) gW.targetSize[gW.Below(2)] = 0x80000001u + gW.Below(100); // unsigned
    static const float corners[] = {-FLT_MAX, FLT_MAX, 0.0f, -0.0f};
    for (float &w : gW.box) w = gW.Chance(4) ? gW.Of(corners) : gW.Real(-3, 3);
    if (gW.Chance(70))
        for (unsigned i = 0; i < 3; ++i) gW.box[i + 3] = gW.box[i] + gW.Real(0, 4);

    gW.com.Reset<kCom>(200);
    gW.com.On(3, [](Fake &, const uint32_t *a) {
        switch (a[0]) {
        case 0x25232b11: return GiveIf(92, a[2], gW.scene);
        case 0xdca76dbb: return GiveIf(92, a[2], gW.viewer);
        case 0x65246462: return GiveIf(92, a[2], gW.transform);
        case 0x5afeef66: return GiveIf(85, a[2], gW.animManager);
        case 0xfafef2f2: return GiveIf(85, a[2], gW.animTimer);
        case 0xdaff3bda: return GiveIf(85, a[2], gW.queue);
        case 0xa9de6c9c: return GiveIf(85, a[2], gW.handler[0]);
        case 0x68ece76a: return GiveIf(85, a[2], gW.handler[1]);
        case 0xc470d325: return Give(a[2], gW.buffer), 1u;
        default: return Note("unexpected class", a[0]), 0u;
        }
    });
    gW.textures.Reset<kTextures>(201);
    gW.textures.On(17, [](Fake &, const uint32_t *) { return kTargetId; });
    gW.textures.On(25, [](Fake &, const uint32_t *) { return gW.Truth(90); });
    gW.textures.Returns(23, gW.Or(gW.target, 8));
    gW.target.Reset<kTarget>(202);
    gW.target.Returns(6, gW.Truth(90));
    gW.target.Returns(8, &gW.deviceTexture);
    gW.deviceTexture.Reset<kDeviceTexture>(203);
    gW.deviceTexture.Returns(17, gW.deviceSize[0]);
    gW.deviceTexture.Returns(18, gW.deviceSize[1]);
    static const uint32_t sizes[] = {0, 64, 128, 256, 300, 1000, 1, 2000};
    gW.context.Reset<kContext>(204);
    gW.context.Returns(19, gW.Of(sizes));
    gW.context.Returns(20, gW.Of(sizes));
    gW.context.Returns(3, gW.Below(4));
    gW.context.On(4, [](Fake &, const uint32_t *a) {
        return gW.materialName[a[0]] == nullptr ? 0u : shape::P(&gW.material[a[0]]);
    });
    for (unsigned i = 0; i < 3; ++i) {
        gW.material[i].Reset<kMaterial>(210 + i);
        gW.material[i].value[0] = i;
        gW.material[i].Returns(3, &gW.materialBase[i]);
        gW.material[i].On(6, [](Fake &self, const uint32_t *a) {
            ::new (&At<char>(a[0])) GZString(gW.subsetName[self.value[0]]);
            return a[0];
        });
        gW.materialBase[i].Reset<kMaterialBase>(214 + i);
        gW.subsetName[i] = gW.Of(kSubsets);
        gW.materialName[i] = gW.Chance(10) ? nullptr : gW.Of(kMaterialNames);
        gW.materialBase[i].Returns(13, gW.materialName[i]);
    }
    gW.slaves.clear();
    for (uint32_t n = gW.Below(4); n; --n) gW.slaves.push_back(gW.Of(kSubsets));

    gW.rigs.Reset<kRigs>(220);
    gW.rigs.Returns(13, gW.Or(gW.rig, 10));
    gW.lightSettings.Reset<kLightSettings>(221);
    gW.lighting.Reset<kLighting>(222);
    gW.lighting.Returns(25, &gW.lightSettings);
    // The two services' cells hold the same system in the game; two fakes show which one was asked.
    gW.state.Reset<kSystem>(223);
    gW.state.Returns(47, &gW.rigs);
    gW.state.On(26, [](Fake &, const uint32_t *a) { return GiveIf(85, a[1], gW.animation); });
    gW.state.On(75, [](Fake &, const uint32_t *a) {
        const auto &surface = At<nRZGraphic4::cMemBlockAsSurface>(a[1]);
        const nRZGraphic4::cMemBlockAsSurfaceImpl &impl = *surface.mImpl;
        Note("surface", {surface.mRefs, Ptr(impl.mBits), impl.mPitch, impl.mWidth, impl.mHeight, impl.mRefs,
                         Ptr(impl.mFormat)});
        return gW.Truth(80);
    });
    gW.system.Reset<kSystem>(224);
    gW.system.Returns(49, &gW.lighting);
    gW.bound.Reset<kBound>(225);
    gW.bound.On(39, [](Fake &, const uint32_t *a) {
        std::memcpy(&At<float>(a[0]), gW.box, sizeof(gW.box));
        return a[0];
    });
    gW.manager.Reset<kManager>(226);
    gW.manager.On(3, [](Fake &, const uint32_t *a) { return GiveIf(85, a[2], gW.resource); });
    gW.format.Reset<kUnknownBase>(228);
    gW.buffer.Reset<kBuffer>(227);
    gW.buffer.AddFace(cIGZBuffer::kIid, gW.buffer);
    gW.buffer.On(3, [](Fake &, const uint32_t *) { return gW.Truth(90); });
    gW.buffer.On(6, [](Fake &, const uint32_t *) { return gW.Truth(90); });
    gW.buffer.Returns(34, gW.pixels + 8);
    gW.buffer.Returns(35, 4 * gW.Below(1000));

    gW.animManager.Reset<kAnimManager>(230);
    gW.animTimer.Reset<kAnimTimer>(232);
    gW.animTimer.face.Returns(11, gW.args());
    if (gW.Chance(80)) gW.animManager.face.Returns(14, &gW.animTimer.object);
    gW.queue.Reset<kQueue>(234);
    gW.handler[0].Reset<kOpaque>(236);
    gW.handler[1].Reset<kOpaque>(238);
    gW.animation.Reset<kOpaque>(240);
    gW.instance.Reset<kOpaque>(242);
    BuildNodes();
    BuildLists();
}

// ---- stand-ins ----

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gW.com); }
void __cdecl StandGrow(float *box, int32_t skipFlag, void *frame, void *node)
{
    Note("GrowByShapeBounds", {uint32_t(skipFlag), Ptr(frame), Ptr(node)});
    for (unsigned i = 0; i < 6; ++i) drawfx::NoteFloat("box", box[i]);
    if (gW.script() % 100 < 85) std::memcpy(box, gW.box, sizeof(gW.box));
}
void __cdecl StandBind(void *node, const char *material, const char *subset)
{
    Note("ForEachShapeBind", {Ptr(node), Hash(material), Hash(subset)});
}
U __cdecl StandAttach(void **out, void *target, void *scene, const void *placement, void *animation, int32_t now, int32_t start,
                      uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11, void *blend, uint32_t a13,
                      uint32_t a14, uint32_t a15, uint32_t a16, const uint32_t *a17, void *a18, void *a19, uint32_t a20,
                      uint32_t a21)
{
    Note("AttachAnimation", {Ptr(target), Ptr(scene), Ptr(placement), Ptr(animation), uint32_t(now), uint32_t(start), a7, a8,
                             a9, a10, a11, Ptr(blend), a13, a14, a15, a16, Ptr(a18), Ptr(a19), a20, a21, *out == nullptr});
    Note("placement", {a17[0], a17[1], a17[2], a17[3], a17[4], a17[5], a17[6]});
    if (gW.script() % 100 < 80) Give(shape::P(out), gW.instance);
    return gW.Truth(70);
}
U __cdecl StandParse(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    Note("ParseKey", {Hash(key), preset, Hash(ext), out->value, out->id, out->hash24, out->crc32});
    *out = {preset, Hash(key) ^ 1, Hash(key) ^ 2, Hash(key) ^ 3};
    return 1;
}
void *__cdecl StandFormat(uint32_t colorType)
{
    Note("GetPixelFormatForColorType", colorType);
    return &gW.format;
}
void *__cdecl StandGeometry(void *node, const cIGZString *subset)
{
    Note("FindGeometryWithSubset", {Ptr(node), Hash(subset->ToChar())});
    return gW.script() % 10 == 0 ? nullptr : &gW.geometry;
}
void __cdecl StandSlaves(void *geometry, const char *subset, DesignMode::SubsetList *out)
{
    Note("SlaveSubsets", {Ptr(geometry), Hash(subset), uint32_t(out->size())});
    for (const char *const slave : gW.slaves) out->push_back(cRZString(slave));
}
void *__cdecl StandFindObject(void *node, const cIGZString *subset)
{
    Note("FindObjectDesignMode", {Ptr(node), Hash(subset->ToChar())});
    const uint32_t k = gW.script() % (kShapes + 1);
    return k == kShapes ? nullptr : &gW.shape[k];
}
// The game's heap is ours, so either side's containers can be freed by the other.
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
void __cdecl GameDeleteUnsized(void *block) { ::operator delete(block); }

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn grow{0xae7d00, &nGZSceneGraph::GrowByShapeBounds, &StandGrow};
    shape::StandIn bind{0xaed420, &nGZSceneGraph::ForEachShapeBind, &StandBind};
    shape::StandIn attach{0xae1f50, &nGZSceneGraph::AttachAnimation, &StandAttach};
    shape::StandIn parse{0xae6e60, &StringKeyParser::ParseKey, &StandParse};
    shape::StandIn format{0x18a7f0, &nGZGraphic4::GetPixelFormatForColorType, &StandFormat};
    shape::StandIn geometry{0x3ab2b0, &DesignMode::FindGeometryWithSubset, &StandGeometry};
    shape::StandIn slaves{0x3aafa0, &DesignMode::SlaveSubsets, &StandSlaves};
    shape::StandIn find{0x3ab990, &DesignMode::FindObjectDesignMode, &StandFindObject};
};

// ---- the object ----

enum Route { kOriginal, kOurs, kHooked };
const char *const kRouteNames[] = {"original", "ours", "hooked"};
constexpr unsigned kSlots = 35, kFaceSlots = 10;

using Construct = void *(__thiscall *)(void *);

void BuildObject(difftest::Context &ctx, void *memory, Route route)
{
    std::memset(memory, 0x5e, sizeof(Scene));
    const auto constructor =
        route == kOurs ? reinterpret_cast<Construct>(const_cast<uint8_t *>(&cTSUIThumbnailFactorySceneBased_Constructor))
                       : ctx.Original<Construct>(0x7cb058);
    const void *const built = constructor(memory);
    const auto *const words = static_cast<const uint32_t *>(memory);
    const vtpair::Side side = route == kOurs ? vtpair::Side::Ours : vtpair::Side::Original;
    Note("constructed", {built == memory, vtpair::IsTableOf(words[0], side, Scene::kVTable),
                         vtpair::IsTableOf(words[4], side, Scene::kFactoryVTable)});
}

// Gives the object the copies of its route's tables, with the fake self in slot 12 and in `patched`.
void UseTables(void *memory, Route route, std::initializer_list<unsigned> patched)
{
    if (route == kHooked) {
        static const hookedtable::HookedTable primary{Scene::kVTable, kSlots}, face{Scene::kFactoryVTable, kFaceSlots};
        std::memcpy(gW.primary, primary.slots.data(), sizeof(gW.primary));
        std::memcpy(gW.face, face.slots.data(), sizeof(gW.face));
    } else {
        std::memcpy(gW.primary, *static_cast<void **>(memory), sizeof(gW.primary));
        std::memcpy(gW.face, static_cast<void **>(memory)[4], sizeof(gW.face));
    }
    gW.self.Reset<kSelf>(250);
    gW.self.On(12, [](Fake &, const uint32_t *) { return gW.Truth(80); });
    gW.self.On(14, [](Fake &, const uint32_t *) { return gW.Truth(80); });
    for (const unsigned slot : {16u, 17u})
        gW.self.On(slot, [](Fake &, const uint32_t *) { return gW.Truth(50); });
    gW.self.Returns(34, 0x5e17);
    gW.self.Embed(memory);
    gW.primary[12] = gW.self.etable[12];
    for (const unsigned slot : patched) gW.primary[slot] = gW.self.etable[slot];
    static_cast<void **>(memory)[0] = gW.primary;
    static_cast<void **>(memory)[4] = gW.face;
}

// Slot `slot` of the face at `face` of `object`.
template <class R = U, class... Args> R CallSlot(void *object, uint32_t face, int slot, Args... args)
{
    void *const self = static_cast<uint8_t *>(object) + face;
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(self))[slot](self, args...);
}

// Everything the object can hold, each with a chance of being missing.
void FillObject(void *memory)
{
    Peek &o = *static_cast<Peek *>(memory);
    o.mContext = To<cITSUIThumbnailFactoryContext>(gW.Or(gW.context, 10));
    o.mTransform = To<nGZSceneGraph::cITransformNode>(gW.Or(gW.transform, 10));
    o.mScene = To<nGZSceneGraph::cISceneNode>(gW.Or(gW.scene, 10));
    o.mModel = To<cICompositionTreeNode>(gW.Or(gW.model, 15));
    o.mViewer = To<nGZSceneGraph::cIViewerRefNode>(gW.Or(gW.viewer, 10));
    o.mTarget.mId = gW.Chance(85) ? kTargetId : nGZSceneGraph::cTextureHandle::kNone;
    if (gW.Chance(70)) o.mAnimManager = gW.animManager.As<nGZSceneDBAnim::cIAnimManager>();
    if (gW.Chance(70)) o.mAnimTimer = gW.animTimer.As<nGZSceneDBAnim::cIAnimTimer>();
    if (gW.Chance(70)) o.mChoreoQueue = gW.queue.As<nGZSceneDBAnim::cIChoreoQueue>();
    static const float sides[] = {0.0f, 0.00001f, 1.0f, 1.0f};
    for (float *side : {&o.mModelSize.x, &o.mModelSize.y, &o.mModelSize.z})
        *side = gW.Chance(25) ? gW.Of(sides) : gW.Real(0, 5);
    const auto left = static_cast<int32_t>(gW.Below(30)), top = static_cast<int32_t>(gW.Below(30));
    o.mPictureRect = {left, top, left + 1 + static_cast<int32_t>(gW.Below(500)), top + 1 + static_cast<int32_t>(gW.Below(500))};
    if (gW.Chance(30)) o.mDefaultWidth = 200, o.mDefaultHeight = 90;
    for (uint32_t n = gW.Below(4); n; --n) o.mLightNodes.insert(Node(&gW.node[gW.Below(kNodes)]));
    for (uint32_t n = gW.Below(4); n; --n) o.mAppliedMaterials.emplace_back(cRZString(gW.Of(kSubsets)), cRZString(gW.Of(kMaterialNames)));
}

void NoteObject(void *memory)
{
    Peek &o = *static_cast<Peek *>(memory);
    Note("object", {o.mRefCount, Ptr(o.mContext.Get()), Ptr(o.mTransform.Get()), Ptr(o.mScene.Get()), Ptr(o.mModel.Get()),
                    Ptr(o.mViewer.Get()), o.mTarget.mId, Ptr(o.mAnimManager.Get()), Ptr(o.mAnimTimer.Get()),
                    Ptr(o.mChoreoQueue.Get())});
    drawfx::NoteFloat("model x", o.mModelSize.x);
    drawfx::NoteFloat("model y", o.mModelSize.y);
    drawfx::NoteFloat("model z", o.mModelSize.z);
    Note("picture", {uint32_t(o.mPictureRect.left), uint32_t(o.mPictureRect.top), uint32_t(o.mPictureRect.right),
                     uint32_t(o.mPictureRect.bottom), uint32_t(o.mDefaultWidth), uint32_t(o.mDefaultHeight)});
    for (cICompositionTreeNode *const light : o.mLightNodes) Note("light", Ptr(light));
    for (const Scene::cAppliedMaterial &applied : o.mAppliedMaterials)
        Note("applied", {Hash(applied.mSubset.ToChar()), Hash(applied.mPrevious.ToChar())});
}

void NoteResult(uint32_t result)
{
    Note("result", result & 0xff);
    Note("out", Ptr(gW.out));
}
void NoteRefs()
{
    for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
}

enum Option : uint32_t { kQuietCounts = 1 }; // AddRef and Release not compared one by one

template <class Build, class Run>
std::pair<drawfx::Log, std::vector<std::string>> Side(uint32_t options, Build &&build, Run &&run)
{
    auto side = drawfx::Side(
        [&] {
            build();
            drawfx::gLog.clear();
        },
        run);
    std::vector<drawfx::Call> &calls = side.first;
    std::erase_if(calls, [&](const drawfx::Call &c) {
        const bool counted = c.iface && (c.iface->slots[1].name[0] == 'A' && c.iface->slots[1].name[1] == 'd') &&
                             (c.slot == 1 || c.slot == 2);
        return IsQuiet(c) || ((options & kQuietCounts) != 0 && counted);
    });
    return side;
}

// `call` makes the call and notes what it answered; every route's log must be the original's.
template <class Call>
void CompareRoutes(difftest::Context &ctx, const char *name, std::initializer_list<unsigned> patched, Call call,
                   uint32_t seeds, uint32_t options = 0)
{
    Stands stands;
    const auto side = [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return Side(
            options,
            [&] {
                BuildWorld(seed);
                cells.Set(kTextureManagerCell, &gW.textures);
                cells.Set(kStateServiceCell, &gW.state);
                cells.Set(kSgSystemCell, &gW.system);
                cells.Set(kManagerCell, gW.Or(gW.manager, 5));
                BuildObject(ctx, gW.object, route);
                UseTables(gW.object, route, patched);
                gW.peek()->mRefCount = 5;
                FillObject(gW.object);
            },
            [&] {
                call(route);
                NoteObject(gW.object);
                CallSlot(gW.object, 0, 7, 0u); // the destructor
                NoteRefs();
            });
    };
    // With no manager the persist cell is filled from the framework: none here.
    drawfx::Cells framework;
    framework.Set(0x10c9378, 0u);
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const auto original = side(kOriginal, seed);
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        for (const Route route : {kOurs, kHooked}) {
            const auto replaced = side(route, seed);
            if (!drawfx::Same(ctx, original.first, replaced.first, name, seed, replaced.second)) {
                ctx.Fail("%s: the %s route", name, kRouteNames[route]);
                return;
            }
        }
    }
}

// A member that is not a slot, by its hook row for every route but the original's.
template <class Fn> Fn Member(difftest::Context &ctx, Route route, uint32_t rva)
{
    return route == kOriginal ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(hookedtable::HookAt(rva)->replacement);
}

Fake *AnyModel()
{
    Fake *const models[] = {nullptr, &gW.model, &gW.otherModel, &gW.otherModel};
    return gW.Of(models);
}
uint32_t Iid() { return gW.Chance(85) ? cIGZBuffer::kIid : kOtherIid; }

} // namespace

// ---- construction ----

// The constructor, the destructor (0x7cb0f2), and the deleting destructor (0x7cb19f) in slot 7 and through Release.
DIFF_TEST(ThumbnailFactoryScene_Lifetime, 0x7cb058)
{
    Stands stands;
    const auto side = [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return Side(0, [&] {
            BuildWorld(seed);
            cells.Set(kTextureManagerCell, &gW.textures);
        }, [&] {
            void *const block = ::operator new(sizeof(Scene));
            drawfx::AddRange(block, sizeof(Scene), 0x73000000);
            BuildObject(ctx, block, route);
            const auto *const words = static_cast<const uint32_t *>(block);
            for (unsigned i = 5; i < 14; ++i) Note("built", {i, words[i]}); // the pointers and the target
            Note("built sizes", {words[0x54 / 4], words[0x58 / 4], words[0x60 / 4], words[0x64 / 4], words[0x68 / 4], words[0x6c / 4]});
            UseTables(block, route, {});
            FillObject(block);
            const uint32_t flags = gW.Below(4);
            const uint32_t how = gW.Below(3);
            shape::DeleteRecorder deletes;
            void *returned = nullptr;
            uint32_t released = 0;
            static_cast<Peek *>(block)->mRefCount = 1;
            deletes.Begin();
            if (how == 0) { // the destructor itself, as the subclasses' call it
                using Destruct = void(__thiscall *)(void *);
                if (route == kOurs) static_cast<Scene *>(block)->Scene::~Scene();
                else Member<Destruct>(ctx, route, 0x7cb0f2)(block);
            } else if (how == 1) {
                returned = CallSlot<void *>(block, 0, 7, flags);
            } else {
                released = CallSlot(block, 16, 2);
            }
            deletes.End();
            Note("deleted", {how, returned == block, released, uint32_t(deletes.Count())});
            for (int i = 0; i < deletes.Count(); ++i) Note("block", {deletes.At(i).block == block, deletes.At(i).size});
            NoteRefs();
            const bool kept = how == 0 || (how == 1 && (flags & 1) == 0);
            deletes.Release();
            if (kept) ::operator delete(block);
        });
    };
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const auto original = side(kOriginal, seed);
        for (const Route route : {kOurs, kHooked}) {
            const auto replaced = side(route, seed);
            if (!drawfx::Same(ctx, original.first, replaced.first, "Lifetime", seed, replaced.second)) return;
        }
    }
}

// The slots that do nothing or answer a constant (shared bodies, not hooked: docs/subsystems/ui-game.md).
DIFF_TEST(ThumbnailFactoryScene_SharedSlots, 0x72df74)
{
    CompareRoutes(ctx, "SharedSlots", {}, [](Route) {
        CallSlot(gW.object, 0, 13, gW.args(), gW.args());
        CallSlot(gW.object, 0, 32);
        CallSlot(gW.object, 0, 33);
        Note("render type", CallSlot(gW.object, 0, 34));
    }, 20);
}

// ---- the picture ----

DIFF_TEST(ThumbnailFactoryScene_Render, 0x7cbf2e)
{
    CompareRoutes(ctx, "Render", {13, 14, 15, 16}, [](Route) {
        NoteResult(CallSlot(gW.object, 16, 9, gW.args(), gW.args(), Iid(), &gW.out));
    }, 200);
}

DIFF_TEST(ThumbnailFactoryScene_SetUpScene, 0x7cc088)
{
    CompareRoutes(ctx, "SetUpScene", {15, 18}, [](Route) {
        if (gW.Chance(30)) { // exactly as wide as the target: the height is not recomputed (that can lose a pixel)
            gW.context.Returns(19, gW.deviceSize[0]);
            gW.context.Returns(20, 1 + gW.Below(1000));
        }
        NoteResult(CallSlot(gW.object, 0, 14));
    }, 2500);
}

DIFF_TEST(ThumbnailFactoryScene_CleanUpScene, 0x7ccd13)
{
    CompareRoutes(ctx, "CleanUpScene", {19, 31}, [](Route) { CallSlot(gW.object, 0, 15); }, 300);
}

DIFF_TEST(ThumbnailFactoryScene_RenderFrame, 0x7cc8a3)
{
    CompareRoutes(ctx, "RenderFrame", {17, 28, 34},
                  [](Route) { NoteResult(CallSlot(gW.object, 0, 16, Iid(), &gW.out)); }, 200);
}

DIFF_TEST(ThumbnailFactoryScene_ReadBackPixels, 0x7cbd67)
{
    CompareRoutes(ctx, "ReadBackPixels", {}, [](Route) {
        if (gW.Chance(8)) gW.target.Returns(8, 0u);
        NoteResult(CallSlot(gW.object, 0, 17, Iid(), &gW.out));
    }, 500);
}

// ---- the viewer ----

DIFF_TEST(ThumbnailFactoryScene_UpdateViewport, 0x7cc98a)
{
    CompareRoutes(ctx, "UpdateViewport", {}, [](Route) { NoteResult(CallSlot(gW.object, 0, 18)); }, 2000);
}

DIFF_TEST(ThumbnailFactoryScene_FrameModel, 0x7cba67)
{
    CompareRoutes(ctx, "FrameModel", {}, [](Route) { CallSlot(gW.object, 0, 22); }, 3000);
}

DIFF_TEST(ThumbnailFactoryScene_FrameModelFrom, 0x7cbbdd)
{
    CompareRoutes(ctx, "FrameModelFrom", {}, [](Route) {
        const float sides[] = {1.0f, -1.0f, 1.0f, -1.0f, 0.5f};
        CallSlot(gW.object, 0, 23, gW.Of(sides));
    }, 3000);
}

DIFF_TEST(ThumbnailFactoryScene_LoadViewer, 0x7cc350)
{
    CompareRoutes(ctx, "LoadViewer", {}, [](Route) {
        if (!gW.peek()->mTransform) gW.peek()->mTransform = To<nGZSceneGraph::cITransformNode>(&gW.transform);
        static const char *const texts[] = {"front", "Side", "back", "nowhere", "", nullptr, nullptr};
        gW.otherModel.value[4] = gW.Chance(92) ? shape::P(&gW.extension[0]) : 0;
        Fake *const node = gW.Or(gW.otherModel, 4);
        const char *const preferred = gW.Of(texts);
        NoteResult(CallSlot(gW.object, 0, 24, node, preferred, gW.Of(texts)));
    }, 4000, kQuietCounts);
}

// ---- the model ----

DIFF_TEST(ThumbnailFactoryScene_SetModel, 0x7ccd0e)
{
    CompareRoutes(ctx, "SetModel", {20}, [](Route) { CallSlot(gW.object, 0, 19, AnyModel(), gW.Or(gW.bound, 50)); }, 50);
}

DIFF_TEST(ThumbnailFactoryScene_PlaceModel, 0x7ccab9)
{
    CompareRoutes(ctx, "PlaceModel", {}, [](Route) {
        Fake *const model = AnyModel();
        if (model != nullptr && !gW.peek()->mTransform)
            gW.peek()->mTransform = To<nGZSceneGraph::cITransformNode>(&gW.transform);
        CallSlot(gW.object, 0, 20, model, gW.Or(gW.bound, 60));
    }, 4000);
}

DIFF_TEST(ThumbnailFactoryScene_SetModelRotation, 0x7cccb2)
{
    CompareRoutes(ctx, "SetModelRotation", {}, [](Route) {
        const float rotation[4] = {gW.Real(-1, 1), gW.Real(-1, 1), gW.Real(-1, 1), gW.Real(-1, 1)};
        CallSlot(gW.object, 0, 21, rotation);
    }, 100);
}

DIFF_TEST(ThumbnailFactoryScene_CubeAround, 0x19d690)
{
    using Fn = void(__thiscall *)(void *, const float *, float);
    std::mt19937 rng(1);
    const auto ours = reinterpret_cast<Fn>(hookedtable::HookAt(0x19d690)->replacement);
    for (unsigned i = 0; i < 2000; ++i) {
        float center[3], boxes[2][6];
        for (float &c : center) c = float(int32_t(rng())) / 1e7f;
        const float half = float(rng() % 1000) / 7.0f;
        ctx.Original<Fn>(0x19d690)(boxes[0], center, half);
        ours(boxes[1], center, half);
        ++ctx.cases;
        if (std::memcmp(boxes[0], boxes[1], sizeof(boxes[0])) != 0) {
            ctx.Fail("case %u: a corner differs", i);
            return;
        }
    }
}

// ---- lights ----

DIFF_TEST(ThumbnailFactoryScene_LoadLightRig, 0x7cb508)
{
    CompareRoutes(ctx, "LoadLightRig", {}, [](Route) { NoteResult(CallSlot(gW.object, 0, 25, "a rig")); }, 400);
}

DIFF_TEST(ThumbnailFactoryScene_CollectLightNodes, 0x7cb5d6)
{
    CompareRoutes(ctx, "CollectLightNodes", {}, [&](Route route) {
        Member<void(__thiscall *)(void *, void *)>(ctx, route, 0x7cb5d6)(gW.object, &gW.node[0]);
    }, 300);
}

// ---- animation ----

DIFF_TEST(ThumbnailFactoryScene_SetUpAnimation, 0x7cb1be)
{
    CompareRoutes(ctx, "SetUpAnimation", {}, [](Route) { NoteResult(CallSlot(gW.object, 0, 26)); }, 1500);
}

DIFF_TEST(ThumbnailFactoryScene_PlayAnimation, 0x7cb381)
{
    CompareRoutes(ctx, "PlayAnimation", {}, [](Route) {
        const cRZString name("an animation");
        NoteResult(CallSlot(gW.object, 0, 27, &name));
    }, 400);
}

DIFF_TEST(ThumbnailFactoryScene_UpdateAnimation, 0x7cba31)
{
    CompareRoutes(ctx, "UpdateAnimation", {}, [](Route) { NoteResult(CallSlot(gW.object, 0, 28)); }, 100);
}

// ---- materials ----

DIFF_TEST(ThumbnailFactoryScene_AppliedMaterial, 0x7cada4)
{
    using Fn = void *(__thiscall *)(void *, const cIGZString *, const cRZString *);
    Stands stands;
    for (const char *const subset : kSubsets) {
        for (const char *const material : kMaterialNames) {
            const cRZString a(subset), b(material);
            for (const Fn fn : {ctx.Original<Fn>(0x7cada4), reinterpret_cast<Fn>(hookedtable::HookAt(0x7cada4)->replacement)}) {
                alignas(8) uint8_t memory[sizeof(Scene::cAppliedMaterial)];
                std::memset(memory, 0x5e, sizeof(memory));
                const void *const built = fn(memory, &a, &b);
                auto &applied = *reinterpret_cast<Scene::cAppliedMaterial *>(memory);
                ++ctx.cases;
                if (built != memory || std::strcmp(applied.mSubset.ToChar(), subset) != 0 ||
                    std::strcmp(applied.mPrevious.ToChar(), material) != 0)
                    ctx.Fail("%s / %s: %s / %s", subset, material, applied.mSubset.ToChar(), applied.mPrevious.ToChar());
                applied.~cAppliedMaterial();
            }
        }
    }
}

DIFF_TEST(ThumbnailFactoryScene_FindBoundMaterial, 0x7cbf7f)
{
    using Fn = const char *(__thiscall *)(void *, void *, const char *);
    CompareRoutes(ctx, "FindBoundMaterial", {}, [&](Route route) {
        Fake *const node = gW.Or(gW.node[0], 5);
        const char *const subset = gW.Chance(5) ? nullptr : gW.Of(kSubsets);
        Note("material", Hash(Member<Fn>(ctx, route, 0x7cbf7f)(gW.object, node, subset)));
    }, 500);
}

DIFF_TEST(ThumbnailFactoryScene_ApplyMaterial, 0x7cb638)
{
    CompareRoutes(ctx, "ApplyMaterial", {}, [](Route) {
        for (uint32_t n = 1 + gW.Below(4); n; --n) {
            const cRZString subset(gW.Of(kSubsets)), material(gW.Of(kMaterialNames));
            NoteResult(CallSlot(gW.object, 0, 29, gW.Or(gW.node[gW.Below(kNodes)], 8), &subset, &material));
        }
    }, 600);
}

DIFF_TEST(ThumbnailFactoryScene_ApplyContextMaterials, 0x7cb6eb)
{
    CompareRoutes(ctx, "ApplyContextMaterials", {29}, [](Route) { NoteResult(CallSlot(gW.object, 0, 30)); }, 1500);
}

DIFF_TEST(ThumbnailFactoryScene_RestoreMaterials, 0x7cc944)
{
    CompareRoutes(ctx, "RestoreMaterials", {}, [](Route) { CallSlot(gW.object, 0, 31); }, 100);
}
