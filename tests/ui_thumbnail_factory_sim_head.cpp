// Differential tests for cTSUIThumbnailFactorySimHead (lane 261225y): its life, the messages it hears, the picture's key and
// properties, and the scene it sets up around a sim's head. Its base classes: ui_thumbnail_factory_scene.cpp and
// ui_thumbnail_factory.cpp; the shadow: ui_thumbnail_factory_sim_head_shadow.cpp; what the head wears:
// ui_thumbnail_factory_sim_head_accessories.cpp. The fixture, the three routes and what a log leaves out:
// ui_thumbnail_factory_sim_head_fixture.h.
//
// Stood in for on both sides (each verified by its own tests): GZCOM 0x1ae18d, FindNodeByName 0xae7490, RelativeTransform
// 0xaeb2c0, CopyOutfitSkins 0x3a9bd0, CopyGripObjects 0x3a98d0, MessageIdSet's two walks 0x1c0458 and 0x1c081e, and in the
// CreateInstance test the base's (0x7cab15). The generator's clock seed (0x1b8ecb, ours by gRZRandomClockSeedOverride) is
// the case's. In AddSubject the object's own scene and animation slots (19, 25 to 28) are the test's.
//
// Narrowings (what the callers and the engine's classes guarantee, and what no caller can see):
// - 0x72cff5 AddSubject: used unchecked, so there, are an object table (0x72d075), for a live sim its person data (0x72d145),
//   the person data's source file (0x72d14f, 0x72d232: a neighbour comes from a file of its own), a viewer (0x72daac) and a
//   transform node (0x72db49): SetUpScene made the last two before AddSubject runs. The repeated getters are not compared
//   by their count, nor the ones whose answers are dropped: the second FindObjectByHandle (0x72d0e1), the outfit's
//   stretch (0x72d2b3), the head's own transform (0x72d718).
// - 0x72ddf2 ResolveKey: there are a globals object with neighbours and a source file for the person data (used unchecked
//   from 0x72de0f on). The outfit's species and the neighbour's attribute 0xba are asked and dropped: not compared.
// - 0x72cdc9 DoMessage: there are a globals object, and for a deleted sim a UI service manager (0x72cedc uses it unchecked).
// - 0x72cd64 RenderWithProperties: only al is compared (0x72cdc3 clears it; the caller tests a byte).
#include "ui_thumbnail_factory_sim_head_fixture.h"

#include "compgeom/ConvexShapes.h"
#include "gz/cGZAny.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "rz/cRZRandom.h"
#include "sg/SGUtilities.h"
#include "sg/cIPerson.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cObject.h"
#include "sg/cViewerRefNodeImpl.h"
#include "ui/SimHeadAccessories.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h" // CopyOutfitSkins
#include "ui/cTSUIThumbnailFactorySimHead.h"

#include <new>
#include <set>

using Head = cTSUIThumbnailFactorySimHead;

namespace simheadtest {
template <> struct Rvas<Head> {
    static constexpr uint32_t kConstruct = 0x72cba7, kDestruct = 0x72cc49, kCreate = 0x72cf3d;
    static constexpr unsigned kFaceCount = 3;
    static constexpr FaceTable kFaces[kFaceCount] = {
        {0, Head::kVTable, 35}, {0x10, Head::kFactoryVTable, 10}, {0x70, Head::kMessageVTable, 4}};
};
} // namespace simheadtest

namespace {

using namespace simheadtest;

const vtpair::Entry kPairs[] = {
    {"cTSUIThumbnailFactorySimHead", Head::kVTable, &Head::OwnVTable},
    {"cTSUIThumbnailFactorySimHead_factory", Head::kFactoryVTable, &Head::OwnFactoryVTable},
    {"cTSUIThumbnailFactorySimHead_message", Head::kMessageVTable, &Head::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kPairs);

// The fields the object keeps to itself.
constexpr uint32_t kFactoryFace = 0x10, kMessageFace = 0x70, kMessageIds = 0x74, kOutfitField = 0x7c, kPropertiesField = 0x80,
                   kLoadFlagsField = 0x84, kRandomField = 0x88;
constexpr uint32_t kClockSite = 0x72cc09; // where the original's constructor call returns to

struct Peek : Head {
    using Head::mContext;
    using Head::mDefaultHeight;
    using Head::mDefaultWidth;
    using Head::mTransform;
    using Head::mViewer;
};
Peek &Fields(void *memory) { return *static_cast<Peek *>(memory); }

FAKE_IFACE(kCom, 4, {3, "GetClassObject", "uua"});
FAKE_IFACE(kNode, 65, {45, "AddChild", "a"}, {53, "GetLocalTransform", "a"}, {64, "SetTranslation", "F3"});
FAKE_IFACE(kViewer, 140, {65, "SetRotation", "F4"}, {125, "SetEntryPlacement", "uF7"}, {134, "SetNearFar", "uff"},
           {139, "GetEntry", "u"});
// The shape's two getters are one shared body: either is the bound's own data.
FAKE_IFACE(kBound, 45, {39, "GetBoundBox", "a"}, {43, "ShapeData", ""}, {44, "ShapeDataConst", ""});
FAKE_IFACE(kPerson, 22, {8, "GetSimObject", ""}, {10, "GetPersonData", "uu"}, {19, "GetAgeCategory", ""}, {21, "BodyKind", ""});
FAKE_IFACE(kSimObject, 10, {9, "QueryComponent", "uua"});
FAKE_IFACE(kProperties, 10, {9, "GetPropertyValue", "aa"});
FAKE_IFACE(kMessage, 10, {4, "GetType", ""}, {8, "HasData1", ""}, {9, "GetData1", ""});
FAKE_IFACE(kSelf, 29, {19, "SetModel", "aa"}, {25, "LoadLightRig", "s"}, {26, "SetUpAnimation", ""}, {27, "PlayAnimation", "S"},
           {28, "UpdateAnimation", ""});

// Asked in another order or more than once by the original, without an effect (as kPureGetters). When the properties are let
// go of again is not compared either (0x72cff5 holds them a little longer), only that they are (NoteRefs).
bool IsPureHere(const drawfx::Call &call)
{
    return (call.iface == &kPerson && call.slot != 1 && call.slot != 2) || (call.iface == &kNode && call.slot == 53) ||
           (call.iface == &kBound && call.slot >= 43) || (call.iface == &kMessage && call.slot >= 4) ||
           (call.iface == &kProperties && call.slot == 2);
}

struct Scene {
    Fake com, holder, model, keptModel, head, transform, viewer, bound, person, simObject, keptOutfit, properties, message,
        context, self;
    FacesFake scenePerson;
    nGZSceneGraph::cViewerRefEntry entry;
    float shape[6];
    nGZCompGeom::BoundBox box;
    float headPlace[7];
    uint32_t clock;
    void *out;
    alignas(8) uint8_t object[sizeof(Head)];
    Tables<Head> tables;
};
Scene gS;

// What the cases must have reached.
struct Witness {
    uint32_t live, stored, kept, hats, framed;
} gSeen;

void BuildScene(uint32_t seed, bool sure)
{
    BuildWorld(seed, sure);
    drawfx::AddRange(gS.object, sizeof(gS.object), 0x71000000);
    drawfx::AddRange(&gS.entry, sizeof(gS.entry), 0x72000000);
    drawfx::AddRange(&gS.out, sizeof(gS.out), 0x74000000);
    gS.out = nullptr;
    gS.clock = gW.args() & 0x7fffffff;
    gS.com.Reset<kCom>(200);
    gS.com.value[0] = gW.Chance(94) ? 100 : 50;
    gS.com.On(3, [](Fake &self, const U *a) {
        switch (a[0]) {
        case 0x65245517: return GiveIf(self.value[0], a[2], gS.holder);
        case 0x3ce553fa: return GiveIf(self.value[0], a[2], gS.bound);
        default: return Note("unexpected class", a[0]), 0u;
        }
    });
    Fake *const nodes[] = {&gS.holder, &gS.model, &gS.keptModel, &gS.head, &gS.transform};
    uint32_t id = 201;
    for (Fake *const node : nodes) node->Reset<kNode>(id++);
    gS.head.On(53, [](Fake &, const U *a) {
        std::memset(&At<float>(a[0]), 0, sizeof(gS.headPlace));
        return a[0];
    });
    gS.viewer.Reset<kViewer>(206);
    gS.viewer.Returns(139, &gS.entry);
    gS.entry.mFov = gW.Float(0.2f, 2.0f);
    for (float &v : gS.entry.mPlacement.mValues) v = gW.Float(-1.0f, 1.0f);
    for (float &v : gS.headPlace) v = gW.Float(-2.0f, 2.0f);
    for (float &v : gS.shape) v = -1.0f;
    gS.bound.Reset<kBound>(207);
    gS.bound.Returns(43, gS.shape);
    gS.bound.Returns(44, gS.shape);
    const auto put = [](float &low, float &high) {
        low = gW.Float(-3.0f, 3.0f);
        high = low + (gW.Chance(10) ? 0.001f : gW.Float(0.05f, 2.0f));
    };
    put(gS.box.min.x, gS.box.max.x);
    put(gS.box.min.y, gS.box.max.y);
    put(gS.box.min.z, gS.box.max.z);
    gS.bound.On(39, [](Fake &, const U *a) {
        for (const float v : gS.shape) drawfx::NoteFloat("shape", v);
        std::memcpy(&At<float>(a[0]), &gS.box, sizeof(gS.box));
        return a[0];
    });

    static const uint32_t bodies[] = {1, 1, 1, 2, 4, 8, 0, 6, 0x10};
    static const uint32_t creatures[] = {0, 0, 0, 1, 4, 0x40, 5, 0x41, 0x44, 0x45, 2, 0x88, 0x100};
    gS.person.Reset<kPerson>(208);
    gS.person.Returns(8, &gS.simObject);
    gS.person.Returns(19, gW.Below(15));
    gS.person.Returns(21, gW.Of(bodies));
    gS.person.value[0] = gW.Of(creatures);
    gS.person.On(10, [](Fake &self, const U *a) { return a[0] == 0x54 ? self.value[0] : 0xbadu; });
    gW.objectTable.value[0] = gW.Chance(70);
    gW.objectTable.On(43, [](Fake &self, const U *a) {
        return a[0] == gW.handle && self.value[0] ? drawfx::P(&gS.person) : 0u;
    });
    gS.simObject.Reset<kSimObject>(209);
    gS.simObject.On(9, [](Fake &, const U *a) { return GiveIf(80, a[2], gS.scenePerson); });
    gS.scenePerson.Reset<kPlain>(400);

    gW.persist.On(5, [](Fake &, const U *a) { return GiveIf(92, a[2], gW.outfit); });
    gW.outfit.Returns(19, World::Byte(gW.Chance(50), gW.args()));
    gW.outfit.On(88, [](Fake &, const U *a) { return GiveIf(95, a[0], gS.model); });
    gS.keptOutfit.Reset<kOutfit>(210);
    gS.keptOutfit.Returns(22, gW.Chance(40) ? 0x20 : 8);
    gS.keptOutfit.Returns(23, gW.Below(4));
    gS.keptOutfit.Returns(45, gW.Or(gS.keptModel, 30));
    gS.properties.Reset<kProperties>(211);
    if (gW.Chance(60)) gS.properties.AddFace(0x4bb0d269, gS.properties);
    if (gW.Chance(60)) gS.properties.AddFace(kOutfitIid, gS.keptOutfit);
    gS.properties.On(9, [](Fake &, const U *a) {
        Note("property", {Hash(At<GZServiceString>(a[0]).c_str()), At<uint32_t>(a[1] + 4)});
        static const uint32_t types[] = {0, 1, 1, 2, 0x101};
        if (gW.script() % 100 >= 85) return World::Byte(false, gW.script());
        At<uint32_t>(a[1] + 4) = types[gW.script() % 5];
        return World::Byte(true, gW.script());
    });
    gS.message.Reset<kMessage>(212);
    gS.context.Reset<kPlain>(213);
}

// ---- stand-ins ----

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gS.com); }
void *__cdecl StandFindNode(const char *name, void *node, int32_t skipFlag)
{
    Note("FindNodeByName", {Hash(name), Ptr(node), uint32_t(skipFlag)});
    return gW.script() % 100 < 95 ? &gS.head : nullptr;
}
const float *__cdecl StandRelative(float *out, void *bone, void *node)
{
    Note("RelativeTransform", {Ptr(bone), Ptr(node)});
    std::memcpy(out, gS.headPlace, sizeof(gS.headPlace));
    return out;
}
void __cdecl StandSkins(void *source, void *model, uint32_t parts)
{
    Note("CopyOutfitSkins", {Ptr(source), Ptr(model), parts});
    ++gSeen.live;
}
void __cdecl StandGrip(const char *grip, void *source, void *model)
{
    Note("CopyGripObjects", {Hash(grip), Ptr(source), Ptr(model)});
    if (std::strcmp(grip, "hat_grip") == 0) ++gSeen.hats;
}
void NoteWalk(const char *what, const std::set<uint32_t> *ids, void *target, void *server)
{
    Note(what, {Ptr(target), Ptr(server)});
    for (const uint32_t id : *ids) Note("id", id);
}
void __fastcall StandAdd(const std::set<uint32_t> *ids, void *, void *target, void *server) { NoteWalk("listens", ids, target, server); }
void __fastcall StandRemove(const std::set<uint32_t> *ids, void *, void *target, void *server) { NoteWalk("stops", ids, target, server); }

void __fastcall StandSeed(cRZRandom *self, void *, uint32_t seed)
{
    if (seed != UINT32_MAX) Note("another seed", seed);
    self->mIntegerSeed = gS.clock;
    self->mRealSeed = int32_t(gS.clock);
}
uint32_t OurClock(int kind, uint32_t site)
{
    if (kind != 0 || site != kClockSite) Note("clock asked elsewhere", {uint32_t(kind), site});
    return gS.clock;
}
struct ClockScope {
    shape::CodePatch image{0x1b8ecbu, shape::CodeOf(&StandSeed)};
    decltype(gRZRandomClockSeedOverride) saved = gRZRandomClockSeedOverride;
    ClockScope() { gRZRandomClockSeedOverride = &OurClock; }
    ~ClockScope() { gRZRandomClockSeedOverride = saved; }
};

struct Stands : HeapStands {
    ClockScope clock;
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    shape::StandIn relative{0xaeb2c0, &nGZSceneGraph::RelativeTransform, &StandRelative};
    shape::StandIn skins{0x3a9bd0, &CopyOutfitSkins, &StandSkins};
    shape::StandIn grips{0x3a98d0, &CopyGripObjects, &StandGrip};
    shape::StandIn add{0x1c0458, &MessageIdSet::AddNotifications, &StandAdd};
    shape::StandIn remove{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemove};
};

// ---- the object ----

// Everything the object can hold.
void FillObject(void *memory)
{
    Peek &o = Fields(memory);
    if (gW.Chance(60)) o.mContext = To<cITSUIThumbnailFactoryContext>(&gS.context);
    o.mViewer = To<nGZSceneGraph::cIViewerRefNode>(&gS.viewer);
    o.mTransform = To<nGZSceneGraph::cITransformNode>(&gS.transform);
    if (gW.Chance(40)) ++gS.keptOutfit.refs, Field<Fake *>(memory, kOutfitField) = &gS.keptOutfit;
    if (gW.Chance(70)) ++gS.properties.refs, Field<Fake *>(memory, kPropertiesField) = &gS.properties;
    Field<uint32_t>(memory, kLoadFlagsField) = gW.Below(3);
    Field<uint32_t>(memory, kRandomField) = gW.args();
}

void NoteObject(void *memory)
{
    Peek &o = Fields(memory);
    Note("object", {o.mRefCount, Ptr(o.mContext.Get()), Ptr(Field<void *>(memory, kOutfitField)),
                    Ptr(Field<void *>(memory, kPropertiesField)), Field<uint32_t>(memory, kLoadFlagsField),
                    Field<uint32_t>(memory, kRandomField), Field<uint32_t>(memory, kRandomField + 4)});
}

// `call` makes the call and notes what it answered, on an object with the fake self in the slots `patched`.
template <class Call>
void Compare(difftest::Context &ctx, const char *name, std::initializer_list<unsigned> patched, bool sure, uint32_t seeds, Call call)
{
    Stands stands;
    CompareSides(ctx, name, seeds, {kOurs, kHooked}, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        auto result = drawfx::Side(
            [&] {
                BuildScene(seed, sure);
                SetCells(cells);
                BuildObject<Head>(ctx, gS.object, route);
                gS.tables.Use(gS.object, route);
                gS.self.Reset<kSelf>(250);
                gS.self.On(26, [](Fake &, const U *) { return gW.Truth(95); });
                gS.self.On(25, [](Fake &, const U *) { return gW.Truth(50); });
                gS.self.On(27, [](Fake &, const U *) { return gW.Truth(50); });
                gS.self.On(28, [](Fake &, const U *) { return gW.Truth(50); });
                const void *const table = Field<void *>(gS.object, 0);
                gS.self.Embed(gS.object);
                Field<const void *>(gS.object, 0) = table;
                for (const unsigned slot : patched) gS.tables.slot[0][slot] = gS.self.etable[slot];
                Fields(gS.object).mRefCount = 5;
                FillObject(gS.object);
                drawfx::gLog.clear();
            },
            [&] {
                call(cells);
                NoteObject(gS.object);
                CallSlot(gS.object, 0, 7, 0u); // the destructor
                NoteRefs();
            });
        std::erase_if(static_cast<std::vector<drawfx::Call> &>(result.first), IsPureHere);
        return result;
    });
}

} // namespace

// ---- construction ----

// The constructor, the destructor (0x72cc49) and the deleting destructor (0x72ccb1), also by Release of each face.
DIFF_TEST(ThumbnailFactorySimHead_Life, 0x72cba7)
{
    Stands stands;
    CompareSides(ctx, "Life", 200, {kOurs, kHooked}, [&](Route route, uint32_t seed) {
        return drawfx::Side([&] { BuildScene(seed, false); }, [&] {
            void *const block = ::operator new(sizeof(Head));
            drawfx::AddRange(block, sizeof(Head), 0x73000000);
            BuildObject<Head>(ctx, block, route);
            NoteTables<Head>(block, route == kOurs);
            const auto *const words = static_cast<const uint32_t *>(block);
            for (unsigned i = 1; i < sizeof(Head) / 4; ++i)
                // Not the tables, the lock's block, nor the two sets' heads.
                if (i != 4 && i != 0x70 / 4 && i != 0xc / 4 && i != 0x5c / 4 && i != kMessageIds / 4) Note("built", {i, words[i]});
            for (const uint32_t id : Field<std::set<uint32_t>>(block, kMessageIds)) Note("hears", id);
            gS.tables.Use(block, route);
            FillObject(block);
            Fields(block).mRefCount = 1;
            EndLife<Head>(ctx, block, route);
        });
    });
}

// The director's factory: a new object by its factory face, with no reference counted.
DIFF_TEST(ThumbnailFactorySimHead_Create, 0x72cf3d)
{
    Stands stands;
    CompareSides(ctx, "Create", 3, {kOurs, kHooked}, [&](Route route, uint32_t seed) {
        return drawfx::Side([&] { BuildScene(seed, false); }, [&] {
            auto *const made = static_cast<uint8_t *>(Member<void *(__cdecl *)()>(ctx, route, Rvas<Head>::kCreate)());
            void *const object = made - kFactoryFace;
            NoteTables<Head>(object, route != kOriginal);
            Peek &o = Fields(object);
            Note("new", {o.mRefCount, uint32_t(o.mDefaultWidth), uint32_t(o.mDefaultHeight)});
            for (const uint32_t face : {0u, kFactoryFace, kMessageFace}) {
                void *out = nullptr;
                Note("asked", CallSlot(object, face, 0, 1u, &out) & 0xff);
                Note("face", uint32_t(static_cast<uint8_t *>(out) - static_cast<uint8_t *>(object)));
                Note("counted", CallSlot(object, face, 1));
                Note("counted", CallSlot(object, face, 2));
            }
            for (int i = 0; i < 3; ++i) Note("counted", CallSlot(object, kMessageFace, 2)); // the last: the object is gone
        });
    });
}

// ---- messages ----

DIFF_TEST(ThumbnailFactorySimHead_Init, 0x72cf83)
{
    Compare(ctx, "Init", {}, false, 20, [](drawfx::Cells &) { NoteResult(CallSlot(gS.object, kFactoryFace, 4)); });
}

DIFF_TEST(ThumbnailFactorySimHead_Shutdown, 0x72ddd1)
{
    Compare(ctx, "Shutdown", {}, false, 40, [](drawfx::Cells &) { NoteResult(CallSlot(gS.object, kFactoryFace, 5)); });
}

DIFF_TEST(ThumbnailFactorySimHead_DoMessage, 0x72cdc9)
{
    uint32_t forgotten = 0, cleared = 0;
    Compare(ctx, "DoMessage", {}, false, 3000, [&](drawfx::Cells &) {
        static const uint32_t types[] = {0x9d, 0x9d, 0x9d, 0xb5, 0xb5, 0xbe, 0xbe, 0x9c, 0xbd, 0xbf, 0};
        const uint32_t type = gW.Of(types);
        if (gW.Chance(96)) gS.message.AddFace(cIGZMessage2Standard::kIid, gS.message);
        gS.message.Returns(4, type);
        gS.message.Returns(8, World::Byte(gW.Chance(85), gW.args()));
        gS.message.Returns(9, gW.Chance(50) ? 0u : uint32_t(gW.args()));
        if (type == 0x9d) gW.hasServices = true;
        gW.thumbnails.On(3, [](Fake &, const U *) { return gW.Truth(50); });
        const size_t before = drawfx::gLog.size();
        NoteResult(CallSlot(gS.object, kMessageFace, 3, &gS.message));
        for (size_t i = before; i < drawfx::gLog.size(); ++i)
            if (const drawfx::Call &call = drawfx::gLog[i]; call.iface == &kThumbnails)
                forgotten += call.slot == 20, cleared += call.slot == 3;
    });
    fuzz::RequireOccurred(ctx, "a sim's pictures forgotten", forgotten, 100);
    fuzz::RequireOccurred(ctx, "all pictures forgotten", cleared, 100);
}

// ---- the picture's key and properties ----

DIFF_TEST(ThumbnailFactorySimHead_ResolveKey, 0x72ddf2)
{
    uint32_t stored = 0, aged = 0;
    Compare(ctx, "ResolveKey", {}, true, 3000, [&](drawfx::Cells &) {
        uint32_t key[4] = {gW.args(), gW.args(), gW.key, gW.args()};
        const int32_t outfits = gW.outfit.refs;
        gW.persist.On(5, [](Fake &, const U *a) { return GiveIf(50, a[2], gW.outfit); });
        CallSlot<void>(gS.object, kFactoryFace, 7, static_cast<uint32_t *>(key));
        NoteKey("key", key);
        Note("outfits", uint32_t(gW.outfit.refs - outfits));
        if (key[0] == 0x856ddbac) ++(key[2] == gW.outfit.ret[22] ? stored : aged);
    });
    fuzz::RequireOccurred(ctx, "the outfit's age", stored, 100);
    fuzz::RequireOccurred(ctx, "the neighbour's age", aged, 100);
}

DIFF_TEST(ThumbnailFactorySimHead_CreateInstance, 0x72cce8)
{
    using Stand = U(__fastcall *)(void *, void *, void *, uint32_t, void **, uint32_t, uint32_t);
    const Stand base = [](void *self, void *, void *record, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved) {
        Note("base", {Ptr(self), Ptr(record), riid, Ptr(out), loadFlags, Ptr(reserved)});
        return gW.Truth(50);
    };
    shape::StandIn stand(0x7cab15, shape::VirtualMemberCode(&cTSUIThumbnailFactory::CreateInstance,
                                                            static_cast<void *const *>(cTSUIThumbnailFactory::OwnVTable())), base);
    Compare(ctx, "CreateInstance", {}, false, 600, [](drawfx::Cells &) {
        NoteResult(CallSlot(gS.object, 0, 3, &gW.segment, gW.args(), &gS.out, gW.args(), gW.Or(gS.properties, 15)));
    });
}

DIFF_TEST(ThumbnailFactorySimHead_RenderWithProperties, 0x72cd64)
{
    Compare(ctx, "RenderWithProperties", {}, false, 600, [](drawfx::Cells &) {
        NoteResult(CallSlot(gS.object, kFactoryFace, 8, gW.args(), gW.Or(gS.properties, 15), gW.args(), gW.args(), gW.args(),
                            &gS.out));
    });
}

DIFF_TEST(ThumbnailFactorySimHead_RemoveSubject, 0x72cfd7)
{
    Compare(ctx, "RemoveSubject", {}, false, 60, [](drawfx::Cells &) {
        CallSlot<void>(gS.object, 0, 13, gW.args(), gW.args());
    });
}

// ---- the sim ----

DIFF_TEST(ThumbnailFactorySimHead_AddSubject, 0x72cff5)
{
    gSeen = {};
    Compare(ctx, "AddSubject", {19, 25, 26, 27, 28}, false, 6000, [](drawfx::Cells &cells) {
        if (gW.Chance(2)) cells.Set(kGlobalsCell, 0u), cells.Set(kFrameworkCell, 0u);
        if (Field<uint32_t>(gS.object, kLoadFlagsField) == Head::kLiveSim) gW.neighbor.Returns(10, &gW.personData);
        gW.personData.Returns(67, &gW.sourceFile);
        const bool kept = Field<void *>(gS.object, kOutfitField) != nullptr;
        const uint32_t live = gSeen.live;
        const uint32_t result = CallSlot(gS.object, 0, 12, gW.key, gW.args());
        NoteResult(result);
        if ((result & 0xff) == 0) return;
        ++gSeen.framed;
        if (gSeen.live != live) return;
        ++(kept ? gSeen.kept : gSeen.stored);
    });
    for (const auto &[what, count] : {std::pair{"the live sim's skins", gSeen.live}, {"a stored outfit", gSeen.stored},
                                      {"a kept model", gSeen.kept}, {"a hat", gSeen.hats}, {"a head framed", gSeen.framed}})
        fuzz::RequireOccurred(ctx, what, count, 200);
}
