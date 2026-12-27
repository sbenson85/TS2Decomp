// Differential tests for src/ui/cTSUIThumbnailFactoryFamily.size.cpp (lane 261225zf): the family factory's life, its scene
// and the messages it listens for. Who stands where, and how: ui_thumbnail_factory_family_poses.cpp. The fakes and the
// household: the fixture's header.
//
// Stood in for on both sides (verified by their own tests): GZCOM 0x1ae18d, ParseKey 0xae6e60, SetNodeTag 0xae78f0,
// SetLayerBitsInTree 0xaeb190, ScaleSkeleton 0xae3cd0, RenderGroupRegistry 0xaeb370, ApplyOutfitMorphs 0x3ad940,
// MakePlainQuadMesh 0xaf1eb0, AcquireSettingsService 0x1cbaf3, MessageIdSet's AddNotifications 0x1c0458 and
// RemoveNotifications 0x1c081e; and in AddSubject's test the functions tested on their own: AddPerson 0x72f4cf,
// PoseEveryone 0x730f07 and ParseVector3 0xb421b0.
//
// Narrowings (what the callers and the engine's classes guarantee, and what no caller can see):
// - 0x72f4cf AddPerson: the neighbour is not null (0x72f4e8 uses it unchecked; AddSubject checked it), its selector has a
//   source file (0x72f57f, unchecked), there is a scene (0x72f629; SetUpScene made it before AddSubject runs), and the
//   director makes the transform node and the queue (0x72f629, 0x72f6a0: used unchecked).
// - 0x73199b AddSubject: the outside is there: the settings service (0x731b43 calls it unchecked), a parser
//   (0x731b83), a shadow manager (0x731c23), and light settings (0x731de2, 0x731deb); the director makes the shape and its
//   node (0x731d10, 0x731d1f: unchecked), and a loaded material has a definition (0x731bee).
// - 0x72fcff DoMessage: the message is not null (0x72fd23 uses it unchecked: the server hands on what was sent).
#include "ui_thumbnail_factory_family_fixture.h"

#include "gz/EvalFunctionTable.h"
#include "gz/ExpressionEvaluator.h"
#include "gz/cIGZPropertySet.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "sg/cCompositionTreeIterators.h"
#include "sg/cMaterialManager.h"
#include "sg/cNullArrayAttributeEntryIterator.h"
#include "sg/cShapeRefNode.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService
#include "ui/cTSWinSimView.h" // ApplyOutfitMorphs

namespace {

using namespace familyfx;

const vtpair::Entry kPairs[] = {
    {"cTSUIThumbnailFactoryFamily", Family::kOriginalVTable, &Family::OwnVTable},
    {"cTSUIThumbnailFactoryFamily_factory", Family::kOriginalFactoryVTable, &Family::OwnFactoryVTable},
    {"cTSUIThumbnailFactoryFamily_message", Family::kOriginalMessageVTable, &Family::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the outside of the scene and of the messages ----

FAMILY_IFACE(kCom, 13, {3, "GetClassObject", "uua"});
FAMILY_IFACE(kSelector, 68, {67, "GetSourceFileRef", ""});
FAMILY_IFACE(kSourceFile, 12, {11, "GetGroup", ""});
FAMILY_IFACE(kPersist, 6, {5, "GetResource", "W4uauu"});
constexpr auto kOutfitSlots = [] {
    auto slots = Slots<91>({{15, "SetWearOverrides", "b"},
                            {19, "WearsOverrides", ""},
                            {27, "GetStretch", ""},
                            {88, "LoadSkeletonModel", "a"},
                            {90, "ApplyParts", "auubb"}},
                           true);
    slots[27].ret = Ret::Float;
    return slots;
}();
constexpr Iface kOutfit = {"kOutfit", 91, kOutfitSlots.data(), false, drawfx::kTestTable};
FAMILY_IFACE(kRegistry, 4, {3, "BitOfName", "s"});
FAMILY_IFACE(kFamilies, 12, {11, "GetFamily", "u"});
FAMILY_IFACE(kNeighbors, 18, {17, "FindNeighborByKey", "u"});
FAMILY_IFACE(kFamily, 42, {24, "CountMembers", "u"}, {27, "GetMemberId", "u"}, {41, "GetFamilyId", ""});
FAMILY_IFACE(kProperties, 10, {9, "GetPropertyValue", "aa"});
FAMILY_IFACE(kMaterials, 34, {19, "AddRefName", "s"}, {20, "AddRefIndex", "u"}, {21, "ReleaseIndex", "u"},
             {31, "IsLoaded", "s"}, {33, "GetInfo", "au"});
FAMILY_IFACE(kDefinition, 24, {23, "FindProperty", "s"});
FAMILY_IFACE(kShape, 42, {34, "BindMaterial", "ss"}, {41, "AddPart", "au"});
FAMILY_IFACE(kSceneGraph, 12, {11, "GetMaterialParser", ""});
FAMILY_VB_IFACE(kParser, 16, {15, "RunLine", "s"});
FAMILY_IFACE(kShadows, 11, {10, "MakeStaticShadow", "F3aa"});
FAMILY_IFACE(kLighting, 26, {25, "LightSettings", ""});
FAMILY_IFACE(kLightSettings, 10, {9, "Apply", "a"});
FAMILY_IFACE(kFramework, 6, {5, "GetSystemService", "uua"});
FAMILY_IFACE(kServices, 5, {4, "GetService3", ""});
FAMILY_IFACE(kThumbnails, 9, {7, "GetFamilyThumbnail", "uua"}, {8, "RemoveFamilyThumbnail", "u"});
FAMILY_IFACE(kStates, 20, {14, "GetActiveFamily", ""}, {18, "IsCommunityLot", ""}, {19, "IsCasLot", ""});
FAMILY_IFACE(kMessage, 10, {4, "GetType", ""}, {8, "HasData1", ""}, {9, "GetData1", ""});
FAMILY_VB_IFACE(kTimed, 15, {2, "Update", "bb"}, {14, "Timer", ""});
FAMILY_VB_IFACE(kTimer, 5, {4, "Update", ""});

// More getters whose calls are not compared.
constexpr QuietSlot kQuietServices[] = {{&kFamily, 41}, {&kServices, 4}, {&kStates, 14}, {&kTimed, 14}, {&kMessage, 4}};

constexpr uint32_t kPersistCell = 0x10faf6c, kUIServicesCell = 0x10cc2a0, kMaterialManagerCell = 0x10cc2cc,
                   kSgMaterialManagerCell = 0x10f8fcc, kSceneGraphCell = 0x10cc2c8, kSgSystemCell = 0x10cc29c,
                   kResourcesCell = 0x10cc2d8, kFrameworkCell = 0x10c9378;
constexpr uint32_t kMessageStandardIid = 0x65297976, kShapeRefNodeIid = 0xa516cd10;

// The material parser: cIBaseParser is its second virtual base.
struct ParserFake {
    static constexpr int32_t kBases[3] = {-4, 4, 8}; // from the base table pointer
    Fake parser;
    struct {
        const void *table;
        const int32_t *bases;
        const void *unknownTable, *parserTable;
    } object;
};

struct Outside {
    Fake com, selector, sourceFile, persist, outfit, registry, families, neighbors, family, properties, materials, definition;
    Fake shape, sceneGraph, shadows, sgSystem, lighting, lightSettings, services, thumbnails, states, message, standard;
    Fake holder, ground, transform, model, shadow, quad, picture, resources, framework;
    VirtualBaseFake queue, handler[2], timed, timer;
    ParserFake parser;
    unsigned shapeNodes; // made so far: the holder, then the ground
    uint32_t materialName, direction; // texts, or null
};
Outside gO;

uint32_t MakeObject(Fake &, const uint32_t *a)
{
    switch (a[0]) {
    case 0x65245517: // a shape reference node
        if (gO.shapeNodes++ == 0) return GiveIf(92, a[2], gO.holder);
        return Give(a[2], gO.ground), 1u;
    case 0x65246462: return Give(a[2], gO.transform), 1u;
    case 0xfc6eb1f7: return Give(a[2], gO.shape), 1u;
    case 0xdaff3bda: return Give(a[2], gO.queue), 1u;
    case 0xa9de6c9c: return GiveIf(80, a[2], gO.handler[0]);
    case 0x68ece76a: return GiveIf(80, a[2], gO.handler[1]);
    default: return Note("unexpected class", a[0]), 0u;
    }
}

void BuildPersonOutside()
{
    gO.shapeNodes = 0;
    gO.com.Reset<kCom>(300);
    gO.com.On(3, &MakeObject);
    uint32_t id = 301;
    for (Fake *const node : {&gO.holder, &gO.ground, &gO.transform, &gO.model, &gO.shadow, &gO.quad}) node->Reset<kNode>(id++);
    gO.selector.Reset<kSelector>(310);
    gO.selector.Returns(67, &gO.sourceFile);
    gO.sourceFile.Reset<kSourceFile>(311);
    gO.sourceFile.Returns(11, gW.args());
    gO.persist.Reset<kPersist>(312);
    gO.framework.Reset<kFramework>(390);
    gO.framework.On(5, [](Fake &, const uint32_t *a) {
        if (a[0] != 0x056b906e || a[1] != 0x9af5e924) return Note("unexpected service", a[1]), 0u;
        return Give(a[2], gO.persist), 1u;
    });
    gO.persist.On(5, [](Fake &, const uint32_t *a) { return GiveIf(88, a[2], gO.outfit); });
    gO.outfit.Reset<kOutfit>(313);
    gO.outfit.On(19, [](Fake &, const uint32_t *) { return gW.Truth(50); });
    gO.outfit.ReturnsFloat(27, float(gW.Below(100)) / 7.0f);
    gO.outfit.On(88, [](Fake &, const uint32_t *a) { return GiveIf(90, a[0], gO.model); });
    gO.registry.Reset<kRegistry>(314);
    gO.registry.Returns(3, gW.Below(32));
    gO.queue.Reset<kQueue>(320);
    for (unsigned i = 0; i < 2; ++i) gO.handler[i].Reset<kHeldOnly>(322 + 2 * i);
}

void BuildSceneOutside()
{
    gO.shape.Reset<kShape>(315);
    gO.families.Reset<kFamilies>(330);
    gO.families.Returns(11, gW.Or(gO.family, 6));
    gO.family.Reset<kFamily>(331);
    gO.family.Returns(24, gW.members);
    gO.family.On(27, [](Fake &, const uint32_t *a) { return a[0] < gW.members ? 0xab0000u | gW.member[a[0]].id : 0xbadu; });
    gO.neighbors.Reset<kNeighbors>(332);
    gO.neighbors.On(17, [](Fake &, const uint32_t *a) {
        Member *const m = FindMember(a[0]);
        return m != nullptr && gW.script() % 100 < 90 ? shape::P(&m->neighbor) : 0u;
    });
    gO.properties.Reset<kProperties>(333);
    gO.properties.On(9, [](Fake &, const uint32_t *a) {
        bool &on = At<bool>(a[1] + 4);
        Note("property", {Hash(At<GZServiceString>(a[0]).c_str()), uint32_t(on)});
        if (gW.script() % 100 < 40) on = false;
        return gW.Truth(50);
    });
    gO.materialName = gW.Chance(90) ? shape::P("FamilyThumbnailShadow") : 0;
    gO.direction = gW.Chance(80) ? shape::P("(0.5, 1, -2)") : 0;
    gO.materials.Reset<kMaterials>(334);
    gO.materials.Returns(19, 77u);
    gO.materials.Returns(31, World::Byte(gW.Chance(60), gW.args()));
    gO.materials.On(33, [](Fake &, const uint32_t *a) {
        const uint32_t info[5] = {gO.materialName, shape::P(&gO.definition), 0, 1, 2};
        std::memcpy(&At<uint32_t>(a[0]), info, sizeof(info));
        return a[0];
    });
    gO.definition.Reset<kDefinition>(335);
    gO.definition.On(23, [](Fake &, const uint32_t *) { return gO.direction; });
    gO.sceneGraph.Reset<kSceneGraph>(336);
    gO.sceneGraph.Returns(11, &gO.parser.object);
    gO.parser.parser.Reset<kParser>(337);
    gO.parser.object.bases = ParserFake::kBases;
    gO.parser.parser.Embed(&gO.parser.object.parserTable);
    gO.shadows.Reset<kShadows>(338);
    gO.shadows.On(10, [](Fake &, const uint32_t *a) {
        if (gW.script() % 100 < 10) return World::Byte(true, gW.script()); // made, but nothing to show for it
        return GiveIf(80, a[2], gO.shadow);
    });
    gW.state.Returns(50, &gO.shadows);
    gO.sgSystem.Reset<kSystem>(339);
    gO.sgSystem.Returns(49, &gO.lighting);
    gO.lighting.Reset<kLighting>(340);
    gO.lighting.Returns(25, &gO.lightSettings);
    gO.lightSettings.Reset<kLightSettings>(341);
    gO.resources.Reset<kPersist>(342);
    gO.resources.On(5, [](Fake &, const uint32_t *a) { return GiveIf(90, a[2], gW.backdrop); });
    gW.globals.Returns(9, gW.Or(gO.families, 5));
    gW.globals.Returns(10, gW.Or(gO.neighbors, 5));
}

void BuildMessageOutside()
{
    gO.services.Reset<kServices>(350);
    gO.services.Returns(4, gW.Or(gO.thumbnails, 10));
    gO.thumbnails.Reset<kThumbnails>(351);
    gO.thumbnails.On(7, [](Fake &, const uint32_t *a) { return GiveIf(70, a[2], gO.picture); });
    gO.picture.Reset<kPlain>(352);
    gO.states.Reset<kStates>(353);
    gO.states.Returns(14, gW.Or(gO.family, 10));
    gO.states.Returns(18, World::Byte(gW.Chance(15), gW.args()));
    gO.states.Returns(19, World::Byte(gW.Chance(15), gW.args()));
    gO.family.Returns(41, gW.Of({0u, 1u, 7u, 500u, 31999u, 32000u, 32001u, 0x7fffffffu, 0xffffffffu}));
    gW.globals.Returns(23, gW.Or(gO.states, 10));
    gO.message.Reset<kPlain>(354);
    gO.standard.Reset<kMessage>(355);
    if (gW.Chance(94)) gO.message.AddFace(kMessageStandardIid, gO.standard);
    gO.standard.Returns(4, gW.Of({0xbfu, 0xbfu, 0xbfu, 0xa4u, 0xa5u, 0xa3u, 0xa6u, 0xbeu, 0xc0u, 0u}));
    gO.standard.Returns(8, World::Byte(gW.Chance(80), gW.args()));
    gO.standard.Returns(9, gW.args());
}

void BuildOutside(uint32_t seed)
{
    BuildWorld(seed);
    const unsigned sims = gW.Below(6), pets = gW.Below(3);
    MakeHousehold(sims, pets);
    MakeTies(sims);
    BuildMembers();
    BuildPersonOutside();
    BuildSceneOutside();
    BuildMessageOutside();
    for (unsigned i = 0; i < gW.members; ++i) gW.member[i].neighbor.Returns(10, gW.Or(gO.selector, 5));
    gO.timed.Reset<kTimed>(360);
    gO.timer.Reset<kTimer>(362);
    if (gW.Chance(80)) gO.timed.face.Returns(14, &gO.timer.object);
}

void SetCells(drawfx::Cells &cells)
{
    cells.Set(kStateServiceCell, &gW.state);
    cells.Set(kGlobalsCell, &gW.globals);
    if (gW.Chance(80)) cells.Set(kPersistCell, &gO.persist);
    else cells.Set(kPersistCell, 0u); // filled from the framework
    cells.Set(kUIServicesCell, &gO.services);
    cells.Set(kMaterialManagerCell, &gO.materials);
    cells.Set(kSgMaterialManagerCell, &gO.materials);
    cells.Set(kSceneGraphCell, &gO.sceneGraph);
    cells.Set(kSgSystemCell, &gO.sgSystem);
    cells.Set(kResourcesCell, &gO.resources);
    cells.Set(kFrameworkCell, &gO.framework);
}

// ---- stand-ins ----

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gO.com); }
U __cdecl StandParse(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    Note("ParseKey", {Hash(key), preset, Hash(ext), out->value, out->id, out->hash24, out->crc32});
    *out = {preset, Hash(key) ^ 1, Hash(key) ^ 2, Hash(key) ^ 3};
    return 1;
}
void __cdecl StandTag(void *node, const char *tag) { Note("SetNodeTag", {Ptr(node), Hash(tag)}); }
void __cdecl StandLayers(void *node, uint32_t add, uint32_t remove) { Note("SetLayerBitsInTree", {Ptr(node), add, remove}); }
U __cdecl StandScale(void *skeleton, float scale, uint32_t skipModel)
{
    Note("ScaleSkeleton", {Ptr(skeleton), std::bit_cast<uint32_t>(scale), skipModel});
    return gW.Truth(50);
}
void *__cdecl StandRegistry() { return &gO.registry; }
void __cdecl StandMorphs(int32_t age, uint32_t flags, void *queue)
{
    Note("ApplyOutfitMorphs", {uint32_t(age), flags, Ptr(queue)});
}
void **__cdecl StandQuad(void **out, const float *center, const float *size, uint32_t normal)
{
    Note("quad", normal & 0xff);
    for (unsigned i = 0; i < 3; ++i) drawfx::NoteFloat("center", center[i]);
    for (unsigned i = 0; i < 2; ++i) drawfx::NoteFloat("size", size[i]);
    Give(shape::P(out), gO.quad);
    return out;
}
ScopedRef *__fastcall StandSettings(ScopedRef *out)
{
    ++gO.properties.refs;
    out->mObject = &gO.properties;
    return out;
}
void __fastcall StandAddNotifications(void *ids, void *, void *target, void *server)
{
    Note("AddNotifications", {Ptr(ids), Ptr(target), Ptr(server)});
}
void __fastcall StandRemoveNotifications(void *ids, void *, void *target, void *server)
{
    Note("RemoveNotifications", {Ptr(ids), Ptr(target), Ptr(server)});
}
U __fastcall StandAddPerson(Family *, void *, void *neighbor)
{
    Note("AddPerson", Ptr(neighbor));
    return gW.Truth(80);
}
void __fastcall StandPoseEveryone(Family *f) { Note("PoseEveryone", uint32_t(Access::PeopleOf(*f).size())); }
U __cdecl StandVector(const char *text, float *out)
{
    Note("ParseVector3", Hash(text));
    for (unsigned i = 0; i < 3; ++i) drawfx::NoteFloat("default", out[i]);
    const uint32_t parsed = gW.Truth(80);
    if ((parsed & 0xff) != 0) out[0] = 0.25f, out[1] = -3.0f, out[2] = 7.5f;
    return parsed;
}

struct Stands : CommonStands {
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn parse{0xae6e60, &StringKeyParser::ParseKey, &StandParse};
    shape::StandIn tag{0xae78f0, &nGZSceneGraph::SetNodeTag, &StandTag};
    shape::StandIn layers{0xaeb190, &nGZSceneGraph::SetLayerBitsInTree, &StandLayers};
    shape::StandIn scale{0xae3cd0, &nGZSceneGraph::ScaleSkeleton, &StandScale};
    shape::StandIn registry{0xaeb370, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry};
    shape::StandIn morphs{0x3ad940, &ApplyOutfitMorphs, &StandMorphs};
    shape::StandIn quad{0xaf1eb0, &nGZSceneGraph::MakePlainQuadMesh, &StandQuad};
    shape::StandIn settings{0x1cbaf3, &AcquireSettingsService, &StandSettings};
    shape::StandIn add{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifications};
    shape::StandIn remove{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifications};
};

// ---- the sides ----

template <class OneSide>
void CompareSides(difftest::Context &ctx, const char *name, uint32_t seeds, OneSide side,
                  std::initializer_list<Scenario> scenarios = {})
{
    Stands stands;
    CompareSeeds(ctx, name, seeds, side, scenarios);
}

// A call on a factory: `call(factory, side, cells)`, with the fake self in the slots `patched`.
template <class Call>
void CompareCalls(difftest::Context &ctx, const char *name, uint32_t seeds, std::initializer_list<unsigned> patched, Call call,
                  std::initializer_list<Scenario> scenarios)
{
    CompareSides(ctx, name, seeds, [&](Side side, uint32_t seed) {
        drawfx::Cells cells;
        Family &f = gW.Factory();
        return drawfx::Side(
            [&] {
                BuildOutside(seed);
                SetCells(cells);
                Construct(ctx, gW.object, side);
                UseTables(gW.object, patched);
                Access::Model(f) = To<cICompositionTreeNode>(&gW.parent);
                drawfx::gLog.clear();
            },
            [&] {
                call(f, side, cells);
                NoteFactory(f);
                Note("backdrop", Ptr(Access::Backdrop(f).Get()));
                CallSlot(gW.object, 0, 7, 0u); // the destructor
                NoteRefs();
                DropQuietCalls();
                DropQuietCalls(kQuietServices);
            });
    }, scenarios);
}

constexpr const char *kPoses[] = {"", "a pose with a name longer than fifteen", "sit"};

// The state of an earlier picture: people, units, spots.
void FillFactory(Family &f)
{
    for (unsigned i = 0; i < gW.members; ++i) {
        Member &m = gW.member[i];
        Person &person = Access::PeopleOf(f)[m.id];
        person = Person(To<cITSNeighbor>(&m.neighbor), To<cITransformNode>(&m.transform), To<cICompositionTreeNode>(&m.model),
                        m.queue.As<nGZSceneDBAnim::cIChoreoQueue>());
        person.mPose = gW.Of(kPoses);
        Access::ByAge(f)[person.GetAge()].push_back(&person);
        if (gW.Chance(50)) Access::AddToUnit(f, &person, Access::NewUnit(f));
        if (gW.Chance(20)) Access::AddCouple(f, &person, &person);
        for (uint32_t n = gW.Below(4); n; --n) Access::FreeSpots(f)[gW.Below(4)].push_back(gW.Below(11));
    }
    if (gW.Chance(70)) Access::Backdrop(f) = To<cICompositionTreeNode>(&gW.backdrop);
}

vtpair::Side TablesOf(Side side) { return side == kOriginal ? vtpair::Side::Original : vtpair::Side::Ours; }

} // namespace

// ---- its life ----

DIFF_TEST(ThumbnailFactoryFamily_Constructor, 0x72f046)
{
    CompareSides(ctx, "Constructor", 3, [&](Side side, uint32_t seed) {
        return drawfx::Side([&] { BuildOutside(seed); }, [&] {
            Family &f = gW.Factory();
            Construct(ctx, gW.object, side);
            const auto *const words = reinterpret_cast<const uint32_t *>(gW.object);
            Note("tables", {vtpair::IsTableOf(words[0], TablesOf(side), Family::kOriginalVTable),
                            vtpair::IsTableOf(words[4], TablesOf(side), Family::kOriginalFactoryVTable),
                            vtpair::IsTableOf(words[28], TablesOf(side), Family::kOriginalMessageVTable)});
            for (const uint32_t id : Access::MessageIds(f)) Note("listens for", id);
            Note("size", {uint32_t(Access::Width(f)), uint32_t(Access::Height(f))});
            Note("held", {Ptr(Access::Backdrop(f).Get()), Ptr(Access::Scene(f).Get()), Ptr(Access::Model(f).Get()),
                          Ptr(Access::Transform(f).Get()), Hash(Access::Text(f).ToChar())});
            NoteFactory(f);
            CallSlot(gW.object, 0, 7, 0u);
        });
    },
    {{"the messages", [](const Log &log) { return Notes(log, "listens for") == 3; }}});
}

namespace {

// `end(block, side)` ends the life of a filled factory; true when the block is still there.
template <class End>
void CompareEnds(difftest::Context &ctx, const char *name, End end, std::initializer_list<Scenario> scenarios)
{
    CompareSides(ctx, name, 200, [&](Side side, uint32_t seed) {
        return drawfx::Side([&] { BuildOutside(seed); }, [&] {
            void *const block = ::operator new(sizeof(Family));
            drawfx::AddRange(block, sizeof(Family), 0x73000000);
            Construct(ctx, block, side);
            Family &f = *static_cast<Family *>(block);
            FillFactory(f);
            Access::Text(f).FromChar("a text longer than fifteen characters");
            drawfx::gLog.clear();
            shape::DeleteRecorder deletes;
            deletes.Begin();
            const bool kept = end(block, side);
            deletes.End();
            Note("blocks", uint32_t(deletes.Count()));
            for (int i = 0; i < deletes.Count(); ++i) Note("block", {deletes.At(i).block == block, uint32_t(deletes.At(i).size)});
            deletes.Release();
            if (kept) ::operator delete(block);
            NoteRefs();
            DropQuietCalls();
        });
    }, scenarios);
}

} // namespace

DIFF_TEST(ThumbnailFactoryFamily_Destructor, 0x72f2c9)
{
    CompareEnds(ctx, "Destructor", [&](void *block, Side side) {
        if (side == kOriginal) Original<void(__thiscall *)(void *)>(ctx, 0x72f2c9)(block);
        else static_cast<Family *>(block)->Family::~Family();
        return true;
    },
    {{"a filled one", [](const Log &log) { return Notes(log, "block") > 40; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_DeletingDestructor, 0x72f487)
{
    CompareEnds(ctx, "DeletingDestructor", [&](void *block, Side) {
        const uint32_t flags = gW.Below(4), how = gW.Below(3);
        if (how == 0) {
            Note("returned", CallSlot<void *>(block, 0, 7, flags) == block);
            return (flags & 1) == 0;
        }
        const uint32_t face = how == 1 ? 0x10 : 0x70;
        Note("counted", CallSlot(block, face, 1));
        Note("counted", CallSlot(block, face, 2)); // the last
        return false;
    },
    {{"its own block freed", [](const Log &log) { return Noted(log, "block", 0, 1); }},
     {"kept", [](const Log &log) { return Notes(log, "returned") != 0 && !Noted(log, "block", 0, 1); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_Create, 0x730850)
{
    CompareSides(ctx, "Create", 3, [&](Side side, uint32_t seed) {
        return drawfx::Side([&] { BuildOutside(seed); }, [&] {
            void *const made = side == kOriginal ? Original<void *(__cdecl *)()>(ctx, 0x730850)()
                                                 : static_cast<void *>(Family::Create());
            uint8_t *const object = static_cast<uint8_t *>(made) - Family::kFaceOffset;
            Note("tables", vtpair::IsTableOf(*reinterpret_cast<uint32_t *>(object), TablesOf(side), Family::kOriginalVTable));
            Note("size", uint32_t(Access::Width(*reinterpret_cast<Family *>(object))));
            Note("render type", CallSlot(object, 0, 34));
            Note("counted", CallSlot(made, 0, 1));
            uint32_t references = 1;
            for (const uint32_t face : {0u, 0x10u, 0x70u})
                for (const uint32_t iid : {1u, kMessageStandardIid, 0x1234u, cITSUIThumbnailFactory::kIid}) {
                    void *out = nullptr;
                    NoteResult(CallSlot(object, face, 0, iid, &out));
                    Note("answers", out != nullptr ? uint32_t(static_cast<uint8_t *>(out) - object) : 0xffffu);
                    references += out != nullptr;
                }
            for (; references; --references) Note("counted", CallSlot(made, 0, 2)); // with the last the object is gone
        });
    },
    {{"an answer", [](const Log &log) { return Noted(log, "answers", 0, 0x10); }}});
}

// ---- a person ----

DIFF_TEST(ThumbnailFactoryFamily_PersonConstructor, 0x72ef4e)
{
    CompareSides(ctx, "PersonConstructor", 50, [&](Side side, uint32_t seed) {
        return drawfx::Side([&] { BuildOutside(seed); }, [&] {
            if (gW.members == 0) return;
            Member &m = gW.member[0];
            alignas(Person) uint8_t memory[sizeof(Person)];
            std::memset(memory, 0x5e, sizeof(memory));
            Fake *const neighbor = gW.Or(m.neighbor, 20), *const transform = gW.Or(m.transform, 20),
                       *const model = gW.Or(m.model, 20);
            auto *const queue = gW.Chance(20) ? nullptr : m.queue.As<nGZSceneDBAnim::cIChoreoQueue>();
            if (side == kOriginal)
                Original<void *(__thiscall *)(void *, void *, void *, void *, void *)>(ctx, 0x72ef4e)(memory, neighbor, transform,
                                                                                                     model, queue);
            else
                ::new (memory) Person(To<cITSNeighbor>(neighbor), To<cITransformNode>(transform), To<cICompositionTreeNode>(model),
                                      queue);
            auto &person = *reinterpret_cast<Person *>(memory);
            NotePerson(person);
            NoteRefs();
            person.~Person();
        });
    },
    {{"a person", [](const Log &log) { return Notes(log, "person") != 0; }}});
}

namespace {

// Two people with everything set, for the assignment and the destructor; `call` ends their lives.
template <class Call>
void ComparePeople(difftest::Context &ctx, const char *name, Call call, std::initializer_list<Scenario> scenarios)
{
    CompareSides(ctx, name, 200, [&](Side side, uint32_t seed) {
        return drawfx::Side([&] { BuildOutside(seed); }, [&] {
            alignas(Person) uint8_t memory[2][sizeof(Person)];
            for (auto &block : memory) {
                Person &p = *::new (block) Person();
                if (gW.members != 0 && gW.Chance(85)) {
                    Member &m = gW.member[gW.Below(gW.members)];
                    p = Person(To<cITSNeighbor>(&m.neighbor), To<cITransformNode>(gW.Or(m.transform, 20)),
                               To<cICompositionTreeNode>(gW.Or(m.model, 20)), m.queue.As<nGZSceneDBAnim::cIChoreoQueue>());
                }
                p.mInUnit = gW.Chance(50);
                p.mSpot = gW.Below(11);
                p.mPose = gW.Of(kPoses);
                p.mDisgruntled = gW.Chance(50);
            }
            call(*reinterpret_cast<Person *>(memory[0]), *reinterpret_cast<Person *>(memory[1]), side);
            NoteRefs();
        });
    }, scenarios);
}

} // namespace

DIFF_TEST(ThumbnailFactoryFamily_PersonAssign, 0x72f39c)
{
    ComparePeople(ctx, "PersonAssign", [&](Person &to, Person &from, Side side) {
        const Person &source = gW.Chance(10) ? to : from;
        const void *const returned = side == kOriginal
                                         ? Original<void *(__thiscall *)(void *, const void *)>(ctx, 0x72f39c)(&to, &source)
                                         : static_cast<const void *>(&(to = source));
        Note("returned", returned == &to);
        NotePerson(to);
        NotePerson(from);
        to.~Person();
        from.~Person();
    },
    {{"a person", [](const Log &log) { return Notes(log, "person") == 2; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_PersonDestructor, 0x72f1fa)
{
    ComparePeople(ctx, "PersonDestructor", [&](Person &first, Person &second, Side side) {
        shape::DeleteRecorder deletes;
        deletes.Begin();
        for (Person *const p : {&first, &second}) {
            if (side == kOriginal) Original<void(__thiscall *)(void *)>(ctx, 0x72f1fa)(p);
            else p->~Person();
        }
        deletes.End();
        for (int i = 0; i < deletes.Count(); ++i) Note("block", uint32_t(deletes.At(i).size));
        deletes.Release();
    },
    {{"a long pose", [](const Log &log) { return Notes(log, "block") != 0; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_PersonGetAge, 0x730b01)
{
    CompareSides(ctx, "PersonGetAge", 300, [&](Side side, uint32_t seed) {
        return drawfx::Side([&] { BuildOutside(seed); }, [&] {
            if (gW.members == 0) return;
            Member &m = gW.member[0];
            const uint32_t stage = gW.Chance(70) ? gW.Below(17) : uint32_t(gW.args()) & 0xffff;
            m.neighbor.Returns(33, uint32_t(gW.args()) << 16 | stage);
            Person person(To<cITSNeighbor>(&m.neighbor), nullptr, nullptr, nullptr);
            Note("age", side == kOriginal ? Original<U(__thiscall *)(void *)>(ctx, 0x730b01)(&person) : U(person.GetAge()));
        });
    },
    {{"an adult", [](const Log &log) { return Noted(log, "age", 0, 0); }},
     {"the last pet", [](const Log &log) { return Noted(log, "age", 0, 12); }}});
}

// ---- starting and ending ----

DIFF_TEST(ThumbnailFactoryFamily_Clear, 0x72f975)
{
    CompareCalls(ctx, "Clear", 200, {}, [&](Family &f, Side side, drawfx::Cells &) {
        FillFactory(f);
        if (side == kOriginal) Original<void(__thiscall *)(void *)>(ctx, 0x72f975)(&f);
        else Access::Clear(f);
    },
    {{"people let go", [](const Log &log) { return Called(log, kNode, 2); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_Init, 0x730bf8)
{
    CompareCalls(ctx, "Init", 5, {}, [&](Family &, Side, drawfx::Cells &) { NoteResult(CallSlot(gW.object, 0x10, 4)); },
    {{"the messages", [](const Log &log) { return Notes(log, "AddNotifications") == 1; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_Shutdown, 0x731e2d)
{
    CompareCalls(ctx, "Shutdown", 100, {}, [&](Family &f, Side, drawfx::Cells &) {
        FillFactory(f);
        NoteResult(CallSlot(gW.object, 0x10, 5));
    },
    {{"people let go", [](const Log &log) { return Called(log, kNode, 2); }}});
}

// ---- the messages ----

DIFF_TEST(ThumbnailFactoryFamily_DoMessage, 0x72fcff)
{
    CompareCalls(ctx, "DoMessage", 3000, {}, [&](Family &, Side, drawfx::Cells &cells) {
        if (gW.Chance(5)) cells.Set(kGlobalsCell, 0u);
        if (gW.Chance(5)) cells.Set(kUIServicesCell, 0u);
        NoteResult(CallSlot(gW.object, 0x70, 3, &gO.message));
    },
    {{"a new picture", [](const Log &log) { return Called(log, kThumbnails, 7); }},
     {"a family gone", [](const Log &log) { return Called(log, kThumbnails, 8) && !Called(log, kThumbnails, 7); }},
     {"nothing done", [](const Log &log) { return !Called(log, kThumbnails, 8); }}});
}

// ---- the scene ----

DIFF_TEST(ThumbnailFactoryFamily_AddPerson, 0x72f4cf)
{
    CompareCalls(ctx, "AddPerson", 1500, {}, [&](Family &f, Side side, drawfx::Cells &) {
        if (gW.members == 0) return;
        for (int calls = 0; calls < 3; ++calls) {
            Fake *const neighbor = &gW.member[gW.Below(gW.members)].neighbor;
            NoteResult(side == kOriginal ? Original<U(__thiscall *)(void *, void *)>(ctx, 0x72f4cf)(&f, neighbor)
                                         : U(Access::AddPerson(f, To<cITSNeighbor>(neighbor))));
        }
    },
    {{"added", [](const Log &log) { return Noted(log, "result", 0, 1); }},
     {"refused", [](const Log &log) { return Noted(log, "result", 0, 0); }},
     {"with an outfit", [](const Log &log) { return Notes(log, "ScaleSkeleton") != 0; }},
     {"without a stretch", [](const Log &log) { return Notes(log, "result") > Notes(log, "ScaleSkeleton"); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_AddSubject, 0x73199b)
{
    CompareCalls(ctx, "AddSubject", 4000, {19, 26, 28}, [&](Family &f, Side, drawfx::Cells &cells) {
        shape::StandIn addPerson{0x72f4cf, Access::AddPersonMember(), &StandAddPerson};
        shape::StandIn pose{0x730f07, Access::PoseEveryoneMember(), &StandPoseEveryone};
        shape::StandIn vector{0xb421b0, &ParseVector3, &StandVector};
        if (gW.Chance(50)) FillFactory(f);
        if (gW.Chance(4)) cells.Set(kGlobalsCell, 0u);
        NoteResult(CallSlot(gW.object, 0, 12, gW.args(), gW.args()));
    },
    {{"the ground", [](const Log &log) { return Notes(log, "quad") != 0; }},
     {"the material made", [](const Log &log) { return Called(log, kParser, 15); }},
     {"a direction", [](const Log &log) { return Notes(log, "ParseVector3") != 0; }},
     {"people", [](const Log &log) { return Notes(log, "AddPerson") > 1; }},
     {"no picture", [](const Log &log) { return Noted(log, "result", 0, 0); }},
     {"no shadow", [](const Log &log) { return Notes(log, "PoseEveryone") != 0 && Notes(log, "quad") == 0; }}});
}

// ---- the eyes ----

namespace {

using nGZSceneGraph::cArrayAttributeEntryName;
using nGZSceneGraph::cIArrayAttributeEntryIterator;
using nGZSceneGraph::cICompositionTreeNodeIterator;

int gIterators; // alive

// An iterator over a list, equal to another at the same place. A clone has no reference counted, as the game's.
template <class Base, class Item> class ListIterator : public Base {
public:
    ListIterator(const Item *items, uint32_t at) : mItems(items), mAt(at) { ++gIterators; }
    virtual ~ListIterator() { --gIterators; }
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mCount; }
    uint32_t Release() override
    {
        const uint32_t left = --mCount;
        if (left == 0) delete this;
        return left;
    }
    bool IsEqual(const Base *other) override { return static_cast<const ListIterator *>(other)->mAt == mAt; }
    Item Get() override { return mItems[mAt]; }
    void Next() override { ++mAt; }

protected:
    const Item *mItems;
    uint32_t mAt, mCount = 0;
};
class NodeIterator : public ListIterator<cICompositionTreeNodeIterator, cICompositionTreeNode *> {
public:
    using ListIterator::ListIterator;
    cICompositionTreeNodeIterator *Clone() override { return new NodeIterator(mItems, mAt); }
};
class EntryIterator : public ListIterator<cIArrayAttributeEntryIterator, cArrayAttributeEntryName> {
public:
    using ListIterator::ListIterator;
    cIArrayAttributeEntryIterator *Clone() override { return new EntryIterator(mItems, mAt); }
    void Previous() override { Note("Previous", 1u); }
    void Advance(int32_t) override { Note("Advance", 1u); }
    cArrayAttributeEntryName At(int32_t) override { return Note("At", 1u), cArrayAttributeEntryName{}; }
};

constexpr uint32_t kVector2Attributes = 0x9f5fdb6;
FAMILY_IFACE(kEyes, 52, {7, "SetAttribute", "uua"}, {25, "HasInterface", "u"},
             {51, "MakeIterator51", "au"});

constexpr unsigned kEyeShapes = 4, kEntries = 6;
struct Eyes {
    Fake shape[kEyeShapes];
    cICompositionTreeNode *nodes[kEyeShapes + 1];
    cArrayAttributeEntryName vectors[kEntries], floats[kEntries];
    uint32_t nodeCount, vectorCount, floatCount;
};
Eyes gEyes;

// {a clone of the first, the first, the end}, each counted.
template <class Iterator, class Range, class Item> void MakeRange(uint32_t out, const Item *items, uint32_t count)
{
    auto *const current = new Iterator(items, 0);
    auto *const begin = new Iterator(items, 0);
    auto *const end = new Iterator(items, count);
    current->AddRef(), begin->AddRef(), end->AddRef();
    At<Range>(out) = {current, begin, end};
}

uint32_t MakeEntries(Fake &, const uint32_t *a)
{
    using Range = nGZSceneGraph::cArrayAttributeEntryRange;
    if (a[1] == kVector2Attributes) MakeRange<EntryIterator, Range>(a[0], gEyes.vectors, gEyes.vectorCount);
    else MakeRange<EntryIterator, Range>(a[0], gEyes.floats, gEyes.floatCount);
    return a[0];
}

uint32_t NoteAttribute(Fake &, const uint32_t *a)
{
    Note("x", At<uint32_t>(a[2] + 4)); // past the event's table
    if (a[0] == kVector2Attributes) Note("y", At<uint32_t>(a[2] + 8));
    return 0;
}

uint32_t MakeNodes(Fake &, const uint32_t *a)
{
    auto &filter = At<nGZSceneGraph::cIBranchNodesStrategy>(a[2]);
    for (unsigned i = 0; i < kEyeShapes; ++i) Note("filter", filter.Classify(gEyes.nodes[i]));
    MakeRange<NodeIterator, nGZSceneGraph::cCompositionTreeNodeRange>(a[0], gEyes.nodes, gEyes.nodeCount);
    return a[0];
}

void BuildEyes()
{
    static const char *const names[] = {"eyedirection", "EyeDirection", "l_eyestretch", "R_EyeStretch",
                                        "r_eyestretch", "mouth", ""};
    gIterators = 0;
    gEyes.nodeCount = gW.Below(kEyeShapes + 1);
    gEyes.vectorCount = gW.Below(kEntries);
    gEyes.floatCount = gW.Below(kEntries);
    for (auto *const list : {gEyes.vectors, gEyes.floats})
        for (unsigned i = 0; i < kEntries; ++i) list[i] = {gW.Chance(50) ? "eyedirection" : "l_eyestretch", gW.Of(names)};
    for (unsigned i = 0; i < kEyeShapes; ++i) {
        Fake &shape = gEyes.shape[i];
        shape.Reset<kEyes>(400 + i);
        if (gW.Chance(85)) shape.AddFace(kShapeRefNodeIid, shape);
        shape.On(25, [](Fake &self, const uint32_t *a) { return U(a[0] == kShapeRefNodeIid && self.faceCount != 0); });
        shape.On(51, &MakeEntries);
        shape.On(7, &NoteAttribute);
        gEyes.nodes[i] = To<cICompositionTreeNode>(&shape);
    }
    gW.parent.On(44, &MakeNodes);
}

} // namespace

DIFF_TEST(ThumbnailFactoryFamily_ResetEyes, 0x73174f)
{
    CompareSides(ctx, "ResetEyes", 1000, [&](Side side, uint32_t seed) {
        return drawfx::Side(
            [&] {
                BuildOutside(seed);
                BuildEyes();
            },
            [&] {
                auto *const root = To<cICompositionTreeNode>(gW.Or(gW.parent, 3));
                if (side == kOriginal) Original<void(__stdcall *)(void *)>(ctx, 0x73174f)(root);
                else ResetEyes(root);
                Note("iterators left", uint32_t(gIterators));
                NoteRefs();
            });
    },
    {{"a value set", [](const Log &log) { return Called(log, kEyes, 7); }},
     {"several shapes", [](const Log &log) { return Notes(log, "x") > 3; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_UpdateAnimation, 0x72f95b)
{
    CompareCalls(ctx, "UpdateAnimation", 300, {}, [&](Family &f, Side, drawfx::Cells &) {
        BuildEyes();
        if (gW.Chance(80)) Access::Scene(f) = To<nGZSceneGraph::cISceneNode>(&gW.parent);
        if (gW.Chance(80)) Access::AnimManager(f) = gO.timed.As<nGZSceneDBAnim::cIAnimManager>();
        NoteResult(CallSlot(gW.object, 0, 28));
        Note("iterators left", uint32_t(gIterators));
    },
    {{"updated", [](const Log &log) { return Called(log, kTimed, 2); }},
     {"nothing to update", [](const Log &log) { return !Called(log, kTimed, 2); }},
     {"eyes ahead", [](const Log &log) { return Called(log, kEyes, 7); }}});
}

// ---- the shadow's direction ----

DIFF_TEST(ThumbnailFactoryFamily_ParseVector3, 0xb421b0)
{
    // The evaluator's table, which the game's start-up fills, in the cell both sides use; and the C runtime's flag for its
    // SSE2 mathematics (tests/gz_expression_evaluator.cpp).
    uint32_t *const flag = ctx.image.At<uint32_t>(0x110a38c);
    const uint32_t savedFlag = *flag;
    *flag = 1;
    using Table = nGZCommandParser::EvalFunctionTable;
    auto *const cell = ctx.image.At<Table>(0x10fb30c);
    uint8_t saved[sizeof(Table)];
    std::memcpy(saved, cell, sizeof(saved));
    ::new (cell) Table;

    static const char *const texts[] = {
        "(1,2,3)", "(0.5, 1, -2)", "(1,2)", "(1,2,3,4)", "7", "\"text\"", "(1,1,2) * 2", "-(1,2,3)", "", "(", "(1,2,3",
        "nothing(1)", "1 +", "(sin(1), 2 * 3, 0)", "(1,2,3) + 1", "true", "(1e10, 0, -0.0)", ")",
    };
    for (const char *const text : texts) {
        float expected[3] = {9.0f, 8.0f, 7.0f}, actual[3] = {9.0f, 8.0f, 7.0f};
        const uint32_t a = Original<U(__cdecl *)(const char *, float *)>(ctx, 0xb421b0)(text, expected) & 0xff;
        const uint32_t b = ParseVector3(text, actual);
        ++ctx.cases;
        if (a != b || std::memcmp(expected, actual, sizeof(expected)) != 0)
            ctx.Fail("'%s': orig %u (%g %g %g) | ours %u (%g %g %g)", text, a, expected[0], expected[1], expected[2], b, actual[0],
                     actual[1], actual[2]);
    }
    cell->~Table();
    std::memcpy(cell, saved, sizeof(saved));
    *flag = savedFlag;
}
