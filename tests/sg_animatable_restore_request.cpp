// Differential test for nTSSG::cAnimatable's request restorer (lane 261126ag; src/sg/AnimatableRestoreRequest.cpp):
// cIAnimatable slot 10 RestoreRequest (0x273830). Hook shape: the original runs on the same fakes as ours.
//
// The object is a wide fake (tests/sg_tssg_wide.h): its primary vtable (slot 23 ParseAnimSpec) and its virtual-base table
// (word 2 the cIObject face, word 3 the cIAnimatable face: slot 0 MakeRequest, 26 words, a hand-made fake logging each
// word by kind; slot 12 AnimationKeyFor; slot 13 PreloadAnimation). `this` is the object + 0x1bc, as the vtordisp thunks
// hand it. Everything else is a wide fake: the saved request, the app singleton (cell 0x10cc288) and its object table,
// the target object, its cIAnimatable (the model: word 1 its references, word 2 its cIObject with the animated face and
// the parent), the animated face, the state service (cell 0x10cc458: the animation by name), the animation (slot 36, its
// length, a float), the framework and the new request, the made request (word 2 its choreography request), the linked
// object, the parent and the string pool (cell 0x10f9070). Stood in on both sides (ours): 0x1ae18d (the framework
// getter), logging.
//
// Compared after each run: the event log (calls with their arguments, the references counted on every fake), the
// result's low byte (the image leaves the rest of eax), the frees, the fakes and the cells.
//
// Narrowings (written down, docs/lane/test.md): texts are at most 15 characters (the image's string code never
// allocates). RestoreRequest has no throw path of its own.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/cAnimatableFaces.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <utility>

namespace {

using namespace svcfx;
using nTSSG::animatable_faces::cAnimatableAdapters;
using sgwide::W;

constexpr uint32_t kStateCell = 0x10cc458, kPoolCell = 0x10f9070;
constexpr uint32_t kCells[] = {kAppCell, kStateCell, kPoolCell};
constexpr char kCellKinds[] = "ppp";
constexpr uint32_t kFace = 0x1bc; // RestoreRequest's `this`: the cIAnimatable face

enum : uint32_t { evStand = 0x81, evMake = 0x82, evKey = 0x83 };

uint32_t Al(uint32_t v) { return 0xabcd0000u | (v & 0xff); }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
float Float(uint32_t v)
{
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }

enum : unsigned {
    wThis = 0,
    wObj,
    wList,
    wSaved,
    wApp,
    wObjects,
    wTarget,
    wModel,
    wModelUnk,
    wModelObj,
    wQueue,
    wQueueUnk,
    wState,
    wAnim,
    wAnimUnk,
    wFramework,
    wReq,
    wReqUnk,
    wMade,
    wMadeChoreo,
    wOther,
    wParent,
    wPool,
    wEnd,
};
static_assert(wEnd <= sgwide::kWide);

const char *const kSpecs[] = {"", "walk", "a2o-sit:x", "o-generic-pose"};
const char *const kNames[] = {"", "walk", "a-sit-loop", "x", "o-generic-pose1"}; // short: in place
const char *const kTags[] = {nullptr, "", "int", "head"};

struct Draw {
    uint32_t intA8, intAC, spec, name, parsed, object, model, modelOk, queue, queueOk, anim, length;
    uint32_t flags, made, flagOut, writeFlag, tag, int50, triple[3], other, id, parent, handle, crc, key[2];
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
uint32_t ParseSpec(sgwide::Wide *, uint32_t *args) // (spec, &name)
{
    reinterpret_cast<cRZString *>(uintptr_t(args[1]))->mString.assign(kNames[gD.name]);
    return gD.parsed;
}
uint32_t TargetObject(sgwide::Wide *, uint32_t *) { return gD.object ? P(&W(wTarget)) : 0u; }
uint32_t Model(sgwide::Wide *, uint32_t *args) // (iid, iid, &model)
{
    // As a QueryInterface: the model written exactly when it answers true.
    const bool ok = gD.model && gD.modelOk;
    if (ok) Give(args, 2, wModel, wModelUnk);
    return Al(ok);
}
uint32_t Animated(sgwide::Wide *, uint32_t *args) // (iid, &animated, 0)
{
    const bool ok = gD.queue && gD.queueOk;
    if (ok) Give(args, 1, wQueue, wQueueUnk);
    return Al(ok);
}
uint32_t AnimByName(sgwide::Wide *, uint32_t *args) // (name, &animation, 0)
{
    if (gD.anim) Give(args, 1, wAnim, wAnimUnk);
    return 0;
}
uint32_t NewRequest(sgwide::Wide *, uint32_t *args) // (class, iid, &request)
{
    Give(args, 2, wReq, wReqUnk);
    return Al(1);
}
uint32_t Triple(sgwide::Wide *, uint32_t *args) // (&a, &b, &c)
{
    for (unsigned i = 0; i < 3; ++i) sgwide::Out(args, i, gD.triple[i]);
    return 0;
}
uint32_t KeyFor(sgwide::Wide *, uint32_t *args) // (&key, request)
{
    sgwide::Out(args, 0, gD.key[0]);
    *reinterpret_cast<uint32_t *>(uintptr_t(args[0]) + 4) = gD.key[1];
    return args[0];
}
uint32_t Preload(sgwide::Wide *, uint32_t *args) // (&key)
{
    const uint32_t *const key = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    Ev(evKey), Ev(key[0]), Ev(key[1]);
    return 0;
}

// ---- the list's slot 0, MakeRequest: 26 words ----
template <size_t> using Word = uint32_t;
template <class Seq> struct MakeGen;
template <size_t... I> struct MakeGen<std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(sgwide::Wide *self, void *, Word<I>... a)
    {
        uint32_t args[] = {a...};
        Ev(evMake), Ev(self->id);
        DumpWords(gEv, args, 5 * 4, "dpppp");
        Text(args[5]);
        DumpWords(gEv, args + 6, 20 * 4, "pddd dddd dpdd dddd ppdd");
        if (gD.writeFlag) *reinterpret_cast<int32_t *>(uintptr_t(args[15])) = int32_t(gD.flagOut);
        return gD.made ? P(&W(wMade)) : 0u;
    }
};
using Make26 = MakeGen<std::make_index_sequence<26>>;

// ---- stand-ins (both sides) ----
void *__cdecl StandFramework()
{
    Ev(evStand), Ev(0x1ae18d);
    return &W(wFramework);
}

struct Fixture {
    Globals globals;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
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
    self.Set(23, "dp", 0u, &ParseSpec);
    self.text[23] = 1;
    W(wList).table[0] = reinterpret_cast<void *>(&Make26::Fn);
    W(wList).Set(12, "pp", 0u, &KeyFor);
    W(wList).Set(13, "p", 0u, &Preload);

    sgwide::Wide &saved = W(wSaved);
    saved.Set(52, 0, gD.intA8);
    saved.Set(54, 0, kSpecs[gD.spec]);
    saved.Set(53, 0, gD.intAC);
    saved.Set(23, "d");
    saved.Set(28, 0, gD.flags);
    saved.Set(30, 0, kTags[gD.tag]);
    saved.Set(31, 0, gD.int50);
    saved.Set(58, "ppp", 0u, &Triple);

    W(wApp).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", 0u, &TargetObject);
    W(wTarget).Set(9, "ddp", 0u, &Model);
    W(wTarget).Set(71, 0, gD.other ? P(&W(wOther)) : 0u);
    W(wOther).Set(47, 0, Junk16(gD.id));

    W(wModel).Base(1, &W(wModelUnk));
    W(wModel).Base(2, &W(wModelObj));
    W(wModel).Set(2, "p");
    W(wModelObj).Set(24, "dpd", 0u, &Animated);
    W(wModelObj).Set(34, 0, gD.parent ? P(&W(wParent)) : 0u);
    W(wParent).Set(27, 0, gD.handle);
    W(wPool).Set(11, "d", gD.crc);
    W(wQueue).Base(1, &W(wQueueUnk));

    W(wState).Set(26, "dpd", 0u, &AnimByName);
    W(wState).text[26] = 1;
    W(wAnim).Base(1, &W(wAnimUnk));
    W(wAnim).SetFloat(36, 0, Float(gD.length));

    W(wFramework).Set(3, "ddp", 0u, &NewRequest);
    sgwide::Wide &req = W(wReq);
    req.Base(1, &W(wReqUnk));
    req.Set(2, "d");
    req.Set(3, "d");
    req.text[3] = 1;
    req.Set(4, "d");
    req.text[4] = 1;
    req.Set(5, "d");
    req.Set(6, "d");
    req.Set(7, "p");
    req.Set(12, "d");
    req.Set(13, "d");
    req.Set(16, "d");
    req.Set(17, "d");
    req.Set(26, "dd");
    req.Set(57, "ddd");
    W(wMade).Base(2, &W(wMadeChoreo));
}

void DrawCase(std::mt19937 &gen)
{
    Draw &d = gD;
    d.intA8 = Pick(gen, {0, 0, 1, 0xffffffffu, 0x80000000u, 0x7fffffffu, gen()});
    d.intAC = Pick(gen, {0, 1, 0x7fff, 0x8000, 0xffff, 0x10000u, 0x12348001u, gen()});
    d.spec = gen() % 4;
    d.name = gen() % 5 == 0 ? 0 : gen() % 5;
    d.parsed = Pick(gen, {0, 1, 2, 3, 0xffffffffu, gen()});
    d.object = gen() % 6 != 0;
    d.model = gen() % 6 != 0;
    d.modelOk = gen() % 6 != 0;
    d.queue = gen() % 6 != 0;
    d.queueOk = gen() % 6 != 0;
    d.anim = gen() % 3 != 0;
    // The length at and around zero: zero, negative zero, the smallest denormal either side, NaN, one and others.
    d.length = Pick(gen, {0, 0, 0x80000000u, 0x00000001u, 0x80000001u, 0x7fc00000u, 0xffc00000u, 0x3f800000u,
                          0xbf800000u, 0x7f800000u, gen()});
    d.flags = Pick(gen, {0, 1, 2, 3, 0xffffffffu, 0xfffffff6u, 0xfffffff5u, 0x80000000u, 0x80000001u, gen()});
    d.made = gen() % 5 != 0;
    d.writeFlag = gen() % 2;
    d.flagOut = Pick(gen, {1, 2, 3, 0, 0xffffffffu, gen()});
    d.tag = gen() % 4;
    d.int50 = Pick(gen, {0, 5, 0xffffffffu, gen()});
    for (uint32_t &t : d.triple) t = Pick(gen, {0, 0xffffffffu, gen()});
    d.other = gen() % 4 != 0;
    d.id = Pick(gen, {0, 0, 1, 0x7fff, 0x8000, 0xffff, gen() & 0xffff});
    d.parent = gen() % 4 != 0;
    d.handle = gen();
    d.crc = Pick(gen, {0, 0, 1, 0xffffffffu, gen()});
    d.key[0] = Pick(gen, {0, 0, 1, 0x80000000u, gen()});
    d.key[1] = gen();
}

} // namespace

// 0x273830 RestoreRequest: the saved status word negative or not (zero, -1, INT_MIN, INT_MAX); the parsed name empty or
// not; the object id's low half at the sign boundary (0x7fff, 0x8000, 0xffff, 0x10000) and the object found or not;
// the model and the animated face answered or not (and an answer with nothing written); the animation found or not,
// its length at zero, negative zero, the denormals either side, NaN, infinity and others; the flags odd and even, at the
// top and where +10 wraps; the request made or none, the out flag written or not; the linked object, its id (zero, the
// sign boundary), the parent and the crc each zero or not; the animation key zero or not.
DIFF_TEST(sg_animatable_restore_request, 0x273830)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, void *);
    auto original = ctx.Original<Fn>(0x273830);
    gEv.reserve(1 << 14);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x273830u);
        DrawCase(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            Wire();
            *GameAddress<void *>(kAppCell) = &W(wApp);
            *GameAddress<void *>(kStateCell) = &W(wState);
            *GameAddress<void *>(kPoolCell) = &W(wPool);
            void *const face = reinterpret_cast<uint8_t *>(&W(wThis)) + kFace;
            auto *const saved = reinterpret_cast<nTSSG::cIAnimRequest *>(&W(wSaved));
            ctx.Mark(side ? "ours" : "original");
            difftest::FreeRecorder frees;
            const uint32_t result = side == 0 ? original(face, saved)
                                              : uint32_t(cAnimatableAdapters::RestoreRequest(face, nullptr, saved));
            frees.Stop();
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(result & 0xff);
            b.push_back(uint32_t(frees.Count()));
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            svcfx::DumpCells(b, kCells, kCellKinds);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "restore_request", seed);
    }
}
