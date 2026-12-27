// Differential tests for the ten thumbnail factories of the build catalogue (src/ui/cTSUIThumbnailFactoryBuild.h) and
// what they make their scenes with (src/ui/cTSUIThumbnailFactoryBuildScene.h), lane 261223d. Their base classes:
// ui_thumbnail_factory.cpp and ui_thumbnail_factory_scene.cpp.
//
// Each case runs on three routes: the original's constructor and tables, ours (the hook rows' constructor and the
// compiler's tables), and the game's tables with the hook rows in (tests/hooked_table.h: the adapters). The base slots
// AddSubject calls (19, 21, 22, 23, 25) are the test's fake, and so is the outside (tests/drawfx_core.h): catalogue,
// products, object definitions, scene system, and every object the COM director makes. The answers come from a script
// seeded with the case; a byte answer has junk in its high bytes. A log holds every call with what it passes (names,
// positions, rotations, mesh data, bit for bit), the counts taken and dropped in order, the result, and each object's
// reference count at the end.
//
// Stood in for on both sides (each verified by its own tests): GZCOM 0x1ae18d, TSGlobals 0x20ddfb, GetCachedQueriedObject
// 0xae8900.
//
// Narrowings (what the callers and the engine's classes guarantee):
// - 0x73834e (fireplace) AddSubject: the COM director always makes the group (dereferenced unchecked at 0x738577) and
//   transform nodes (unchecked at 0x73855b, 0x7385f2, 0x73868a, 0x738728), whatever it answers.
// - 0x73705a (stairs) AddSubject: the COM director always makes the transform (unchecked at 0x7371e7) and group nodes
//   (unchecked at 0x737204), whatever it answers.
// - 0x737a8d (roof pattern) AddSubject: the COM director always makes the tangent builder (unchecked at 0x737e39; null
//   already passed to AddPart at 0x737e2a).
// - 0x734e3f (terrain) AddSubject: the factory has a context. The original uses it unchecked at 0x734e52 (the service sets
//   one before it asks for a picture).
// - 0x7379fe MakeRoofMaterial (and 0x737a8d, which calls it): there is a material manager (unchecked at 0x737a12), it has
//   a definition for the name (unchecked at 0x737a33), and the definition makes a copy (unchecked at 0x737a45).
// - 0x7368d0 (awning) AddSubject: the scene system's cell is filled. The original calls GetCachedStateService at 0x73693c
//   before checking the model name at 0x736946; with no model name and an empty cell the original fills it, while ours
//   leaves that to the next model looked up.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "hooked_table.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "gz/cIGZCOM.h"
#include "misc/UtilitiesE.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cMaterialManager.h"
#include "ts/cTSCustomContentSupportProducts.h" // the products' interface ids
#include "ui/cTSUIThumbnailFactoryBuild.h"
#include "ui/cTSUIThumbnailFactoryBuildScene.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <initializer_list>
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
using U = uint32_t;

// ---- the classes ----

struct Kind {
    const char *name;
    uint32_t vtable, factoryVTable;
    const void *(*ownVTable)();
    const void *(*ownFactoryVTable)();
    uint32_t construct, destruct, deletingDestructor, create, addSubject;
};
template <class F>
constexpr Kind KindOf(const char *name, uint32_t construct, uint32_t destruct, uint32_t deleting, uint32_t create, uint32_t add)
{
    static_assert(sizeof(F) == 0x70);
    return {name, F::kVTable, F::kFactoryVTable, &F::OwnVTable, &F::OwnFactoryVTable, construct, destruct, deleting, create, add};
}
enum KindIndex { kAwning, kDormer, kFence, kFenceArch, kFireplace, kFloor, kStairs, kRoof, kTerrain, kWall, kKinds };
const Kind kKind[kKinds] = {
    KindOf<cTSUIThumbnailFactoryAwning>("Awning", 0x73683d, 0x73685c, 0x73686e, 0x73688d, 0x7368d0),
    KindOf<cTSUIThumbnailFactoryDormer>("Dormer", 0x737455, 0x737474, 0x737486, 0x7374a5, 0x7374e8),
    KindOf<cTSUIThumbnailFactoryFence>("Fence", 0x732f2b, 0x732f4a, 0x732f5c, 0x733311, 0x733354),
    KindOf<cTSUIThumbnailFactoryFenceArch>("FenceArch", 0x733817, 0x733836, 0x733848, 0x733867, 0x7338aa),
    KindOf<cTSUIThumbnailFactoryFireplace>("Fireplace", 0x738120, 0x73813f, 0x738151, 0x738170, 0x73834e),
    KindOf<cTSUIThumbnailFactoryFloorPattern>("FloorPattern", 0x734716, 0x734735, 0x734747, 0x734766, 0x7347a9),
    KindOf<cTSUIThumbnailFactoryModularStairs>("ModularStairs", 0x736ec3, 0x736ee2, 0x736ef4, 0x736f13, 0x73705a),
    KindOf<cTSUIThumbnailFactoryRoofPattern>("RoofPattern", 0x73796b, 0x73798a, 0x73799c, 0x7379bb, 0x737a8d),
    KindOf<cTSUIThumbnailFactoryTerrainPattern>("TerrainPattern", 0x734dac, 0x734dcb, 0x734ddd, 0x734dfc, 0x734e3f),
    KindOf<cTSUIThumbnailFactoryWallPattern>("WallPattern", 0x733ec0, 0x733edf, 0x733ef1, 0x733f10, 0x733f53),
};

#define FACTORY_PAIRS(Class)                                                                                           \
    {#Class, Class::kVTable, &Class::OwnVTable}, {#Class "_factory", Class::kFactoryVTable, &Class::OwnFactoryVTable}
const vtpair::Entry kPairs[] = {
    FACTORY_PAIRS(cTSUIThumbnailFactoryAwning),         FACTORY_PAIRS(cTSUIThumbnailFactoryDormer),
    FACTORY_PAIRS(cTSUIThumbnailFactoryFence),          FACTORY_PAIRS(cTSUIThumbnailFactoryFenceArch),
    FACTORY_PAIRS(cTSUIThumbnailFactoryFireplace),      FACTORY_PAIRS(cTSUIThumbnailFactoryFloorPattern),
    FACTORY_PAIRS(cTSUIThumbnailFactoryModularStairs),  FACTORY_PAIRS(cTSUIThumbnailFactoryRoofPattern),
    FACTORY_PAIRS(cTSUIThumbnailFactoryTerrainPattern), FACTORY_PAIRS(cTSUIThumbnailFactoryWallPattern),
};
static_assert(sizeof(kPairs) / sizeof(kPairs[0]) == 2 * kKinds);
REGISTER_VT_PAIRS(kPairs);

// The base class with its fields in reach.
struct Peek : Scene {
    bool AddSubject(uint32_t, uint32_t) override { return false; }
    using Scene::mAppliedMaterials;
    using Scene::mContext;
    using Scene::mLightNodes;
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
#define FAKE_IFACE_OF(id, count, unknown, ...)                                                                         \
    constexpr auto id##Slots = Slots<count>({__VA_ARGS__}, unknown);                                                   \
    constexpr Iface id = {#id, count, id##Slots.data(), false, drawfx::kTestTable}
#define FAKE_IFACE(id, count, ...) FAKE_IFACE_OF(id, count, true, __VA_ARGS__)
// An interface whose cIGZUnknown is a virtual base: its first slots are its own.
#define FAKE_VB_IFACE(id, count, ...) FAKE_IFACE_OF(id, count, false, __VA_ARGS__)

FAKE_IFACE(kCom, 13, {3, "GetClassObject", "uua"});
FAKE_IFACE(kGlobals, 25, {16, "GetCatalog", ""}, {24, "GetObjectDefTable", ""});
FAKE_IFACE(kCatalog, 111, {26, "FindFenceByKey", "ub"}, {27, "GetDefaultFence", ""}, {31, "FindHalfWallByKey", "u"},
           {34, "FindFenceArchByKey", "ub"}, {54, "FindStairs", "u"}, {57, "FindFireplace", "u"}, {61, "FindAwningByKey", "u"},
           {64, "FindRoof", "u"}, {67, "FindRoofPattern", "ub"});
FAKE_IFACE(kFolder, 50, {14, "FindObject", "u"}, {16, "FindObjectByName", "s"}, {21, "FindLeadContained", "a"});
FAKE_IFACE(kSelector, 34, {4, "GetDefinition", ""}, {18, "GetBehavior", ""});
FAKE_IFACE(kBehavior, 40, {39, "CheckFramework", "uua"});
FAKE_IFACE(kDefinition, 20, {3, "GetField", "u"});
FAKE_IFACE(kSystem, 104, {23, "FindModel", "saauas"});
FAKE_IFACE(kNode, 100, {15, "Clone", "uuaa"}, {45, "AddChild", "a"}, {64, "SetTranslation", "F3"}, {65, "SetRotation", "F4"},
           {94, "AddShape", "a"});
FAKE_IFACE(kShape, 61, {34, "BindMaterial", "ss"}, {41, "AddPart", "au"});
FAKE_IFACE(kGeometry, 50, {32, "AddPart", "a"});
FAKE_IFACE(kMaterial, 27, {7, "Clone", ""}, {10, "SetMaterialName", "s"}, {12, "SetMaterialType", "s"}, {13, "SetProperty", "ss"});
FAKE_IFACE(kMaterials, 38, {19, "FindOrLoad", "s"}, {20, "AddRefIndex", "u"}, {21, "ReleaseIndex", "u"},
           {23, "AddMaterial", "au"}, {33, "GetInfo", "au"});
FAKE_IFACE(kContext, 21, {14, "GetProduct", ""});
FAKE_IFACE(kUnknownBase, 3, {0, "QueryInterface", "ua"});
FAKE_VB_IFACE(kMesh, 48, {0, "Reset", "b"}, {1, "Finish", ""}, {9, "AddPosition", "F3"}, {10, "AddNormal", "F3"},
              {11, "AddTexCoord", "F2u"}, {27, "SetGroupName", "s"}, {28, "MarkUnknown", ""}, {29, "CommitGroup", ""},
              {35, "AddPositionIndex", "u"}, {36, "AddNormalIndex", "u"}, {37, "AddTexCoordIndex", "uu"});
FAKE_VB_IFACE(kTangents, 1, {0, "AddName", "s"});
FAKE_VB_IFACE(kText, 19, {18, "GetNameText", ""});
FAKE_VB_IFACE(kNoFace, 1, {0, "none", ""});
FAKE_VB_IFACE(kFenceProduct, 12, {6, "RailModelName", ""}, {8, "Name", ""});
FAKE_VB_IFACE(kArchProduct, 8, {4, "CenterModelName", ""}, {5, "EastModelName", ""}, {6, "WestModelName", ""},
              {7, "ArchPostModelName", ""});
FAKE_VB_IFACE(kAwningProduct, 27, {22, "HCapPoleModelName", ""});
FAKE_VB_IFACE(kRoofProduct, 8, {5, "DefaultRoofPatternName", ""});
FAKE_VB_IFACE(kFireplaceProduct, 12, {7, "MantleObjectName", ""}, {8, "ChimneyHearthObjectName", ""},
              {9, "ChimneyTopObjectName", ""});
FAKE_VB_IFACE(kStairsProduct, 2, {1, "PartObjectId", "u"});
FAKE_VB_IFACE(kPatternProduct, 12, {8, "MaterialName", ""});
FAKE_VB_IFACE(kRoofPatternProduct, 14, {8, "TopTexture", ""}, {9, "TopNormalMapTexture", ""}, {10, "IsTopNormalMapEnabled", ""});
FAKE_VB_IFACE(kPaintProduct, 8, {4, "GetName", ""});
// The base slots AddSubject calls.
FAKE_IFACE(kSelf, 35, {19, "SetModel", "aa"}, {21, "SetModelRotation", "F4"}, {22, "FrameModel", ""}, {23, "FrameModelFrom", "f"},
           {25, "LoadLightRig", "s"});

// ---- the world ----

constexpr uint32_t kStateServiceCell = 0x10cc458;
constexpr uint32_t kGroupClass = 0x65245517, kTransformClass = 0x65246462, kShapeClass = 0xfc6eb1f7, kGeometryClass = 0x7ba3838c,
                   kMeshClass = 0x9bffc10d, kTangentClass = 0x5d054225, kMaterialClass = 0x49596978;

// A product: its own face, and its cIGZUnknown and text faces as the first two virtual bases. `bases` has room for the
// half wall's six, whose last is a fence.
struct ProductFake {
    Fake face, unknown, text;
    int32_t bases[7];
    struct {
        const void *table;
        const int32_t *bases;
        const void *unknownTable, *textTable, *noTable;
    } object;

    template <const Iface &I> void Reset(uint32_t id)
    {
        face.Reset<I>(id);
        unknown.Reset<kUnknownBase>(id + 1);
        text.Reset<kText>(id + 2);
        text.Returns(18, "the product's text");
        object.bases = bases;
        bases[0] = -4;
        bases[1] = 4;
        bases[2] = 8;
        for (unsigned i = 3; i < 7; ++i) bases[i] = 12;
        face.Embed(&object.table);
        unknown.Embed(&object.unknownTable);
        text.Embed(&object.textTable);
        object.noTable = nullptr;
        drawfx::AddRange(&object, sizeof(object), 0x60000000 | id << 8);
    }
};

// A geometry builder: its own face and its cIGeometryBuilder, a virtual base.
const int32_t kBuilderBases[2] = {-4, 4};
struct BuilderFake {
    Fake face, unknown;
    struct {
        const void *table;
        const int32_t *bases;
        const void *unknownTable;
    } object;

    template <const Iface &I> void Reset(uint32_t id)
    {
        face.Reset<I>(id);
        unknown.Reset<kUnknownBase>(id + 1);
        object.bases = kBuilderBases;
        face.Embed(&object.table);
        unknown.Embed(&object.unknownTable);
        drawfx::AddRange(&object, sizeof(object), 0x60000000 | id << 8);
    }
};

constexpr unsigned kNodes = 24, kShapes = 2, kSelectors = 4;

struct World {
    std::mt19937 args;   // the call's arguments and the state
    std::mt19937 script; // the fakes' answers, in call order

    Fake self, com, globals, catalog, folder, selector[kSelectors], lead[kSelectors], behavior[2 * kSelectors],
        definition[2 * kSelectors], state, node[kNodes], shape[kShapes], geometry, material, materialCopy, materials, context;
    BuilderFake mesh, tangents;
    ProductFake fence, defaultFence, halfWall, halfWallFence, arch, awning, roof, fireplace, stairs, pattern, roofPattern, paint,
        contextProduct;
    unsigned nodesMade, shapesMade;
    bool alwaysMade;   // groups are made even when the answer is false
    uint32_t failures; // percent of the director's answers that are false
    uint32_t partId[5];

    alignas(8) uint8_t object[sizeof(Scene)];
    void *primary[35], *face[10];

    Peek *peek() { return reinterpret_cast<Peek *>(object); }

    uint32_t Below(uint32_t n) { return args() % n; }
    bool Chance(uint32_t percent) { return args() % 100 < percent; }
    template <class T, size_t N> T Of(const T (&list_)[N]) { return list_[args() % N]; }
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

template <class T> T &At(uint32_t address) { return *reinterpret_cast<T *>(uintptr_t(address)); }
bool Yes(uint32_t answer) { return (answer & 0xff) != 0; }

void Give(uint32_t out, Fake &fake)
{
    ++fake.refs;
    At<void *>(out) = &fake;
}
template <class F> void Give(uint32_t out, F &fake)
{
    ++fake.unknown.refs;
    At<void *>(out) = &fake.object;
}

Fake *NextNode()
{
    if (gW.nodesMade == kNodes) {
        drawfx::gErrors.push_back("more nodes than the test has");
        return nullptr;
    }
    return &gW.node[gW.nodesMade++];
}

// cIGZCOM::GetClassObject: a false answer may still come with an object, which then has to be let go of.
uint32_t MakeObject(Fake &, const uint32_t *a)
{
    const uint32_t answer = gW.Truth(100 - gW.failures);
    const bool unchecked = a[0] == kTangentClass || a[0] == kTransformClass || (gW.alwaysMade && a[0] == kGroupClass);
    // The terrain's material is the one object whose answer is not looked at but whose pointer is.
    const bool made = unchecked || (a[0] == kMaterialClass ? gW.script() % 100 >= gW.failures
                                                           : Yes(answer) || gW.script() % 2 == 0);
    if (!made) return answer;
    switch (a[0]) {
    case kGroupClass:
    case kTransformClass:
        if (Fake *const node = NextNode()) Give(a[2], *node);
        break;
    case kShapeClass: Give(a[2], gW.shape[gW.shapesMade++ % kShapes]); break;
    case kGeometryClass: Give(a[2], gW.geometry); break;
    case kMeshClass: Give(a[2], gW.mesh); break;
    case kTangentClass: Give(a[2], gW.tangents); break;
    case kMaterialClass: Give(a[2], gW.material); break;
    default: drawfx::gErrors.push_back("a class the factories do not make");
    }
    return answer;
}

const char *const kNames[] = {"ufo_model", "a model name longer than fifteen characters", "x", "", "Fence_Post_cres"};
const char *AnyName(uint32_t percentNull) { return gW.Chance(percentNull) ? nullptr : gW.Of(kNames); }

const void *Or(ProductFake &product, uint32_t percentNull) { return gW.Chance(percentNull) ? nullptr : &product.object; }

void BuildProducts()
{
    uint32_t fenceId = 100;
    for (ProductFake *const fence : {&gW.fence, &gW.defaultFence, &gW.halfWallFence}) {
        fence->Reset<kFenceProduct>(fenceId);
        fence->face.Returns(6, AnyName(20));
        fence->face.Returns(8, AnyName(20));
        fenceId += 4;
    }
    gW.halfWall.Reset<kNoFace>(120);
    gW.halfWall.bases[6] = int32_t(drawfx::P(&gW.halfWallFence.object) - drawfx::P(&gW.halfWall.object.bases));
    gW.arch.Reset<kArchProduct>(124);
    for (unsigned slot = 4; slot < 8; ++slot) gW.arch.face.Returns(slot, AnyName(25));
    gW.awning.Reset<kAwningProduct>(128);
    gW.awning.face.Returns(22, AnyName(10));
    gW.roof.Reset<kRoofProduct>(132);
    gW.roof.face.Returns(5, AnyName(10));
    gW.fireplace.Reset<kFireplaceProduct>(136);
    gW.fireplace.face.Returns(7, AnyName(5));
    gW.fireplace.face.Returns(8, AnyName(15));
    gW.fireplace.face.Returns(9, AnyName(15));
    gW.stairs.Reset<kStairsProduct>(140);
    for (uint32_t &id : gW.partId) id = gW.Chance(12) ? 0 : 1 + gW.Below(1000);
    gW.stairs.face.On(1, [](Fake &, const uint32_t *a) { return a[0] < 5 ? gW.partId[a[0]] : 0; });
    gW.pattern.Reset<kPatternProduct>(144);
    gW.pattern.face.Returns(8, AnyName(10));
    gW.roofPattern.Reset<kRoofPatternProduct>(148);
    gW.roofPattern.face.Returns(8, AnyName(10));
    gW.roofPattern.face.Returns(9, AnyName(40));
    gW.roofPattern.face.On(10, [](Fake &, const uint32_t *) { return gW.Truth(50); });
    gW.paint.Reset<kPaintProduct>(152);
    gW.paint.face.Returns(4, AnyName(10));
    gW.contextProduct.Reset<kNoFace>(156);
    gW.contextProduct.unknown.On(0, [](Fake &, const uint32_t *a) {
        const uint32_t answer = gW.Truth(92);
        if (!Yes(answer)) return answer;
        if (a[0] == kPatternProductIid) Give(a[1], gW.pattern);
        else if (a[0] == kTerrainPaintProductIid) Give(a[1], gW.paint);
        else drawfx::gErrors.push_back("a product interface the factories do not ask for");
        return answer;
    });

    gW.catalog.Reset<kCatalog>(160);
    gW.catalog.Returns(26, Or(gW.fence, 60));
    gW.catalog.Returns(27, Or(gW.defaultFence, 15));
    gW.catalog.Returns(31, Or(gW.halfWall, 40));
    gW.catalog.Returns(34, Or(gW.arch, 4));
    gW.catalog.Returns(54, Or(gW.stairs, 4));
    gW.catalog.Returns(57, Or(gW.fireplace, 4));
    gW.catalog.Returns(61, Or(gW.awning, 4));
    gW.catalog.Returns(64, Or(gW.roof, 4));
    gW.catalog.Returns(67, Or(gW.roofPattern, 4));
}

// The object folder and the definitions: a name or an id is one of a few objects, half of which are their own lead.
void BuildDefinitions()
{
    gW.folder.Reset<kFolder>(170);
    const drawfx::Handler any = [](Fake &, const uint32_t *) {
        const uint32_t k = gW.script() % 40;
        return k == 0 ? 0u : drawfx::P(&gW.selector[k % kSelectors]);
    };
    gW.folder.On(14, any);
    gW.folder.On(16, any);
    gW.folder.On(21, [](Fake &, const uint32_t *a) {
        for (unsigned i = 0; i < kSelectors; ++i)
            if (a[0] == drawfx::P(&gW.selector[i])) return i % 2 ? drawfx::P(&gW.lead[i]) : 0u;
        drawfx::gErrors.push_back("the lead of something that is not an object");
        return 0u;
    });
    for (unsigned i = 0; i < 2 * kSelectors; ++i) {
        Fake &selector = i < kSelectors ? gW.selector[i] : gW.lead[i - kSelectors];
        selector.Reset<kSelector>(172 + i);
        gW.behavior[i].Reset<kBehavior>(182 + i);
        gW.definition[i].Reset<kDefinition>(192 + i);
        gW.definition[i].Returns(3, uint32_t(int32_t(gW.Below(8)) - 2));
        if (!gW.Chance(3)) selector.Returns(4, &gW.definition[i]);
        if (!gW.Chance(3)) selector.Returns(18, &gW.behavior[i]);
        gW.behavior[i].On(39, [](Fake &, const uint32_t *a) {
            const uint32_t answer = gW.Truth(93);
            // The string set's text, empty for an entry without any; a failed look-up leaves the string alone.
            if (Yes(answer)) {
                const uint32_t which = gW.script() % 5;
                const std::string text = which == 3 ? "" : kNames[which] + std::to_string(a[1]);
                At<cIGZString>(a[2]).FromChar(text.c_str());
            }
            return answer;
        });
    }
}

void BuildWorld(uint32_t seed)
{
    gW.args.seed(seed * 7919 + 1);
    gW.script.seed(seed * 104729 + 3);
    gW.nodesMade = gW.shapesMade = 0;
    gW.alwaysMade = false;
    gW.failures = seed % 3 == 0 ? 12 : 0;

    gW.com.Reset<kCom>(1);
    gW.com.On(3, &MakeObject);
    gW.globals.Reset<kGlobals>(2);
    if (!gW.Chance(3)) gW.globals.Returns(16, &gW.catalog);
    if (!gW.Chance(3)) gW.globals.Returns(24, &gW.folder);
    gW.state.Reset<kSystem>(3);
    gW.state.On(23, [](Fake &, const uint32_t *a) {
        if (gW.script() % 100 < 80)
            if (Fake *const node = NextNode()) Give(a[4], *node);
        return uint32_t(gW.script());
    });
    for (unsigned i = 0; i < kNodes; ++i) {
        gW.node[i].Reset<kNode>(10 + i);
        gW.node[i].On(15, [](Fake &, const uint32_t *a) {
            if (gW.script() % 100 < 90)
                if (Fake *const copy = NextNode()) Give(a[2], *copy);
            return 0u;
        });
    }
    for (unsigned i = 0; i < kShapes; ++i) gW.shape[i].Reset<kShape>(40 + i);
    gW.geometry.Reset<kGeometry>(44);
    gW.mesh.Reset<kMesh>(46);
    gW.tangents.Reset<kTangents>(48);
    gW.material.Reset<kMaterial>(50);
    gW.material.Returns(7, &gW.materialCopy);
    gW.materialCopy.Reset<kMaterial>(51);
    gW.materials.Reset<kMaterials>(52);
    gW.materials.On(19, [](Fake &, const uint32_t *) { return uint32_t(gW.script() % 1000); });
    gW.materials.On(23, [](Fake &, const uint32_t *) { return uint32_t(gW.script() % 1000); });
    gW.materials.On(33, [](Fake &, const uint32_t *a) {
        At<nGZSceneGraph::MaterialInfo>(a[0]) = {"its name", &gW.material, nullptr, 1, 0};
        return a[0];
    });
    gW.context.Reset<kContext>(54);
    BuildProducts();
    if (!gW.Chance(5)) gW.context.Returns(14, &gW.contextProduct.object);
    BuildDefinitions();
}

// ---- stand-ins ----

bool gNoGlobals, gNoMaterials;
cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gW.com); }
cITSGlobals *__cdecl StandTSGlobals() { return gNoGlobals ? nullptr : reinterpret_cast<cITSGlobals *>(&gW.globals); }
nGZSceneGraph::cIMaterialManager *__cdecl StandMaterials()
{
    return gNoMaterials ? nullptr : reinterpret_cast<nGZSceneGraph::cIMaterialManager *>(&gW.materials);
}
// The game's heap is ours, so either side's strings and objects can be freed by the other.
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
void __cdecl GameDeleteUnsized(void *block) { ::operator delete(block); }

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn globals{0x20ddfb, &TSGlobals, &StandTSGlobals};
    shape::StandIn materials{0xae8900, &GetCachedQueriedObject, &StandMaterials};
};

// ---- the routes ----

enum Route { kOriginal, kOurs, kHooked };
const char *const kRouteNames[] = {"original", "ours", "hooked"};
constexpr unsigned kSlots = 35, kFaceSlots = 10;

// A function by its RVA: the original, or what its hook row installs.
template <class Fn> Fn Function(difftest::Context &ctx, Route route, uint32_t rva)
{
    return route == kOriginal ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(hookedtable::HookAt(rva)->replacement);
}

// Slot `slot` of the face at `face` of `object`.
template <class R = U, class... Args> R CallSlot(void *object, uint32_t face, int slot, Args... args)
{
    void *const self = static_cast<uint8_t *>(object) + face;
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(self))[slot](self, args...);
}

void NoteTables(const void *object, Route route, const Kind &kind)
{
    const auto *const words = static_cast<const uint32_t *>(object);
    const vtpair::Side side = route == kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
    Note("tables", {vtpair::IsTableOf(words[0], side, kind.vtable), vtpair::IsTableOf(words[4], side, kind.factoryVTable)});
}

// Gives the object the copies of its route's tables; `faked` puts the test's fake in the base slots AddSubject calls.
void UseTables(void *memory, Route route, const Kind &kind, bool faked)
{
    if (route == kHooked) {
        const hookedtable::HookedTable primary{kind.vtable, kSlots}, face{kind.factoryVTable, kFaceSlots};
        std::memcpy(gW.primary, primary.slots.data(), sizeof(gW.primary));
        std::memcpy(gW.face, face.slots.data(), sizeof(gW.face));
    } else {
        std::memcpy(gW.primary, *static_cast<void **>(memory), sizeof(gW.primary));
        std::memcpy(gW.face, static_cast<void **>(memory)[4], sizeof(gW.face));
    }
    if (faked) {
        gW.self.Reset<kSelf>(250);
        gW.self.On(25, [](Fake &, const uint32_t *) { return gW.Truth(50); });
        gW.self.Embed(memory);
        for (const unsigned slot : {19u, 21u, 22u, 23u, 25u}) gW.primary[slot] = gW.self.etable[slot];
    }
    static_cast<void **>(memory)[0] = gW.primary;
    static_cast<void **>(memory)[4] = gW.face;
}

void NoteRefs()
{
    for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
}
uint32_t Hash(const char *text)
{
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 16777619u;
    return h;
}
void NoteNames(std::initializer_list<const cRZString *> names)
{
    for (const cRZString *const name : names) Note("name", Hash(name->ToChar()));
}

// Runs `call` on every route after `build`, on the same world; every log must be the original's.
template <class Build, class Call>
void CompareRoutes(difftest::Context &ctx, const char *name, uint32_t seeds, Build build, Call call)
{
    Stands stands;
    const auto side = [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                BuildWorld(seed);
                cells.Set(kStateServiceCell, &gW.state);
                gNoGlobals = gW.Chance(3);
                gNoMaterials = false;
                build(route);
                drawfx::gLog.clear();
            },
            [&] {
                call(route);
                NoteRefs();
            });
    };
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

struct SubjectOptions {
    bool alwaysMade = false;   // the group's creation is not checked
    bool noMaterials = false;  // sometimes there is no material manager
    bool needsContext = false; // the factory has a context
};
void CompareAddSubject(difftest::Context &ctx, KindIndex which, SubjectOptions options = {})
{
    const Kind &kind = kKind[which];
    CompareRoutes(ctx, kind.name, 3000, [&](Route route) {
        gW.alwaysMade = options.alwaysMade;
        gNoMaterials = options.noMaterials && gW.Chance(5);
        std::memset(gW.object, 0x5e, sizeof(gW.object));
        Function<void *(__thiscall *)(void *)>(ctx, route, kind.construct)(gW.object);
        UseTables(gW.object, route, kind, true);
        gW.peek()->mRefCount = 5;
        if (options.needsContext || !gW.Chance(5))
            gW.peek()->mContext = reinterpret_cast<cITSUIThumbnailFactoryContext *>(&gW.context);
    }, [&](Route) {
        // Small numbers are roof types (0x7ffde0), which the dormers look at.
        const uint32_t instance = gW.Chance(70) ? gW.Below(16) : gW.args();
        Note("result", CallSlot(gW.object, 0, 12, instance, uint32_t(gW.args())) & 0xff);
        CallSlot(gW.object, 0, 7, 0u); // the destructor: the context let go of
    });
}

} // namespace

// ---- construction ----

// The constructor on raw memory and the factory (Create), then the destructor, the deleting destructor in slot 7, and
// Release through the factory face, on an object whose containers hold something.
DIFF_TEST(ThumbnailFactoryBuild_Lifetime, 0x73683d)
{
    for (const Kind &kind : kKind) {
        CompareRoutes(ctx, kind.name, 60, [](Route) {}, [&](Route route) {
            uint8_t *block;
            if (gW.Chance(50)) {
                block = Function<uint8_t *(__cdecl *)()>(ctx, route, kind.create)() - 0x10;
            } else {
                block = static_cast<uint8_t *>(::operator new(sizeof(Scene)));
                std::memset(block, 0x5e, sizeof(Scene));
                const void *const built = Function<void *(__thiscall *)(void *)>(ctx, route, kind.construct)(block);
                Note("constructed", built == block);
            }
            NoteTables(block, route, kind);
            const auto *const words = reinterpret_cast<const uint32_t *>(block);
            for (unsigned i = 5; i < 14; ++i) Note("built", {i, words[i]}); // the pointers and the target
            Note("built sizes", {words[0x54 / 4], words[0x58 / 4], words[0x60 / 4], words[0x64 / 4], words[0x68 / 4], words[0x6c / 4]});

            UseTables(block, route, kind, false);
            Peek &object = *reinterpret_cast<Peek *>(block);
            object.mContext = reinterpret_cast<cITSUIThumbnailFactoryContext *>(&gW.context);
            for (uint32_t n = gW.Below(4); n; --n)
                object.mLightNodes.insert(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&gW.node[gW.Below(kNodes)]));
            for (uint32_t n = gW.Below(4); n; --n)
                object.mAppliedMaterials.emplace_back(cRZString(gW.Of(kNames)), cRZString(gW.Of(kNames)));
            object.mRefCount = 1;

            const uint32_t flags = gW.Below(4), how = gW.Below(3);
            const void *returned = nullptr;
            uint32_t released = 0;
            shape::DeleteRecorder deletes;
            deletes.Begin();
            if (how == 0) Function<void(__thiscall *)(void *)>(ctx, route, kind.destruct)(block);
            else if (how == 1) returned = CallSlot<void *>(block, 0, 7, flags);
            else released = CallSlot(block, 16, 2);
            deletes.End();
            Note("deleted", {how, returned == block, released, uint32_t(deletes.Count())});
            for (int i = 0; i < deletes.Count(); ++i) Note("block", {deletes.At(i).block == block, deletes.At(i).size});
            const bool kept = how == 0 || (how == 1 && (flags & 1) == 0);
            deletes.Release();
            if (kept) ::operator delete(block);
        });
    }
}

// The classes' tables: everything but the deleting destructor (7) and AddSubject (12) is the scene based class's, in the
// game's tables and in ours.
DIFF_TEST(ThumbnailFactoryBuild_Tables, 0x73686e)
{
    const auto check = [&](const char *name, const void *table, const void *base, unsigned count, bool primary) {
        const auto *const slots = static_cast<const void *const *>(table);
        const auto *const baseSlots = static_cast<const void *const *>(base);
        for (unsigned i = 0; i < count; ++i) {
            const bool own = primary && (i == 7 || i == 12);
            ++ctx.cases;
            if ((slots[i] != baseSlots[i]) != own) ctx.Fail("%s: slot %u is %s", name, i, own ? "the base's" : "its own");
        }
    };
    for (const Kind &kind : kKind) {
        check(kind.name, GameAddress<void>(kind.vtable), GameAddress<void>(Scene::kVTable), kSlots, true);
        check(kind.name, GameAddress<void>(kind.factoryVTable), GameAddress<void>(Scene::kFactoryVTable), kFaceSlots, false);
        check(kind.name, kind.ownVTable(), Scene::OwnVTable(), kSlots, true);
        check(kind.name, kind.ownFactoryVTable(), Scene::OwnFactoryVTable(), kFaceSlots, false);
        const auto *const slots = GameAddress<const uint8_t *const>(kind.vtable);
        if (slots[7] != GameAddress<uint8_t>(kind.deletingDestructor) || slots[12] != GameAddress<uint8_t>(kind.addSubject))
            ctx.Fail("%s: slots 7 and 12 are not the functions tested", kind.name);
    }
}

// ---- what each kind adds ----

DIFF_TEST(ThumbnailFactoryBuild_Awning, 0x7368d0) { CompareAddSubject(ctx, kAwning); }
DIFF_TEST(ThumbnailFactoryBuild_Dormer, 0x7374e8) { CompareAddSubject(ctx, kDormer); }
DIFF_TEST(ThumbnailFactoryBuild_Fence, 0x733354) { CompareAddSubject(ctx, kFence); }
DIFF_TEST(ThumbnailFactoryBuild_FenceArch, 0x7338aa) { CompareAddSubject(ctx, kFenceArch); }
DIFF_TEST(ThumbnailFactoryBuild_Fireplace, 0x73834e) { CompareAddSubject(ctx, kFireplace, {.alwaysMade = true}); }
DIFF_TEST(ThumbnailFactoryBuild_FloorPattern, 0x7347a9) { CompareAddSubject(ctx, kFloor); }
DIFF_TEST(ThumbnailFactoryBuild_ModularStairs, 0x73705a) { CompareAddSubject(ctx, kStairs, {.alwaysMade = true}); }
DIFF_TEST(ThumbnailFactoryBuild_RoofPattern, 0x737a8d) { CompareAddSubject(ctx, kRoof); }
DIFF_TEST(ThumbnailFactoryBuild_TerrainPattern, 0x734e3f)
{
    CompareAddSubject(ctx, kTerrain, {.noMaterials = true, .needsContext = true});
}
DIFF_TEST(ThumbnailFactoryBuild_WallPattern, 0x733f53) { CompareAddSubject(ctx, kWall); }

// ---- the parts ----

DIFF_TEST(ThumbnailFactoryBuild_MakeHalfWallPlate, 0x732f7b)
{
    CompareRoutes(ctx, "MakeHalfWallPlate", 1000, [](Route) {}, [&](Route route) {
        void *wall = nullptr;
        Function<void(__cdecl *)(void **)>(ctx, route, 0x732f7b)(&wall);
        Note("wall", Ptr(wall));
    });
}

DIFF_TEST(ThumbnailFactoryBuild_IsMansardToDiagonalRoofType, 0x7ffde0)
{
    using Fn = uint32_t(__cdecl *)(uint32_t);
    std::mt19937 rng(1);
    const auto ours = reinterpret_cast<Fn>(hookedtable::HookAt(0x7ffde0)->replacement);
    for (uint32_t i = 0; i < 2000; ++i) {
        const uint32_t type = i < 40 ? i - 10 : rng();
        ++ctx.cases;
        if (((ctx.Original<Fn>(0x7ffde0)(type) ^ ours(type)) & 0xff) != 0) ctx.Fail("roof type %u", type);
    }
}

DIFF_TEST(ThumbnailFactoryBuild_MakeRoofMaterial, 0x7379fe)
{
    CompareRoutes(ctx, "MakeRoofMaterial", 400, [](Route) {}, [&](Route route) {
        static const uint32_t flags[] = {0, 1, 0x80, 0x100, 0xffffff00};
        const char *const base = AnyName(5);
        const char *const normalMap = AnyName(40);
        using Fn = uint32_t(__cdecl *)(const char *, const char *, const char *, uint32_t);
        Note("index", Function<Fn>(ctx, route, 0x7379fe)("a material", base, normalMap, gW.Of(flags)));
    });
}

DIFF_TEST(ThumbnailFactoryBuild_StairsPartModelName, 0x736fda)
{
    CompareRoutes(ctx, "StairsPartModelName", 1000, [](Route) {}, [&](Route route) {
        cRZString name("before");
        using Fn = uint32_t(__cdecl *)(uint32_t, cIGZString *);
        Note("result", Function<Fn>(ctx, route, 0x736fda)(gW.args(), &name) & 0xff);
        NoteNames({&name});
    });
}

DIFF_TEST(ThumbnailFactoryBuild_StairsModelNames, 0x736f56)
{
    CompareRoutes(ctx, "StairsModelNames", 1500, [](Route) {}, [&](Route route) {
        cRZString top("t"), middle("m"), bottom("b");
        using Fn = uint32_t(__cdecl *)(uint32_t, cIGZString *, cIGZString *, cIGZString *);
        Note("result", Function<Fn>(ctx, route, 0x736f56)(gW.args(), &top, &middle, &bottom) & 0xff);
        NoteNames({&top, &middle, &bottom});
    });
}

DIFF_TEST(ThumbnailFactoryBuild_ObjectModelName, 0x7382da)
{
    CompareRoutes(ctx, "ObjectModelName", 1000, [](Route) {}, [&](Route route) {
        cRZString name("before");
        const char *const object = gW.Of(kNames);
        using Fn = uint32_t(__cdecl *)(const char *, cIGZString *, uint32_t);
        Note("result", Function<Fn>(ctx, route, 0x7382da)(object, &name, gW.Below(9)) & 0xff);
        NoteNames({&name});
    });
}

DIFF_TEST(ThumbnailFactoryBuild_FireplaceModelNames, 0x7381b3)
{
    CompareRoutes(ctx, "FireplaceModelNames", 1500, [](Route) {}, [&](Route route) {
        cRZString mantle("m"), hearth("h"), top("t"), cap("c");
        using Fn = uint32_t(__cdecl *)(uint32_t, cIGZString *, cIGZString *, cIGZString *, cIGZString *);
        Note("result", Function<Fn>(ctx, route, 0x7381b3)(gW.args(), &mantle, &hearth, &top, &cap) & 0xff);
        NoteNames({&mantle, &hearth, &top, &cap});
    });
}
