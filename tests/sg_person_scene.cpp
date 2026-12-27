// Differential tests of nTSSG::cPerson in the scene (lane 261223zzf; src/sg/cPersonScene.cpp): the frame, the visitors, the
// censor boxes and the player's view of the lot, on a whole person in a drawn world of fakes (tests/sg_person_fx.h says
// what is compared and what is not).
//
// The functions no table reaches (AddCensorBoxes, FollowGroundLevel, ShowOnlyCurrentLevel, PostLevelViewed,
// ShowInsideObjects) run for real under their callers, and are tested alone too. Stood in for on both sides, as they have
// their own tests: worldheights::NearestGroundLevel (0x7e2cc0), RenderGroupRegistry (0xaeb370), ReplaceLayerBitsInTree
// (0x267400), FindSkinExtension (0xae9f70), cObject::Update (0x261af0), and BodyPartBox (0x28c780) but in its own test,
// which has the boxes drawn: with and without an extent, on any axis.
//
// Narrowings:
//   - the choreography queue, the world and an object's owner are always there where the game uses them unchecked
//     (0x28d590, 0x28f5ff, 0x28f407);
//   - BodyPartBox on a bone the skeleton does not have: the game hands back a box it never wrote, ours an empty one
//     (0x28c804 jumps past every store to it; DEVIATION in the source);
//   - what Accept and AcceptReadOnly answer: the game's answer is what the visitor's Release left (the call at 0x28fc2b).
#include "sg_person_fx.h"

#include "misc/SmallVirtuals.h"
#include "sg/cObjectModel.h"
#include "sg/cPersonInternals.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cShape.h"
#include "world/cWorldDB.h"
#include "world/WorldHeights.h"

#include <cfloat>

using namespace personfx;
using nGZCompGeom::BoundBox;

namespace {

constexpr unsigned kScenes = 3, kPerScene = 4, kObjects = kScenes * kPerScene, kLists = 1 + kScenes, kBones = 7;
constexpr uint32_t kSkinWords[] = {nTSCASCore::kSkinWordBody, nTSCASCore::kSkinWordBottom,   nTSCASCore::kSkinWordTop,
                                   nTSCASCore::kSkinWordHair, nTSCASCore::kSkinWordHairExtra};
constexpr int32_t kBoneIds[kBones] = {0x666b79e2,
                                      int32_t(0xe087d770),
                                      0x42cd1793,
                                      0x37631ca5,
                                      0x02929242,
                                      int32_t(0x9a7875f5),
                                      int32_t(0xaf89fb12)};

// An object's owner: its slots asked for here go past a Fake's table.
struct Owner {
    void *const *table;
    bool kind, routing;
    nTSWorld::WorldPoint place;
};
uint32_t __fastcall OwnerKind(Owner *owner, void *) { return 0x33445500u + owner->kind; }
uint32_t __fastcall OwnerRouting(Owner *owner, void *) { return 0x77665500u + owner->routing; }
void __fastcall OwnerPlace(Owner *owner, void *, nTSWorld::WorldPoint *out) { *out = owner->place; }
void __fastcall OwnerOther(Owner *, void *) { std::abort(); }
void *const *OwnerTable()
{
    static void *table[226];
    for (void *&slot : table) slot = reinterpret_cast<void *>(&OwnerOther);
    table[42] = reinterpret_cast<void *>(&OwnerPlace);
    table[99] = reinterpret_cast<void *>(&OwnerKind);
    table[225] = reinterpret_cast<void *>(&OwnerRouting);
    return table;
}

struct SceneWorld {
    Fake renderGroups, blur, traversal, visitor;
    Fake skins[5], bone, shapes[3], bounds[3];
    bool hasSkin[5];
    nGZCompGeom::cIBound *partBounds[4];
    uint32_t transformCount[3];
    bool hasPartBounds[3];
    BoundBox boxes[kBones], partBoxes[3];
    float place[7];
    int32_t level; // the nearest ground's
    // The scene: lists of nodes, each handed out as three counted iterators.
    Fake graph, rooms, scenes[kScenes], nodes[kObjects], iterators[kLists][3];
    Shared objects[kObjects];
    Owner owners[kObjects];
    uint32_t listed[kLists];
    uint16_t room[4];
    bool hasGraph;
};
SceneWorld gc;

// ---- iteration ----
// value[0]: the place in the list; value[1]: the list (0 the scenes, 1 + n the n-th scene's nodes)
uint32_t HandOut(uint32_t out, unsigned list)
{
    auto **const range = static_cast<Fake **>(reinterpret_cast<void *>(uintptr_t(out)));
    for (unsigned i = 0; i < 3; ++i) {
        Fake &iterator = gc.iterators[list][i];
        iterator.value[0] = i == 2 ? gc.listed[list] : 0;
        iterator.value[1] = list;
        ++iterator.refs;
        range[i] = &iterator;
    }
    return out;
}
uint32_t SceneNodes(Fake &, const uint32_t *a) { return HandOut(a[0], 0); }
uint32_t MakeNodeIterator(Fake &self, const uint32_t *a)
{
    const auto *const filter = reinterpret_cast<const nRZSceneGraph::cBranchNodesIIDFilter *>(uintptr_t(a[2]));
    Note("the nodes with interface", filter->mIID);
    return HandOut(a[0], 1 + unsigned(&self - gc.scenes));
}
uint32_t IteratorIsEqual(Fake &self, const uint32_t *a)
{
    const uint32_t end = reinterpret_cast<const Fake *>(uintptr_t(a[0]))->value[0];
    return self.value[0] == end ? 0x12345601u : 0x12345600u;
}
uint32_t IteratorGet(Fake &self, const uint32_t *)
{
    return self.value[1] == 0 ? P(&gc.scenes[self.value[0]]) : P(&gc.nodes[(self.value[1] - 1) * kPerScene + self.value[0]]);
}
uint32_t IteratorNext(Fake &self, const uint32_t *) { return ++self.value[0], 0; }
uint32_t NodeQuery(Fake &self, const uint32_t *a)
{
    if (a[0] != 0xfa1c39ed || !self.value[2]) return 0x55667700u;
    Shared &object = gc.objects[&self - gc.nodes];
    ++object.own.refs;
    SetWord(reinterpret_cast<void *>(uintptr_t(a[1])), &object.object);
    return 0x55667701u;
}
uint32_t RoomAt(Fake &, const uint32_t *a)
{
    const auto &place = *reinterpret_cast<const nTSWorld::WorldPoint *>(uintptr_t(a[0]));
    Note("room at", {std::bit_cast<uint32_t>(place.x), std::bit_cast<uint32_t>(place.y), uint32_t(place.level), a[1],
                     a[2] & 0xff});
    return 0xabcd0000u | gc.room[uint32_t(place.x) % 4];
}
uint32_t SceneServices(const uint32_t *a)
{
    if (a[0] == 0x4a037ee3 && a[1] == 0x49ff7d6f) return Give(a[2], gw.worldDb);
    if (a[0] == 0xe5074b6b && a[1] == 0x25074b4d) return gc.hasGraph ? Give(a[2], gc.graph) : 0;
    Note("unknown service", {a[0], a[1]});
    return 0;
}

// ---- boxes ----
uint32_t GetPart(Fake &, const uint32_t *a) { return P(&gc.shapes[a[0]]); }
uint32_t RenderInfo(Fake &self, const uint32_t *a)
{
    const unsigned shape = unsigned(&self - gc.shapes);
    auto *const info = reinterpret_cast<nGZSceneGraph::cShapeLodInfo *>(uintptr_t(a[0]));
    info->mTransformCount = gc.transformCount[shape];
    info->mPartBounds = gc.hasPartBounds[shape] ? gc.partBounds : nullptr;
    return 1;
}
uint32_t PartBox(Fake &self, const uint32_t *a)
{
    *reinterpret_cast<BoundBox *>(uintptr_t(a[0])) = gc.partBoxes[&self - gc.bounds];
    return a[0];
}
uint32_t NodePlace(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gc.place, sizeof gc.place);
    return a[0];
}
BoundBox DrawBox(Rng &rng)
{
    if (rng() % 4 == 0) return {{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
    BoundBox box;
    float *const words = &box.min.x;
    for (unsigned axis = 0; axis < 3; ++axis) {
        words[axis] = DrawFloat(rng) / 16.0f;
        words[3 + axis] = words[axis] + (rng() % 8 ? float(rng() % 2000) / 300.0f : 0.0f);
    }
    if (rng() % 6 == 0) std::swap(words[rng() % 3], words[3 + rng() % 3]);
    return box;
}

int32_t __cdecl StandGroundLevel(const float *position)
{
    Note("NearestGroundLevel", {std::bit_cast<uint32_t>(position[0]), std::bit_cast<uint32_t>(position[1]),
                                std::bit_cast<uint32_t>(position[2])});
    return gc.level;
}
nGZSceneGraph::cIRenderGroupRegistry *__cdecl StandRegistry()
{
    return reinterpret_cast<nGZSceneGraph::cIRenderGroupRegistry *>(&gc.renderGroups);
}
void __cdecl StandReplaceBits(nGZSceneGraph::cICompositionTreeNode *node, uint32_t add, uint32_t remove)
{
    Note("ReplaceLayerBitsInTree", {Ptr(node), add, remove});
}
nGZSceneGraph::cISkinExtension *__cdecl StandFindSkin(nGZSceneGraph::cIObjectGraphNode *node, uint32_t word,
                                                      nGZSceneGraph::cISkinExtension *after)
{
    Note("FindSkinExtension", {Ptr(node), word, Ptr(after)});
    for (unsigned i = 0; i < 5; ++i)
        if (word == kSkinWords[i] && gc.hasSkin[i]) return reinterpret_cast<nGZSceneGraph::cISkinExtension *>(&gc.skins[i]);
    return nullptr;
}
BoundBox __cdecl StandPartBox(nGZSceneDBAnim::cIChoreoQueue *queue, int32_t bone, nGZSceneGraph::cISkinExtension *a,
                              nGZSceneGraph::cISkinExtension *b, nGZSceneGraph::cISkinExtension *c)
{
    Note("BodyPartBox", {Ptr(queue), uint32_t(bone), Ptr(a), Ptr(b), Ptr(c)});
    for (unsigned i = 0; i < kBones; ++i)
        if (bone == kBoneIds[i]) return gc.boxes[i];
    Note("unknown bone", uint32_t(bone));
    return {};
}
void __fastcall StandUpdate(void *node, void *) { Note("cObject::Update", Ptr(node)); }

struct Stands {
    Services services;
    shape::StandIn level{0x7e2cc0, &worldheights::NearestGroundLevel, &StandGroundLevel};
    shape::StandIn registry{0xaeb370, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry};
    shape::StandIn replaceBits{0x267400, &nTSSG::ReplaceLayerBitsInTree, &StandReplaceBits};
    shape::StandIn findSkin{0xae9f70, &nGZSceneGraph::FindSkinExtension, &StandFindSkin};
};
struct FrameStands : Stands {
    shape::StandIn partBox{0x28c780, &nTSSG::person::BodyPartBox, &StandPartBox};
    BaseStandIn update{0x261af0, kNode0, 89, &StandUpdate};
};

void DrawScene(Rng &rng)
{
    SceneWorld &w = gc;
    w.renderGroups.Reset<kRenderGroups>(100);
    w.blur.Reset<kBlur>(101);
    w.traversal.Reset<kTraversal>(102);
    w.visitor.Reset<kVisitor>(103);
    w.graph.Reset<kGraph>(104);
    w.rooms.Reset<kPartitions>(105);
    w.bone.Reset<kNode>(106);
    w.renderGroups.On(3, [](Fake &, const uint32_t *a) {
        sgfx::NoteText("bit of", reinterpret_cast<const char *>(uintptr_t(a[0])));
        return 9u;
    });
    for (unsigned i = 0; i < 5; ++i) {
        w.skins[i].Reset<kSkin>(110 + i);
        w.hasSkin[i] = Often(rng);
        w.skins[i].Returns(15, rng() % 4);
        w.skins[i].On(4, &GetPart);
        w.skins[i].On(5, &GetPart);
    }
    for (unsigned i = 0; i < 3; ++i) {
        w.shapes[i].Reset<kShape>(120 + i);
        w.bounds[i].Reset<kBound>(125 + i);
        w.shapes[i].On(52, &RenderInfo);
        w.bounds[i].On(39, &PartBox);
        w.partBoxes[i] = DrawBox(rng);
        w.transformCount[i] = rng() % 5;
        w.hasPartBounds[i] = Mostly(rng);
    }
    for (auto *&bound : w.partBounds)
        bound = Mostly(rng) ? reinterpret_cast<nGZCompGeom::cIBound *>(&w.bounds[rng() % 3]) : nullptr;
    for (BoundBox &box : w.boxes) box = DrawBox(rng);
    for (unsigned i = 0; i < 3; ++i) w.place[i] = DrawFloat(rng);
    const float half = Coin(rng) ? 0.5f : -0.5f; // a unit quaternion
    if (Coin(rng))
        w.place[3] = w.place[4] = half, w.place[5] = -half, w.place[6] = 0.5f;
    else
        w.place[3] = w.place[4] = w.place[5] = 0.0f, w.place[6] = 1.0f;
    w.bone.On(54, &NodePlace);
    w.bone.Returns(55, rng() % 4);
    gw.queue.own.On(52, [](Fake &, const uint32_t *a) {
        Note("the bone", a[0]);
        ++gc.bone.refs;
        return P(&gc.bone);
    });
    gw.queue.own.Returns(44, rng() % 3);

    // the lot
    w.level = int32_t(rng() % 6) - 1;
    w.hasGraph = Mostly(rng);
    for (uint16_t &room : w.room) room = uint16_t(rng() % 3);
    w.graph.On(3, &SceneNodes);
    w.rooms.On(80, &RoomAt);
    for (unsigned list = 0; list < kLists; ++list) {
        w.listed[list] = rng() % (1 + (list ? kPerScene : kScenes));
        for (unsigned i = 0; i < 3; ++i) {
            Fake &iterator = w.iterators[list][i];
            iterator.Reset<kNodeIterator>(130 + list * 3 + i);
            iterator.On(4, &IteratorIsEqual);
            iterator.On(5, &IteratorGet);
            iterator.On(6, &IteratorNext);
        }
    }
    for (unsigned i = 0; i < kScenes; ++i) {
        w.scenes[i].Reset<kNode>(150 + i);
        w.scenes[i].On(44, &MakeNodeIterator);
    }
    for (unsigned i = 0; i < kObjects; ++i) {
        w.nodes[i].Reset<kNode>(160 + i);
        w.nodes[i].On(0, &NodeQuery);
        w.nodes[i].value[2] = Often(rng);
        w.objects[i].Reset<kNode>(180 + 2 * i);
        w.objects[i].own.Returns(120, &w.owners[i]);
        // (counted through its virtual base or its own table: the same count, as in the game's objects)
        w.objects[i].object.vbt[1] = int32_t(P(&w.objects[i].object) - P(&w.objects[i].object.vbptr));
        w.owners[i] = {OwnerTable(), rng() % 6 == 0, rng() % 6 == 0, {float(rng() % 64), float(rng() % 64) + 0.5f,
                                                                      int32_t(rng() % 4)}};
    }
    gw.worldDb.Returns(39, &w.rooms);
    gw.worldDb.Returns(88, uint32_t(-int32_t(rng() % 3)));
    gw.worldDb.Returns(89, rng() % 5);
    gw.moreServices = &SceneServices;

    // the person
    gw.node.On(54, &NodePlace);
    gw.node.Returns(128, Byte(rng, Mostly(rng)));
    gw.node.Returns(131, Byte(rng, Mostly(rng)));
    if (rng() % 8 == 0) gw.node.Returns(34, 0u);
    gw.state.Returns(67, Mostly(rng) ? &w.blur : nullptr);
    gw.face.Returns(20, Byte(rng, Coin(rng)));
    gw.owner.Returns(13, Half(rng, rng() % 4 == 0));
    gw.owner.On(13, [](Fake &self, const uint32_t *a) { return a[0] == 0x38 ? self.ret[13] : 0x77u; });
    gw.simulator.On(15, [](Fake &, const uint32_t *a) { return a[0] == 0 ? 0x13u : a[0] == 5 ? 0x2bu : 0x999u; });
    gw.simulator.Returns(26, Byte(rng, rng() % 4 == 0));
    if (Coin(rng)) Person().mLastLevel = w.level;
}

// The parts to blur: none, each alone, several, the whole body; the sign bit makes them a negative number.
uint16_t DrawParts(Rng &rng)
{
    switch (rng() % 8) {
    case 0: return 0;
    case 1: return uint16_t(1u << rng() % 16);
    case 2: return uint16_t(0x80 | rng() % 0x80);
    default: return uint16_t(rng() % 0x80);
    }
}

} // namespace

// The box of a body part: its bounds in up to three skins, carried to where the bone is.
DIFF_TEST(SG_Person_BodyPartBox, 0x28c780)
{
    Stands stands;
    Check(ctx, "BodyPartBox", 5000, &DrawScene, [&](Rng &rng) {
        using Fn = BoundBox(__cdecl *)(nGZSceneDBAnim::cIChoreoQueue *, int32_t, nGZSceneGraph::cISkinExtension *,
                                       nGZSceneGraph::cISkinExtension *, nGZSceneGraph::cISkinExtension *);
        const Fn fn = gw.original ? gCtx->Original<Fn>(0x28c780) : &nTSSG::person::BodyPartBox;
        const auto skin = [&](unsigned i) {
            return Often(rng) ? reinterpret_cast<nGZSceneGraph::cISkinExtension *>(&gc.skins[i]) : nullptr;
        };
        auto *const queue = Mostly(rng) ? reinterpret_cast<nGZSceneDBAnim::cIChoreoQueue *>(&gw.queue.object) : nullptr;
        auto *const a = skin(0), *const b = skin(1), *const c = skin(2);
        const BoundBox box = fn(queue, kBoneIds[rng() % kBones], a, b, c);
        const float *const words = &box.min.x;
        for (unsigned i = 0; i < 6; ++i) Note("box", std::bit_cast<uint32_t>(words[i]));
    });
}

DIFF_TEST(SG_Person_AddCensorBoxes, 0x290380)
{
    FrameStands stands;
    const Body body{0x290380, &cPersonAdapters::AddCensorBoxes, kPrimary0, kNoSlot};
    Check(ctx, "AddCensorBoxes", 8000,
          [](Rng &rng) {
              DrawScene(rng);
              gw.data[nTSSG::person::kCensoredPartsData] = DrawParts(rng);
          },
          [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_Accept, 0x28fb80)
{
    Stands stands;
    const Body body{0x28fb80, &cPersonAdapters::Accept, kNode0, 30};
    Check(ctx, "Accept", 300, &DrawScene, [&](Rng &rng) {
        if (Often(rng)) gc.traversal.AddFace(0x9a2e59ac, gc.visitor);
        if (Coin(rng)) gc.traversal.AddFace(0x5a355ad5, gc.visitor);
        body(reinterpret_cast<nGZSceneGraph::cICompositionTreeTraversal *>(&gc.traversal));
    });
}

DIFF_TEST(SG_Person_AcceptReadOnly, 0x28fc50)
{
    Stands stands;
    const Body body{0x28fc50, &cPersonAdapters::AcceptReadOnly, kNode0, 50};
    Check(ctx, "AcceptReadOnly", 300, &DrawScene, [&](Rng &rng) {
        if (Coin(rng)) gc.traversal.AddFace(0x9a2e59ac, gc.visitor);
        if (Often(rng)) gc.traversal.AddFace(0x5a355ad5, gc.visitor);
        body(reinterpret_cast<nGZSceneGraph::cICompositionTreeTraversal *>(&gc.traversal));
    });
}

// The frame: seen in mirrors, drawn or not, the boxes, the level, the next age's picture.
DIFF_TEST(SG_Person_Update, 0x28d3e0)
{
    FrameStands stands;
    const Body body{0x28d3e0, &cPersonAdapters::Update, kNode0, 89};
    Check(ctx, "Update", 8000,
          [](Rng &rng) {
              DrawScene(rng);
              gw.data[nTSSG::person::kCensoredPartsData] = rng() % 4 ? 0 : DrawParts(rng);
              gw.data[nTSSG::person::kAppearanceData] = uint16_t(rng());
              gw.hasPerson = gw.hasCharacter = gw.hasStored = gw.hasQueue = true;
              if (rng() % 8 == 0) gw.node.Returns(120, Person().mNextAgePicturePending ? P(&gw.owner) : 0u);
          },
          [&](Rng &) { body(); });
}

// ---- the player's view ----
DIFF_TEST(SG_Person_SetSelected, 0x28f720)
{
    Stands stands;
    const Body body{0x28f720, &cPersonAdapters::SetSelected, kPerson0, 13};
    Check(ctx, "SetSelected", 200, &DrawScene, [&](Rng &rng) { body(Coin(rng)); });
}

DIFF_TEST(SG_Person_SetLevelView, 0x28e450)
{
    Stands stands;
    const Body body{0x28e450, &cPersonAdapters::SetLevelView, kPerson0, 14};
    Check(ctx, "SetLevelView", 200, &DrawScene, [&](Rng &rng) {
        const bool follow = Coin(rng), up = Coin(rng);
        body(follow, up, Coin(rng));
    });
}

DIFF_TEST(SG_Person_SetInsideObjectOnlyOnSelectedSimLevel, 0x28e410)
{
    Stands stands;
    const Body body{0x28e410, &cPersonAdapters::SetInsideObjectOnlyOnSelectedSimLevel, kPerson0, 15};
    Check(ctx, "SetInsideObjectOnlyOnSelectedSimLevel", 1000, &DrawScene, [&](Rng &rng) { body(Coin(rng)); });
}

DIFF_TEST(SG_Person_FollowGroundLevel, 0x290f20)
{
    Stands stands;
    const Body body{0x290f20, &cPersonAdapters::FollowGroundLevel, kPrimary0, kNoSlot};
    Check(ctx, "FollowGroundLevel", 3000, &DrawScene, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_ShowOnlyCurrentLevel, 0x28f5b0)
{
    Stands stands;
    const Body body{0x28f5b0, &cPersonAdapters::ShowOnlyCurrentLevel, kPrimary0, kNoSlot};
    Check(ctx, "ShowOnlyCurrentLevel", 500, &DrawScene, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_PostLevelViewed, 0x28f7b0)
{
    Stands stands;
    const Body body{0x28f7b0, &cPersonAdapters::PostLevelViewed, kPrimary0, kNoSlot};
    Check(ctx, "PostLevelViewed", 200, &DrawScene, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_ShowInsideObjects, 0x28f290)
{
    Stands stands;
    const Body body{0x28f290, &cPersonAdapters::ShowInsideObjects, kPrimary0, kNoSlot};
    Check(ctx, "ShowInsideObjects", 4000, &DrawScene, [&](Rng &rng) { body(Coin(rng)); });
}
