// Differential tests of the effect keys (lane 261125t, src/sg/EffectKeys.h): the effect manager getter
// nTSSG::EffectManagerOf (0xb3c1d0) and the effect key handler nTSSG::HandleEffectKey (0xb3c350).
//
//   SG_EffectKeys_ManagerOf    EffectManagerOf on a drawn node: its FindExtension answers the node's effects extension
//                              (counted), nothing, or writes it and says no; else the COM director's GetClassObject
//                              hands out a new one (or writes it and says no); its tag asked answers text or null. Every
//                              call the getter makes (the iids, the class, what AddExtension is given), the return and the
//                              counts are noted.
//   SG_EffectKeys_Handle       HandleEffectKey on a drawn key and request: the key's effectName, boneName and op
//                              properties each one of a list (the "l_" / "r_" prefixes in either case and too short to
//                              swap, empty, every op in mixed case and its near misses: a letter short or long, empty) or
//                              not written; the request mirrored (slot 46: 1, 0 or 0x100, a bool read by its low byte);
//                              the owner answering the composition tree node, nothing, or writing it and saying no; the
//                              node's effects extension found or made as above. The manager getter runs as each side's own
//                              (the image's 0xb3c1d0 on the game side, ours on ours): its own test is the one above.
//
// The fakes, each as its real producer or consumer:
//   the key: cIEventKey (src/sg/cEventKey.h) GetProperty (14) as cEventKey's: the property's text written into the out
//     string through its FromChar (slot 4), or nothing when the key has none.
//   the request: cIChoreoRequest (src/sg/cIChoreoRequest.h) Node (28): the request's choreography queue, a cIChoreoQueue
//     face (cChoreoQueue's) whose vbptr leads to its cIExtension (an sgfx::MakeExtension fake, GetOwner 18: the owner);
//     IsMirrored (46) drawn.
//   the owner: the queue's owner (cIObjectGraphNode); its QueryInterface (cObjectGraphNode's) answers the composition
//     tree node (cICompositionTreeNode 0x4512dd13) counted, or not.
//   the node: cICompositionTreeNode (sgfx::kNode, cObjectGraphNodeImpl's slots): FindExtension (24; the extension
//     counted on success, as the Impl's), AddExtension (22; the Impl's takes a reference), GetTag (26, null when empty).
//   the effects extensions (nGZSceneGraph::cTSEffectsExtension, ts/cTSEffectsExtension.h): the cITSEffectsExtension
//     face (its own table 0xeb8d74: slot 0 the start, ret 0; slot 1 Dispatch, ret 0x18) whose vbptr's word 1 leads to its
//     cIExtension (counted). The found one is 2091, the made one 2094.
//   the director: GZCOM (0x1ae18d) stood in on both sides; its cIGZCOM GetClassObject (3) as
//     cGZCOM's: the out written on success.
//
// Narrowings (demands the game's callers meet, also in docs/subsystems/animation.md, A10): the node handed to the
// getter is never null; the director always makes the effects extension (cTSEffectsExtension is registered: its class
// 0xabb263da is in the COM director's list), so a null extension after GetClassObject is not drawn (the image calls its
// slot 0 unchecked); the request's node and the queue's owner are never null (both read unchecked). Drawn beyond what
// the game does: a FindExtension, GetClassObject or owner QueryInterface that writes its out yet says no (what is used
// and released then shows).
//
// RVAs these tests reach (status entries cite them): 0xb3c1d0 0xb3c350, the image's SwapSidePrefix 0xae68a0 and
// GetNodeTag 0xae7900 on the game side.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/StaticGetters.h"
#include "sg/EffectKeys.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

template <unsigned N> using Slots = std::array<Slot, N>;
template <unsigned N> constexpr Slots<N> Unsettled()
{
    auto r = Slots<N>{};
    for (unsigned i = 0; i < N; ++i) r[i] = {0, Ret::Int, false, "", ""};
    r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    r[1] = {0, Ret::Int, true, "AddRef", ""};
    r[2] = {0, Ret::Int, true, "Release", ""};
    return r;
}

// ---- the interfaces (arities from the implementing bodies' ret N) ----
constexpr Slots<15> KeySlots()
{
    auto r = Unsettled<15>();
    r[14] = {2, Ret::Int, true, "GetProperty", "sa"}; // cEventKey's (name, out string)
    return r;
}
constexpr auto kKeySlots = KeySlots();
inline constexpr drawfx::Iface kKey{"EventKey", 15, kKeySlots.data(), false, drawfx::kTestTable};

constexpr Slots<47> RequestSlots()
{
    auto r = Unsettled<47>();
    r[28] = {0, Ret::Int, true, "Node", ""};
    r[46] = {0, Ret::Int, true, "IsMirrored", ""};
    return r;
}
constexpr auto kRequestSlots = RequestSlots();
inline constexpr drawfx::Iface kRequest{"ChoreoRequest", 47, kRequestSlots.data(), false, drawfx::kTestTable};

constexpr Slots<3> PlainSlots() { return Unsettled<3>(); }
constexpr auto kPlainSlots = PlainSlots();
inline constexpr drawfx::Iface kOwner{"OwnerNode", 3, kPlainSlots.data(), false, drawfx::kTestTable};

// cITSEffectsExtension's own table (0xeb8d74): slot 0 0xcc5e80 (ret 0), slot 1 0xcc5ef0 (ret 0x18).
inline constexpr Slot kEffectsSlots[] = {
    {0, Ret::Int, true, "Start", ""},
    {6, Ret::Int, true, "Dispatch", "uaauuu"},
};
inline constexpr drawfx::Iface kEffects{"EffectsExtension", 2, kEffectsSlots, false, drawfx::kTestTable};

constexpr Slots<4> FrameworkSlots()
{
    auto r = Unsettled<4>();
    r[3] = {3, Ret::Int, true, "GetClassObject", "uua"};
    return r;
}
constexpr auto kFrameworkSlots = FrameworkSlots();
inline constexpr drawfx::Iface kFramework{"Framework", 4, kFrameworkSlots.data(), false, drawfx::kTestTable};

// A face over a virtual base: its own vtable word, a vbptr whose word 1 leads to the base.
struct VbFace {
    void *vt;
    const int32_t *vbptr;
    int32_t vbtable[2];
};
void Link(VbFace &face, Fake &base, uint32_t tag)
{
    face.vbptr = face.vbtable;
    face.vbtable[0] = -4;
    face.vbtable[1] = int32_t(P(&base) - P(&face.vbptr));
    drawfx::AddRange(&face, sizeof(face), 0x7d000000 | (tag << 8));
}

struct Effects {
    VbFace face;   // tag
    Fake faceFake; // its slots
    Fake base;     // its cIExtension (counted)
};

struct World {
    Fake key;        // 2080: value[0..2] each property's pick (kNone: not written)
    Fake request;    // 2081
    VbFace queue;    // tag 2082
    Fake ext;        // 2083: the queue's cIExtension (counted; GetOwner the owner)
    Fake owner;      // 2084: value[0] its answer mode
    Fake node;       // 2085: value[0] FindExtension's mode, [1] whether GetTag answers text
    Fake framework;  // 2086: value[0] GetClassObject's mode
    Effects effects[2]; // 2090-2092 (found), 2093-2095 (made)
};
World w;

constexpr uint32_t kEffectsIid = 0x0bb263d5, kTreeNodeIid = 0x4512dd13;
constexpr uint32_t kEffectName = 0xdb41f4, kBoneName = 0xdb4200, kOp = 0xdb420c; // the property names the image asks

void *__cdecl StandFramework() { return &w.framework; }

// FindExtension (iid, out, start): 0 nothing, 1 the found extension (counted), 2 it written yet false.
uint32_t NodeFind(Fake &self, const uint32_t *a)
{
    drawfx::Note("find extension", {a[0], drawfx::Ptr(a[2])});
    void **const out = reinterpret_cast<void **>(uintptr_t(a[1]));
    if (self.value[0] == 0) return 0;
    ++w.effects[0].base.refs;
    *out = &w.effects[0].face;
    return self.value[0] == 1 ? 1 : 0x100; // a bool read by its low byte
}
// AddExtension: the Impl's takes a reference on the extension it is given.
uint32_t NodeAdd(Fake &, const uint32_t *a)
{
    drawfx::Note("add extension", drawfx::Ptr(a[0]));
    for (Effects &e : w.effects)
        if (a[0] == P(&e.base)) ++e.base.refs;
    return 0;
}
uint32_t NodeTag(Fake &self, const uint32_t *)
{
    drawfx::Note("tag asked", self.value[1]);
    static const char kTag[] = "body";
    return self.value[1] ? P(kTag) : 0;
}
// GetClassObject (class, iid, out): the made extension (counted), answered true (0) or false (1).
uint32_t FrameworkClass(Fake &self, const uint32_t *a)
{
    drawfx::Note("class object", {a[0], a[1]});
    ++w.effects[1].base.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &w.effects[1].face;
    return self.value[0] == 0;
}
uint32_t EffectsStart(Fake &self, const uint32_t *)
{
    drawfx::Note("start", self.id);
    return 1;
}
uint32_t EffectsDispatch(Fake &self, const uint32_t *a)
{
    drawfx::Note("dispatch", {self.id, a[0], a[3], a[4], a[5]});
    sgfx::NoteText("effect", reinterpret_cast<const char *>(uintptr_t(a[1])));
    sgfx::NoteText("bone", reinterpret_cast<const char *>(uintptr_t(a[2])));
    return 1;
}
// The owner's QueryInterface: 0 nothing, 1 the node (counted), 2 the node written yet false.
uint32_t OwnerQuery(Fake &self, const uint32_t *a)
{
    drawfx::Note("owner asked", a[0]);
    if (a[0] != kTreeNodeIid || self.value[0] == 0) return 0;
    ++w.node.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &w.node;
    return self.value[0] == 1 ? 1 : 0x100;
}

// The property texts: effect and bone names around the side prefixes' boundaries, the ops and their near misses.
constexpr uint32_t kNone = 0xffffffffu;
const char *const kEffectNames[] = {"l_spark", "r_glow", "L_dust", "R_", "l_", "l", "", "fx_l_smoke", "r", "_r_x"};
const char *const kBoneNames[] = {"l_hand", "R_foot", "head", "", "r_", "x", "l_l_"};
const char *const kOps[] = {"softStart", "hardStart", "softStop", "hardStop", "SOFTSTART", "HardStop",
                            "softStar",  "hardStopx", "",         "start",    "softstop",  "HARDSTART"};

uint32_t KeyProperty(Fake &self, const uint32_t *a)
{
    const char *const asked = reinterpret_cast<const char *>(uintptr_t(a[0]));
    const char *text = nullptr;
    if (std::strcmp(asked, GameAddress<const char>(kEffectName)) == 0) {
        if (self.value[0] != kNone) text = kEffectNames[self.value[0]];
    } else if (std::strcmp(asked, GameAddress<const char>(kBoneName)) == 0) {
        if (self.value[1] != kNone) text = kBoneNames[self.value[1]];
    } else if (std::strcmp(asked, GameAddress<const char>(kOp)) == 0) {
        if (self.value[2] != kNone) text = kOps[self.value[2]];
    } else {
        sgfx::NoteText("other property", asked);
    }
    if (!text) return 0; // the key has no such property: the out is left as it is
    void *const out = reinterpret_cast<void *>(uintptr_t(a[1]));
    using FromCharFn = uint32_t(__thiscall *)(void *, const char *);
    reinterpret_cast<FromCharFn>((*static_cast<void ***>(out))[4])(out, text);
    return 1;
}

void MakeEffects(Effects &e, uint32_t id)
{
    e.base.Reset<sgfx::kUnknown>(id + 2);
    e.faceFake.Reset<kEffects>(id + 1);
    Link(e.face, e.base, id);
    e.faceFake.Embed(&e.face);
    // (drawfx counts slots 1 / 2 as AddRef / Release unless they have a handler: this face's slot 1 is Dispatch.)
    e.faceFake.On(0, &EffectsStart);
    e.faceFake.On(1, &EffectsDispatch);
}

void BuildWorld(uint32_t, drawfx::Cells &)
{
    w.key.Reset<kKey>(2080);
    w.key.On(14, &KeyProperty);
    w.request.Reset<kRequest>(2081);
    w.request.Returns(28, &w.queue);
    sgfx::MakeExtension(w.ext, 2083);
    w.queue.vt = nullptr;
    Link(w.queue, w.ext, 2082);
    w.owner.Reset<kOwner>(2084);
    w.owner.On(0, &OwnerQuery);
    w.ext.value[sgfx::kExtOwnerWord] = P(&w.owner);
    w.node.Reset<sgfx::kNode>(2085);
    w.node.On(22, &NodeAdd);
    w.node.On(24, &NodeFind);
    w.node.On(26, &NodeTag);
    w.framework.Reset<kFramework>(2086);
    w.framework.On(3, &FrameworkClass);
    MakeEffects(w.effects[0], 2090);
    MakeEffects(w.effects[1], 2093);
}

// Draws the node's answers (the getter's world).
void DrawNode(std::mt19937 &rng)
{
    w.node.value[0] = rng() % 5 < 2 ? 0 : rng() % 4 ? 1 : 2;
    w.node.value[1] = rng() % 2;
    w.framework.value[0] = rng() % 4 == 0;
    drawfx::Note("node world", {w.node.value[0], w.node.value[1], w.framework.value[0]});
}

void NoteCounts()
{
    drawfx::Note("counts", {uint32_t(w.effects[0].base.refs), uint32_t(w.effects[1].base.refs), uint32_t(w.node.refs),
                            uint32_t(w.ext.refs), uint32_t(w.owner.refs), uint32_t(w.request.refs),
                            uint32_t(w.key.refs)});
}

struct Stands {
    shape::StandIn framework{0x1ae18d, &::GZCOM, &StandFramework};
};

} // namespace

// EffectManagerOf on drawn nodes (the header's list).
DIFF_TEST(SG_EffectKeys_ManagerOf, 0xb3c1d0)
{
    const Stands stands;
    using Fn = nGZSceneGraph::cITSEffectsExtension *(__cdecl *)(nGZSceneGraph::cICompositionTreeNode *);
    sgfx::CheckSides(ctx, "effect manager of", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const Fn fn = original ? ctx.Original<Fn>(0xb3c1d0) : &nTSSG::EffectManagerOf;
        for (int i = 0; i < 8; ++i) {
            DrawNode(rng);
            auto *const got = fn(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&w.node));
            drawfx::Note("manager", drawfx::Ptr(got));
            NoteCounts();
        }
    });
}

// HandleEffectKey on drawn keys and requests (the header's list).
DIFF_TEST(SG_EffectKeys_Handle, 0xb3c350)
{
    const Stands stands;
    using Fn = void(__cdecl *)(nGZSceneDBAnim::cIEventKey *, nGZSceneDBAnim::cIChoreoRequest *, int32_t);
    static const uint32_t kMirror[] = {0, 1, 0, 1, 0x100};
    static const int32_t kNows[] = {0, 1, -1, 12345};
    sgfx::CheckSides(ctx, "handle effect key", 128, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const Fn fn = original ? ctx.Original<Fn>(0xb3c350) : &nTSSG::HandleEffectKey;
        for (int i = 0; i < 8; ++i) {
            char step[32];
            std::snprintf(step, sizeof(step), "call %d", i);
            sgfx::MarkStep(ctx, step);
            w.key.value[0] = rng() % 8 ? rng() % std::size(kEffectNames) : kNone;
            w.key.value[1] = rng() % 8 ? rng() % std::size(kBoneNames) : kNone;
            w.key.value[2] = rng() % 8 ? rng() % std::size(kOps) : kNone;
            w.request.Returns(46, kMirror[rng() % std::size(kMirror)]);
            w.owner.value[0] = rng() % 6 == 0 ? 0 : rng() % 6 == 0 ? 2 : 1;
            DrawNode(rng);
            const int32_t now = kNows[rng() % std::size(kNows)];
            drawfx::Note("key", {w.key.value[0], w.key.value[1], w.key.value[2], w.request.ret[46], w.owner.value[0],
                                 uint32_t(now)});
            fn(reinterpret_cast<nGZSceneDBAnim::cIEventKey *>(&w.key),
               reinterpret_cast<nGZSceneDBAnim::cIChoreoRequest *>(&w.request), now);
            NoteCounts();
        }
    });
}
