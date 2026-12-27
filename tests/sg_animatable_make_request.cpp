// Differential tests for nTSSG::cAnimatable's request maker and request clearing (lane 261126ag; src/sg/
// AnimatableMakeRequest.cpp, src/sg/cAnimatableFaces.cpp): cIAnimatable slot 0 MakeRequest (0x26bfc0) and primary slot 37
// ClearRequests (0x271c00). Hook shape: the original runs on the same fakes as ours.
//
// The object is a wide fake (tests/sg_tssg_wide.h): its primary vtable (slots 21 EventFraction, 22 BlendMode, 24
// MakeBlend: logging fakes here) and its virtual-base table (word 2 the cIObject face, word 3 the cIAnimatable face, the
// request list). MakeRequest's `this` is the object + 0x1bc, as the vtordisp thunks hand it. Everything else is a wide
// fake: the queue (its slot 52 IK target nodes, its extension face whose owner answers the tagged node), the node, the
// animation (its face's references through word 1; its part), the state service (cell 0x10cc458: the animation by name,
// the clock, the missing-animation switch), the common system (cell 0x10faf64) and its effects manager and headline, the
// framework and the track parameters, the blend, the sim, the owner (slot 234: a private vtable), the app singleton (cell
// 0x10cc288) and its object list, the IK target object (a multi-tile one through its host chain), the IK model and the
// made request. The list's slot 1 (QueueEvent, 30 words) and the object's slot 24 (MakeBlend, 12 words) are beyond the
// wide fakes' 7 arguments: hand-made fakes logging each word by kind. Stood in on both sides (ours): 0x1ae18d (the
// framework getter), 0xae7900 (GetNodeTag), 0xae3fb0 (CanFindIKTargets), 0xae1f50 (AttachAnimation), all logging.
//
// Compared after each run: the event log (calls with their arguments, the references counted on every fake), the
// result, the frees, the out words (the flag, the blend mode, the target id), the fakes and the cells.
//
// Narrowings (written down, docs/lane/test.md): the throws (int16 0x7e zero speed, 0x17 no object, 0x62 no target, 0x63
// no model, 0x64 / 0x65 IK targets missing) are not run, the harness cannot catch them; the cases clear `strict`'s low byte
// whenever a throw would follow (a zero speed, an IK animation without a target id, its object or its model), and
// CanFindIKTargets answers true. So the value CanFindIKTargets finds in its `otherMissing` byte on entry (the image's
// top byte of `strict`, an ORIGINAL-BUG ours reproduces as nonzero or not) is only read on a throw path and not logged.
// The animation's eight answers the event carries are compared in their low byte: the image pushes words whose high
// bytes are whatever its stack held (QueueAnimEvent reads bytes). CanFindIKTargets' `alt` is compared as its low byte
// nonzero or not: the image pushes the whole `side` word, ours the bool. Texts are at most 15 characters (the image's
// string code never allocates). The animation name is never null (the image takes its length first).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimatableFaces.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <utility>

namespace {

using namespace svcfx;
using nTSSG::animatable_faces::cAnimatableAdapters;
using sgwide::W;

constexpr uint32_t kStateCell = 0x10cc458, kCommonCell = 0x10faf64;
constexpr uint32_t kCells[] = {kAppCell, kStateCell, kCommonCell};
constexpr char kCellKinds[] = "ppp";
constexpr uint32_t kFace = 0x1bc; // MakeRequest's `this`: the cIAnimatable face

enum : uint32_t { evStand = 0x81, evQueue = 0x82, evBlend = 0x83, evOwner = 0x84, evOut = 0x85 };

uint32_t Al(uint32_t v) { return 0xabcd0000u | (v & 0xff); }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
float Float(uint32_t v)
{
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }
uint32_t Bool(std::mt19937 &gen, unsigned oneIn)
{
    const uint32_t v = gen() % oneIn == 0;
    return Pick(gen, {0xabcd0000u, 0x100u, 0u, 0xffffff00u}) | v;
}

enum : unsigned {
    wThis = 0,
    wObj,
    wList,
    wQueue,
    wQueueExt,
    wQueueOwner,
    wNode,
    wHit0,
    wHit1,
    wAnim,
    wAnimUnk,
    wPart,
    wState,
    wStateClock,
    wClock,
    wCommon,
    wEffects,
    wHeadline,
    wFramework,
    wParams,
    wParamsUnk,
    wBlend,
    wBlendUnk,
    wSim,
    wOwner,
    wApp,
    wObjects,
    wTarget,
    wMulti,
    wHost,
    wModelObj,
    wIK,
    wIKUnk,
    wMade,
    wMadeUnk,
    wTypeOut,
    wTransform,
    wEnd,
};
static_assert(wEnd <= sgwide::kWide);

const char *const kNames[] = {"walk", "", "a-sit-loop", "o-generic-pose", "Run2", "x"}; // short: in place
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);
const char *const kTags[] = {nullptr, "", "head", "Bone_Spine1"};

struct Draw {
    uint32_t kind, resource, found, unused7, offset, mode, channel, fade, side, blendFlag, speed, outFlag, facing;
    uint32_t unusedTag, eventId, flag19, flag20, flag21, blendModeOut, typeOut, reportMissing, strict;
    uint32_t sim, owner, target, targetId, name;
    uint32_t node, nodeOk, transform, nodeTarget, tag;
    uint32_t value52, value50[3], ik[3], value53, part, partWord, has23;
    uint32_t tick, report, hits, headline, headlineOk;
    uint32_t fraction, blendMode, params, blendGive, request;
    uint32_t sim5, sim9, sim14;
    uint32_t object, multi, model, made;
};
Draw gD;

void Text(uint32_t p)
{
    for (const char *c = reinterpret_cast<const char *>(uintptr_t(p)); c && *c; ++c) Ev(uint8_t(*c));
    Ev(0x7e57);
}
// A counted answer through an out word: the reference is the face's (`counted`).
void Give(uint32_t *args, unsigned index, unsigned fake, unsigned counted)
{
    sgwide::Out(args, index, P(&W(fake)));
    ++W(counted).refs;
}

// ---- customs ----
uint32_t AnimByName(sgwide::Wide *, uint32_t *args) // (name, &animation, 0)
{
    if (gD.found) Give(args, 1, wAnim, wAnimUnk);
    return 0;
}
uint32_t TaggedNode(sgwide::Wide *, uint32_t *args) // (iid, &node)
{
    // As a QueryInterface: the node written exactly when it answers true.
    const bool ok = gD.node && gD.nodeOk;
    if (ok) Give(args, 1, wNode, wNode);
    return Al(ok);
}
uint32_t NodeTransform(sgwide::Wide *, uint32_t *args) // (&scratch)
{
    // Real GetLocalTransform (cObjectTemplates.cpp:309) always writes *out and returns out.
    return args[0];
}
uint32_t IKValue(sgwide::Wide *, uint32_t *args) { return args[0] < 3 ? gD.ik[args[0]] : 0x77u; }
uint32_t Value50(sgwide::Wide *, uint32_t *args) { return args[0] >= 7 && args[0] <= 9 ? gD.value50[args[0] - 7] : 0x77u; }
uint32_t IKTarget(sgwide::Wide *, uint32_t *args) // (id)
{
    if (args[0] == 0xd08f50dbu) return gD.hits & 1 ? P(&W(wHit0)) : 0u;
    if (args[0] == 0xe6e97a71u) return gD.hits & 2 ? P(&W(wHit1)) : 0u;
    return 0;
}
uint32_t Headline(sgwide::Wide *, uint32_t *args) // (name, &headline)
{
    // A lookup: the headline written exactly when it answers true.
    const bool ok = gD.headline && gD.headlineOk;
    if (ok) Give(args, 1, wHeadline, wHeadline);
    return Al(ok);
}
uint32_t TrackParams(sgwide::Wide *, uint32_t *args) // (class, iid, &params)
{
    if (gD.params) Give(args, 2, wParams, wParamsUnk);
    return Al(gD.params);
}
uint32_t TargetObject(sgwide::Wide *, uint32_t *) { return gD.object ? P(&W(wTarget)) : 0u; }
uint32_t MultiTile(sgwide::Wide *, uint32_t *args) // (iid, &host chain)
{
    Give(args, 1, wMulti, wMulti);
    return Al(1);
}
uint32_t Model(sgwide::Wide *, uint32_t *args) // (iid, iid, &model)
{
    if (gD.model) Give(args, 2, wIK, wIKUnk);
    return Al(gD.model);
}

// ---- the many-word slots ----
template <size_t> using Word = uint32_t;
template <uint32_t (*Body)(sgwide::Wide *, uint32_t *), class Seq> struct ManyGen;
template <uint32_t (*Body)(sgwide::Wide *, uint32_t *), size_t... I> struct ManyGen<Body, std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(sgwide::Wide *self, void *, Word<I>... a)
    {
        uint32_t args[] = {a...};
        return Body(self, args);
    }
};

// The list's slot 1, QueueEvent: (animation, tag, sim, owner, start, 0, found, forward, side, type, flag, flag19..21, 1,
// eight answers, word, 0, 0, -1, x, y, z).
uint32_t QueueBody(sgwide::Wide *self, uint32_t *args)
{
    Ev(evQueue), Ev(self->id);
    Text(args[0]), Text(args[1]);
    DumpWords(gEv, args + 2, 7 * 4, "ppdd ddd");
    Text(args[9]);
    DumpWords(gEv, args + 10, 20 * 4, "ddddd bbbbbbbb dddd ddd");
    return 0;
}
// The object's slot 24, MakeBlend: (time base, offset, mode, animation, blend, weight, fade, blend flag, speed, flag19,
// flag20, &blend).
uint32_t BlendBody(sgwide::Wide *self, uint32_t *args)
{
    Ev(evBlend), Ev(self->id);
    DumpWords(gEv, args, 12 * 4, "dddp dddd ddd p");
    if (gD.blendGive) Give(args, 11, wBlend, wBlendUnk);
    return gD.request;
}

// The owner's slot 234 (beyond the wide fakes' 192), logged like a wide fake's slot.
void *gOwnerTable[235];
uint32_t __fastcall OwnerTold(sgwide::Wide *self, void *, uint32_t word)
{
    Ev(evOwner), Ev(self->id), Ev(word);
    return 0;
}

// ---- stand-ins (both sides) ----
void *__cdecl StandFramework()
{
    Ev(evStand), Ev(0x1ae18d);
    return &W(wFramework);
}
const char *__cdecl StandNodeTag(void *node)
{
    Ev(evStand), Ev(0xae7900), Ev(Norm(P(node)));
    return kTags[gD.tag];
}
uint32_t __cdecl StandCanFind(void *subject, void *other, void *chains, uint32_t alt, void *otherMissing)
{
    Ev(evStand), Ev(0xae3fb0), Ev(Norm(P(subject))), Ev(Norm(P(other))), Ev(Norm(P(chains)));
    Ev((alt & 0xff) != 0);
    Ev(Norm(P(otherMissing)));
    return Al(1); // a false answer throws (not run)
}
template <class Seq> struct Stand;
template <size_t... I> struct Stand<std::index_sequence<I...>> {
    // 0xae1f50: (out, queue, ik, 0, animation, time base, start, blend, weight, mode, channel, fade, blend, side, blend
    // flag, speed, facing, transform, node target, params, 0, 1)
    static void __cdecl Attach(Word<I>... a)
    {
        const uint32_t args[] = {a...};
        Ev(evStand), Ev(0xae1f50);
        DumpWords(gEv, args, sizeof(args), "ppp-pddd dddd pddd dpdp -d");
        if (gD.made) {
            *reinterpret_cast<uint32_t *>(uintptr_t(args[0])) = P(&W(wMade));
            ++W(wMadeUnk).refs;
        }
    }
};
using Stand22 = Stand<std::make_index_sequence<22>>;

struct Fixture {
    Globals globals;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn nodeTag{0xae7900, &nGZSceneGraph::GetNodeTag, &StandNodeTag};
    shape::StandIn canFind{0xae3fb0, &nGZSceneGraph::CanFindIKTargets, &StandCanFind};
    shape::StandIn attach{0xae1f50, &nGZSceneGraph::AttachAnimation, &Stand22::Attach};
    Fixture()
    {
        for (uint32_t cell : kCells) globals.SetWord(cell, 0);
    }
};

void Wire()
{
    sgwide::Wide &self = W(wThis);
    self.Base(2, &W(wObj));
    self.Base(3, &W(wList));
    self.SetFloat(21, "pdd", Float(gD.fraction));
    self.Set(22, "dp", gD.blendMode);
    self.table[24] = reinterpret_cast<void *>(&ManyGen<&BlendBody, std::make_index_sequence<12>>::Fn);
    W(wList).table[1] = reinterpret_cast<void *>(&ManyGen<&QueueBody, std::make_index_sequence<30>>::Fn);

    W(wQueue).Base(1, &W(wQueueExt));
    W(wQueue).Set(52, "d", 0u, &IKTarget);
    W(wQueueExt).Set(18, 0, &W(wQueueOwner));
    W(wQueueOwner).Set(0, "dp", 0u, &TaggedNode);
    W(wNode).Set(53, "p", 0u, &NodeTransform);
    W(wNode).Set(34, 0, gD.nodeTarget);

    sgwide::Wide &anim = W(wAnim);
    anim.Base(1, &W(wAnimUnk));
    anim.Set(52, 0, gD.value52);
    anim.Set(50, "d", 0u, &Value50);
    anim.Set(55, "d", 0u, &IKValue);
    anim.Set(53, 0, gD.value53);
    anim.Set(17, 0, gD.part ? P(&W(wPart)) : 0u);
    anim.Set(23, "dd", gD.has23);
    W(wPart).Set(13, 0, gD.partWord);

    W(wState).Set(26, "dpd", 0u, &AnimByName);
    W(wState).text[26] = 1;
    W(wState).Set(52, 0, &W(wStateClock));
    W(wState).Set(70, 0, gD.report);
    W(wStateClock).Base(2, &W(wClock));
    W(wClock).Set(11, 0, gD.tick);

    W(wCommon).Set(4, 0, &W(wEffects));
    W(wEffects).Set(14, "dp", 0u, &Headline);
    W(wEffects).text[14] = 1;
    W(wHeadline).Set(14, "dp");
    W(wHeadline).Set(3, "d");

    W(wFramework).Set(3, "ddp", 0u, &TrackParams);
    W(wParams).Base(1, &W(wParamsUnk));
    W(wBlend).Base(1, &W(wBlendUnk));

    W(wSim).Set(5, 0, Junk16(gD.sim5));
    W(wSim).Set(9, 0, Junk16(gD.sim9));
    W(wSim).Set(14, 0, Junk16(gD.sim14));

    // Slot 234 is beyond the wide fakes' 192 slots: a private vtable, the fake's own slots then OwnerTold.
    for (unsigned i = 0; i < sgwide::kSlots; ++i) gOwnerTable[i] = W(wOwner).table[i];
    gOwnerTable[234] = reinterpret_cast<void *>(&OwnerTold);
    W(wOwner).vt = gOwnerTable;

    W(wApp).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", 0u, &TargetObject);
    W(wTarget).Set(104, 0, Al(gD.multi));
    W(wTarget).Set(0, "dp", 0u, &MultiTile);
    W(wTarget).Set(9, "ddp", 0u, &Model);
    W(wMulti).Set(6, 0, &W(wHost));
    W(wHost).Set(11, 0, &W(wModelObj));
    W(wModelObj).Set(9, "ddp", 0u, &Model);
    W(wIK).Base(1, &W(wIKUnk));
    W(wMade).Base(1, &W(wMadeUnk));
    W(wTypeOut).Set(4, "d");
    W(wTypeOut).text[4] = 1;
}

void DrawCase(std::mt19937 &gen)
{
    Draw &d = gD;
    d.kind = Pick(gen, {0, 0, 1, 2, 2, 3, 3, 4, 5, 5, 6, 0xffffffffu, 0x80000000u});
    d.channel = Pick(gen, {0, 1, 2, 3, 4, 5, 6, 7, 8, 0xffffffffu, 0x80000000u, gen()});
    d.resource = gen() % 3 == 0;
    d.found = gen() % 4 != 0;
    d.unused7 = gen(), d.unusedTag = gen();
    d.offset = Pick(gen, {0, 1, 0xffffffffu, gen()});
    d.mode = Pick(gen, {0, 3, 4, 5, 6, gen()});
    d.fade = Pick(gen, {0, 0x80000000u, 0x3f800000u, 0x00000001u, 0xbf800000u, 0x7fc00000u, 0x3e800000u});
    d.side = Bool(gen, 2);
    d.blendFlag = Bool(gen, 2);
    d.speed = Pick(gen, {0x3f800000u, 0, 0x80000000u, 0xbf800000u, 0x7fc00000u, 0x00000001u, 0x40000000u});
    d.outFlag = Pick(gen, {1, 1, 0, 2, 3, 0xffffffffu, 0x101u});
    d.facing = gen();
    d.eventId = Pick(gen, {0, 0xffffffffu, gen()});
    d.flag19 = Bool(gen, 3), d.flag20 = Bool(gen, 3), d.flag21 = Bool(gen, 2);
    d.blendModeOut = gen() % 3 != 0;
    d.typeOut = gen() % 3 != 0;
    d.reportMissing = Bool(gen, 2);
    d.strict = Pick(gen, {0, 0x5a000000u, 0x01u, 0x5a000101u, 0x00000100u, gen()});
    d.sim = gen() % 4 != 0;
    d.owner = gen() % 3 != 0;
    d.target = gen() % 4 != 0;
    d.targetId = Pick(gen, {0, 0, 1, 0xffff, 0x7fff, 0x8000, gen() & 0xffff});
    d.name = gen() % kNameCount;
    d.node = gen() % 4 != 0;
    d.nodeOk = Bool(gen, 4) ^ 1;
    d.transform = gen() % 3;
    d.nodeTarget = gen();
    d.tag = gen() % 4;
    d.value52 = gen(), d.value53 = gen();
    for (uint32_t &v : d.value50) v = gen();
    d.ik[0] = gen(), d.ik[1] = gen(), d.ik[2] = Bool(gen, 2);
    d.part = gen() % 2;
    d.partWord = gen();
    d.has23 = Bool(gen, 2);
    d.tick = gen();
    d.report = Bool(gen, 2);
    d.hits = gen() % 4;
    d.headline = gen() % 4 != 0;
    d.headlineOk = Bool(gen, 4) ^ 1;
    d.fraction = Pick(gen, {0, 0x3f000000u, 0x3f800000u, gen()});
    d.blendMode = Pick(gen, {3, 4, 5, 6, gen()});
    d.params = gen() % 4 != 0;
    d.blendGive = gen() % 4 != 0;
    d.request = Pick(gen, {0, 1, 0xffffffffu, gen()});
    d.sim5 = gen(), d.sim9 = gen(), d.sim14 = gen();
    d.object = gen() % 4 != 0;
    d.multi = gen() % 3 == 0;
    d.model = gen() % 4 != 0;
    d.made = gen() % 4 != 0;

    // The throws are not run: `strict` keeps its low byte only when none would follow.
    const bool zeroSpeed = (d.speed & 0x7fffffffu) == 0;
    const bool anim = d.resource || d.found;
    const bool ikThrows = anim && (d.ik[2] & 0xff) && (!d.target || !d.targetId || !d.object || !d.model);
    if (zeroSpeed || ikThrows) d.strict &= ~0xffu;
}

} // namespace

// 0x26bfc0 MakeRequest: the animation given or looked up by name (found or not; a missing one reported or not: the
// state service's switch, the queue's IK target nodes or the object, the headline found or not); the queue owner's node
// (found or not, its transform none, the scratch or another, its tag null, empty or text); the animation's answers (a
// part or none); the type string for every kind and channel boundary and the interactive flags; the out flag asked or
// not and its answer; the blend mode asked (with and without a kind), the track parameters, the fade at and around zero
// (and NaN), the speed's sign (zero, negative zero, NaN); the sim or none; the IK target (none, zero, an object or
// none, multi-tile, its model or none) and the CanFindIKTargets check by `strict`; the request made or none and the
// owner told or not.
DIFF_TEST(sg_animatable_make_request, 0x26bfc0)
{
    Fixture fixture;
    using Fn = void *(__thiscall *)(void *, uint32_t, void *, void *, void *, int16_t *, const char *, void *, uint32_t,
                                    int32_t, int32_t, int32_t, float, uint32_t, uint32_t, float, int32_t *, float,
                                    uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, int32_t *, void *, uint32_t,
                                    uint32_t);
    auto original = ctx.Original<Fn>(0x26bfc0);
    gEv.reserve(1 << 16);
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x26bfc0u);
        DrawCase(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            Wire();
            *GameAddress<void *>(kAppCell) = &W(wApp);
            *GameAddress<void *>(kStateCell) = &W(wState);
            *GameAddress<void *>(kCommonCell) = &W(wCommon);
            int32_t outFlag = int32_t(gD.outFlag);
            int32_t blendMode = 0x5e5e5e5e;
            int16_t target = int16_t(gD.targetId);
            char name[16];
            std::strcpy(name, kNames[gD.name]);
            const Draw &d = gD;
            void *const face = reinterpret_cast<uint8_t *>(&W(wThis)) + kFace;
            void *const queue = &W(wQueue);
            void *const sim = d.sim ? &W(wSim) : nullptr;
            void *const owner = d.owner ? &W(wOwner) : nullptr;
            int16_t *const targetAt = d.target ? &target : nullptr;
            void *const resource = d.resource ? &W(wAnim) : nullptr;
            int32_t *const blendModeAt = d.blendModeOut ? &blendMode : nullptr;
            void *const typeOut = d.typeOut ? &W(wTypeOut) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            difftest::FreeRecorder frees;
            void *const result =
                side == 0
                    ? original(face, d.kind, queue, sim, owner, targetAt, name, resource, d.unused7, int32_t(d.offset),
                               int32_t(d.mode), int32_t(d.channel), Float(d.fade), d.side, d.blendFlag, Float(d.speed),
                               &outFlag, Float(d.facing), d.unusedTag, d.eventId, d.flag19, d.flag20, d.flag21,
                               blendModeAt, typeOut, d.reportMissing, d.strict)
                    : cAnimatableAdapters::MakeRequest(
                          face, nullptr, d.kind, static_cast<nGZSceneDBAnim::cIChoreoQueue *>(queue), sim,
                          static_cast<ifaces::cTSObject *>(owner), targetAt, name, resource, d.unused7,
                          int32_t(d.offset), int32_t(d.mode), int32_t(d.channel), Float(d.fade), d.side, d.blendFlag,
                          Float(d.speed), &outFlag, Float(d.facing), d.unusedTag, d.eventId, d.flag19, d.flag20,
                          d.flag21, blendModeAt, static_cast<cIGZString *>(typeOut), d.reportMissing, d.strict);
            frees.Stop();
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(Norm(P(result)));
            b.push_back(uint32_t(frees.Count()));
            b.push_back(evOut);
            b.push_back(uint32_t(outFlag));
            b.push_back(uint32_t(blendMode));
            b.push_back(uint32_t(uint16_t(target)));
            for (const char *c = name; *c; ++c) b.push_back(uint8_t(*c));
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            svcfx::DumpCells(b, kCells, kCellKinds);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "make_request", seed);
    }
}

// ---- ClearRequests ----
namespace {

struct ClearDraw {
    uint32_t counts[6]; // Count's answers, one per pass (the last 0)
    uint32_t requests[6];
    uint32_t queue;
};
ClearDraw gC;
unsigned gPass;

uint32_t ClearCount(sgwide::Wide *, uint32_t *) { return gC.counts[gPass < 5 ? gPass : 5]; }
uint32_t ClearAt(sgwide::Wide *, uint32_t *) { return gC.requests[gPass < 5 ? gPass : 5] ? P(&W(wHit0 + gPass % 2)) : 0u; }
uint32_t ClearRemove(sgwide::Wide *, uint32_t *) { return ++gPass, 0u; }

void *__cdecl StandAnimatedOf(void *node)
{
    Ev(evStand), Ev(0xae1ed0), Ev(Norm(P(node)));
    return gC.queue ? &W(wQueue) : nullptr;
}

} // namespace

// 0x271c00 ClearRequests: no request, one or several (Count's answers with a zero low byte, the request asked for null
// or not), the animated face with its queue or none.
DIFF_TEST(sg_animatable_clear_requests, 0x271c00)
{
    Globals globals;
    shape::StandIn animatedOf{0xae1ed0, &nGZSceneGraph::AnimatedFaceOf, &StandAnimatedOf};
    using Fn = void(__thiscall *)(void *);
    auto original = ctx.Original<Fn>(0x271c00);
    gEv.reserve(1 << 12);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x271c00u);
        const unsigned passes = gen() % 6;
        for (unsigned i = 0; i < 6; ++i) {
            gC.counts[i] = i < passes ? Pick(gen, {1, 0x100u, 0x80000000u, gen() | 1}) : 0u;
            gC.requests[i] = gen() % 4 != 0;
        }
        gC.queue = gen() % 3 != 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            gPass = 0;
            sgwide::Wide &self = W(wThis);
            self.Base(2, &W(wObj));
            self.Base(3, &W(wList));
            W(wList).Set(23, 0, 0u, &ClearCount);
            W(wList).Set(14, "d", 0u, &ClearAt);
            W(wList).Set(3, "p", 0u, &ClearRemove);
            W(wQueue).Set(11, 0);
            W(wQueue).Set(27, "d");
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(&self);
            else cAnimatableAdapters::ClearRequests(&self, nullptr);
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(gPass);
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "clear_requests", seed);
    }
}
