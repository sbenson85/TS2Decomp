// Differential tests for src/ui/SimHeadAccessories.h (lane 261225y): the glasses and hats of one skeleton hung on another, and
// the transforms copied by their nodes' names. The fixture: ui_thumbnail_factory_sim_head_fixture.h (here the original's
// route and the hook rows', which are our functions themselves).
//
// Stood in for on both sides (each verified by its own tests): FindNodeOfKindByName 0xae7820, NextSkinExtension 0xaea060,
// AddSkinExtension 0xae9da0, UndoAllSkins 0xaea5c0, LoadPersonPart 0xae97a0, FindNodeByName 0xae7490, GetNodeTag 0xae7900,
// and in CopyGripObjects's test CopyNodeTransforms 0x3aa130.
//
// Narrowing:
// - 0x3a98d0 CopyGripObjects: there is a state service (the original calls it unchecked: 0x3a9a52). Whether the source's node
//   has children is asked twice there; the count is not compared.
#include "ui_thumbnail_factory_sim_head_fixture.h"

#include "sg/SGUtilities.h"
#include "sg/cCompositionTreeIterators.h"
#include "sg/cObject.h"
#include "sg/cSkinExtension.h"
#include "ui/SimHeadAccessories.h"

namespace {

using namespace simheadtest;

FAKE_IFACE(kSystem, 24, {23, "FindModel", "sW1suas"});
FAKE_IFACE(kSource, 92, {91, "FindNamedNode", "s"});
FAKE_IFACE(kNode, 65, {29, "SetFlag", "ub"}, {38, "GetNextSibling", ""}, {42, "GetChildren", "a"}, {44, "MakeIterator44", "aua"},
           {45, "AddChild", "a"}, {52, "HasChildren", ""}, {53, "GetLocalTransform", "a"}, {63, "SetTransform", "F7"},
           {64, "UnidentifiedSlot64", ""});
FAKE_IFACE(kObject, 125, {124, "GetName", ""});
FAKE_IFACE(kIterator, 7, {4, "IsEqual", "a"}, {5, "Get", ""}, {6, "Next", ""});
FAKE_IFACE(kSkin, 3, {0, "QueryInterface", "ua"});

constexpr unsigned kChildren = 4, kSkins = 5;
constexpr uint32_t kTransformIid = 0xe51c10f5;

struct Hung {
    Fake state, source, sourceGrip, grip, model, child[kChildren], copy, skin[kSkins], iterator, begin, end, same;
    FacesFake object[kChildren];
    unsigned children, skins, at;
    const char *tag[kChildren];
    float transform[7];
};
Hung gS;
uint32_t gCopied, gMoved;

const char *const kNames[] = {"glasses", "a hat with a name longer than fifteen", "x", "", nullptr, "cap"};

void Build(uint32_t seed)
{
    BuildWorld(seed, false);
    gS.children = gW.Below(kChildren + 1);
    gS.skins = gW.Below(kSkins + 1);
    gS.at = 0;
    gS.state.Reset<kSystem>(200);
    gS.state.On(23, [](Fake &, const U *a) { return GiveIf(85, a[4], gS.copy); });
    gS.source.Reset<kSource>(201);
    gS.source.Returns(91, gW.Or(gS.sourceGrip, 8));
    Fake *const nodes[] = {&gS.sourceGrip, &gS.grip, &gS.model, &gS.copy, &gS.same};
    uint32_t id = 202;
    for (Fake *const node : nodes) node->Reset<kNode>(id++);
    gS.copy.Returns(64, gW.args());
    gS.sourceGrip.Returns(52, World::Byte(gW.Chance(90), gW.args()));
    gS.sourceGrip.On(42, [](Fake &, const U *a) {
        auto &range = At<nGZSceneGraph::cChildRange>(a[0]);
        auto *const first = gS.children != 0 ? To<nGZSceneGraph::cICompositionTreeNode>(&gS.child[0]) : nullptr;
        range = {first, first, nullptr};
        return a[0];
    });
    for (unsigned i = 0; i < kChildren; ++i) {
        gS.object[i].Reset<kObject>(300 + 10 * i);
        gS.object[i].face.Returns(124, gW.Of(kNames));
        gS.tag[i] = gW.Of(kNames);
        Fake &child = gS.child[i];
        child.Reset<kNode>(210 + i);
        child.value[0] = i;
        child.value[1] = gW.Chance(80);
        child.On(0, [](Fake &self, const U *a) {
            if (self.value[1] == 0) return World::Byte(false, self.value[0]);
            if (a[0] == nTSSG::cIObject::kIid) Give(a[1], gS.object[self.value[0]]);
            else if (a[0] == kTransformIid) Give(a[1], self);
            else return Note("unexpected face", a[0]), 0u;
            return World::Byte(true, self.value[0]);
        });
        child.Returns(38, i + 1 < gS.children ? drawfx::P(&gS.child[i + 1]) : 0u);
        child.On(53, [](Fake &self, const U *a) {
            for (unsigned word = 0; word < 7; ++word) At<float>(a[0] + 4 * word) = gS.transform[word] + float(self.value[0]);
            return a[0];
        });
    }
    for (float &v : gS.transform) v = gW.Float(-5.0f, 5.0f);
    for (unsigned i = 0; i < kSkins; ++i) gS.skin[i].Reset<kSkin>(220 + i);

    gS.iterator.Reset<kIterator>(230);
    gS.begin.Reset<kIterator>(231);
    gS.end.Reset<kIterator>(232);
    gS.iterator.On(4, [](Fake &, const U *) { return World::Byte(gS.at >= gS.children, gS.at); });
    gS.iterator.On(5, [](Fake &, const U *) { return gS.at < gS.children ? drawfx::P(&gS.child[gS.at]) : 0u; });
    gS.iterator.On(6, [](Fake &, const U *) { return ++gS.at, 0u; });
    gS.model.On(44, [](Fake &, const U *a) {
        ++gS.iterator.refs, ++gS.begin.refs, ++gS.end.refs;
        const uint32_t range[3] = {drawfx::P(&gS.iterator), drawfx::P(&gS.begin), drawfx::P(&gS.end)};
        std::memcpy(&At<uint32_t>(a[0]), range, sizeof(range));
        return a[0];
    });
}

// ---- stand-ins ----

U __cdecl StandFindKind(const char *name, void *node, int32_t skipFlag, uint32_t iid, void **out)
{
    Note("FindNodeOfKindByName", {Hash(name), Ptr(node), uint32_t(skipFlag), iid});
    return GiveIf(92, drawfx::P(out), gS.grip);
}
void *__cdecl StandFindNode(const char *name, void *node, int32_t skipFlag)
{
    Note("FindNodeByName", {Hash(name), Ptr(node), uint32_t(skipFlag)});
    return gW.script() % 100 < 80 ? &gS.same : nullptr;
}
const char *__cdecl StandTag(void *node)
{
    Note("GetNodeTag", Ptr(node));
    return gS.tag[static_cast<Fake *>(node)->value[0]];
}
void *__cdecl StandNextSkin(void *node, void *previous)
{
    Note("NextSkinExtension", {Ptr(node), Ptr(previous)});
    const uint32_t next = previous == nullptr ? 0 : uint32_t(static_cast<Fake *>(previous) - gS.skin) + 1;
    return next < gS.skins ? &gS.skin[next] : nullptr;
}
void *__cdecl StandAddSkin(void *node, const char *name, uint32_t word, int32_t filter)
{
    Note("AddSkinExtension", {Ptr(node), Hash(name), word, uint32_t(filter)});
    return nullptr;
}
void __cdecl StandUndo(void *node) { Note("UndoAllSkins", Ptr(node)); }
U __cdecl StandPersonPart(void *node, nGZSceneGraph::SkinVector *sources, int32_t filter)
{
    Note("LoadPersonPart", {Ptr(node), uint32_t(filter), uint32_t(sources->size())});
    for (const void *const skin : *sources) Note("skin", Ptr(skin));
    return gW.Truth(50);
}
void __cdecl StandTransforms(void *source, void *copy)
{
    Note("CopyNodeTransforms", {Ptr(source), Ptr(copy)});
    ++gCopied;
}

struct Stands : HeapStands {
    shape::StandIn kind{0xae7820, &nGZSceneGraph::FindNodeOfKindByName, &StandFindKind};
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    shape::StandIn tag{0xae7900, &nGZSceneGraph::GetNodeTag, &StandTag};
    shape::StandIn nextSkin{0xaea060, &nGZSceneGraph::NextSkinExtension, &StandNextSkin};
    shape::StandIn addSkin{0xae9da0, &nGZSceneGraph::AddSkinExtension, &StandAddSkin};
    shape::StandIn undo{0xaea5c0, &nGZSceneGraph::UndoAllSkins, &StandUndo};
    shape::StandIn personPart{0xae97a0, &nGZSceneGraph::LoadPersonPart, &StandPersonPart};
};

template <class Call> void Compare(difftest::Context &ctx, const char *name, uint32_t seeds, Call call)
{
    CompareSides(ctx, name, seeds, {kHooked}, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        auto result = drawfx::Side(
            [&] {
                Build(seed);
                SetCells(cells);
                cells.Set(kStateServiceCell, &gS.state);
            },
            [&] {
                call(route);
                NoteRefs();
            });
        std::erase_if(static_cast<std::vector<drawfx::Call> &>(result.first),
                      [](const drawfx::Call &c) { return c.iface == &kNode && c.slot == 52; });
        return result;
    });
}

} // namespace

DIFF_TEST(SimHeadAccessories_CopyGripObjects, 0x3a98d0)
{
    gCopied = 0;
    Stands stands;
    shape::StandIn transforms(0x3aa130, &CopyNodeTransforms, &StandTransforms);
    Compare(ctx, "CopyGripObjects", 2000, [&](Route route) {
        Member<void(__cdecl *)(const char *, void *, void *)>(ctx, route, 0x3a98d0)(gW.Chance(50) ? "hat_grip" : "glasses_grip",
                                                                                  &gS.source, &gS.model);
    });
    fuzz::RequireOccurred(ctx, "an object copied", gCopied, 1000);
}

DIFF_TEST(SimHeadAccessories_CopyNodeTransforms, 0x3aa130)
{
    gMoved = 0;
    Stands stands;
    Compare(ctx, "CopyNodeTransforms", 1000, [&](Route route) {
        Member<void(__cdecl *)(void *, void *)>(ctx, route, 0x3aa130)(&gS.model, &gS.copy);
        for (const drawfx::Call &call : drawfx::gLog) gMoved += call.iface == &kNode && call.slot == 63;
    });
    fuzz::RequireOccurred(ctx, "a transform copied", gMoved, 500);
}
