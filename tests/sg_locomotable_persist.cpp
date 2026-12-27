// nTSSG::cLocomotable's last four bodies (lane 261128a; src/sg/cLocomotable.cpp) against the original, each called at its
// RVA on identically planted objects: ReadFromStream 0x286530 and WriteToStream 0x287820 (`this` the object), the
// aggregate's ObjectRemoved 0x287050 (`this` the object + 0x354) and the cIObject face's UpdateLayerTags 0x287cc0 (`this`
// the object + 0x35c). Ours are the class adapters (sg/cLocomotable.h cLocomotableClassAdapters).
//
// The world (cleared at each side's start, filled from the seed's rng alike on both sides):
//   The object    0x37c random bytes; the primary fake at +0 (12 GetSkySampleKey writes a planted key and answers a byte
//                 with bits above it; 49 EndStep, 50 EndPose logged), its vbptr at +4 ({-4, 0x350, 0x358, 0x364,
//                 0x370}), the cIObject face fake at +0x35c (24 FindExtension: the queue, counted, or nothing, a planted
//                 answer; 44 MakeIterator44: three counted iterators; 72 GetBoundBox: six planted floats; 120 GetOwner:
//                 an owner or null).
//   Owners        two ifaces::cTSObject fakes: 71 GetLinkedObject (the other owner or null), 92 GetName.
//   The queue     a cIChoreoQueue reached as a virtual-base object (face, vbptr {-4, 4}, base): 59 FindHandler writes
//                 the handler counted or not and answers a planted byte.
//   The handler   the walk styles' cIChoreoHandlerLoco, likewise based: its entries are indices into the set pool (up to
//                 16); 0 SetLocoSet, 1 PushEntry (counted), 2 RemoveEntryAt (uncounted), 3 LocoSet (null, an entry, or a
//                 set outside them), 4 EntryAt, 6 IndexOfEntry (-1 when absent), 7 EntryCount.
//   Sets          a pool of based cILocoSet fakes: 0 SetWord, 1 Add (the resource counted), 4 GetWord, 5 At, 6 ValueAt,
//                 14 Count over planted (resource, value) pairs; the entries are the first ones, the framework (0x1ae18d
//                 stood in: slot 3 GetClassObject) hands out the next, counted.
//   Resources     four based cIAnimResource fakes: 38 Kind (0, 100 or another), 44 Time (st0: at, above or below 0, NaN);
//                 their bases' 17 GetName (a text or null).
//   Services      the state service at cell 0x10cc458: 26 (name, out, 0) follows a plan per call (nothing written, null,
//                 or a resource counted); the world DB at cell 0x10cc45c: 39 the partitions (80 GetLevelAt answers a word
//                 with bits above its low 16).
//   Streams       the input stream reads a tape (8 / 9 / 12 one word each, 15 a text through the string's FromChar);
//                 "keep" tokens answer 0 and leave the target alone; past the end a word reads 0. The output stream logs
//                 8 / 9 / 12 / 14 / 15.
//   The walk      UpdateLayerTags' iterators: IsEqual (4) against a planted count, Get (5) a node (81 SetLayerTag
//                 logged), Next (6).
// Stand-ins (both sides; each ours): GetNodeTag 0xae7900, AnimatedFaceOf 0xae1ed0 (the queue or null), the framework getter
// 0x1ae18d, WithLevelOfGround 0x7ddd90, SkySampleKey 0x3a97d0, and cAnimatable's ReadFromStream 0x271dc0, WriteToStream
// 0x274520 and ObjectRemoved 0x272210 (each notes `this` against the object and answers a planted byte). The game's
// operator new / delete (0x824632 / 0x824624) are patched to ours (long names in the original's strings).
// Each case notes the answer's low byte, the tape position, every fake's count, the handler's entries and current set,
// each set's word and pairs, and the call counts.
//
// Narrowings (docs/subsystems/animation.md, lane 261128a):
//   - ReadFromStream: in case 0 a record that passes the checks (and cAnimatable's part) always finds a handler written
//     by the queue; case 4 reads such a record without one (queue present and FindHandler finding none, or no queue),
//     which runs the sets and pairs and then faults on the handler at the end (ORIGINAL-BUG in the source): both sides
//     must fault, after the same reads and calls. A word read past the tape's end is written 0 (a real stream leaves
//     it, and the original then reads its uninitialised local).
//   - FindHandler / FindExtension answering true have written their out (read unchecked, as a QueryInterface).
//   - The state service and world DB cells are non-null (lazily fetched otherwise); the framework always makes a set.
//   - The answers are bools in al: compared by their low byte.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cLightingManager.h"
#include "sg/cLocomotable.h"
#include "world/WorldHeights.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using LA = nTSSG::cLocomotableClassAdapters;
using AA = nTSSG::animatable_faces::cAnimatableAdapters;

struct At {
    unsigned slot;
    Slot s;
};
template <size_t N, size_t K> constexpr std::array<Slot, N> Plain(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
constexpr const char *kDeclared = drawfx::kTestTable;
constexpr Slot kAddRef{0, Ret::Int, true, "AddRef", ""};
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};

// cLocomotable's primary (70 slots).
constexpr At kPrimaryAt[] = {{12, {1, Ret::Int, true, "GetSkySampleKey", "a"}},
                             {49, {3, Ret::Int, true, "EndStep", "auu"}},
                             {50, {5, Ret::Int, true, "EndPose", "ufuua"}}};
constexpr auto kPrimarySlots = Plain<70>(kPrimaryAt);
constexpr drawfx::Iface kPrimary{"cLocomotable", 70, kPrimarySlots.data(), false, kDeclared};
// cIObject (135 slots).
constexpr At kIObjectAt[] = {{24, {3, Ret::Int, true, "FindExtension", "uaa"}},
                          {44, {3, Ret::Int, true, "MakeIterator44", "aua"}},
                          {72, {1, Ret::Int, true, "GetBoundBox", "a"}},
                          {120, {0, Ret::Int, true, "GetOwner", ""}}};
constexpr auto kFaceSlots = Plain<135>(kIObjectAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
// ifaces::cTSObject (93 slots used).
constexpr At kOwnerAt[] = {{71, {0, Ret::Int, true, "GetLinkedObject", ""}}, {92, {0, Ret::Int, true, "GetName", ""}}};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
// A counted base (the virtual-base cIGZUnknown of the based objects).
constexpr At kBaseAt[] = {{1, kAddRef}, {2, kRelease}};
constexpr auto kBaseSlots = Plain<3>(kBaseAt);
constexpr drawfx::Iface kBase{"cIGZUnknown", 3, kBaseSlots.data(), false, kDeclared};
// A resource's base (cISGResource, 18 slots): 17 GetName.
constexpr At kResBaseAt[] = {{1, kAddRef}, {2, kRelease}, {17, {0, Ret::Int, true, "GetName", ""}}};
constexpr auto kResBaseSlots = Plain<18>(kResBaseAt);
constexpr drawfx::Iface kResBase{"cISGResource", 18, kResBaseSlots.data(), false, kDeclared};
// cIChoreoQueue (84 slots).
constexpr At kQueueAt[] = {{59, {3, Ret::Int, true, "FindHandler", "uau"}}};
constexpr auto kQueueSlots = Plain<84>(kQueueAt);
constexpr drawfx::Iface kQueue{"cIChoreoQueue", 84, kQueueSlots.data(), false, kDeclared};
// cIChoreoHandlerLoco (8 slots).
constexpr At kHandlerAt[] = {{0, {1, Ret::Int, true, "SetLocoSet", "a"}},     {1, {1, Ret::Int, true, "PushEntry", "a"}},
                             {2, {1, Ret::Int, true, "RemoveEntryAt", "u"}},  {3, {0, Ret::Int, true, "LocoSet", ""}},
                             {4, {1, Ret::Int, true, "EntryAt", "u"}},        {6, {1, Ret::Int, true, "IndexOfEntry", "a"}},
                             {7, {0, Ret::Int, true, "EntryCount", ""}}};
constexpr auto kHandlerSlots = Plain<8>(kHandlerAt);
constexpr drawfx::Iface kHandler{"cIChoreoHandlerLoco", 8, kHandlerSlots.data(), false, kDeclared};
// cILocoSet (18 slots).
constexpr At kSetAt[] = {{0, {1, Ret::Int, true, "SetWord", "u"}},  {1, {2, Ret::Int, true, "Add", "af"}},
                         {4, {0, Ret::Int, true, "GetWord", ""}},   {5, {1, Ret::Int, true, "At", "u"}},
                         {6, {1, Ret::Float, true, "ValueAt", "u"}}, {14, {0, Ret::Int, true, "Count", ""}}};
constexpr auto kSetSlots = Plain<18>(kSetAt);
constexpr drawfx::Iface kSet{"cILocoSet", 18, kSetSlots.data(), false, kDeclared};
// cIAnimResource (45 slots).
constexpr At kResAt[] = {{38, {0, Ret::Int, true, "Kind", ""}}, {44, {0, Ret::Float, true, "Time", ""}}};
constexpr auto kResSlots = Plain<45>(kResAt);
constexpr drawfx::Iface kRes{"cIAnimResource", 45, kResSlots.data(), false, kDeclared};
// cIGZCOM (4 slots), the state service (27), the world DB (40), cIPartitionManager (81).
constexpr At kComAt[] = {{3, {3, Ret::Int, true, "GetClassObject", "uua"}}};
constexpr auto kComSlots = Plain<4>(kComAt);
constexpr drawfx::Iface kCom{"cIGZCOM", 4, kComSlots.data(), false, kDeclared};
constexpr At kStateAt[] = {{26, {3, Ret::Int, true, "FindResource", "sau"}}};
constexpr auto kStateSlots = Plain<27>(kStateAt);
constexpr drawfx::Iface kState{"SGSystemService", 27, kStateSlots.data(), false, kDeclared};
constexpr At kWorldAt[] = {{39, {0, Ret::Int, true, "GetPartitions", ""}}};
constexpr auto kWorldSlots = Plain<40>(kWorldAt);
constexpr drawfx::Iface kWorld{"cIWorldDB", 40, kWorldSlots.data(), false, kDeclared};
constexpr At kPartsAt[] = {{80, {3, Ret::Int, true, "GetLevelAt", "F3uu"}}};
constexpr auto kPartsSlots = Plain<81>(kPartsAt);
constexpr drawfx::Iface kParts{"cIPartitionManager", 81, kPartsSlots.data(), false, kDeclared};
// cISceneNodeIterator (7 slots) and the renderable nodes (82 slots).
constexpr At kIterAt[] = {{1, kAddRef},
                          {2, kRelease},
                          {4, {1, Ret::Int, true, "IsEqual", "a"}},
                          {5, {0, Ret::Int, true, "Get", ""}},
                          {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kIterSlots = Plain<7>(kIterAt);
constexpr drawfx::Iface kIter{"cISceneNodeIterator", 7, kIterSlots.data(), false, kDeclared};
constexpr At kNodeAt[] = {{81, {1, Ret::Int, true, "SetLayerTag", "u"}}};
constexpr auto kNodeSlots = Plain<82>(kNodeAt);
constexpr drawfx::Iface kNode{"cIRenderableNode", 82, kNodeSlots.data(), false, kDeclared};
// The streams (16 slots).
constexpr At kInAt[] = {{8, {1, Ret::Int, true, "GetSint32", "a"}},
                        {9, {1, Ret::Int, true, "GetUint32", "a"}},
                        {12, {1, Ret::Int, true, "GetFloat32", "a"}},
                        {15, {1, Ret::Int, true, "GetGZStr", "a"}}};
constexpr auto kInSlots = Plain<16>(kInAt);
constexpr drawfx::Iface kIn{"cIGZIStream", 16, kInSlots.data(), false, kDeclared};
constexpr At kOutAt[] = {{8, {1, Ret::Int, true, "SetSint32", "u"}},
                         {9, {1, Ret::Int, true, "SetUint32", "u"}},
                         {12, {1, Ret::Int, true, "SetFloat32", "f"}},
                         {14, {1, Ret::Int, true, "SetRZCharStr", "s"}},
                         {15, {1, Ret::Int, true, "SetGZStr", "S"}}};
constexpr auto kOutSlots = Plain<16>(kOutAt);
constexpr drawfx::Iface kOut{"cIGZOStream", 16, kOutSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x37c;
constexpr uint32_t kAggregateAt = 0x354, kFaceAt = 0x35c;
constexpr uint32_t kStateCell = 0x10cc458, kWorldCell = 0x10cc45c;
constexpr uint32_t kSets = 14, kResources = 4, kOwners = 2, kNodes = 4, kMaxEntries = 16, kMaxPairs = 8;

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[5];
};
struct Based {
    void *face;
    const int32_t *vbptr;
    void *base;
    int32_t vbtable[2];
};
struct Pair {
    uint32_t resource; // an index into the resources, or 0xff.. for a pointer from elsewhere
    uint32_t value;    // float bits
};
struct SetState {
    uint32_t word;
    unsigned pairs;
    Pair pair[kMaxPairs];
};
struct Token {
    uint32_t word;
    std::string text;
    bool keep;
};

struct World {
    Object object;
    Based queue, handler, sets[kSets], resources[kResources];
    Fake primary, face, queueFace, queueBase, handlerFace, handlerBase, com, state, world, parts, in, out;
    Fake owners[kOwners], setFaces[kSets], setBases[kSets], resFaces[kResources], resBases[kResources], iters[3],
        nodes[kNodes];
    // the handler
    unsigned entries[kMaxEntries], entryCount;
    int loco; // -1 none, else a set index
    // sets
    SetState set[kSets];
    unsigned nextSet; // the framework's next
    unsigned frameworkCalls;
    // the state service
    int plan[32]; // -2 nothing, -1 null, else a resource
    unsigned stateCalls;
    // queue / extension answers: 0 false and nothing written, 1 false but written, 2 true and written
    int extensionMode, handlerMode;
    bool queuePresent;
    uint8_t animAnswer;
    // the walk
    unsigned walkCount, cursor;
    int32_t ground[3];
    float box[6];
};
World gw;

std::vector<Token> gTape;
size_t gPosition;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
uint32_t *Out(uint32_t word) { return reinterpret_cast<uint32_t *>(uintptr_t(word)); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
const float kNaN = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
float AnyFloat(std::mt19937 &rng)
{
    static const float kFloats[] = {0.0f, -0.0f, 1.0f, 1.0f, 0.5f, 2.0f, -1.0f, 100.0f, 1e-30f, kNaN, kInf, -kInf};
    return rng() % 6 ? kFloats[rng() % std::size(kFloats)] : float(int32_t(rng() % 2001) - 1000) / 64.0f;
}
uint32_t AnyWord(std::mt19937 &rng)
{
    static const uint32_t kWords[] = {0, 1, 2, 0x7fffffffu, 0x80000000u, 0xffffffffu, 0xfffffffeu};
    return rng() % 3 ? kWords[rng() % std::size(kWords)] : uint32_t(rng());
}

int SetOf(uint32_t face)
{
    for (unsigned i = 0; i < kSets; ++i)
        if (face == drawfx::P(&gw.sets[i].face)) return int(i);
    return -1;
}
int ResourceOf(uint32_t face)
{
    for (unsigned i = 0; i < kResources; ++i)
        if (face == drawfx::P(&gw.resources[i].face)) return int(i);
    return -1;
}
uint32_t SetFace(unsigned i) { return drawfx::P(&gw.sets[i].face); }

// ---- the streams ----
const Token *Take()
{
    if (gPosition >= gTape.size()) {
        ++gPosition;
        return nullptr;
    }
    return &gTape[gPosition++];
}
uint32_t GetWord(Fake &, const uint32_t *a)
{
    const Token *t = Take();
    if (t && t->keep) return 0;
    *Out(a[0]) = t ? t->word : 0u; // the narrowing: past the end, 0
    return t != nullptr;
}
uint32_t GetText(Fake &, const uint32_t *a)
{
    const Token *t = Take();
    if (!t || t->keep) return 0;
    using FromChar = void(__thiscall *)(void *, const char *);
    void *const s = reinterpret_cast<void *>(uintptr_t(a[0]));
    (*reinterpret_cast<FromChar *const *>(s))[4](s, t->text.c_str());
    return 1;
}

// ---- the handlers ----
uint32_t SkyKey(Fake &self, const uint32_t *a)
{
    if (self.value[2]) *Out(a[0]) = self.value[0];
    return self.value[1];
}
uint32_t FindExtension(Fake &self, const uint32_t *a)
{
    if (gw.extensionMode) {
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.queue.face;
        ++gw.queueBase.refs;
    }
    return self.value[0];
}
uint32_t FindHandler(Fake &self, const uint32_t *a)
{
    if (gw.handlerMode) {
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.handler.face;
        ++gw.handlerBase.refs;
    }
    return self.value[0];
}
uint32_t BoundBox(Fake &, const uint32_t *a)
{
    std::memcpy(Out(a[0]), gw.box, sizeof(gw.box));
    return a[0];
}
uint32_t MakeIterator(Fake &, const uint32_t *a)
{
    const uint32_t *filter = Out(a[2]);
    drawfx::Note("filter", {filter[0], filter[1], filter[2]});
    uint32_t *out = Out(a[0]);
    for (unsigned k = 0; k < 3; ++k) {
        out[k] = drawfx::P(&gw.iters[k]);
        ++gw.iters[k].refs;
    }
    gw.cursor = 0;
    return a[0];
}
uint32_t IterEqual(Fake &self, const uint32_t *a)
{
    if (&self != &gw.iters[0] || a[0] != drawfx::P(&gw.iters[2])) drawfx::gErrors.emplace_back("IsEqual off the range");
    return (self.value[0] & ~0xffu) | (gw.cursor >= gw.walkCount);
}
uint32_t IterGet(Fake &, const uint32_t *) { return drawfx::P(&gw.nodes[gw.cursor % kNodes]); }
uint32_t IterNext(Fake &, const uint32_t *)
{
    ++gw.cursor;
    return 0;
}
uint32_t SetLocoSet(Fake &, const uint32_t *a)
{
    gw.loco = a[0] ? SetOf(a[0]) : -1;
    if (a[0] && gw.loco < 0) drawfx::gErrors.emplace_back("SetLocoSet of no set");
    return 0;
}
uint32_t PushEntry(Fake &, const uint32_t *a)
{
    const int s = SetOf(a[0]);
    if (s < 0 || gw.entryCount >= kMaxEntries) {
        drawfx::gErrors.emplace_back("PushEntry of no set, or too many");
        return 0;
    }
    gw.entries[gw.entryCount++] = unsigned(s);
    ++gw.setBases[s].refs;
    return 0;
}
uint32_t RemoveEntryAt(Fake &, const uint32_t *a)
{
    if (a[0] >= gw.entryCount) {
        drawfx::gErrors.emplace_back("RemoveEntryAt past the entries");
        return 0;
    }
    --gw.setBases[gw.entries[a[0]]].refs;
    for (unsigned i = a[0]; i + 1 < gw.entryCount; ++i) gw.entries[i] = gw.entries[i + 1];
    --gw.entryCount;
    return 0;
}
uint32_t LocoSet(Fake &, const uint32_t *) { return gw.loco < 0 ? 0u : SetFace(unsigned(gw.loco)); }
uint32_t EntryAt(Fake &, const uint32_t *a)
{
    if (a[0] >= gw.entryCount) {
        drawfx::gErrors.emplace_back("EntryAt past the entries");
        return 0;
    }
    return SetFace(gw.entries[a[0]]);
}
uint32_t IndexOfEntry(Fake &, const uint32_t *a)
{
    for (unsigned i = 0; i < gw.entryCount; ++i)
        if (SetFace(gw.entries[i]) == a[0]) return i;
    return 0xffffffffu;
}
uint32_t EntryCount(Fake &, const uint32_t *) { return gw.entryCount; }

SetState &StateOf(Fake &self) { return gw.set[&self - gw.setFaces]; }
uint32_t SetWord(Fake &self, const uint32_t *a)
{
    StateOf(self).word = a[0];
    return 0;
}
uint32_t AddPair(Fake &self, const uint32_t *a)
{
    SetState &s = StateOf(self);
    const int r = ResourceOf(a[0]);
    if (r < 0 || s.pairs >= kMaxPairs) {
        drawfx::gErrors.emplace_back("Add of no resource, or too many");
        return 0;
    }
    s.pair[s.pairs++] = {uint32_t(r), a[1]};
    ++gw.resBases[r].refs;
    return 0;
}
uint32_t GetSetWord(Fake &self, const uint32_t *) { return StateOf(self).word; }
uint32_t PairAt(Fake &self, const uint32_t *a)
{
    SetState &s = StateOf(self);
    if (a[0] >= s.pairs) {
        drawfx::gErrors.emplace_back("At past the pairs");
        return 0;
    }
    return drawfx::P(&gw.resources[s.pair[a[0]].resource].face);
}
uint32_t ValueAt(Fake &self, const uint32_t *a)
{
    SetState &s = StateOf(self);
    if (a[0] >= s.pairs) {
        drawfx::gErrors.emplace_back("ValueAt past the pairs");
        return 0;
    }
    return s.pair[a[0]].value;
}
uint32_t PairCount(Fake &self, const uint32_t *) { return StateOf(self).pairs; }

uint32_t GetClassObject(Fake &self, const uint32_t *a)
{
    ++gw.frameworkCalls;
    if (gw.nextSet >= kSets) {
        drawfx::gErrors.emplace_back("the set pool ran out");
        return 0;
    }
    const unsigned s = gw.nextSet++;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gw.sets[s].face;
    ++gw.setBases[s].refs;
    return self.value[0];
}
uint32_t FindResource(Fake &self, const uint32_t *a)
{
    const int pick = gw.plan[gw.stateCalls++ % std::size(gw.plan)];
    if (pick == -1) *reinterpret_cast<void **>(uintptr_t(a[1])) = nullptr;
    if (pick >= 0) {
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.resources[pick].face;
        ++gw.resBases[pick].refs;
    }
    return self.value[0];
}

// ---- stand-ins (both sides) ----
uint32_t FromObject(const void *p) { return uint32_t(drawfx::P(p) - drawfx::P(gw.object.bytes)); }
const char *__cdecl StandNodeTag(void *node)
{
    drawfx::Note("node tag of", FromObject(node));
    return "tag";
}
void *__cdecl StandAnimatedFace(void *node)
{
    drawfx::Note("animated face of", FromObject(node));
    return gw.queuePresent ? &gw.queue.face : nullptr;
}
void *__cdecl StandFramework() { return &gw.com; }
int32_t *__cdecl StandGround(int32_t *out, const float *in)
{
    drawfx::Note("ground of", {Bits(in[0]), Bits(in[1]), Bits(in[2])});
    std::memcpy(out, gw.ground, sizeof(gw.ground));
    return out;
}
int32_t __cdecl StandSky(int32_t sample)
{
    drawfx::Note("sky sample", uint32_t(sample));
    return sample * 7 + 3;
}
uint8_t __fastcall StandAnimRead(void *object, void *, ifaces::cIGZIStream *stream)
{
    drawfx::Note("cAnimatable read", {FromObject(object), drawfx::Ptr(stream), uint32_t(gPosition)});
    return gw.animAnswer;
}
uint8_t __fastcall StandAnimWrite(void *object, void *, ifaces::cIGZOStream *stream)
{
    drawfx::Note("cAnimatable write", {FromObject(object), drawfx::Ptr(stream)});
    return gw.animAnswer;
}
uint8_t __fastcall StandAnimRemoved(void *face, void *, ifaces::cTSObject *object)
{
    drawfx::Note("cAnimatable removed", {FromObject(face), uint32_t(drawfx::P(object))});
    return gw.animAnswer;
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void Embed(Based &b, Fake &face, Fake &base)
{
    b.vbtable[0] = -4;
    b.vbtable[1] = 4;
    b.vbptr = b.vbtable;
    face.Embed(&b.face);
    base.Embed(&b.base);
}

void Build(uint32_t, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    std::memset(w.entries, 0, sizeof(w.entries));
    std::memset(w.set, 0, sizeof(w.set));
    std::memset(w.plan, 0, sizeof(w.plan));
    w.entryCount = w.nextSet = w.frameworkCalls = w.stateCalls = w.walkCount = w.cursor = 0;
    w.loco = -1;
    gTape.clear();
    gPosition = 0;
    uint32_t id = 100;
    w.primary.Reset<kPrimary>(id++);
    w.face.Reset<kFace>(id++);
    w.queueFace.Reset<kQueue>(id++);
    w.queueBase.Reset<kBase>(id++);
    w.handlerFace.Reset<kHandler>(id++);
    w.handlerBase.Reset<kBase>(id++);
    w.com.Reset<kCom>(id++);
    w.state.Reset<kState>(id++);
    w.world.Reset<kWorld>(id++);
    w.parts.Reset<kParts>(id++);
    w.in.Reset<kIn>(id++);
    w.out.Reset<kOut>(id++);
    for (Fake &f : w.owners) f.Reset<kOwner>(id++);
    for (Fake &f : w.setFaces) f.Reset<kSet>(id++);
    for (Fake &f : w.setBases) f.Reset<kBase>(id++);
    for (Fake &f : w.resFaces) f.Reset<kRes>(id++);
    for (Fake &f : w.resBases) f.Reset<kResBase>(id++);
    for (Fake &f : w.iters) f.Reset<kIter>(id++);
    for (Fake &f : w.nodes) f.Reset<kNode>(id++);
    drawfx::AddRange(&w.object, sizeof(w.object), 0x7e000000u);
    drawfx::AddRange(w.sets, sizeof(w.sets), 0x7e100000u);
    drawfx::AddRange(w.resources, sizeof(w.resources), 0x7e200000u);
    drawfx::AddRange(&w.queue, sizeof(w.queue), 0x7e300000u);
    drawfx::AddRange(&w.handler, sizeof(w.handler), 0x7e400000u);

    // the object: vbptr at +4, faces embedded
    Object &o = w.object;
    o.vbtable[0] = -4;
    o.vbtable[1] = 0x350;
    o.vbtable[2] = 0x358;
    o.vbtable[3] = 0x364;
    o.vbtable[4] = 0x370;
    w.primary.Embed(o.bytes);
    w.face.Embed(o.bytes + kFaceAt);
    Embed(w.queue, w.queueFace, w.queueBase);
    Embed(w.handler, w.handlerFace, w.handlerBase);
    for (unsigned i = 0; i < kSets; ++i) Embed(w.sets[i], w.setFaces[i], w.setBases[i]);
    for (unsigned i = 0; i < kResources; ++i) Embed(w.resources[i], w.resFaces[i], w.resBases[i]);

    w.primary.On(12, SkyKey);
    w.face.On(24, FindExtension);
    w.face.On(44, MakeIterator);
    w.face.On(72, BoundBox);
    w.queueFace.On(59, FindHandler);
    w.handlerFace.On(0, SetLocoSet);
    w.handlerFace.On(1, PushEntry);
    w.handlerFace.On(2, RemoveEntryAt);
    w.handlerFace.On(3, LocoSet);
    w.handlerFace.On(4, EntryAt);
    w.handlerFace.On(6, IndexOfEntry);
    w.handlerFace.On(7, EntryCount);
    for (Fake &f : w.setFaces) {
        f.On(0, SetWord);
        f.On(1, AddPair);
        f.On(4, GetSetWord);
        f.On(5, PairAt);
        f.On(6, ValueAt);
        f.On(14, PairCount);
    }
    w.com.On(3, GetClassObject);
    w.state.On(26, FindResource);
    w.world.Returns(39, drawfx::P(&w.parts));
    w.in.On(8, GetWord);
    w.in.On(9, GetWord);
    w.in.On(12, GetWord);
    w.in.On(15, GetText);
    w.iters[0].On(4, IterEqual);
    w.iters[0].On(5, IterGet);
    w.iters[0].On(6, IterNext);
    cells.Set(kStateCell, drawfx::P(&w.state));
    cells.Set(kWorldCell, drawfx::P(&w.world));
}

// The common planting: the object's words, the owners, the handler's entries, the sets and the resources.
void Fill(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 8; at < kObjectSize; at += 4)
        if (at != kAggregateAt && at != kFaceAt) At32<uint32_t>(o, at) = Word(rng);
    At32<const int32_t *>(o, 4) = o.vbtable;

    const unsigned ownerPick = rng() % (kOwners + 1);
    w.face.Returns(120, ownerPick < kOwners ? drawfx::P(&w.owners[ownerPick]) : 0u);
    for (unsigned i = 0; i < kOwners; ++i) {
        w.owners[i].Returns(71, rng() % 2 ? drawfx::P(&w.owners[(i + 1) % kOwners]) : 0u);
        w.owners[i].Returns(92, Word(rng));
    }

    // the handler's entries: sets[0..n-1]
    w.entryCount = rng() % 7;
    if (rng() % 4 == 0) w.entryCount = 2 + rng() % 2; // the fixed entries' boundary
    for (unsigned i = 0; i < w.entryCount; ++i) w.entries[i] = i;
    w.nextSet = w.entryCount;
    const unsigned locoPick = rng() % 4;
    w.loco = locoPick == 0 || !w.entryCount ? (rng() % 2 ? -1 : int(kSets - 1)) : int(rng() % w.entryCount);
    for (unsigned i = 0; i < kSets; ++i) {
        SetState &s = w.set[i];
        const unsigned r = rng() % 5;
        s.word = r == 0 ? 0u : r == 1 ? 0xffffffffu : r == 2 ? 0x80000000u : r == 3 ? 1u : Word(rng);
        s.pairs = rng() % 4;
        for (unsigned j = 0; j < s.pairs; ++j) s.pair[j] = {uint32_t(rng() % kResources), Bits(AnyFloat(rng))};
    }
    static const char *const kResNames[] = {"walk_a", "", "a_rather_long_cycle_name_for_the_string", "run"};
    for (unsigned i = 0; i < kResources; ++i) {
        const unsigned k = rng() % 4;
        w.resFaces[i].Returns(38, k == 0 ? 0u : k == 3 ? Word(rng) : 100u);
        static const float kTimes[] = {0.0f, -0.0f, 1.0f, -1.0f, 1e-30f, kNaN, 0.25f};
        w.resFaces[i].ReturnsFloat(44, kTimes[rng() % std::size(kTimes)]);
        w.resBases[i].Returns(17, rng() % 5 ? reinterpret_cast<const void *>(kResNames[rng() % 4]) : nullptr);
    }
    w.com.value[0] = ByteWord(rng, AnyBool(rng));
    w.state.value[0] = Word(rng);
    for (int &p : w.plan) {
        const unsigned r = rng() % 6;
        p = r == 0 ? -2 : r == 1 ? -1 : int(rng() % kResources);
    }

    // queue and handler answers: a true answer has written its out (the narrowing)
    w.queuePresent = rng() % 4 != 0;
    w.extensionMode = rng() % 3;
    w.face.value[0] = ByteWord(rng, w.extensionMode == 2 ? (rng() % 4 ? 1u : uint32_t(1 + rng() % 255)) : 0u);
    w.handlerMode = rng() % 3;
    w.queueFace.value[0] = ByteWord(rng, w.handlerMode == 2 ? (rng() % 4 ? 1u : uint32_t(1 + rng() % 255)) : 0u);
    w.animAnswer = rng() % 5 ? uint8_t(1 + rng() % 255) : 0;
}

// ReadFromStream's tape, as 0x286530 reads it; now and then wrong, kept or cut short.
void WriteTape(std::mt19937 &rng)
{
    gTape.clear();
    gPosition = 0;
    auto put = [](uint32_t word) { gTape.push_back({word, std::string(), false}); };
    auto keep = [] { gTape.push_back({0, std::string(), true}); };
    const uint32_t r0 = rng() % 8;
    put(r0 ? nTSSG::cLocomotable::kClassId : rng() % 2 ? nTSSG::cLocomotable::kClassId + 1 : Word(rng));
    const uint32_t r1 = rng() % 8;
    put(r1 ? 4u : rng() % 2 ? 3u + 2u * (rng() % 2) : Word(rng));
    static const char *const kTypes[] = {"cLocomotable", "", "cLocomotable_with_a_long_type_name"};
    gTape.push_back({0, kTypes[rng() % 3], false});
    const uint32_t c = rng() % 6;
    put(c == 0 ? 0xffffffffu : c == 1 ? Word(rng) : rng() % 10);
    const uint32_t n = rng() % 10;
    const int32_t count = n == 0 ? -1 : n == 1 ? int32_t(0x80000000u) : int32_t(rng() % 7);
    put(uint32_t(count));
    static const char *const kNames[] = {"walk_a", "", "a_rather_long_cycle_name_for_the_string", "run", "x"};
    for (int32_t i = 0; i < count; ++i) {
        put(AnyWord(rng));
        uint32_t pairs = rng() % 4;
        if (rng() % 8 == 0) {
            keep();
            pairs = gw.set[gw.entryCount + unsigned(i)].pairs; // the new set's own count is used instead
        } else {
            put(pairs);
        }
        for (uint32_t j = 0; j < pairs; ++j) {
            if (rng() % 8 == 0) keep();
            else gTape.push_back({0, kNames[rng() % std::size(kNames)], false});
            if (rng() % 8 == 0) keep();
            else put(Bits(AnyFloat(rng)));
        }
    }
    if (rng() % 8 == 0 && !gTape.empty()) gTape.resize(rng() % gTape.size());
}

void NoteWorld(uint32_t answer)
{
    World &w = gw;
    drawfx::Note("answer", {answer & 0xff, uint32_t(gPosition)});
    drawfx::Call c;
    c.note = "counts";
    for (const Fake *f : {&w.queueBase, &w.handlerBase}) c.words.push_back(uint32_t(f->refs));
    for (const Fake &f : w.setBases) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.resBases) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.iters) c.words.push_back(uint32_t(f.refs));
    c.words.push_back(w.frameworkCalls);
    c.words.push_back(w.stateCalls);
    c.words.push_back(w.nextSet);
    drawfx::gLog.push_back(std::move(c));
    drawfx::Call h;
    h.note = "handler";
    h.words.push_back(uint32_t(w.loco));
    for (unsigned i = 0; i < w.entryCount; ++i) h.words.push_back(w.entries[i]);
    drawfx::gLog.push_back(std::move(h));
    for (unsigned i = 0; i < kSets; ++i) {
        drawfx::Call s;
        s.note = "set";
        s.words.push_back(i);
        s.words.push_back(w.set[i].word);
        for (unsigned j = 0; j < w.set[i].pairs; ++j) {
            s.words.push_back(w.set[i].pair[j].resource);
            s.words.push_back(w.set[i].pair[j].value);
        }
        drawfx::gLog.push_back(std::move(s));
    }
}

using StreamFn = uint32_t(__fastcall *)(void *, void *, void *);
using RemovedFn = uint32_t(__fastcall *)(void *, void *, uint32_t);
using V0 = void(__fastcall *)(void *, void *);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

// ReadFromStream with an access violation caught (no C++ objects here): a record read without a handler runs its sets
// and pairs, then faults on the unchecked handler at the end (the ORIGINAL-BUG in the source), on both sides.
uint32_t GuardedRead(StreamFn fn, void *object, void *stream, bool *faulted)
{
    __try {
        return fn(object, nullptr, stream);
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                                  : EXCEPTION_CONTINUE_SEARCH) {
        *faulted = true;
        return 0xfa;
    }
}

constexpr unsigned kCases = 5;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng);
    void *const object = w.object.bytes;
    uint32_t answer = 0;
    switch (which) {
    case 0: {
        WriteTape(rng);
        // the narrowing (ORIGINAL-BUG in the source): a record that passes the checks finds a handler
        const bool passes = gTape.size() >= 2 && gTape[0].word == nTSSG::cLocomotable::kClassId && gTape[1].word == 4 &&
                            w.animAnswer != 0;
        if (passes) {
            w.queuePresent = true;
            if (!w.handlerMode) w.handlerMode = 1 + rng() % 2;
            w.queueFace.value[0] = ByteWord(rng, w.handlerMode == 2 ? 1u : 0u);
        }
        answer = Body<StreamFn>(original, 0x286530, &LA::ReadFromStream)(object, nullptr, &w.in);
        break;
    }
    case 1: answer = Body<StreamFn>(original, 0x287820, &LA::WriteToStream)(object, nullptr, &w.out); break;
    case 2: {
        if (rng() % 2) { // half the runs reach the handler's entries (the extension and the handler found)
            w.extensionMode = 2;
            w.face.value[0] = ByteWord(rng, 1u);
            w.handlerMode = 2;
            w.queueFace.value[0] = ByteWord(rng, 1u);
        }
        const unsigned r = rng() % 5;
        const uint32_t arg = r == 0 ? 0u : r == 1 ? w.face.ret[120] : r == 2 ? drawfx::P(&w.owners[rng() % kOwners])
                                                                          : r == 3 ? 0u : Word(rng) | 1u;
        answer = Body<RemovedFn>(original, 0x287050, &LA::ObjectRemoved)(w.object.bytes + kAggregateAt, nullptr, arg);
        break;
    }
    case 3: {
        w.primary.value[0] = Word(rng);
        w.primary.value[1] = ByteWord(rng, AnyBool(rng));
        w.primary.value[2] = rng() % 2;
        w.walkCount = rng() % (kNodes + 1);
        w.iters[0].value[0] = Word(rng);
        for (int32_t &g : w.ground) g = int32_t(rng() % 64) - 8;
        for (float &f : w.box) f = AnyFloat(rng);
        w.parts.Returns(80, Word(rng));
        Body<V0>(original, 0x287cc0, &LA::UpdateLayerTags)(w.object.bytes + kFaceAt, nullptr);
        break;
    }
    case 4: {
        // a record that passes the checks, read without a loco handler: the queue present with FindHandler finding
        // none, or no queue at all. The sets are made and their pairs read, nothing pushed or looked up, then both
        // sides fault on the handler at the end.
        WriteTape(rng);
        while (gTape.size() < 2) gTape.push_back({0, std::string(), false});
        gTape[0] = {nTSSG::cLocomotable::kClassId, std::string(), false};
        gTape[1] = {4u, std::string(), false};
        if (!w.animAnswer) w.animAnswer = uint8_t(1 + rng() % 255);
        w.handlerMode = 0;
        w.queueFace.value[0] = ByteWord(rng, 0u);
        bool faulted = false;
        answer = GuardedRead(Body<StreamFn>(original, 0x286530, &LA::ReadFromStream), object, &w.in, &faulted);
        drawfx::Note("faulted", {uint32_t(faulted), uint32_t(w.queuePresent)});
        break;
    }
    }
    NoteWorld(answer);
}

} // namespace

// Verifies (lane 261128a): cLocomotable's ReadFromStream 0x286530, WriteToStream 0x287820, ObjectRemoved 0x287050 and
// UpdateLayerTags 0x287cc0.
DIFF_TEST(SG_LocomotablePersist, 0x286530)
{
    gCtx = &ctx;
    shape::StandIn nodeTag{0xae7900u, &nGZSceneGraph::GetNodeTag, &StandNodeTag};
    shape::StandIn animated{0xae1ed0u, &nGZSceneGraph::AnimatedFaceOf, &StandAnimatedFace};
    shape::StandIn framework{0x1ae18du, &GZCOM, &StandFramework};
    shape::StandIn ground{0x7ddd90u, &worldheights::WithLevelOfGround, &StandGround};
    shape::StandIn sky{0x3a97d0u, &nTSSG::SkySampleKey, &StandSky};
    shape::StandIn animRead{0x271dc0u, &AA::ReadFromStream, &StandAnimRead};
    shape::StandIn animWrite{0x274520u, &AA::WriteToStream, &StandAnimWrite};
    shape::StandIn animRemoved{0x272210u, &AA::ObjectRemoved, &StandAnimRemoved};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cLocomotable persist", kCases * 400,
                     [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kCases);
                         if (!original) ++reached[which];
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}
