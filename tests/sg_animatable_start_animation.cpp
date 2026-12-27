// Differential tests for nTSSG::cAnimatable's animation-start primitives (primary slots 29 and 31, 0x276090 and
// 0x276ed0; src/sg/AnimatableStartAnimation.cpp). Hook shape: the original runs on the same object image as ours.
//
// The object is a byte block: word 0 a vtable of recording functions (slot 23 the name check, slots 40-43 the animation
// table lookups), the vbptr (+4) reaching two wide fakes (tests/sg_tssg_wide.h): word 2 the owner side (slot 120 its sim
// object), word 3 the track list (slot 12 add, 13 the result back).
// Everything else is a wide fake: the owner's sim object (stack shorts, the stack's target id and tick, its sim object,
// slot 239 the error report past the wide table),
// the object list (the app cell's slot 26; the target for the stack's id, another object otherwise, whose sim object
// carries the table attributes), the target (model node, sim object, definition, lot, slot 221 past the wide table),
// the node (playing tracks, the build call with its 26 arguments past the generated arity, events), the node's inner
// face (animated face, resource), three definitions with two text groups each, the definition service, the sim, the
// state service's clock (cell 0x10cc458), the tree face, the track, the controller, the object cell 0x10f9070, the
// mode cell 0x10cc28c. The director framework (svcfx) hands out the controller and the track. Stood in on both sides:
// cTSString's loading constructor 0x1d0df0 (logs its key and the ranged attribute's current value; texts by a per-case
// mask over the call order, with the last fallback always giving a text). FacingAngle 0x7dcee0 runs as the image's on
// one side and ours (verified, tests/world_tile_math.cpp) on the other.
//
// Compared after each run: the event log, the result's low byte, the object's bytes, the operands, the fakes, the cells
// and the frees (count and sorted sizes).
//
// Narrowings (written down, docs/lane/test.md): the throws (int16 8, 0x17, 0x1c, 0x41, 0x43, 0x4a, 0x4e, 0x70, 0x73)
// are not run, the harness cannot catch them; the cases stay off them (the target, its node and animated face, the
// table object and its sim object always answer; an index through the sim's list is in range; slot 23 accepts; the
// final name is never empty; the object's own list (key 0x80) only with a target sim object; at most one of the two
// playing-track lookups answers; repeat counts are -1 or positive). That leaves the already-playing dump (DumpPlaying:
// GetNodeTag, CleanTrackObjectName, DumpTrackRecords, 0x26ef60, DumpAnimationChannels) unrun here: it always ends in
// throw 0x4e. DumpTrackRecords has its own test (tests/sg_anim_dump_names.cpp). The original does not check for null
// the framework's track or controller, the state service, the clock's face or the mode cell (GetCachedSingletonB
// acquires it): the game always hands them out, so the cases always do too. The build call's channel, not-bit-7 and
// not-bit-6 arguments (12, 19, 20) are compared in their low byte only: the original pushes the whole stack word of a
// byte local (slot 29 [ebp+0x20], [ebp+0x24], [ebp+0x2c]; slot 31 [ebp+0x18], [ebp+0x3c], [ebp+0x34]), so the upper bytes are whatever the frame held (undetermined). The same goes for the track's slots 12, 16 and 17
// (slot 29: [ebp+0x68], the operands argument's word with its low byte rewritten, [ebp+0x24], [ebp+0x2c]): low byte only.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/AnimatableStartAnimation.h"
#include "ts/cTSString.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <utility>

namespace {

using namespace svcfx;
using nTSSG::cAnimatableStartAnimationBodies;
using sgwide::W;
using Op = nTSSG::StartAnimationOperands;

constexpr uint32_t kObjectSize = 0x150;
constexpr uint32_t kObjectTag = 0x5e000000;
constexpr uint32_t kVbTag = 0x5f000000;
constexpr uint32_t kStateCell = 0x10cc458;
constexpr uint32_t kObjBCell = 0x10f9070;
constexpr uint32_t kModeCell = 0x10cc28c;
constexpr uint32_t kCells[] = {kAppCell, kStateCell, kObjBCell, kModeCell};
constexpr char kCellKinds[] = "pppp";
constexpr int32_t kNoTick = 0x7fffff00;

enum : uint32_t { evText = 0x81, evBig = 0x82, evWords = 0x83, evBuild = 0x84, evObj = 0x85 };

constexpr unsigned kDefs = 3;
enum : unsigned {
    wOwner = 0,
    wTracks,
    wOwnerSim,
    wStack,
    wApp,
    wObjects,
    wOther,
    wTableSim,
    wTarget,
    wNode,
    wNodeUnk,
    wNodeInner,
    wAnimated,
    wAnimatedUnk,
    wDefs,
    wSim,
    wSimSub,
    wState,
    wService,
    wClock,
    wTree,
    wTreeFace,
    wTrack,
    wTrackUnk,
    wFound,
    wFoundUnk,
    wController,
    wEvent,
    wObjB,
    wEntry,
    wResource,
    wLot,
    wMode,
    wTargetSim,
    wTSOwner,
    wSimObj,
    wDef,                         // kDefs: the target's, the sim's own, the target sim object's owner's
    wGroup = wDef + kDefs,        // 2 * kDefs: definition d's first group 2d, second 2d + 1
    wEnd = wGroup + 2 * kDefs,
};
static_assert(wEnd <= sgwide::kWide);

enum : unsigned { fFramework = 0 };

struct Draw {
    uint8_t op[0x14];
    int16_t stack[7];
    uint32_t id, tick, number, ownerNumber;
    uint32_t count, listed;
    uint32_t gate, ranged;
    uint32_t tables[kDefs];
    bool second[kDefs];
    uint32_t guid, defGuid;
    uint32_t textMask, textPick;
    uint32_t checked, checkedOut, result54, typePick, simWordOut;
    uint32_t playing, at;
    bool targetSim, tsOwner, simObj, tree, lot, resource, entry;
    uint32_t lotId, resourceKey;
    uint32_t clock, clockRunning, mode;
    uint32_t blendIn, eventKey, event, eventTime;
    uint32_t simA, simB, simWord, simTwelve;
    uint32_t added[2];
    int32_t stored[2];
    uint32_t findWrites, found[2], accept, nameEarly;
};
Draw gD;
unsigned gTextCalls, gFindCalls, gAcceptCalls, gPlayingCalls;

const char *const kTexts[] = {"walk", "a_dance_anim", "x"};         // test text (short: in place)
const char *const kTableNames[] = {"", "tbl", "a_table_name"};      // test text
const char *const kTypes[] = {"", "loco", "anim_type_x"};           // test text

uint32_t Al(uint32_t v) { return 0xabcd0000u | v; }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
void *Ptr(uint32_t v) { return reinterpret_cast<void *>(uintptr_t(v)); }
void LogText(const char *text)
{
    if (!text) return Ev(0xdead);
    for (const char *c = text; *c; ++c) Ev(uint8_t(*c));
    Ev(0x7e57);
}
void LogWords(const void *p, unsigned count)
{
    Ev(evWords);
    if (!p) return Ev(0xdead);
    for (unsigned i = 0; i < count; ++i) Ev(static_cast<const uint32_t *>(p)[i]);
}
const char *NameText(uint32_t s) { return static_cast<cRZString *>(Ptr(s))->mString.c_str(); }
void SetName(uint32_t s, const char *t) { static_cast<cRZString *>(Ptr(s))->mString.assign(t); }

// ---- the object's own slots ----
uint32_t __fastcall ObjCheckName(void *self, void *, uint32_t text, uint32_t str) // 23
{
    Ev(evObj), Ev(23), Ev(Norm(P(self))), LogText(static_cast<const char *>(Ptr(text))), Ev(Norm(str));
    LogText(NameText(str));
    return gD.checked;
}
uint32_t __fastcall ObjFind(void *self, void *, uint32_t sim, uint32_t key, uint32_t table, uint32_t again,
                            uint32_t zero) // 40
{
    Ev(evObj), Ev(40), Ev(Norm(P(self))), Ev(Norm(sim)), Ev(key), Ev(Norm(table)), Ev(again), Ev(zero);
    LogText(NameText(table));
    const unsigned n = gFindCalls++;
    if (gD.findWrites >> n & 1) SetName(table, kTableNames[(n + gD.textPick) % 3]);
    return gD.found[n & 1];
}
uint32_t __fastcall ObjOwnName(void *self, void *, uint32_t name, uint32_t index) // 41
{
    Ev(evObj), Ev(41), Ev(Norm(P(self))), Ev(Norm(name)), Ev(index);
    LogText(NameText(name));
    SetName(name, kTexts[gD.textPick % 3]);
    return 0x41414141u;
}
uint32_t __fastcall ObjAccept(void *self, void *, uint32_t index, uint32_t name, uint32_t table, uint32_t found,
                              uint32_t def) // 42
{
    Ev(evObj), Ev(42), Ev(Norm(P(self))), Ev(index), Ev(Norm(name)), Ev(Norm(table)), Ev(found), Ev(Norm(def));
    LogText(NameText(name)), LogText(NameText(table));
    const unsigned n = gAcceptCalls++;
    const uint32_t ok = gD.accept >> n & 1;
    if (ok || (gD.nameEarly >> n & 1)) SetName(name, kTexts[(n + 1 + gD.textPick) % 3]);
    return Al(ok);
}
uint32_t __fastcall ObjFallback(void *self, void *, uint32_t key, uint32_t table, uint32_t sim, uint32_t index,
                                uint32_t name, uint32_t def) // 43
{
    Ev(evObj), Ev(43), Ev(Norm(P(self))), Ev(key), Ev(Norm(table)), Ev(Norm(sim)), Ev(index), Ev(Norm(name));
    Ev(Norm(def));
    LogText(NameText(name)), LogText(NameText(table));
    SetName(name, kTexts[(gD.textPick + 2) % 3]);
    return 0x43434343u;
}
void *gObjVt[64];

// ---- wide customs ----
uint32_t StackShort(sgwide::Wide *, uint32_t *args) { return args[0] < 7 ? Junk16(uint16_t(gD.stack[args[0]])) : 0x77u; }
uint32_t ObjectFor(sgwide::Wide *, uint32_t *args)
{
    return args[0] == uint32_t(int32_t(int16_t(gD.id))) ? P(&W(wTarget)) : P(&W(wOther));
}
uint32_t OtherQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wTableSim))), Al(1); }
uint32_t Attribute(sgwide::Wide *self, uint32_t *args)
{
    if (args[0] == 0xba) return Junk16(gD.gate);
    if (args[0] == 0x3a) return Junk16(self->value[0]);
    return 0x99u;
}
uint32_t SetAttribute(sgwide::Wide *self, uint32_t *args)
{
    if (args[0] == 0x3a) self->value[0] = args[1];
    return 0x88u;
}
uint32_t NodeQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 2, P(&W(wNode))), Al(1); }
uint32_t TargetSimQuery(sgwide::Wide *, uint32_t *args)
{
    if (gD.targetSim) sgwide::Out(args, 1, P(&W(wTargetSim)));
    return Al(gD.targetSim);
}
uint32_t SimObjQuery(sgwide::Wide *, uint32_t *args)
{
    if (gD.simObj) sgwide::Out(args, 1, P(&W(wSimObj)));
    return Al(gD.simObj);
}
uint32_t AnimatedQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wAnimated))), Al(1); }
uint32_t Playing(sgwide::Wide *, uint32_t *)
{
    const unsigned n = gPlayingCalls++;
    return n == 0 && gD.playing ? P(&W(wFound)) : 0u;
}
uint32_t TracksAdd(sgwide::Wide *, uint32_t *args)
{
    uint32_t *const out = static_cast<uint32_t *>(Ptr(args[0]));
    out[0] = gD.added[0], out[1] = gD.added[1];
    return 0x12u;
}
uint32_t TracksResult(sgwide::Wide *, uint32_t *args) { return LogWords(Ptr(args[0]), 2), 0x13u; }
uint32_t Indexed(sgwide::Wide *, uint32_t *) { return Junk16(gD.listed); }

uint32_t FrameworkGet(Obj *, uint32_t *args) // (class, iid, out)
{
    uint32_t object = 0;
    if (args[0] == 0x6c9eaf29) object = P(&W(wController));
    else if (args[0] == 0x09d0ce69) object = P(&W(wTrack));
    *static_cast<uint32_t *>(Ptr(args[2])) = object;
    return object != 0;
}

// ---- slots past the wide table or the generated arity ----
uint32_t __fastcall OwnerReport(sgwide::Wide *self, void *, uint32_t text, uint32_t a) // owner's sim object slot 239
{
    Ev(evBig), Ev(self->id), Ev(239), LogText(static_cast<const char *>(Ptr(text))), Ev(a);
    return 0x6b6b6b6bu;
}
uint32_t __fastcall TargetAfter(sgwide::Wide *self, void *) // target slot 221
{
    Ev(evBig), Ev(self->id), Ev(221);
    return 0x6c6c6c6cu;
}
template <size_t> using Word = uint32_t;
// Node slot 0, the animation build: (kind, animated, sim, target, sim word or null, name, 0, 0, tick, mode, layer,
// weight, channel, repeats, blend, &checked, facing, track word, priority, not bit 7, not bit 6, 0, &result, &type,
// 1, 1).
template <class Seq> struct Build;
template <size_t... I> struct Build<std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(sgwide::Wide *self, void *, Word<I>... a)
    {
        const uint32_t args[] = {a...};
        Ev(evBuild), Ev(self->id);
        for (unsigned i = 0; i < sizeof...(I); ++i) {
            if (i == 5) LogText(static_cast<const char *>(Ptr(args[i])));
            else if (i == 1 || i == 2 || i == 3 || i == 4 || i == 15 || i == 22 || i == 23) Ev(Norm(args[i]));
            else if (i == 12 || i == 19 || i == 20) Ev(args[i] & 0xff); // byte locals pushed as whole stack words
            else Ev(args[i]);
        }
        if (args[4]) Ev(*static_cast<uint32_t *>(Ptr(args[4]))) , *static_cast<uint32_t *>(Ptr(args[4])) = gD.simWordOut;
        Ev(*static_cast<uint32_t *>(Ptr(args[15])));
        *static_cast<uint32_t *>(Ptr(args[15])) = gD.checkedOut;
        *static_cast<uint32_t *>(Ptr(args[22])) = gD.result54;
        LogText(NameText(args[23]));
        SetName(args[23], kTypes[gD.typePick]);
        return gD.tree ? P(&W(wTree)) : 0u;
    }
};
using Build26 = Build<std::make_index_sequence<26>>;

void *gOwnerSimVt[256], *gTargetVt[256], *gNodeVt[256];
void Extend(sgwide::Wide &w, void **vt)
{
    for (unsigned i = 0; i < 256; ++i) vt[i] = i < sgwide::kSlots ? w.table[i] : nullptr;
    w.vt = vt;
}

// ---- stand-in ----
bool GroupForced(uint32_t group)
{
    for (unsigned d = 0; d < kDefs; ++d) {
        if (group == W(wGroup + 2 * d + 1).ret[11]) return true;                    // a second group
        if (group == W(wGroup + 2 * d).ret[11] && !gD.second[d]) return true;       // a first group with no second
    }
    return false;
}
cTSString *__fastcall StandText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags,
                                uint32_t type)
{
    for (uint32_t w : {uint32_t(evText), Norm(P(self)), table & 0xffff, entry & 0xffff, group, flags & 0xff, type}) Ev(w);
    Ev(W(wTableSim).value[0] & 0xffff);
    const unsigned n = gTextCalls++;
    const char *text = "";
    if ((table & 0xffff) == 0x86 && GroupForced(group)) text = kTexts[gD.textPick % 3];
    else if (n < 32 && (gD.textMask >> n & 1)) text = kTexts[(n + gD.textPick) % 3];
    self->ConstructEmpty();
    self->mString.FromChar(text);
    return self;
}

struct Fixture {
    Globals globals;
    shape::StandIn loadText{0x1d0df0,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                                &cTSString::Construct),
                            &StandText};
    Fixture()
    {
        for (uint32_t cell : kCells) globals.SetWord(cell, 0);
        gFrameworkIndex = fFramework;
    }
};

uint32_t FloatOf(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

void Wire()
{
    F(fFramework).Set(3, "ddp", 0u, &FrameworkGet);

    W(wOwner).Set(120, 0, &W(wOwnerSim));
    W(wTracks).Set(12, "pp", 0u, &TracksAdd);
    W(wTracks).Set(13, "p", 0u, &TracksResult);

    sgwide::Wide &os = W(wOwnerSim);
    os.Set(6, 0, &W(wStack));
    os.Set(19, "d", 0u, &StackShort);
    os.Set(0, "dp", 0u, &SimObjQuery);
    os.Set(47, 0, Junk16(gD.ownerNumber));
    W(wStack).Set(7, "ddddddd", Junk16(gD.id));
    W(wStack).Set(26, 0, Junk16(gD.tick));

    W(wApp).Set(26, 0, &W(wObjects));
    W(wApp).Set(24, 0, &W(wDefs));
    W(wObjects).Set(29, "d", 0u, &ObjectFor);
    W(wOther).Set(0, "dp", 0u, &OtherQuery);
    W(wTableSim).Set(10, "dd", 0u, &Attribute);
    W(wTableSim).Set(11, "ddd", 0u, &SetAttribute);
    W(wTableSim).Values("d");
    W(wTableSim).value[0] = gD.ranged;

    sgwide::Wide &t = W(wTarget);
    t.Set(9, "ddp", 0u, &NodeQuery);
    t.Set(0, "dp", 0u, &TargetSimQuery);
    t.Set(61, 0, &W(wDef));
    t.Set(47, 0, Junk16(gD.number));
    t.Set(71, 0, gD.lot ? P(&W(wLot)) : 0u);

    sgwide::Wide &n = W(wNode);
    n.Base(1, &W(wNodeUnk));
    n.Base(2, &W(wNodeInner));
    n.Set(17, "pdddd", 0u, &Playing);
    n.text[17] = 1;
    n.Set(22, "p", gD.at);
    n.Set(29, "dddd", gD.event ? P(&W(wEvent)) : 0u);
    n.Set(2, "p");
    W(wNodeInner).Set(24, "dpd", 0u, &AnimatedQuery);
    W(wNodeInner).Set(34, 0, gD.resource ? P(&W(wResource)) : 0u);
    W(wAnimated).Base(1, &W(wAnimatedUnk));
    W(wAnimated).Set(1, "ddddd");
    W(wAnimated).Set(13, 0);

    for (unsigned d = 0; d < kDefs; ++d) {
        sgwide::Wide &def = W(wDef + d);
        def.Set(18, 0, &W(wGroup + 2 * d));
        def.Set(70, 0, gD.second[d] ? P(&W(wGroup + 2 * d + 1)) : 0u);
        def.Set(15, "p", 0xabcd0000u | gD.tables[d]);
        W(wGroup + 2 * d).Set(11, 0, 0x47000000u + 0x111u * (2 * d));
        W(wGroup + 2 * d + 1).Set(11, 0, 0x47000000u + 0x111u * (2 * d + 1));
    }
    W(wDefs).Set(14, "d", &W(wDef + 1));

    sgwide::Wide &s = W(wSim);
    s.Set(26, 0, gD.count);
    s.Set(30, "d", 0u, &Indexed);
    s.Set(20, 0, &W(wSimSub));
    s.Set(12, 0, Junk16(gD.simTwelve));
    s.Set(5, 0, Junk16(gD.simA)); // cTSTreeStackElem slots 5, 9 (GetTreeId) and 14: no argument (ret 0)
    s.Set(9, 0, Junk16(gD.simB));
    s.Set(14, 0, Junk16(gD.simWord));
    W(wSimSub).Set(38, 0, gD.guid);

    W(wState).Set(52, 0, &W(wService));
    W(wService).Base(2, &W(wClock));
    W(wClock).Set(11, 0, gD.clock);
    W(wClock).Set(9, 0, Al(gD.clockRunning));

    W(wTree).Base(2, &W(wTreeFace));
    float blendIn;
    std::memcpy(&blendIn, &gD.blendIn, 4);
    W(wTreeFace).SetFloat(40, 0, blendIn);
    float eventTime;
    std::memcpy(&eventTime, &gD.eventTime, 4);
    W(wEvent).SetFloat(11, 0, eventTime);

    sgwide::Wide &k = W(wTrack);
    k.Base(1, &W(wTrackUnk));
    for (unsigned slot : {2u, 5u, 6u, 8u, 9u, 10u, 12u, 13u, 15u, 16u, 17u, 19u}) k.Set(slot, "d");
    k.Set(57, "ddd"); // the stack element's slot-14 word, tree id (slot 9), slot-5 word
    k.Set(3, "p");
    k.text[3] = 1;
    k.Set(4, "p");
    k.text[4] = 1;
    k.Set(7, "p");
    k.Set(11, "p");
    k.low[12] = k.low[16] = k.low[17] = 1; // bools pushed as whole stack words (see the header)
    k.Set(34, 0, gD.eventKey);
    k.Set(26, "dp");
    W(wFound).Base(1, &W(wFoundUnk));
    W(wController).Set(3, "d");
    W(wController).Set(4, "d");

    W(wObjB).Set(11, "d", gD.entry ? P(&W(wEntry)) : 0u);
    W(wResource).Set(27, 0, gD.resourceKey);
    W(wLot).Set(47, 0, Junk16(gD.lotId));
    W(wMode).Set(24, 0, gD.mode);
    W(wTargetSim).Set(142, 0, gD.tsOwner ? P(&W(wTSOwner)) : 0u);
    W(wTargetSim).Set(121, "d");
    W(wTSOwner).Set(61, 0, &W(wDef + 2));
    W(wSimObj).Set(121, "d");

    Extend(W(wOwnerSim), gOwnerSimVt);
    gOwnerSimVt[239] = reinterpret_cast<void *>(&OwnerReport);
    Extend(W(wTarget), gTargetVt);
    gTargetVt[221] = reinterpret_cast<void *>(&TargetAfter);
    Extend(W(wNode), gNodeVt);
    gNodeVt[0] = reinterpret_cast<void *>(&Build26::Fn);
}

alignas(16) uint8_t gObject[kObjectSize];
int32_t gVb[4];

void Build(const uint8_t *start)
{
    for (void *&v : gObjVt) v = nullptr;
    gObjVt[23] = reinterpret_cast<void *>(&ObjCheckName);
    gObjVt[40] = reinterpret_cast<void *>(&ObjFind);
    gObjVt[41] = reinterpret_cast<void *>(&ObjOwnName);
    gObjVt[42] = reinterpret_cast<void *>(&ObjAccept);
    gObjVt[43] = reinterpret_cast<void *>(&ObjFallback);
    std::memcpy(gObject, start, kObjectSize);
    void **vt = gObjVt;
    std::memcpy(gObject, &vt, 4);
    const int32_t *vb = gVb;
    std::memcpy(gObject + 4, &vb, 4);
    const uint32_t base = P(gObject + 4);
    gVb[0] = -4;
    gVb[1] = 0x10;
    gVb[2] = int32_t(P(&W(wOwner)) - base);
    gVb[3] = int32_t(P(&W(wTracks)) - base);
    std::memcpy(gObject + 0x144, &gD.stored[0], 4);
    std::memcpy(gObject + 0x148, &gD.stored[1], 4);
}

uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }
uint32_t FloatBits(std::mt19937 &gen)
{
    const uint32_t picks[] = {0x00000000u, 0x80000000u, 0x3f800000u, 0xbf000000u, 0x42c80000u, 0x7f7fffffu,
                              0x3eaaaaabu, 0xc1234567u, 0x00000003u};
    return picks[gen() % 9] ^ (gen() % 2 ? gen() & 0x007fffffu : 0u);
}
int32_t StoredTick(std::mt19937 &gen, uint32_t clock)
{
    switch (gen() % 4) {
    case 0: return kNoTick;
    case 1: return int32_t(clock) + int32_t(Pick(gen, {0, 0x8c, uint32_t(-0x8c), 0x8d, uint32_t(-0x8d), 1, uint32_t(-1)}));
    case 2: return int32_t(clock) + int32_t(gen() % 0x119) - 0x8c;
    default: return int32_t(gen());
    }
}

template <bool Keyed> void DrawCase(std::mt19937 &gen)
{
    for (uint8_t &b : gD.op) b = uint8_t(gen());
    uint8_t *op = gD.op;
    const uint8_t flags = op[Op::kFlags];
    uint16_t index = uint16_t(Pick(gen, {0, 1, 5, 0xff, 0xfffe, 0xffff, 0x7fff, uint32_t(gen())}));
    gD.count = gen();
    if (flags & 4) { // the index through the sim's list: in range
        index = uint16_t(gen() % 0xfe);
        gD.count = (gen() & 0xffffff00u) | (index + 1 + gen() % (0xff - index));
    }
    std::memcpy(op + Op::kIndex, &index, 2);
    gD.listed = Pick(gen, {0, 1, 0xffff, 0x8000, uint32_t(gen())});
    if (Keyed) {
        op[Op::kTableKey] = uint8_t(Pick(gen, {0x80, 0x80, 0, 1, 0x7f, 0xff, uint32_t(gen())}));
        op[Op::kWeight] = uint8_t(Pick(gen, {0, 50, 100, 101, 0xff, 0x80, 0x7f, uint32_t(gen())}));
        op[Op::kLayer] = uint8_t(Pick(gen, {0, 1, 2, 3, 4, 5, 0xff, 0x80, uint32_t(gen())}));
    }
    for (int16_t &s : gD.stack) s = int16_t(Pick(gen, {0, 1, 2, 0xffff, 0x8000, 0x7fff, 3, uint32_t(gen())}));
    if (flags & 0x20) gD.stack[1] = int16_t(Pick(gen, {1, 0xffff, 5, 0x7fff, 2}));
    gD.id = Pick(gen, {0xffff, 3, 0x8001, 0x7fff, uint32_t(gen())});
    if (gD.stack[5] == int16_t(gD.id)) gD.stack[5] = int16_t(gD.id + 1);
    gD.tick = gen();
    gD.number = gen(), gD.ownerNumber = gen();
    gD.gate = Pick(gen, {0, 0, 1, 0x10000, 0xffff, uint32_t(gen())});
    gD.ranged = Pick(gen, {0x12, 0x13, 0x32, 0x33, 0x20, 0, 0xffff, 0x10020, uint32_t(gen())}) | (gen() & 0x7fff0000u);
    for (unsigned d = 0; d < kDefs; ++d) {
        gD.tables[d] = gen() & 0xffff;
        if (gD.tables[d] == 0x86) gD.tables[d] = 0x87;
        gD.second[d] = gen() % 2;
    }
    gD.guid = gen(), gD.defGuid = gen();
    gD.textMask = Pick(gen, {0, 0, 1, 2, 4, 8, 0x10, 0x20, 0x40, uint32_t(gen()), 0xffffffffu});
    gD.textPick = gen() % 3;
    gD.checked = Pick(gen, {1, 0x100, 0xffffffffu, uint32_t(gen() | 1)});
    gD.checkedOut = gen();
    gD.result54 = gen();
    gD.typePick = gen() % 3;
    gD.simWordOut = Pick(gen, {0, 0x10000, 5, 0xffff, uint32_t(gen())});
    gD.playing = gen() % 3 == 0;
    gD.at = Pick(gen, {0, 1, 0xffffffffu, uint32_t(gen())});
    gD.targetSim = gen() % 3 != 0;
    if (Keyed && op[Op::kTableKey] == 0x80) gD.targetSim = true; // throw 0x4a otherwise
    gD.tsOwner = gen() % 2;
    gD.simObj = gen() % 3 != 0;
    gD.tree = gen() % 6 != 0;
    gD.lot = gen() % 2;
    gD.lotId = Pick(gen, {0, 0x10000, 5, 0xffff, uint32_t(gen())});
    gD.resource = gen() % 3 != 0;
    gD.resourceKey = gen();
    gD.entry = gen() % 3 != 0;
    gD.clock = gen();
    gD.clockRunning = Pick(gen, {0, 1, 1, 0x100});
    gD.mode = Pick(gen, {3, 4, 0xb, 0, 5, 0x103, uint32_t(gen())});
    gD.blendIn = FloatBits(gen);
    gD.eventKey = gen();
    gD.event = gen() % 3 != 0;
    gD.eventTime = FloatBits(gen);
    gD.simA = gen(), gD.simB = gen(), gD.simWord = gen(), gD.simTwelve = gen();
    gD.added[0] = Pick(gen, {0, 0, 1, uint32_t(gen())});
    gD.added[1] = gen();
    gD.stored[0] = StoredTick(gen, gD.clock);
    gD.stored[1] = StoredTick(gen, gD.clock);
    gD.findWrites = gen() % 4;
    gD.found[0] = gen(), gD.found[1] = gen();
    gD.accept = gen() % 4;
    gD.nameEarly = gen() % 4;
}

template <bool Keyed> void Run(difftest::Context &ctx, uint32_t rva, const char *what)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, void *, const uint8_t *);
    auto original = ctx.Original<Fn>(rva);
    gEv.reserve(1 << 18);
    const std::string kinds(kObjectSize / 4, 'd');
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 7919u + rva);
        DrawCase<Keyed>(gen);
        uint8_t start[kObjectSize];
        for (uint8_t &byte : start) byte = uint8_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            Wire();
            gTextCalls = gFindCalls = gAcceptCalls = gPlayingCalls = 0;
            *GameAddress<void *>(kAppCell) = &W(wApp);
            *GameAddress<void *>(kStateCell) = &W(wState);
            *GameAddress<void *>(kObjBCell) = &W(wObjB);
            *GameAddress<void *>(kModeCell) = &W(wMode);
            Build(start);
            AddRange(gObject, kObjectSize, kObjectTag);
            AddRange(gVb, sizeof(gVb), kVbTag);
            uint8_t op[sizeof(gD.op)];
            std::memcpy(op, gD.op, sizeof(op));
            ctx.Mark(side ? "ours" : "original");
            difftest::FreeRecorder frees;
            uint32_t result;
            if (side == 0) result = original(gObject, &W(wSim), op);
            else if (Keyed) result = cAnimatableStartAnimationBodies::StartKeyedAnimation(gObject, nullptr, &W(wSim), op);
            else result = cAnimatableStartAnimationBodies::StartNamedAnimation(gObject, nullptr, &W(wSim), op);
            frees.Stop();
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(result & 0xff);
            b.push_back(uint32_t(frees.Count()));
            size_t sizes[256];
            const size_t n = frees.SortedSizes(sizes, 256);
            for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
            b.push_back(frees.Overflowed());
            svcfx::DumpWords(b, gObject, sizeof(gObject), kinds.c_str());
            for (unsigned i = 0; i < sizeof(op); ++i) b.push_back(op[i]);
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            svcfx::DumpCells(b, kCells, kCellKinds);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], what, seed);
    }
}

} // namespace

// 0x276090 StartNamedAnimation: the index direct or through the sim's list; the table object from the stack or none;
// the target's definition or the sim's own; the string-table chain (each text present or empty by call order; the gate
// and ranged attributes, the ranged value inside, at the edges and outside 0x13..0x32 with junk upper bits; a second
// group or none); the channel from the flag or stack word 3; a playing track found first or not; repeats, blend and
// priority from the operands or the stack; start ticks from +0x144 / +0x148 (unset, inside, at and past the window,
// far); the owner's sim object or none; a tree or none (the report); the lot (its id 0 in 16 bits), the director
// controller, slot 221; the node's resource, the object entry; the event; the track list's result set or not; the
// mode cell's modes and the clock's running flag.
DIFF_TEST(sg_animatable_start_named, 0x276090) { Run<false>(ctx, 0x276090, "start_named"); }

// 0x276ed0 StartKeyedAnimation: as above, with the name from the object's own list (key 0x80), from the animation
// tables (slots 40 / 42 / 43; the table name written or not, each acceptance in order, the target sim object's owner's
// definition or the sim's), or from the string tables for a target without a sim object; the weight (0..100, outside),
// the layer (clamped, 4), the facing from stack word 4, the sim object's word from stack word 6 (rewritten by the
// build, 0 in 16 bits).
DIFF_TEST(sg_animatable_start_keyed, 0x276ed0) { Run<true>(ctx, 0x276ed0, "start_keyed"); }

// Invalid repeat count (< -1) must throw 0x70.
DIFF_TEST(sg_animatable_start_repeats_invalid, 0x276090)
{
    Fixture fixture;
    std::mt19937 gen(0x70u);
    DrawCase<false>(gen);
    uint8_t start[kObjectSize];
    for (uint8_t &byte : start) byte = uint8_t(gen());
    gD.op[Op::kFlags] |= 0x20;
    gD.op[Op::kFlags] &= ~0x04;
    gD.op[Op::kFlags29] = 0;
    gD.stack[1] = -2;
    gD.accept = 1;
    gD.nameEarly = 1;
    ResetAll();
    sgwide::ResetWide();
    Wire();
    *GameAddress<void *>(kAppCell) = &W(wApp);
    *GameAddress<void *>(kStateCell) = &W(wState);
    *GameAddress<void *>(kObjBCell) = &W(wObjB);
    *GameAddress<void *>(kModeCell) = &W(wMode);
    Build(start);
    AddRange(gObject, kObjectSize, kObjectTag);
    AddRange(gVb, sizeof(gVb), kVbTag);
    uint8_t op[sizeof(gD.op)];
    std::memcpy(op, gD.op, sizeof(op));
    int16_t caught = 0;
    try {
        cAnimatableStartAnimationBodies::StartNamedAnimation(gObject, nullptr, &W(wSim), op);
    } catch (int16_t code) {
        caught = code;
    }
    if (caught != 0x70) ctx.Fail("repeats=-2 threw 0x%x, expected 0x70", static_cast<unsigned>(uint16_t(caught)));
}
