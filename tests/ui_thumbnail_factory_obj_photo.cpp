// Differential tests for the factories of src/ui/cTSUIThumbnailFactoryObjPhoto.h (a deck tile, an object, a neighbourhood
// decoration, the photo booth) and for the context (lane 261223f). Their base classes: ui_thumbnail_factory_scene.cpp and
// ui_thumbnail_factory.cpp.
//
// Each object is built on raw memory and its functions run through copies of its vtables on three routes: the original's
// constructor and tables, ours (the compiler's tables), and the game's tables with the hook rows in (tests/hooked_table.h:
// the adapters). In the copies the slots a test names are the test's fake, so a function that calls the base's slots is
// compared by those calls. The outside is recording fakes (tests/drawfx_core.h) answering from a script seeded with the
// case; a byte answer has junk in its high bytes. A log holds what the calls asked of the outside, the object's fields, and
// each fake's reference count after the object is gone.
//
// Stood in for on both sides (each verified by its own tests): GZCOM 0x1ae18d, FindNodeByName 0xae7490, SetBoundFlagInTree
// 0xaeb210, BindSubsetMaterial 0x3ad4a0, MakeQuadMesh 0xaf16f0, MakeQuadMeshXZ 0xaf1ad0, SetNodeTag 0xae78f0,
// SetLayerBitsInTree 0xaeb190, ScaleSkeleton 0xae3cd0, NextSkinExtension 0xaea060, LoadPersonPart 0xae97a0, AttachAnimation
// 0xae1f50, RenderGroupRegistry 0xaeb370, ApplyOutfitMorphs 0x3ad940, ParseKey 0xae6e60; the C runtime's clock() 0x1ba00b;
// and in the callers' tests the functions of this file tested on their own: GetDeckInfo 0x7355b8, NeedsShapeColorLight
// 0x73252c, AddShapeColorLight 0x732407, CopyOutfitSkins 0x3a9bd0.
//
// Narrowings (what the callers and the engine's classes guarantee, and what no caller can see):
// - 0x732588 RemoveSubject: a borrowed model that has an old parent is a cIObject: 0x732627 calls Show on it unchecked
//   (ORIGINAL-BUG in the source). AddSubject, which sets both, got the model as one.
// - 0x732407 AddShapeColorLight: the light node is made (0x732483 uses it unchecked) and there is a scene (0x7324ba:
//   SetUpScene made it before AddSubject runs).
// - 0x7326f2 AddSubject: with a selector there is a globals object (0x732dee uses it unchecked).
// - 0x73abe1 AddSubject: there is a globals object (0x73abf8 uses it unchecked).
// - 0x7357b9 AddSubject: the director makes every class asked for (0x7359ed on use the tile, the shape, the geometry node,
//   the mesh and the transform node unchecked).
// - 0x73c358 AddMaterial: the original leaves in al whether there was a material (0x73c3a9, 0x73c3ad); the interface returns
//   nothing and no caller looks, so it is not compared.
// - 0x73c47d SetModelName: the name is not null (tail jmp 0x73c482 forwards it to cRZString slot 16, which reads it
//   unchecked).
// - 0x73b342 AddPoser: there is a model and an animation manager (0x73b4cd and 0x73b640 use them unchecked: SetUpBooth made
//   both before it adds a poser), the director makes the transform node and the queue (0x73b4db, 0x73b544 likewise), and a
//   sim has a definition with a source file (0x73b3cb, 0x73b3d5).
// - 0x73be78 PlacePoser: the poser is not null (0x73be8d reads it unchecked; AddSubject 0x73c0cc hands on its own).
// - 0x73bd70 ChoosePose: the mood is one of the three and the poser's number 0 to 3 (0x73be08, 0x73be16 and 0x73bde9 index
//   the names by them unchecked): RenderWithProperties refuses other moods (0x73b915), and there are two sims.
// - 0x73c0cc AddSubject: the picture is one of the four PickPoses chose for (0x73c0f0 indexes the vector unchecked).
// - 0x73b7d4 RenderWithProperties: there are a globals object, an object table (0x73ba76, 0x73ba88 use them unchecked) and a
//   lighting manager with settings (0x73ba50, 0x73ba5a likewise).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "hooked_table.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "cas/cTSModelMaterialEntry.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "sg/SGLightInterfaces.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cObject.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cSkinExtension.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h"
#include "ui/cTSWinSimView.h" // ApplyOutfitMorphs

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <new>
#include <random>
#include <string>
#include <type_traits>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using Deck = cTSUIThumbnailFactoryDeckFoundation;
using Object = cTSUIThumbnailFactoryObject;
using Decoration = cTSUIThumbnailFactoryCANHObjects;
using Booth = cTSUIThumbnailFactoryPhotoBooth;
using Context = cTSUIThumbnailFactoryContext;
using nGZSceneGraph::cICompositionTreeNode;
using U = uint32_t;

const vtpair::Entry kPairs[] = {
    {"cTSUIThumbnailFactoryDeckFoundation", Deck::kVTable, &Deck::OwnVTable},
    {"cTSUIThumbnailFactoryDeckFoundation_factory", Deck::kFactoryVTable, &Deck::OwnFactoryVTable},
    {"cTSUIThumbnailFactoryObject", Object::kVTable, &Object::OwnVTable},
    {"cTSUIThumbnailFactoryObject_factory", Object::kFactoryVTable, &Object::OwnFactoryVTable},
    {"cTSUIThumbnailFactoryCANHObjects", Decoration::kVTable, &Decoration::OwnVTable},
    {"cTSUIThumbnailFactoryCANHObjects_factory", Decoration::kFactoryVTable, &Decoration::OwnFactoryVTable},
    {"cTSUIThumbnailFactoryPhotoBooth", Booth::kVTable, &Booth::OwnVTable},
    {"cTSUIThumbnailFactoryPhotoBooth_factory", Booth::kFactoryVTable, &Booth::OwnFactoryVTable},
    {"cTSUIThumbnailFactoryContext", Context::kVTable, &Context::OwnVTable},
    {"cTSUIThumbnailFactoryContext_context", Context::kContextVTable, &Context::OwnContextVTable},
};
REGISTER_VT_PAIRS(kPairs);

// A factory with the base's fields in reach.
template <class T> struct Peek : T {
    using T::mAnimManager;
    using T::mContext;
    using T::mDefaultHeight;
    using T::mDefaultWidth;
    using T::mModel;
    using T::mPictureRect;
    using T::mScene;
    using T::mTarget;
    using T::mTransform;
    using T::mViewer;
};
template <class T> Peek<T> &Fields(void *memory) { return *static_cast<Peek<T> *>(memory); }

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

FAKE_IFACE(kNode, 120, {22, "AddExtension", "a"}, {34, "GetParent", ""}, {40, "GetFirstChild", ""}, {45, "AddChild", "a"},
           {46, "RemoveChild", "a"}, {53, "GetLocalTransform", "a"}, {54, "GetWorldTransform", "a"}, {63, "SetTransform", "F7"}, {64, "SetTranslation", "F3"},
           {65, "SetRotation", "F4"}, {89, "Update", ""}, {94, "AddShape", "a"}, {114, "Show", ""}, {115, "Hide", ""});
FAKE_IFACE(kLightNode, 96, {77, "AddLayer", "s"}, {80, "RemoveLayerBits", "u"}, {91, "SetLightFlag", "b"},
           {93, "SetLight", "a"});
FAKE_IFACE(kCom, 13, {3, "GetClassObject", "uua"});
FAKE_IFACE(kTextures, 30, {18, "AddRefId", "u"}, {19, "ReleaseId", "u"});
FAKE_IFACE(kContext, 21, {8, "GetModelName", ""}, {10, "GetModelGroup", ""}, {12, "GetSelector", ""}, {16, "GetScene", ""});
FAKE_IFACE(kSystem, 104, {23, "FindModel", "sW1suas"}, {26, "FindAnimation", "sab"}, {34, "GetWallManager", ""},
           {49, "GetLightingManager", ""});
FAKE_IFACE(kGlobals, 59, {16, "GetCatalog", ""}, {24, "GetObjectDefTable", ""}, {26, "GetObjectTable", ""});
FAKE_IFACE(kCatalog, 80, {23, "FindWallByKey", "u"}, {38, "FindDeckFoundation", "u"}, {42, "FindPattern", "usb"},
           {72, "FindExtra", "u"});
FAKE_IFACE(kLotObject, 91, {9, "QueryComponent", "uua"}, {12, "QueryModelInterface", "uua"}, {13, "GetAttribute", "u"},
           {61, "GetObjectInfo", ""}, {66, "GetSlotCount", ""}, {69, "GetSlotObject", "u"});
FAKE_IFACE(kPlaceable, 5, {4, "MoveTo", "F3fu"});
FAKE_IFACE(kObjects, 40, {16, "CreateObject", "auuu"}, {17, "DeleteObject", "u"}, {29, "FindObject", "u"});
FAKE_IFACE(kSimulation, 24, {20, "PushB0", ""}, {21, "PopB0", ""});
FAKE_IFACE(kFolder, 23, {14, "FindObject", "u"}, {21, "FindLeadContained", "a"});
FAKE_IFACE(kSelector, 68, {4, "GetDefinition", ""}, {18, "GetBehavior", ""}, {67, "GetSourceFileRef", ""});
FAKE_IFACE(kBehavior, 41, {39, "CheckFramework", "uua"});
FAKE_IFACE(kDefinition, 5, {3, "GetField", "u"});
FAKE_IFACE(kWallManager, 30, {28, "BuildWallMaterial", "ssbubb"});
FAKE_IFACE(kMaterials, 38, {20, "AddRefIndex", "u"}, {21, "ReleaseIndex", "u"}, {33, "GetInfo", "au"});
FAKE_IFACE(kShape, 60, {34, "BindMaterial", "ss"}, {41, "AddPart", "au"});
FAKE_IFACE(kGeometry, 34, {32, "AddPart", "a"});
FAKE_IFACE(kPlain, 3, {0, "QueryInterface", "ua"});
FAKE_VB_IFACE(kMesh, 48, {0, "Reset", "b"}, {1, "Finish", ""}, {9, "AddPosition", "F3"}, {10, "AddNormal", "F3"},
              {11, "AddTexCoord", "F2u"}, {27, "SetGroupName", "s"}, {28, "MarkUnknown", ""}, {29, "CommitGroup", ""},
              {35, "AddPositionIndex", "u"}, {36, "AddNormalIndex", "u"}, {37, "AddTexCoordIndex", "uu"});
FAKE_VB_IFACE(kDeckProduct, 23, {12, "DeckKind", ""}, {14, "WallKey", ""}, {15, "FloorPatternName", ""},
              {17, "ModelObjectId", ""}, {20, "UnidentifiedDeckSlot20", ""}, {21, "ModelFlags", ""}, {22, "TileShape", ""});
FAKE_VB_IFACE(kWallProduct, 3, {2, "DefaultPatternName", ""});
FAKE_VB_IFACE(kWallPart, 41, {40, "UsesRoleGraphs", ""});
FAKE_VB_IFACE(kPattern, 12, {8, "MaterialName", ""});
FAKE_VB_IFACE(kDecoration, 9, {8, "GetModelName", ""});
FAKE_VB_IFACE(kDecorationMaterial, 19, {18, "GetNameText", ""});
FAKE_VB_IFACE(kHeldOnly, 1, {0, "none", ""}); // the context's product, a handler, an animation's instance
// The photo booth's.
constexpr auto kOutfitSlots = [] {
    auto slots = Slots<89>({{27, "GetStretch", ""}, {88, "LoadSkeletonModel", "a"}}, true);
    slots[27].ret = Ret::Float;
    return slots;
}();
constexpr Iface kOutfit = {"kOutfit", 89, kOutfitSlots.data(), false, drawfx::kTestTable};
FAKE_IFACE(kViewer, 124, {97, "SetRenderType", "u"}, {109, "GetHandleTexture", ""}, {123, "Render", ""});
FAKE_IFACE(kTarget, 14, {13, "Clear", "aF4fu"});
FAKE_IFACE(kPersist, 6, {3, "GetResourceManager", ""}, {5, "GetResource", "W4uauu"});
FAKE_IFACE(kResources, 6, {5, "GetPrivateResource", "W4uauu"});
FAKE_IFACE(kProperties, 10, {9, "GetPropertyValue", "aa"});
FAKE_IFACE(kPerson, 11, {8, "GetSimObject", ""}, {10, "GetPersonData", "uu"});
FAKE_IFACE(kSourceFile, 12, {11, "GetGroup", ""});
FAKE_IFACE(kLighting, 26, {25, "LightSettings", ""});
FAKE_IFACE(kLightSettings, 10, {9, "Apply", "a"});
FAKE_IFACE(kRegistry, 4, {3, "BitOfName", "s"});
FAKE_IFACE(kSkin, 15, {14, "GetWord", ""});
FAKE_VB_IFACE(kQueue, 85, {11, "DeactivateAll", ""}, {17, "AddHandler", "a"}, {30, "SetSkipFlag", "u"},
              {35, "RefreshNodes", ""}, {40, "CollectIKTargets", "b"});
FAKE_VB_IFACE(kAnimManager, 19, {6, "AddQueue", "a"});
FAKE_VB_IFACE(kAnimation, 49, {48, "RecordField8Bits8To11", ""});
// The object's own slots a test puts fakes in.
FAKE_IFACE(kSelf, 39, {12, "AddSubject", "uu"}, {14, "SetUpScene", ""}, {15, "CleanUpScene", ""}, {17, "ReadBackPixels", "ua"},
           {18, "UpdateViewport", ""}, {26, "SetUpAnimation", ""}, {28, "UpdateAnimation", ""}, {36, "AddPoser", "a"},
           {37, "PlacePoser", "a"}, {38, "ChoosePose", "au"}, {19, "SetModel", "aa"}, {20, "PlaceModel", "aa"}, {21, "SetModelRotation", "F4"}, {22, "FrameModel", ""},
           {23, "FrameModelFrom", "f"}, {24, "LoadViewer", "ass"}, {25, "LoadLightRig", "s"},
           {30, "ApplyContextMaterials", ""});

// ---- the world ----

constexpr uint32_t kTextureManagerCell = 0x10f8f94, kStateServiceCell = 0x10cc458, kGlobalsCell = 0x10cc288,
                   kSimulationCell = 0x10cc290, kMaterialManagerCell = 0x10f8fcc, kFrameworkCell = 0x10c9378,
                   kPersistCell = 0x10faf6c, kSgSystemCell = 0x10cc29c;
constexpr uint32_t kTargetId = 0x77;
constexpr unsigned kHeld = 3, kShapes = 3, kMaterialEntries = 3, kPeople = 2, kSkins = 8;

// An object with a table of its own and up to four virtual bases with one each: a fake for every table.
struct FacesFake {
    static constexpr int32_t kBases[5] = {-4, 8, 12, 16, 20}; // from the base table pointer
    Fake face, base[4];
    struct {
        const void *table;
        const int32_t *bases;
        uint32_t pad;
        const void *baseTable[4];
    } object;

    template <const Iface &I> void Reset(uint32_t id)
    {
        face.Reset<I>(id);
        for (unsigned i = 0; i < 4; ++i) base[i].Reset<kPlain>(id + 1 + i);
        object.bases = kBases;
        object.pad = 0;
        Embed();
        drawfx::AddRange(&object, sizeof(object), 0x60000000 | id << 8);
    }
    // Makes virtual base `n` (from 1) an interface of its own.
    template <const Iface &I> void Base(unsigned n)
    {
        base[n - 1].Reset<I>(face.id + n);
        base[n - 1].Embed(&object.baseTable[n - 1]);
    }

private:
    void Embed()
    {
        face.Embed(&object.table);
        for (unsigned i = 0; i < 4; ++i) base[i].Embed(&object.baseTable[i]);
    }
};

struct World {
    std::mt19937 args;   // the call's arguments and the state
    std::mt19937 script; // the fakes' answers, in call order

    Fake self, com, textures, state, globals, catalog, context;
    Fake holder, node, child, oldParent, otherParent, rootTranslation, rootRotation, viewer, scene, transform, model, lightNode;
    Fake lotObject, held[kHeld], placeable, objects, simulation, selector, folder, tile[2], behavior, definition;
    Fake walls, materials, shape[kShapes], geometry, quad[2], entry[kMaterialEntries];
    FacesFake sceneObject, mesh, deck, wall, pattern[2], decoration, product;
    Fake spot, room, targetTexture, persist, resources, properties, person[kPeople], sourceFile, outfit, system, lighting,
        lightSettings, registry, skin[kSkins];
    FacesFake queue, animManager, handler[2], animation, instance, scenePerson;

    unsigned shapesMade;
    float transformWords[2][7];
    bool isHeld[kHeld];
    const char *infoName;
    cRZString modelName;
    void *light; // what SetLight was given
    void *out;
    uint32_t skins, clock;

    alignas(8) uint8_t object[sizeof(Object)]; // the largest of the three
    void *primary[39], *face[10];

    uint32_t Below(uint32_t n) { return args() % n; }
    bool Chance(uint32_t percent) { return args() % 100 < percent; }
    template <class T, size_t N> T Of(const T (&list)[N]) { return list[args() % N]; }
    Fake *Or(Fake &fake, uint32_t percentNull) { return Chance(percentNull) ? nullptr : &fake; }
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

template <class T> T *To(Fake *fake) { return reinterpret_cast<T *>(fake); }
template <class T> T &At(uint32_t address) { return *reinterpret_cast<T *>(uintptr_t(address)); }
template <class T> T &Field(void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

void Give(uint32_t out, Fake &fake)
{
    ++fake.refs;
    At<void *>(out) = &fake;
}
void Give(uint32_t out, FacesFake &fake)
{
    ++fake.base[0].refs;
    At<void *>(out) = &fake.object;
}
template <class F> uint32_t GiveIf(uint32_t percent, uint32_t out, F &fake)
{
    const uint32_t answer = gW.Truth(percent);
    if ((answer & 0xff) != 0) Give(out, fake);
    return answer;
}
uint32_t Hash(const char *text)
{
    if (text == nullptr) return 0;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 16777619u;
    return h | 1;
}

const char *const kNames[] = {"chair", "a model name longer than fifteen", "table \t ", "", "  ", "x"};
const char *const kMaterialNames[] = {"wall_red", "floor-blue_material_name", "m", "tile", nullptr, ""};

void AnswerTransform(Fake &node, unsigned which)
{
    node.value[0] = which;
    node.On(53, [](Fake &self, const uint32_t *a) {
        std::memcpy(&At<float>(a[0]), gW.transformWords[self.value[0]], sizeof(gW.transformWords[0]));
        return a[0];
    });
}

void BuildCom()
{
    gW.com.Reset<kCom>(200);
    gW.com.value[0] = gW.Chance(85) ? 100 : 60; // how often it makes the holder
    gW.com.On(3, [](Fake &self, const uint32_t *a) {
        switch (a[0]) {
        case 0x65245517: return GiveIf(self.value[0], a[2], gW.holder);
        case 0x65246462: return Give(a[2], gW.node), 1u;
        case 0x253d2018: return Give(a[2], gW.lightNode), 1u;
        case 0xfc6eb1f7: return Give(a[2], gW.shape[gW.shapesMade++]), 1u;
        case 0x7ba3838c: return Give(a[2], gW.geometry), 1u;
        case 0x9bffc10d: return Give(a[2], gW.mesh), 1u;
        case 0xdaff3bda: return Give(a[2], gW.queue), 1u;
        case 0xa9de6c9c: return GiveIf(80, a[2], gW.handler[0]);
        case 0x68ece76a: return GiveIf(80, a[2], gW.handler[1]);
        default: return Note("unexpected class", a[0]), 0u;
        }
    });
}

void BuildCatalog()
{
    gW.catalog.Reset<kCatalog>(202);
    gW.deck.Reset<kDeckProduct>(400);
    gW.wall.Reset<kWallProduct>(410);
    gW.wall.Base<kWallPart>(4);
    gW.decoration.Reset<kDecoration>(440);
    gW.decoration.Base<kDecorationMaterial>(2);
    for (unsigned i = 0; i < 2; ++i) {
        gW.pattern[i].Reset<kPattern>(420 + 10 * i);
        gW.pattern[i].face.Returns(8, gW.Chance(85) ? kMaterialNames[gW.Below(4)] : gW.Of(kMaterialNames));
    }
    if (gW.Chance(94)) gW.catalog.Returns(23, &gW.wall.object);
    if (gW.Chance(94)) gW.catalog.Returns(38, &gW.deck.object);
    if (gW.Chance(90)) gW.catalog.Returns(72, &gW.decoration.object);
    gW.catalog.On(42, [](Fake &, const uint32_t *a) {
        return gW.script() % 100 < 94 ? shape::P(&gW.pattern[a[0] & 1].object) : 0u;
    });
    gW.wall.base[3].Returns(40, gW.Truth(60));
    gW.wall.face.Returns(2, gW.Chance(85) ? "a wallpaper" : gW.Of(kMaterialNames));
    gW.wall.face.On(2, [](Fake &self, const uint32_t *) { return self.ret[2]; }); // not Release here
    Fake &deck = gW.deck.face;
    static const uint32_t flags[] = {0, 1, 2, 3, 4, 0x104, 5, 8};
    deck.Returns(12, gW.args());
    deck.Returns(14, gW.args());
    deck.Returns(15, gW.Chance(85) ? "a floor pattern" : gW.Of(kMaterialNames));
    deck.Returns(17, gW.Chance(80) ? uint32_t(gW.args() | 1) : 0u);
    deck.Returns(20, gW.Chance(60) ? uint32_t(gW.args() | 0x100) : 0u);
    deck.Returns(21, gW.Of(flags));
    deck.Returns(22, gW.args());
    gW.decoration.face.Returns(8, &gW.modelName);
    gW.decoration.base[1].Returns(18, gW.Of(kMaterialNames));

    gW.folder.Reset<kFolder>(210);
    gW.behavior.Reset<kBehavior>(215);
    gW.definition.Reset<kDefinition>(216);
    for (unsigned i = 0; i < 2; ++i) {
        gW.tile[i].Reset<kSelector>(211 + i);
        gW.tile[i].Returns(18, gW.Or(gW.behavior, 7));
        gW.tile[i].Returns(4, gW.Or(gW.definition, 7));
    }
    gW.folder.Returns(14, gW.Or(gW.tile[0], 7));
    gW.folder.Returns(21, gW.Or(gW.tile[1], 40));
    gW.definition.Returns(3, gW.args());
    gW.behavior.On(39, [](Fake &, const uint32_t *a) {
        At<cRZString>(a[2]).FromChar("a found model");
        return gW.Truth(80);
    });
}

void BuildObjects()
{
    static const uint32_t kinds[] = {0, 3, 4, 5, 0x10004, 0x104}; // 16 bits count
    static const uint32_t placements[] = {0, 0x20, 0x100, 0x200, 0x400, 0x8df, 0xffdf, 0x720, 0x10000};
    static const uint32_t counts[] = {0, 1, 2, 3, 3, 3, 0xffffffff}; // signed
    const auto attribute = [](Fake &self, const uint32_t *a) {
        return a[0] == 0x47 ? self.value[0] : a[0] == 0x2a ? self.value[1] : 0xbadu;
    };
    gW.lotObject.Reset<kLotObject>(220);
    gW.lotObject.On(12, [](Fake &, const uint32_t *a) { return GiveIf(92, a[2], gW.sceneObject); });
    gW.lotObject.On(13, attribute);
    gW.lotObject.value[0] = gW.Chance(80) ? gW.Below(4) : gW.Of(kinds);
    gW.lotObject.value[1] = gW.Of(placements);
    gW.lotObject.Returns(66, gW.Of(counts));
    gW.lotObject.On(69, [](Fake &, const uint32_t *a) {
        return a[0] < kHeld && gW.isHeld[a[0]] ? shape::P(&gW.held[a[0]]) : 0u;
    });
    for (unsigned i = 0; i < kHeld; ++i) {
        gW.held[i].Reset<kLotObject>(221 + i);
        gW.held[i].On(13, attribute);
        gW.held[i].value[0] = gW.Of(kinds);
        gW.isHeld[i] = gW.Chance(70);
    }
    gW.objects.Reset<kObjects>(230);
    static const uint32_t ids[] = {1, 0x7fff, 0xffff, 0xabcd8001, 0x12340005, 0};
    gW.objects.Returns(16, gW.Of(ids));
    gW.objects.Returns(29, gW.Or(gW.lotObject, 15));
    gW.simulation.Reset<kSimulation>(231);
    gW.selector.Reset<kSelector>(232);
    gW.placeable.Reset<kPlaceable>(233);

    gW.sceneObject.Reset<kNode>(450);
    gW.sceneObject.face.On(0, [](Fake &self, const uint32_t *a) {
        if (a[0] != nTSSG::cIObject::kIid) return Note("unexpected face", a[0]), 0u;
        if (self.value[1] == 0) return GiveIf(70, a[1], gW.sceneObject);
        Give(a[1], gW.sceneObject); // a model with an old parent always answers (0x732627)
        return 0x4401u;
    });
    gW.sceneObject.base[0].On(0, [](Fake &, const uint32_t *a) {
        return a[0] == 0x1d517d52 ? GiveIf(70, a[1], gW.placeable) : 0u;
    });
    AnswerTransform(gW.sceneObject.face, 0);
    gW.sceneObject.face.Returns(34, gW.Or(gW.otherParent, 40));
    gW.sceneObject.face.Returns(40, gW.Or(gW.child, 25));
}

// What the photo booth asks for.
void BuildBooth()
{
    gW.out = nullptr;
    drawfx::AddRange(&gW.out, sizeof(gW.out), 0x74000000);
    gW.clock = gW.args();
    gW.spot.Reset<kNode>(360);
    gW.spot.value[0] = 1;
    gW.spot.On(54, [](Fake &self, const uint32_t *a) {
        std::memcpy(&At<float>(a[0]), gW.transformWords[self.value[0]], sizeof(gW.transformWords[0]));
        return a[0];
    });
    gW.room.Reset<kNode>(361);
    AnswerTransform(gW.node, 0);
    gW.node.Returns(34, gW.Or(gW.otherParent, 10));
    gW.viewer.Reset<kViewer>(362);
    gW.targetTexture.Reset<kTarget>(363);
    gW.viewer.Returns(109, gW.Or(gW.targetTexture, 10));
    gW.persist.Reset<kPersist>(364);
    gW.persist.Returns(3, &gW.resources);
    gW.persist.On(5, [](Fake &, const uint32_t *a) { return GiveIf(85, a[2], gW.outfit); });
    gW.resources.Reset<kResources>(365);
    gW.resources.On(5, [](Fake &, const uint32_t *a) { return GiveIf(90, a[2], gW.room); });
    gW.outfit.Reset<kOutfit>(366);
    gW.outfit.ReturnsFloat(27, float(gW.Below(100)) / 7.0f);
    gW.outfit.On(88, [](Fake &, const uint32_t *a) { return GiveIf(90, a[0], gW.model); });
    static const uint32_t ages[] = {0, 0xe, 0xf, 0x10, 0x40, 0xffff, 0x1000f, 0x7fff000f, 0x8000}; // 16 bits, signed
    static const uint32_t bodies[] = {0, 1, 0xffff, 0x12348001, 0x2345};
    static const uint32_t creatures[] = {0, 4, 5, 3, 8, 0xfb, 0x104, 0xffff};
    for (unsigned i = 0; i < kPeople; ++i) {
        Fake &person = gW.person[i];
        person.Reset<kPerson>(370 + i);
        person.AddFace(cITSPerson::kIid, person);
        person.Returns(8, &gW.lotObject);
        person.value[0] = gW.Of(ages);
        person.value[1] = gW.Of(bodies);
        person.value[2] = gW.Of(creatures);
        person.On(10, [](Fake &self, const uint32_t *a) {
            return a[0] == 0x3a ? self.value[0] : a[0] == 0x51 ? self.value[1] : a[0] == 0x54 ? self.value[2] : 0xbadu;
        });
    }
    gW.lotObject.On(9, [](Fake &, const uint32_t *a) { return GiveIf(90, a[2], gW.scenePerson); });
    gW.lotObject.Returns(61, &gW.selector);
    gW.selector.Returns(67, &gW.sourceFile);
    gW.sourceFile.Reset<kSourceFile>(374);
    gW.sourceFile.Returns(11, gW.args());
    gW.system.Reset<kSystem>(375);
    gW.system.Returns(49, &gW.lighting);
    gW.lighting.Reset<kLighting>(376);
    gW.lighting.Returns(25, &gW.lightSettings);
    gW.lightSettings.Reset<kLightSettings>(377);
    gW.registry.Reset<kRegistry>(378);
    gW.registry.Returns(3, gW.Below(32));
    static const uint32_t words[] = {0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 14, 15, 0x100 + 9};
    gW.skins = gW.Below(kSkins + 1);
    for (unsigned i = 0; i < kSkins; ++i) {
        gW.skin[i].Reset<kSkin>(380 + i);
        gW.skin[i].Returns(14, gW.Of(words));
    }
    gW.properties.Reset<kProperties>(390);
    if (gW.Chance(96)) gW.properties.AddFace(0x4bb0d269, gW.properties);

    gW.queue.Reset<kQueue>(500);
    gW.animManager.Reset<kAnimManager>(510);
    for (unsigned i = 0; i < 2; ++i) gW.handler[i].Reset<kHeldOnly>(520 + 10 * i);
    gW.animation.Reset<kAnimation>(540);
    gW.animation.face.Returns(48, gW.Below(16));
    gW.instance.Reset<kHeldOnly>(550);
    gW.scenePerson.Reset<kHeldOnly>(560);
    gW.scenePerson.Base<kNode>(2);
    gW.state.On(26, [](Fake &, const uint32_t *a) { return GiveIf(85, a[1], gW.animation); });
}

void BuildWorld(uint32_t seed)
{
    gW.args.seed(seed);
    gW.script.seed(seed * 7919 + 1);
    gW.shapesMade = 0;
    gW.light = nullptr;
    drawfx::AddRange(gW.object, sizeof(gW.object), 0x71000000);
    drawfx::AddRange(&gW.modelName, sizeof(gW.modelName), 0x72000000);
    for (auto &words : gW.transformWords)
        for (float &w : words) w = float(int32_t(gW.args() % 20001) - 10000) / 1000.0f;
    gW.modelName.FromChar(gW.Of(kNames));

    BuildCom();
    gW.textures.Reset<kTextures>(201);
    gW.globals.Reset<kGlobals>(203);
    gW.globals.Returns(16, gW.Or(gW.catalog, 6));
    gW.globals.Returns(24, gW.Or(gW.folder, 6));
    gW.globals.Returns(26, gW.Or(gW.objects, 10));
    gW.context.Reset<kContext>(204);
    gW.context.Returns(8, &gW.modelName);
    gW.context.Returns(10, gW.args());
    gW.context.Returns(12, gW.Or(gW.selector, 30));
    gW.context.Returns(16, gW.Or(gW.lotObject, 40));
    gW.state.Reset<kSystem>(205);
    gW.state.On(23, [](Fake &, const uint32_t *a) { return GiveIf(85, a[4], gW.model); });
    gW.state.Returns(34, gW.Or(gW.walls, 6));
    gW.walls.Reset<kWallManager>(206);
    gW.walls.Returns(28, gW.Below(1000));
    gW.materials.Reset<kMaterials>(207);
    gW.infoName = gW.Chance(85) ? "a masked wall" : gW.Of(kMaterialNames);
    gW.materials.On(33, [](Fake &, const uint32_t *a) {
        const uint32_t info[5] = {shape::P(gW.infoName), 0, 0, 1, 2};
        std::memcpy(&At<uint32_t>(a[0]), info, sizeof(info));
        return a[0];
    });

    Fake *const nodes[] = {&gW.holder, &gW.node, &gW.child, &gW.oldParent, &gW.otherParent, &gW.rootTranslation,
                           &gW.rootRotation, &gW.viewer, &gW.scene, &gW.transform, &gW.model};
    uint32_t id = 300;
    for (Fake *node : nodes) node->Reset<kNode>(id++);
    AnswerTransform(gW.rootRotation, 1);
    gW.lightNode.Reset<kLightNode>(320);
    gW.lightNode.On(93, [](Fake &, const uint32_t *a) { return gW.light = &At<uint8_t>(a[0]), 0u; });
    for (unsigned i = 0; i < kShapes; ++i) gW.shape[i].Reset<kShape>(330 + i);
    gW.geometry.Reset<kGeometry>(340);
    for (unsigned i = 0; i < 2; ++i) gW.quad[i].Reset<kGeometry>(341 + i);
    for (unsigned i = 0; i < kMaterialEntries; ++i) gW.entry[i].Reset<kPlain>(350 + i);
    gW.mesh.Reset<kMesh>(460);
    gW.product.Reset<kHeldOnly>(470);
    BuildCatalog();
    BuildObjects();
    BuildBooth();
}

// ---- stand-ins ----

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gW.com); }
void *__cdecl StandFindNode(const char *name, void *node, int32_t skipFlag)
{
    Note("FindNodeByName", {Hash(name), Ptr(node), uint32_t(skipFlag)});
    Fake &found = std::strcmp(name, "root_trans") == 0 ? gW.rootTranslation : name[0] == 'p' ? gW.spot : gW.rootRotation;
    return gW.script() % 100 < 75 ? &found : nullptr;
}
void __cdecl StandBound(void *node, uint32_t value, uint32_t skip, uint32_t prune, uint32_t require, uint32_t keep)
{
    Note("SetBoundFlagInTree", {Ptr(node), value, skip, prune, require, keep});
}
void __cdecl StandBind(void *node, const char *material, const char *subset)
{
    Note("BindSubsetMaterial", {Ptr(node), Hash(material), Hash(subset)});
}
void **Quad(unsigned which, void **out, const float *center, const float *size, const float *low, const float *high)
{
    Note("quad", which);
    for (unsigned i = 0; i < 3; ++i) drawfx::NoteFloat("center", center[i]);
    for (unsigned i = 0; i < 2; ++i) drawfx::NoteFloat("size", size[i]);
    for (unsigned i = 0; i < 2; ++i) drawfx::NoteFloat("low", low[i]);
    for (unsigned i = 0; i < 2; ++i) drawfx::NoteFloat("high", high[i]);
    Give(shape::P(out), gW.quad[which]);
    return out;
}
void **__cdecl StandQuad(void **out, const float *center, const float *size, const float *low, const float *high)
{
    return Quad(0, out, center, size, low, high);
}
void **__cdecl StandQuadXZ(void **out, const float *center, const float *size, const float *low, const float *high)
{
    return Quad(1, out, center, size, low, high);
}
U __cdecl StandNeedsLight(void *shown)
{
    Note("NeedsShapeColorLight", Ptr(shown));
    return gW.Truth(50);
}
void __fastcall StandAddLight(void *self, void *) { Note("AddShapeColorLight", Ptr(self)); }
U __cdecl StandDeckInfo(uint32_t id, cRZString *wall, cRZString *floor, cRZString *model, uint32_t *tileShape, uint32_t *kind,
                        bool *hasWalls)
{
    Note("GetDeckInfo", {id, uint32_t(wall->Strlen()), uint32_t(floor->Strlen()), uint32_t(model->Strlen())});
    wall->FromChar("the wall's material");
    floor->FromChar("the floor's");
    if (gW.script() % 100 < 60) model->FromChar("a model on the tile");
    *tileShape = gW.script() % 3;
    *kind = gW.script() % 5;
    *hasWalls = gW.script() % 100 < 65;
    return gW.Truth(95);
}

// ---- the photo booth's ----

void __cdecl StandTag(void *node, const char *tag) { Note("SetNodeTag", {Ptr(node), Hash(tag)}); }
void __cdecl StandLayers(void *node, uint32_t add, uint32_t remove) { Note("SetLayerBitsInTree", {Ptr(node), add, remove}); }
U __cdecl StandScale(void *skeleton, float scale, uint32_t skipModel)
{
    Note("ScaleSkeleton", {Ptr(skeleton), std::bit_cast<uint32_t>(scale), skipModel});
    return gW.Truth(50);
}
void *__cdecl StandNextSkin(void *node, void *previous)
{
    Note("NextSkinExtension", {Ptr(node), Ptr(previous)});
    const uint32_t next = previous == nullptr ? 0 : uint32_t(static_cast<Fake *>(previous) - gW.skin) + 1;
    return next < gW.skins ? &gW.skin[next] : nullptr;
}
U __cdecl StandPersonPart(void *node, nGZSceneGraph::SkinVector *sources, int32_t filter)
{
    Note("LoadPersonPart", {Ptr(node), uint32_t(filter)});
    for (const void *const skin : *sources) Note("skin", Ptr(skin));
    return gW.Truth(50);
}
U __cdecl StandAttach(void **out, void *target, void *scene, const void *placement, void *animation, int32_t now, int32_t start,
                      uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11, void *blend, uint32_t a13,
                      uint32_t a14, uint32_t a15, uint32_t a16, const uint32_t *a17, void *a18, void *a19, uint32_t a20,
                      uint32_t a21)
{
    Note("AttachAnimation", {Ptr(target), Ptr(scene), Ptr(placement), Ptr(animation), uint32_t(now), uint32_t(start), a7, a8,
                             a9, a10, a11, Ptr(blend), a13, a14, a15, a16, Ptr(a18), Ptr(a19), a20, a21, *out == nullptr});
    Note("placement", {a17[0], a17[1], a17[2], a17[3], a17[4], a17[5], a17[6]});
    return GiveIf(80, shape::P(out), gW.instance);
}
void *__cdecl StandRegistry() { return &gW.registry; }
void __cdecl StandMorphs(int32_t age, uint32_t flags, void *queue)
{
    Note("ApplyOutfitMorphs", {uint32_t(age), flags, Ptr(queue)});
}
U __cdecl StandParse(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    Note("ParseKey", {Hash(key), preset, Hash(ext), out->value, out->id, out->hash24, out->crc32});
    *out = {preset, Hash(key) ^ 1, Hash(key) ^ 2, Hash(key) ^ 3};
    return 1;
}
void __cdecl StandSkins(void *source, void *model, uint32_t parts) { Note("CopyOutfitSkins", {Ptr(source), Ptr(model), parts}); }

uint32_t __cdecl StandClock() { return gW.clock; }
uint32_t OurClock(int kind, uint32_t site)
{
    if (kind != 0 || site != 0x73baf6) Note("clock asked elsewhere", {uint32_t(kind), site});
    return gW.clock;
}
struct ClockScope {
    shape::CodePatch image{0x1ba00bu, shape::CodeOf(&StandClock)};
    decltype(gRZRandomClockSeedOverride) saved = gRZRandomClockSeedOverride;
    ClockScope() { gRZRandomClockSeedOverride = &OurClock; }
    ~ClockScope() { gRZRandomClockSeedOverride = saved; }
};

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
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    shape::StandIn bound{0xaeb210, &nGZSceneGraph::SetBoundFlagInTree, &StandBound};
    shape::StandIn bind{0x3ad4a0, &nGZSceneGraph::BindSubsetMaterial, &StandBind};
    shape::StandIn quad{0xaf16f0, &nGZSceneGraph::MakeQuadMesh, &StandQuad};
    shape::StandIn quadXZ{0xaf1ad0, &nGZSceneGraph::MakeQuadMeshXZ, &StandQuadXZ};
    shape::StandIn tag{0xae78f0, &nGZSceneGraph::SetNodeTag, &StandTag};
    shape::StandIn layers{0xaeb190, &nGZSceneGraph::SetLayerBitsInTree, &StandLayers};
    shape::StandIn scale{0xae3cd0, &nGZSceneGraph::ScaleSkeleton, &StandScale};
    shape::StandIn nextSkin{0xaea060, &nGZSceneGraph::NextSkinExtension, &StandNextSkin};
    shape::StandIn personPart{0xae97a0, &nGZSceneGraph::LoadPersonPart, &StandPersonPart};
    shape::StandIn attach{0xae1f50, &nGZSceneGraph::AttachAnimation, &StandAttach};
    shape::StandIn registry{0xaeb370, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry};
    shape::StandIn morphs{0x3ad940, &ApplyOutfitMorphs, &StandMorphs};
    shape::StandIn parse{0xae6e60, &StringKeyParser::ParseKey, &StandParse};
    ClockScope clock;
};

// ---- the object ----

enum Route { kOriginal, kOurs, kHooked };
const char *const kRouteNames[] = {"original", "ours", "hooked"};
constexpr unsigned kFaceSlots = 10;
template <class T> constexpr unsigned kSlots = std::is_same_v<T, Booth> ? 39 : 35;

using Construct = void *(__thiscall *)(void *);
using Destruct = void(__thiscall *)(void *);

template <class T> struct Rvas;
template <> struct Rvas<Deck> { static constexpr uint32_t kConstruct = 0x735525, kDestruct = 0x735544, kCreate = 0x735575; };
template <> struct Rvas<Object> { static constexpr uint32_t kConstruct = 0x73230c, kDestruct = 0x7323a2, kCreate = 0x7324e6; };
template <> struct Rvas<Decoration> { static constexpr uint32_t kConstruct = 0x73ab4e, kDestruct = 0x73ab6d, kCreate = 0x73ab9e; };
template <> struct Rvas<Booth> { static constexpr uint32_t kConstruct = 0x73b1ba, kDestruct = 0x73b2bc, kCreate = 0x73be32; };
template <> struct Rvas<Context> { static constexpr uint32_t kConstruct = 0x73c263, kDestruct = 0x73c2c4, kCreate = 0x73c3c7; };

// A function that is not a slot, by its hook row for every route but the original's.
template <class Fn> Fn Member(difftest::Context &ctx, Route route, uint32_t rva)
{
    return route == kOriginal ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(hookedtable::HookAt(rva)->replacement);
}

// The hooked route is an object the original's constructor built, with the hook rows in its tables.
template <class T> void BuildObject(difftest::Context &ctx, void *memory, Route route)
{
    std::memset(memory, 0x5e, sizeof(T));
    const auto constructor = Member<Construct>(ctx, route == kOurs ? kOurs : kOriginal, Rvas<T>::kConstruct);
    Note("constructed", constructor(memory) == memory);
}

// Notes every word of a new factory but the two tables' (which are its side's), its lock's block and the head of the
// light nodes' set.
template <class T> void NoteNewFactory(const void *memory, bool ours)
{
    const auto *const words = static_cast<const uint32_t *>(memory);
    const vtpair::Side side = ours ? vtpair::Side::Ours : vtpair::Side::Original;
    Note("tables", {vtpair::IsTableOf(words[0], side, T::kVTable), vtpair::IsTableOf(words[4], side, T::kFactoryVTable)});
    for (unsigned i = 1; i < sizeof(T) / 4; ++i)
        if (i != 4 && i != 0xc / 4 && i != 0x5c / 4) Note("built", {i, words[i]});
}

// Gives the object the copies of its route's tables, with the fake self in `patched`.
template <class T> void UseTables(void *memory, Route route, std::initializer_list<unsigned> patched)
{
    if (route == kHooked) {
        static const hookedtable::HookedTable primary{T::kVTable, kSlots<T>}, face{T::kFactoryVTable, kFaceSlots};
        std::memcpy(gW.primary, primary.slots.data(), kSlots<T> * sizeof(void *));
        std::memcpy(gW.face, face.slots.data(), sizeof(gW.face));
    } else {
        std::memcpy(gW.primary, *static_cast<void **>(memory), kSlots<T> * sizeof(void *));
        std::memcpy(gW.face, static_cast<void **>(memory)[4], sizeof(gW.face));
    }
    gW.self.Reset<kSelf>(250);
    for (const unsigned slot : {12u, 17u, 18u, 24u, 25u, 28u, 36u}) gW.self.On(slot, [](Fake &, const uint32_t *) { return gW.Truth(50); });
    gW.self.Embed(memory);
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

const char *const kAnimations[] = {"", "a pose", "a pose with a name longer than fifteen", "c"};

// The photo booth's own fields.
void FillBooth(void *memory)
{
    using Poser = Booth::cPoser;
    if (gW.Chance(60)) Field<cRZAutoRefCount<cICompositionTreeNode>>(memory, 0x70) = To<cICompositionTreeNode>(&gW.room);
    Field<uint32_t>(memory, 0x78) = gW.Below(3);
    Field<int32_t>(memory, 0x7c) = static_cast<int32_t>(gW.Below(3));
    for (uint32_t n = gW.Below(4); n; --n) Field<std::vector<uint32_t>>(memory, 0x80).push_back(gW.args());
    auto &posers = Field<std::vector<Poser>>(memory, 0x8c);
    const uint32_t count = gW.Below(4);
    for (uint32_t i = 0; i < count; ++i) {
        posers.push_back(Poser(To<cITSPerson>(&gW.person[gW.Below(kPeople)]), To<nGZSceneGraph::cITransformNode>(&gW.node),
                               To<cICompositionTreeNode>(gW.Or(gW.model, 20)),
                               reinterpret_cast<nGZSceneDBAnim::cIChoreoQueue *>(&gW.queue.object), i + 1));
        posers.back().mAnimation.FromChar(gW.Of(kAnimations));
    }
    for (uint32_t i = 0; i < 4; ++i) Field<std::vector<int32_t>>(memory, 0x98).push_back(int32_t(1 + gW.Below(4)));
}

void NotePoser(const Booth::cPoser &poser)
{
    Note("poser", {Ptr(poser.mTransform.Get()), Ptr(poser.mModel.Get()), Ptr(poser.mQueue.Get()), Ptr(poser.mPerson.Get()),
                   poser.mNumber, Hash(poser.mAnimation.ToChar())});
}

void NoteBooth(void *memory)
{
    Note("booth", {Ptr(Field<void *>(memory, 0x70)), Field<uint8_t>(memory, 0x74), Field<uint32_t>(memory, 0x78),
                   Field<uint32_t>(memory, 0x7c)});
    for (const uint32_t id : Field<std::vector<uint32_t>>(memory, 0x80)) Note("person", id);
    for (const Booth::cPoser &poser : Field<std::vector<Booth::cPoser>>(memory, 0x8c)) NotePoser(poser);
    for (const uint32_t pose : Field<std::vector<uint32_t>>(memory, 0x98)) Note("pose", pose);
}

// Everything the object can hold, each with a chance of being missing.
template <class T> void FillObject(void *memory)
{
    Peek<T> &o = Fields<T>(memory);
    o.mContext = To<cITSUIThumbnailFactoryContext>(gW.Or(gW.context, 6));
    o.mTransform = To<nGZSceneGraph::cITransformNode>(gW.Or(gW.transform, 10));
    o.mScene = To<nGZSceneGraph::cISceneNode>(&gW.scene);
    o.mModel = To<cICompositionTreeNode>(gW.Or(gW.node, 15));
    o.mViewer = To<nGZSceneGraph::cIViewerRefNode>(gW.Or(gW.viewer, 10));
    o.mTarget.mId = std::is_same_v<T, Booth> && gW.Chance(10) ? nGZSceneGraph::cTextureHandle::kNone : kTargetId;
    if (gW.Chance(85)) o.mAnimManager = reinterpret_cast<nGZSceneDBAnim::cIAnimManager *>(&gW.animManager.object);
    if constexpr (std::is_same_v<T, Booth>) FillBooth(memory);
    if constexpr (std::is_same_v<T, Object>) {
        Field<uint8_t>(memory, 0x70) = gW.Chance(75);
        if (gW.Chance(60))
            Field<cRZAutoRefCount<cICompositionTreeNode>>(memory, 0x74) = To<cICompositionTreeNode>(&gW.oldParent);
        Field<uint8_t>(memory, 0x94) = gW.Chance(60);
        for (unsigned i = 0; i < 7; ++i) {
            Field<float>(memory, 0x78 + 4 * i) = float(gW.Below(1000)) / 7.0f;
            Field<float>(memory, 0x98 + 4 * i) = float(gW.Below(1000)) / 7.0f;
        }
    }
}

template <class T> void NoteObject(void *memory)
{
    Peek<T> &o = Fields<T>(memory);
    Note("object", {o.mRefCount, Ptr(o.mContext.Get()), Ptr(o.mTransform.Get()), Ptr(o.mScene.Get()), Ptr(o.mModel.Get()),
                    Ptr(o.mViewer.Get()), Ptr(o.mAnimManager.Get()), o.mTarget.mId, uint32_t(o.mDefaultWidth),
                    uint32_t(o.mDefaultHeight)});
    if constexpr (std::is_same_v<T, Booth>) NoteBooth(memory);
    if constexpr (std::is_same_v<T, Object>) {
        Note("borrowed", {Field<uint8_t>(memory, 0x70), Ptr(Field<void *>(memory, 0x74)), Field<uint8_t>(memory, 0x94)});
        for (unsigned i = 0; i < 7; ++i) {
            drawfx::NoteFloat("old transform", Field<float>(memory, 0x78 + 4 * i));
            drawfx::NoteFloat("old root", Field<float>(memory, 0x98 + 4 * i));
        }
    }
}

void NoteRefs()
{
    for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
}
void NoteResult(uint32_t result) { Note("result", result & 0xff); }

void SetCells(drawfx::Cells &cells)
{
    cells.Set(kTextureManagerCell, &gW.textures);
    cells.Set(kStateServiceCell, &gW.state);
    cells.Set(kGlobalsCell, &gW.globals);
    cells.Set(kSimulationCell, &gW.simulation);
    cells.Set(kMaterialManagerCell, &gW.materials);
    cells.Set(kPersistCell, &gW.persist);
    cells.Set(kSgSystemCell, &gW.system);
    cells.Set(kFrameworkCell, 0u); // an empty cell is filled from the framework: none here
}

// Runs `side(route, seed)` on every route; each log must be the original's.
template <class OneSide> void CompareSides(difftest::Context &ctx, const char *name, uint32_t seeds, OneSide side)
{
    Stands stands;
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

// `call` makes the call and notes what it answered, on an object of class T with the fake self in the slots `patched`.
template <class T, class Call>
void CompareRoutes(difftest::Context &ctx, const char *name, std::initializer_list<unsigned> patched, Call call, uint32_t seeds)
{
    CompareSides(ctx, name, seeds, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                BuildWorld(seed);
                SetCells(cells);
                BuildObject<T>(ctx, gW.object, route);
                UseTables<T>(gW.object, route, patched);
                Fields<T>(gW.object).mRefCount = 5;
                FillObject<T>(gW.object);
                drawfx::gLog.clear();
            },
            [&] {
                call(cells, route);
                NoteObject<T>(gW.object);
                CallSlot(gW.object, 0, 7, 0u); // the destructor
                NoteRefs();
            });
    });
}

// Ends the life of `block` (its count is 1) by the destructor itself, slot `deleting`, or slot 2 of the face at `face`, and
// notes what was freed.
template <class T> void EndLife(difftest::Context &ctx, void *block, Route route, uint32_t face, int deleting)
{
    const uint32_t flags = gW.Below(4);
    const uint32_t how = gW.Below(3);
    shape::DeleteRecorder deletes;
    void *returned = nullptr;
    uint32_t released = 0;
    deletes.Begin();
    if (how == 0) Member<Destruct>(ctx, route, Rvas<T>::kDestruct)(block);
    else if (how == 1) returned = CallSlot<void *>(block, 0, deleting, flags);
    else released = CallSlot(block, face, 2);
    deletes.End();
    Note("deleted", {how, returned == block, released, uint32_t(deletes.Count())});
    for (int i = 0; i < deletes.Count(); ++i) Note("block", {deletes.At(i).block == block, uint32_t(deletes.At(i).size)});
    NoteRefs();
    const bool kept = how == 0 || (how == 1 && (flags & 1) == 0);
    deletes.Release();
    if (kept) ::operator delete(block);
}

// The constructor, the destructor, and the deleting destructor in slot 7 and through Release.
template <class T> void CompareLives(difftest::Context &ctx, const char *name)
{
    CompareSides(ctx, name, 150, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                BuildWorld(seed);
                SetCells(cells);
            },
            [&] {
                void *const block = ::operator new(sizeof(T));
                drawfx::AddRange(block, sizeof(T), 0x73000000);
                BuildObject<T>(ctx, block, route);
                NoteNewFactory<T>(block, route == kOurs);
                UseTables<T>(block, route, {});
                FillObject<T>(block);
                Fields<T>(block).mRefCount = 1;
                EndLife<T>(ctx, block, route, 16, 7);
            });
    });
}

// The director's factory: a new object by its factory face, with no reference counted.
template <class T> void CompareCreate(difftest::Context &ctx, const char *name)
{
    CompareSides(ctx, name, 3, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                BuildWorld(seed);
                SetCells(cells);
            },
            [&] {
                auto *const made = static_cast<uint8_t *>(Member<void *(__cdecl *)()>(ctx, route, Rvas<T>::kCreate)());
                Note("count", Fields<T>(made - 16).mRefCount);
                Note("size", Fields<T>(made - 16).mDefaultWidth);
                Note("tables", vtpair::IsTableOf(*reinterpret_cast<uint32_t *>(made - 16),
                                                 route == kOriginal ? vtpair::Side::Original : vtpair::Side::Ours, T::kVTable));
                Note("counted", CallSlot(made, 0, 1));
                Note("counted", CallSlot(made, 0, 2)); // the last: the object is gone
            });
    });
}

} // namespace

// ---- construction ----

// Each: the constructor, the destructor (0x735544, 0x7323a2, 0x73ab6d, 0x73b2bc) and the deleting destructor (0x735556, 0x7323e5,
// 0x73ab7f, 0x73b320).
DIFF_TEST(ThumbnailFactoryDeck_Life, 0x735525) { CompareLives<Deck>(ctx, "Deck"); }
DIFF_TEST(ThumbnailFactoryObject_Life, 0x73230c) { CompareLives<Object>(ctx, "Object"); }
DIFF_TEST(ThumbnailFactoryDecoration_Life, 0x73ab4e) { CompareLives<Decoration>(ctx, "Decoration"); }
DIFF_TEST(ThumbnailFactoryBooth_Life, 0x73b1ba) { CompareLives<Booth>(ctx, "Booth"); }
DIFF_TEST(ThumbnailFactoryBooth_Create, 0x73be32) { CompareCreate<Booth>(ctx, "Booth"); }
DIFF_TEST(ThumbnailFactoryDeck_Create, 0x735575) { CompareCreate<Deck>(ctx, "Deck"); }
DIFF_TEST(ThumbnailFactoryObject_Create, 0x7324e6) { CompareCreate<Object>(ctx, "Object"); }
DIFF_TEST(ThumbnailFactoryDecoration_Create, 0x73ab9e) { CompareCreate<Decoration>(ctx, "Decoration"); }

// ---- cTSUIThumbnailFactoryObject ----

DIFF_TEST(ThumbnailFactoryObject_AddSubject, 0x7326f2)
{
    CompareRoutes<Object>(ctx, "AddSubject", {19, 20, 21, 22, 24, 25, 30}, [](drawfx::Cells &cells, Route) {
        shape::StandIn needs{0x73252c, &Object::NeedsShapeColorLight, &StandNeedsLight};
        shape::StandIn light{0x732407, &Object::AddShapeColorLight, &StandAddLight};
        if (gW.Chance(20)) cells.Set(kSimulationCell, 0u);
        NoteResult(CallSlot(gW.object, 0, 12, gW.args(), gW.args()));
    }, 3000);
}

DIFF_TEST(ThumbnailFactoryObject_RemoveSubject, 0x732588)
{
    CompareRoutes<Object>(ctx, "RemoveSubject", {20}, [](drawfx::Cells &, Route) {
        Peek<Object> &o = Fields<Object>(gW.object);
        if (o.mModel) o.mModel = reinterpret_cast<cICompositionTreeNode *>(&gW.sceneObject.object);
        gW.sceneObject.face.value[1] = Field<void *>(gW.object, 0x74) != nullptr;
        // The real one drops the model as well.
        gW.self.On(20, [](Fake &, const uint32_t *) { return Fields<Object>(gW.object).mModel.Assign(nullptr), 0u; });
        CallSlot<void>(gW.object, 0, 13, gW.args(), gW.args());
    }, 1500);
}

DIFF_TEST(ThumbnailFactoryObject_NeedsShapeColorLight, 0x73252c)
{
    CompareRoutes<Object>(ctx, "NeedsShapeColorLight", {}, [&](drawfx::Cells &, Route route) {
        NoteResult(Member<bool(__cdecl *)(void *)>(ctx, route, 0x73252c)(gW.Or(gW.lotObject, 5)));
    }, 1000);
}

DIFF_TEST(ThumbnailFactoryObject_AddShapeColorLight, 0x732407)
{
    CompareRoutes<Object>(ctx, "AddShapeColorLight", {}, [&](drawfx::Cells &, Route route) {
        Member<void(__thiscall *)(void *)>(ctx, route, 0x732407)(gW.object);
        auto *const light = static_cast<nGZSceneGraph::cILight *>(gW.light);
        Note("light", light->GetLightType());
        Note("counted", light->AddRef());
        Note("counted", light->Release()); // the fake node kept no reference: the last
    }, 10);
}

// ---- cTSUIThumbnailFactoryCANHObjects ----

DIFF_TEST(ThumbnailFactoryDecoration_AddSubject, 0x73abe1)
{
    CompareRoutes<Decoration>(ctx, "Decoration", {19, 21, 22, 24, 25, 30}, [](drawfx::Cells &, Route) {
        NoteResult(CallSlot(gW.object, 0, 12, gW.args(), gW.args()));
    }, 600);
}

// ---- cTSUIThumbnailFactoryDeckFoundation ----

DIFF_TEST(ThumbnailFactoryDeck_GetDeckInfo, 0x7355b8)
{
    CompareRoutes<Deck>(ctx, "GetDeckInfo", {}, [&](drawfx::Cells &cells, Route route) {
        if (gW.Chance(4)) cells.Set(kGlobalsCell, 0u);
        cRZString wall("w"), floor("f"), model("m");
        uint32_t tileShape = 0x5e5e5e5e, kind = 0x5e5e5e5e;
        uint8_t hasWalls[4] = {0x5e, 0x5e, 0x5e, 0x5e};
        using Fn = bool(__cdecl *)(uint32_t, cRZString *, cRZString *, cRZString *, uint32_t *, uint32_t *, uint8_t *);
        NoteResult(Member<Fn>(ctx, route, 0x7355b8)(gW.args(), &wall, &floor, &model, &tileShape, &kind, hasWalls));
        Note("texts", {Hash(wall.ToChar()), Hash(floor.ToChar()), Hash(model.ToChar())});
        Note("values", {tileShape, kind, hasWalls[0], hasWalls[1]});
    }, 4000);
}

DIFF_TEST(ThumbnailFactoryDeck_AddSubject, 0x7357b9)
{
    CompareRoutes<Deck>(ctx, "Deck", {19, 21, 23, 25}, [](drawfx::Cells &cells, Route) {
        shape::StandIn info{0x7355b8, &Deck::GetDeckInfo, &StandDeckInfo};
        gW.com.value[0] = 100;
        if (gW.Chance(4)) cells.Set(kStateServiceCell, 0u);
        NoteResult(CallSlot(gW.object, 0, 12, gW.args(), gW.args()));
    }, 1000);
}

// ---- cTSUIThumbnailFactoryPhotoBooth ----

// A poser, and its end (0x73b243).
DIFF_TEST(ThumbnailFactoryBooth_PoserLife, 0x73b13a)
{
    using ConstructPoser = Booth::cPoser *(__thiscall *)(void *, void *, void *, void *, void *, uint32_t);
    CompareSides(ctx, "Poser", 200, [&](Route route, uint32_t seed) {
        return drawfx::Side([&] { BuildWorld(seed); }, [&] {
            alignas(8) uint8_t memory[sizeof(Booth::cPoser)];
            std::memset(memory, 0x5e, sizeof(memory));
            void *const queue = gW.Chance(20) ? nullptr : static_cast<void *>(&gW.queue.object);
            Fake *const person = gW.Or(gW.person[0], 20), *const transform = gW.Or(gW.node, 20), *const model = gW.Or(gW.model, 20);
            Booth::cPoser *const poser =
                Member<ConstructPoser>(ctx, route, 0x73b13a)(memory, person, transform, model, queue, gW.args());
            Note("constructed", static_cast<void *>(poser) == memory);
            NotePoser(*poser);
            poser->mAnimation.FromChar(gW.Of(kAnimations));
            shape::DeleteRecorder deletes;
            deletes.Begin();
            Member<Destruct>(ctx, route, 0x73b243)(poser);
            deletes.End();
            for (int i = 0; i < deletes.Count(); ++i) Note("block", uint32_t(deletes.At(i).size));
            deletes.Release();
            NoteRefs();
        });
    });
}

DIFF_TEST(ThumbnailFactoryBooth_ClearPosers, 0x73b7b2)
{
    CompareRoutes<Booth>(ctx, "ClearPosers", {}, [](drawfx::Cells &, Route) { NoteResult(CallSlot(gW.object, 0, 35)); }, 50);
}

DIFF_TEST(ThumbnailFactoryBooth_Shutdown, 0x73c127)
{
    CompareRoutes<Booth>(ctx, "Shutdown", {}, [](drawfx::Cells &, Route) { NoteResult(CallSlot(gW.object, 16, 5)); }, 50);
}

DIFF_TEST(ThumbnailFactoryBooth_AddPoser, 0x73b342)
{
    CompareRoutes<Booth>(ctx, "AddPoser", {}, [](drawfx::Cells &, Route) {
        shape::StandIn skins{0x3a9bd0, &CopyOutfitSkins, &StandSkins};
        Peek<Booth> &o = Fields<Booth>(gW.object);
        o.mModel = To<cICompositionTreeNode>(&gW.child);
        o.mAnimManager = reinterpret_cast<nGZSceneDBAnim::cIAnimManager *>(&gW.animManager.object);
        for (uint32_t n = 1 + gW.Below(2); n; --n) NoteResult(CallSlot(gW.object, 0, 36, gW.Or(gW.person[gW.Below(kPeople)], 5)));
    }, 1000);
}

DIFF_TEST(ThumbnailFactoryBooth_PlacePoser, 0x73be78)
{
    CompareRoutes<Booth>(ctx, "PlacePoser", {}, [](drawfx::Cells &, Route) {
        Booth::cPoser poser(To<cITSPerson>(&gW.person[0]), To<nGZSceneGraph::cITransformNode>(gW.Or(gW.node, 7)),
                            To<cICompositionTreeNode>(&gW.model),
                            gW.Chance(7) ? nullptr : reinterpret_cast<nGZSceneDBAnim::cIChoreoQueue *>(&gW.queue.object),
                            gW.args() % 5 - 1);
        poser.mAnimation.FromChar(gW.Chance(80) ? "a pose with a name longer than fifteen" : gW.Of(kAnimations));
        CallSlot<void>(gW.object, 0, 37, &poser);
        NotePoser(poser);
    }, 2000);
}

DIFF_TEST(ThumbnailFactoryBooth_ChoosePose, 0x73bd70)
{
    CompareRoutes<Booth>(ctx, "ChoosePose", {}, [](drawfx::Cells &, Route) {
        Booth::cPoser poser(To<cITSPerson>(&gW.person[0]), nullptr, nullptr, nullptr, gW.Below(4));
        poser.mAnimation.FromChar(gW.Of(kAnimations));
        const uint32_t pose = gW.Chance(90) ? gW.Below(5) : uint32_t(gW.args());
        CallSlot<void>(gW.object, 0, 38, gW.Chance(5) ? nullptr : &poser, pose);
        NotePoser(poser);
    }, 2000);
}

DIFF_TEST(ThumbnailFactoryBooth_AddSubject, 0x73c0cc)
{
    CompareRoutes<Booth>(ctx, "Booth", {37, 38}, [](drawfx::Cells &cells, Route) {
        if (gW.Chance(5)) cells.Set(kGlobalsCell, 0u);
        const uint32_t picture = gW.Below(4);
        NoteResult(CallSlot(gW.object, 0, 12, picture, uint32_t(gW.args())));
    }, 200);
}

DIFF_TEST(ThumbnailFactoryBooth_RenderWithProperties, 0x73b7d4)
{
    CompareRoutes<Booth>(ctx, "RenderWithProperties", {12, 14, 15, 17, 18, 19, 24, 26, 28, 36}, [](drawfx::Cells &, Route) {
        gW.globals.Returns(26, &gW.objects);
        gW.objects.On(29, [](Fake &, const uint32_t *) {
            const uint32_t which = gW.script() % 8;
            if (which == 7) gW.person[1].faceCount = 0; // not a person
            return which == 6 ? 0u : shape::P(&gW.person[which & 1]);
        });
        gW.properties.On(9, [](Fake &, const uint32_t *a) {
            static const uint32_t moods[] = {0, 1, 2, 1, 0, 2, 3, 0xffffffff};
            const char *const key = At<GZServiceString>(a[0]).c_str();
            const bool isByte = std::strcmp(key, "successCase") == 0;
            uint32_t &value = At<uint32_t>(a[1] + 4);
            Note("property", {Hash(key), isByte ? value & 0xff : value});
            if (isByte) At<uint8_t>(a[1] + 4) = uint8_t(gW.script());
            else value = std::strcmp(key, "type") == 0 ? moods[gW.script() % 8] : uint32_t(gW.script());
            return gW.Truth(97);
        });
        gW.self.On(14, [](Fake &, const uint32_t *) { return gW.Truth(95); });
        gW.self.On(26, [](Fake &, const uint32_t *) { return gW.Truth(92); });
        gW.self.On(18, [](Fake &, const uint32_t *) {
            const auto &rect = Fields<Booth>(gW.object).mPictureRect;
            Note("picture", {uint32_t(rect.left), uint32_t(rect.top), uint32_t(rect.right), uint32_t(rect.bottom)});
            return gW.Truth(50);
        });
        gW.self.On(36, [](Fake &, const uint32_t *) { // a poser, as the real one adds
            const uint32_t added = gW.Truth(75);
            if ((added & 0xff) != 0)
                Field<std::vector<Booth::cPoser>>(gW.object, 0x8c).push_back(Booth::cPoser(nullptr, nullptr, nullptr, nullptr, 1));
            return added;
        });
        Fake *const properties = gW.Or(gW.properties, 3);
        const uint32_t flags = gW.args(), instance = gW.args(), resource = gW.args(), iid = gW.args();
        NoteResult(CallSlot(gW.object, 16, 8, flags, properties, instance, resource, iid, &gW.out));
        const auto &rect = Fields<Booth>(gW.object).mPictureRect;
        Note("picture", {uint32_t(rect.left), uint32_t(rect.top), uint32_t(rect.right), uint32_t(rect.bottom)});
    }, 2000);
}

// Slot 9 draws nothing (the folded body 0x147110, not hooked).
DIFF_TEST(ThumbnailFactoryBooth_Render, 0x147110)
{
    CompareRoutes<Booth>(ctx, "Render", {}, [](drawfx::Cells &, Route) {
        NoteResult(CallSlot(gW.object, 16, 9, 1u, 2u, 3u, &gW.out));
    }, 5);
}

DIFF_TEST(CopyOutfitSkins, 0x3a9bd0)
{
    CompareSides(ctx, "CopyOutfitSkins", 1500, [&](Route route, uint32_t seed) {
        return drawfx::Side([&] { BuildWorld(seed); }, [&] {
            using Fn = void(__cdecl *)(void *, void *, uint32_t);
            const uint32_t parts = seed < 64 ? 1u << seed % 32 : gW.Chance(10) ? 0x3f : uint32_t(gW.args() & gW.args());
            Fake *const source = gW.Or(gW.node, 5), *const model = gW.Or(gW.model, 5);
            Member<Fn>(ctx, route, 0x3a9bd0)(source, model, parts);
            NoteRefs();
        });
    });
}

// ---- cTSUIThumbnailFactoryContext ----

namespace {

constexpr unsigned kOwnSlots = 6, kFaceSlotCount = 21;
constexpr uint32_t kFace = 8; // cITSUIThumbnailFactoryContext in the object

struct ContextTables {
    void *own[kOwnSlots], *face[kFaceSlotCount];
};

void UseContextTables(void *memory, Route route, ContextTables &tables)
{
    if (route != kHooked) return;
    static const hookedtable::HookedTable own{Context::kVTable, kOwnSlots}, face{Context::kContextVTable, kFaceSlotCount};
    std::memcpy(tables.own, own.slots.data(), sizeof(tables.own));
    std::memcpy(tables.face, face.slots.data(), sizeof(tables.face));
    static_cast<void **>(memory)[0] = tables.own;
    static_cast<void **>(memory)[2] = tables.face;
}

// Notes every word of a new context but the tables' (its side's) and the name, by its text.
void NoteNewContext(void *memory, bool ours)
{
    const auto *const words = static_cast<const uint32_t *>(memory);
    const vtpair::Side side = ours ? vtpair::Side::Ours : vtpair::Side::Original;
    Note("tables", {vtpair::IsTableOf(words[0], side, Context::kVTable),
                    vtpair::IsTableOf(words[2], side, Context::kContextVTable)});
    for (unsigned i = 1; i < sizeof(Context) / 4; ++i)
        if (i != 2 && (i < 0x18 / 4 || i >= 0x38 / 4)) Note("built", {i, words[i]});
    Note("name", Hash(Field<cRZString>(memory, 0x18).ToChar()));
}

void NoteContext(void *memory)
{
    Note("context", {Field<uint32_t>(memory, 4), Hash(Field<cRZString>(memory, 0x18).ToChar()), Field<uint32_t>(memory, 0x38),
                     Ptr(Field<void *>(memory, 0x3c)), Ptr(Field<void *>(memory, 0x40)), Ptr(Field<void *>(memory, 0x44)),
                     Field<uint32_t>(memory, 0x48), Field<uint32_t>(memory, 0x4c)});
    for (void *const entry : Field<std::vector<void *>>(memory, 0xc)) Note("material", Ptr(entry));
}

// One call of a slot of the context's face (or QueryInterface and the counts, of either).
void UseContext(void *context)
{
    const auto maybe = [](void *object) { return gW.Chance(25) ? nullptr : object; };
    void *out = nullptr;
    switch (gW.Below(20)) {
    case 0:
    case 1: {
        static const uint32_t iids[] = {cITSUIThumbnailFactoryContext::kIid, 1, 0x1234};
        const uint32_t iid = gW.Of(iids);
        const uint32_t face = gW.Chance(50) ? kFace : 0;
        void **const to = gW.Chance(15) ? nullptr : &out;
        NoteResult(CallSlot<bool>(context, face, 0, iid, to));
        Note("out", Ptr(out));
        if (out != nullptr) CallSlot(out, 0, 2);
        break;
    }
    case 2: {
        const uint32_t face = gW.Chance(50) ? kFace : 0;
        Note("counted", CallSlot(context, face, 1));
        Note("counted", CallSlot(context, face, 2));
        break;
    }
    case 3: Note("count", CallSlot(context, kFace, 3)); break;
    case 4: Note("material", Ptr(CallSlot<void *>(context, kFace, 4, gW.Chance(90) ? gW.Below(6) : uint32_t(gW.args())))); break;
    case 5:
    case 6:
    case 7:
    case 8: CallSlot<void>(context, kFace, 5, maybe(&gW.entry[gW.Below(kMaterialEntries)])); break;
    case 9:
        if (gW.Chance(30)) CallSlot<void>(context, kFace, 6);
        break;
    case 10: {
        const cRZString name(gW.Of(kNames));
        CallSlot<void>(context, kFace, 7, &name);
        break;
    }
    case 11: Note("name", Hash(CallSlot<cRZString *>(context, kFace, 8)->ToChar())); break;
    case 12: CallSlot<void>(context, kFace, 9, uint32_t(gW.args())); break;
    case 13: CallSlot<void>(context, kFace, 11, maybe(&gW.selector)); break;
    case 14: CallSlot<void>(context, kFace, 13, maybe(&gW.product.object)); break;
    case 15: CallSlot<void>(context, kFace, 15, maybe(&gW.lotObject)); break;
    case 16: CallSlot<void>(context, kFace, 17, uint32_t(gW.args()), uint32_t(gW.args())); break;
    case 17: CallSlot<void>(context, kFace, 18); break;
    default:
        Note("getters", {CallSlot(context, kFace, 10), Ptr(CallSlot(context, kFace, 12)), Ptr(CallSlot(context, kFace, 14)),
                         Ptr(CallSlot(context, kFace, 16)), CallSlot(context, kFace, 19), CallSlot(context, kFace, 20)});
    }
}

} // namespace

// A context's whole life: built, filled and used through its slots (0x73c427 QueryInterface, 0x73c40a GetMaterialAt,
// 0x73c358 AddMaterial, 0x73c47d SetModelName, 0x73c48d SetSize, 0x73c46c ResetSize and the folded ones), ended by the
// destructor 0x73c2c4 or the deleting destructor 0x73c339.
DIFF_TEST(ThumbnailFactoryContext_Life, 0x73c263)
{
    CompareSides(ctx, "Context", 600, [&](Route route, uint32_t seed) {
        return drawfx::Side([&] { BuildWorld(seed); }, [&] {
            void *const block = ::operator new(sizeof(Context));
            drawfx::AddRange(block, sizeof(Context), 0x73000000);
            BuildObject<Context>(ctx, block, route);
            NoteNewContext(block, route == kOurs);
            ContextTables tables;
            UseContextTables(block, route, tables);
            Field<uint32_t>(block, 4) = 1;
            for (uint32_t n = gW.Below(60); n; --n) {
                UseContext(block);
                NoteContext(block);
            }
            EndLife<Context>(ctx, block, route, kFace, 3);
        });
    });
}

DIFF_TEST(ThumbnailFactoryContext_Create, 0x73c3c7)
{
    CompareSides(ctx, "Context", 3, [&](Route route, uint32_t seed) {
        return drawfx::Side([&] { BuildWorld(seed); }, [&] {
            auto *const made = static_cast<uint8_t *>(Member<void *(__cdecl *)()>(ctx, route, Rvas<Context>::kCreate)());
            NoteNewContext(made - kFace, route != kOriginal);
            Note("counted", CallSlot(made, 0, 1));
            Note("counted", CallSlot(made, 0, 2)); // the last: the object is gone
        });
    });
}
