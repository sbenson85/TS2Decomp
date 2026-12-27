// nTSSG::cObject's WriteToStream (primary slot 4 / cIObject slot 100, 0x264930; lane 261126ab, src/sg/cObjectStream.cpp)
// against the original, called directly on an object both sides build alike, writing to a stream fake that logs every
// value in order.
//
// The stream (cIGZOStream fake): SetSint32 (8), SetUint32 (9), SetFloat32 (12) log the word, SetRZCharStr (14) the
// text, SetGZStr (15) the text (through the string's slots 6 / 7) and whether the string has the game's cRZString vtable
// and its count.
// The object: 0x180 bytes laid out as cObject (sg/cObject.h cObjectMembers): its vbptr at +4 ({-4, 0x138, 0x140}), the
// cIObject face fake at +0x144, a real cRZString model name at +0x9c; every other word random.
// The face: GetLocalTransform (53: writes a different transform on each call into its hidden result and returns it),
// slot 44 (writes a counted scene-node iterator range over 0-3 morph nodes, begin and end sometimes null; the filter's
// three words noted).
// Stand-ins (both sides; each ours): GetNodeTag 0xae7900 (notes the node, a tag drawn per node), NextSkinExtension
// 0xaea060 (0-3 skin fakes in order; notes the node and the previous skin), GZCOM 0x1ae18d (the
// framework fake: GetClassObject writes the bone traversal, counted).
// The skins: GetName (13), GetWord (14), GetMappedName / GetMappedKey (16 / 17: a text by index), GetNameMapCount (18:
// -1 to 2). The traversal (3, 16, 17 logged; 22 Count 0-3; 21 At a bone node fake, whose slot 53 writes a transform).
// The morph nodes: slot 51 writes a counted iterator range over 0-4 drawn (channel, morph) names (begin and end sometimes
// null), whose slot 5 writes a decoy into its argument and returns the world's name; slot 10 (the event, its id and
// index logged; the event's vtable noted) writes a drawn weight, or (not on a case's first call) leaves it. The names
// are drawn from case variants so that pairs repeat exactly, by case only, and by one name only. The game's operator new
// / delete (0x824632 / 0x824624) are patched to ours. Each case notes every fake's count and the object's words.
//
// Narrowings (docs/subsystems/scenegraph.md, lane 261126ab):
//   - GetClassObject writes the traversal (the original uses it unchecked); slots 44 / 51 write the cursor (its
//     IsEqual is called unchecked); GetNodeTag answers a text (both sides build a string from it unchecked);
//   - the first slot 10 call of a case writes the weight: before it the original's event holds a stale stack word
//     (undetermined); later calls may leave the previous weight, which both sides then write again.
//   - (lane 261209n) the event (nGZEvent::cFloatEvent, vtable 0xdb07f4 or our vtable pair) and the node filter
//     (cBranchNodesMaskBitAndIIDFilter, vtable 0xe7cf60 or its owned copy ts2_rva_e7cf60) carry our own vtable words:
//     their notes accept either; the event's value starts at 0 in ours (stack garbage in the original, undetermined:
//     covered by the first-call-writes narrowing above).
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "sgfx.h"

#include "game/game.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cObject.h"
#include "gz/cFloatEvents.h"
#include "misc/SmallVirtuals.h"
#include "sg/cObjectStream.h"
#include "sg/cSkinExtension.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;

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
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};

constexpr At kFaceAt[] = {{44, {3, Ret::Int, true, "MakeIterator44", "aua"}},
                          {53, {1, Ret::Int, true, "GetLocalTransform", "a"}}};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
constexpr At kStreamAt[] = {{8, {1, Ret::Int, true, "SetSint32", "u"}},
                            {9, {1, Ret::Int, true, "SetUint32", "u"}},
                            {12, {1, Ret::Int, true, "SetFloat32", "f"}},
                            {14, {1, Ret::Int, true, "SetRZCharStr", "s"}},
                            {15, {1, Ret::Int, true, "SetGZStr", "S"}}};
constexpr auto kStreamSlots = Plain<16>(kStreamAt);
constexpr drawfx::Iface kStream{"cIGZOStream", 16, kStreamSlots.data(), false, kDeclared};
constexpr At kSkinAt[] = {{13, {0, Ret::Int, true, "GetName", ""}},
                          {14, {0, Ret::Int, true, "GetWord", ""}},
                          {16, {1, Ret::Int, true, "GetMappedName", "u"}},
                          {17, {1, Ret::Int, true, "GetMappedKey", "u"}},
                          {18, {0, Ret::Int, true, "GetNameMapCount", ""}}};
constexpr auto kSkinSlots = Plain<19>(kSkinAt);
constexpr drawfx::Iface kSkin{"cISkinExtension", 19, kSkinSlots.data(), false, kDeclared};
constexpr At kFrameworkAt[] = {{3, {3, Ret::Int, true, "GetClassObject", "uua"}}};
constexpr auto kFrameworkSlots = Plain<4>(kFrameworkAt);
constexpr drawfx::Iface kFramework{"cIGZCOM", 4, kFrameworkSlots.data(), false, kDeclared};
constexpr At kBonesAt[] = {{2, kRelease},
                           {3, {1, Ret::Int, true, "Traverse", "a"}},
                           {16, {1, Ret::Int, true, "SetFilter", "u"}},
                           {17, {1, Ret::Int, true, "SetCollectUntagged", "b"}},
                           {21, {1, Ret::Int, true, "At", "u"}},
                           {22, {0, Ret::Int, true, "Count", ""}}};
constexpr auto kBonesSlots = Plain<23>(kBonesAt);
constexpr drawfx::Iface kBones{"cIFindBonesTraversal", 23, kBonesSlots.data(), false, kDeclared};
constexpr At kBoneAt[] = {{53, {1, Ret::Int, true, "GetLocalTransform", "a"}}};
constexpr auto kBoneSlots = Plain<54>(kBoneAt);
constexpr drawfx::Iface kBone{"BoneNode", 54, kBoneSlots.data(), false, kDeclared};
constexpr At kMorphNodeAt[] = {{10, {3, Ret::Int, true, "GetAttribute", "auu"}},
                               {51, {2, Ret::Int, true, "MakeIterator51", "au"}}};
constexpr auto kMorphNodeSlots = Plain<52>(kMorphNodeAt);
constexpr drawfx::Iface kMorphNode{"MorphNode", 52, kMorphNodeSlots.data(), false, kDeclared};
constexpr At kNodeIterAt[] = {{2, kRelease},
                              {4, {1, Ret::Int, true, "IsEqual", "a"}},
                              {5, {0, Ret::Int, true, "Get", ""}},
                              {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kNodeIterSlots = Plain<7>(kNodeIterAt);
constexpr drawfx::Iface kNodeIter{"cISceneNodeIterator", 7, kNodeIterSlots.data(), false, kDeclared};
constexpr At kMorphIterAt[] = {{2, kRelease},
                               {4, {1, Ret::Int, true, "IsEqual", "a"}},
                               {5, {1, Ret::Int, true, "Get", "a"}},
                               {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kMorphIterSlots = Plain<7>(kMorphIterAt);
constexpr drawfx::Iface kMorphIter{"MorphAttributeIterator", 7, kMorphIterSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180, kFaceOffset = 0x144, kAggregateAt = 0x13c;
constexpr uint32_t kNameAt = 0xa0, kNameEnd = 0xb8;
constexpr unsigned kSkins = 3, kBoneNodes = 3, kMorphNodes = 3, kMorphNames = 4, kNodeSlots = 4;

constexpr const char *kObjectNames[] = {"chair", "Chair_Body", "", "lamp"};
constexpr const char *kSkinNames[] = {"CHAIR", "chair_body", "", "hair_long"};
constexpr const char *kMapTexts[] = {"sub1", "SUB1", "", "key2", "#group!name"};
constexpr const char *kTags[] = {"root", "joint", "", "ROOT"};
constexpr const char *kChannels[] = {"chan", "CHAN", "other"};
constexpr const char *kMorphs[] = {"fat", "Fat", "thin"};

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
};

struct MorphName {
    const char *channel;
    const char *morph;
};

struct World {
    Object object;
    Fake face, stream, framework, bones;
    Fake skins[kSkins], boneNodes[kBoneNodes], morphNodes[kMorphNodes], nodeIters[3], morphIters[kMorphNodes][3];
    unsigned skinCount;
    int32_t mapCount[kSkins];
    const char *skinName[kSkins];
    const char *mapTexts[kSkins][4];
    uint32_t boneCount;
    const char *tags[kBoneNodes + 1];
    // the scene nodes slot 44 walks (morph node indices), how many, the cursor; the range's ends
    unsigned nodeOrder[kNodeSlots], nodeCount, nodeCursor;
    bool nodeBegin, nodeEnd;
    uint32_t nodeNoise;
    // the morph ranges
    unsigned morphCount[kMorphNodes], cursor[kMorphNodes];
    MorphName morphNames[kMorphNodes][kMorphNames];
    bool hasBegin[kMorphNodes], hasEnd[kMorphNodes];
    uint32_t iterNoise;
    // slot 10: the weights; whether a call writes (bit k for its k-th call; the first always does), the calls so far
    uint32_t writes, attributeCalls, weightSeed;
    std::vector<std::pair<std::string, std::string>> seen; // the (channel, morph) pairs slot 10 was asked about
    MorphName decoy;
    bool constructed;
};
World gw;
bool gOurs;
uint32_t gReached;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
uint32_t *Out(uint32_t word) { return reinterpret_cast<uint32_t *>(uintptr_t(word)); }
void Reach(unsigned bit)
{
    if (gOurs) gReached |= 1u << bit;
}
enum : unsigned {
    kReachSkin,          // a skin written
    kReachMapped,        // a skin's name map written
    kReachMapNegative,   // a negative map count (nothing written)
    kReachBone,          // a bone written
    kReachMorph,         // a morph weight asked for
    kReachSamePair,      // a pair seen again exactly
    kReachCasePair,      // a pair seen again in other case
    kReachSameMorph,     // the same morph on another channel
    kReachSameChannel,   // the same channel with another morph
    kReachKeptWeight,    // slot 10 left the weight
    kReachCount
};

// ---- the stream ----
uint32_t NoteString(Fake &, const uint32_t *args)
{
    const uint32_t *s = Out(args[0]);
    drawfx::Note("string", {uint32_t(vtpair::IsTable(s[0], cRZString::kVTable)), s[7]});
    return 1;
}

// ---- transforms ----
float Finite(uint32_t h) { return float(int(h % 4001) - 2000) / 64.0f; }
uint32_t Transform(Fake &self, const uint32_t *args)
{
    float *const out = reinterpret_cast<float *>(uintptr_t(args[0]));
    const uint32_t call = self.value[1]++;
    for (unsigned k = 0; k < 7; ++k) out[k] = Finite((self.value[2] + call * 7919u + k * 104729u) * 2654435761u >> 7);
    return args[0];
}

// ---- the skins ----
uint32_t MappedText(Fake &self, const uint32_t *args, unsigned which)
{
    const unsigned n = self.value[0];
    return drawfx::P(gw.mapTexts[n][(args[0] * 2 + which) % 4]);
}
uint32_t MappedName(Fake &self, const uint32_t *args)
{
    Reach(kReachMapped);
    return MappedText(self, args, 0);
}
uint32_t MappedKey(Fake &self, const uint32_t *args) { return MappedText(self, args, 1); }
uint32_t MapCount(Fake &self, const uint32_t *)
{
    if (gw.mapCount[self.value[0]] < 0) Reach(kReachMapNegative);
    return uint32_t(gw.mapCount[self.value[0]]);
}

// ---- the bones ----
uint32_t GetClassObject(Fake &, const uint32_t *args)
{
    *reinterpret_cast<void **>(uintptr_t(args[2])) = &gw.bones;
    ++gw.bones.refs;
    return 1;
}
uint32_t BoneAt(Fake &, const uint32_t *args)
{
    Reach(kReachBone);
    return drawfx::P(&gw.boneNodes[args[0] % kBoneNodes]);
}

// ---- the scene nodes ----
uint32_t NodeRange(Fake &, const uint32_t *args)
{
    const uint32_t *filter = Out(args[2]);
    drawfx::Note("filter", {uint32_t((vtpair::ToGame(filter[0]) == drawfx::P(GameAddress(0xe7cf60)))), filter[1], filter[2]});
    uint32_t *const range = Out(args[0]);
    gw.nodeCursor = 0;
    range[0] = drawfx::P(&gw.nodeIters[0]);
    ++gw.nodeIters[0].refs;
    range[1] = gw.nodeBegin ? drawfx::P(&gw.nodeIters[1]) : 0u;
    if (gw.nodeBegin) ++gw.nodeIters[1].refs;
    range[2] = gw.nodeEnd ? drawfx::P(&gw.nodeIters[2]) : 0u;
    if (gw.nodeEnd) ++gw.nodeIters[2].refs;
    return args[0];
}
uint32_t NodeEqual(Fake &, const uint32_t *)
{
    return (gw.nodeNoise & ~0xffu) | uint32_t(gw.nodeCursor >= gw.nodeCount);
}
uint32_t NodeGet(Fake &, const uint32_t *) { return drawfx::P(&gw.morphNodes[gw.nodeOrder[gw.nodeCursor % kNodeSlots]]); }
uint32_t NodeNext(Fake &, const uint32_t *)
{
    ++gw.nodeCursor;
    return 0;
}

// ---- the morphs ----
uint32_t MorphRange(Fake &self, const uint32_t *args)
{
    const unsigned n = unsigned(&self - gw.morphNodes);
    uint32_t *const range = Out(args[0]);
    gw.cursor[n] = 0;
    range[0] = drawfx::P(&gw.morphIters[n][0]);
    ++gw.morphIters[n][0].refs;
    range[1] = gw.hasBegin[n] ? drawfx::P(&gw.morphIters[n][1]) : 0u;
    if (gw.hasBegin[n]) ++gw.morphIters[n][1].refs;
    range[2] = gw.hasEnd[n] ? drawfx::P(&gw.morphIters[n][2]) : 0u;
    if (gw.hasEnd[n]) ++gw.morphIters[n][2].refs;
    return args[0];
}
uint32_t MorphEqual(Fake &self, const uint32_t *)
{
    const unsigned n = self.value[0];
    return (gw.iterNoise & ~0xffu) | uint32_t(gw.cursor[n] >= gw.morphCount[n]);
}
uint32_t MorphGet(Fake &self, const uint32_t *args)
{
    const unsigned n = self.value[0];
    *reinterpret_cast<MorphName *>(uintptr_t(args[0])) = gw.decoy;
    return drawfx::P(&gw.morphNames[n][gw.cursor[n] % kMorphNames]);
}
uint32_t MorphNext(Fake &self, const uint32_t *)
{
    ++gw.cursor[self.value[0]];
    return 0;
}
bool Same(const char *a, const char *b) { return _stricmp(a, b) == 0; }
uint32_t GetAttribute(Fake &self, const uint32_t *args)
{
    const unsigned n = unsigned(&self - gw.morphNodes);
    const MorphName &name = gw.morphNames[n][gw.cursor[n] % kMorphNames];
    if (gOurs) {
        for (const auto &[channel, morph] : gw.seen) {
            const bool sameChannel = Same(channel.c_str(), name.channel), sameMorph = Same(morph.c_str(), name.morph);
            if (sameChannel && sameMorph) Reach(channel == name.channel && morph == name.morph ? kReachSamePair : kReachCasePair);
            if (sameMorph && !sameChannel) Reach(kReachSameMorph);
            if (sameChannel && !sameMorph) Reach(kReachSameChannel);
        }
        gw.seen.emplace_back(name.channel, name.morph);
    }
    uint32_t *const event = Out(args[0]);
    drawfx::Note("event", uint32_t((event[0] == drawfx::P(GameAddress(0xdb07f4)) || event[0] == drawfx::P(nGZEvent::cFloatEvent::OwnVTable()))));
    Reach(kReachMorph);
    const uint32_t k = gw.attributeCalls++;
    if (k == 0 || (gw.writes >> (k % 32) & 1)) { // the narrowing: the first call writes
        const float weight = Finite((gw.weightSeed + k * 31u) * 2246822519u >> 9);
        std::memcpy(&event[1], &weight, 4);
    } else {
        Reach(kReachKeptWeight);
    }
    return 1;
}

// ---- stand-ins (both sides) ----
const char *StandTag(nGZSceneGraph::cICompositionTreeNode *node)
{
    drawfx::Note("tag of", drawfx::Ptr(node));
    const Fake *f = reinterpret_cast<const Fake *>(node);
    for (unsigned k = 0; k < kBoneNodes; ++k)
        if (f == &gw.boneNodes[k]) return gw.tags[k];
    return gw.tags[kBoneNodes];
}
nGZSceneGraph::cISkinExtension *__cdecl StandNextSkin(nGZSceneGraph::cIObjectGraphNode *node,
                                                      nGZSceneGraph::cISkinExtension *previous)
{
    drawfx::Note("next skin", {drawfx::Ptr(node), drawfx::Ptr(previous)});
    unsigned next = 0;
    if (previous) next = unsigned(reinterpret_cast<Fake *>(previous) - gw.skins) + 1;
    return next < gw.skinCount ? reinterpret_cast<nGZSceneGraph::cISkinExtension *>(&gw.skins[next]) : nullptr;
}
void *StandFramework() { return &gw.framework; }
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void Build(uint32_t, drawfx::Cells &)
{
    World &w = gw;
    uint32_t id = 100;
    w.face.Reset<kFace>(id++);
    w.stream.Reset<kStream>(id++);
    w.framework.Reset<kFramework>(id++);
    w.bones.Reset<kBones>(id++);
    for (Fake &f : w.skins) f.Reset<kSkin>(id++);
    for (Fake &f : w.boneNodes) f.Reset<kBone>(id++);
    for (Fake &f : w.morphNodes) f.Reset<kMorphNode>(id++);
    for (Fake &f : w.nodeIters) f.Reset<kNodeIter>(id++);
    for (auto &three : w.morphIters)
        for (Fake &f : three) f.Reset<kMorphIter>(id++);
    drawfx::AddRange(&w.object, sizeof(w.object), 0x7a000000);
}

std::string &Name() { return At32<std::string>(gw.object, kNameAt); }

template <size_t N> const char *Pick(std::mt19937 &rng, const char *const (&from)[N]) { return from[rng() % N]; }

void Fill(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 0; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateAt) - 4;
    o.vbtable[2] = int32_t(kFaceOffset) - 4;
    At32<const int32_t *>(o, 4) = o.vbtable;
    w.face.Embed(o.bytes + kFaceOffset);
    At32<const void *>(o, 0x9c) = cRZString::VTable();
    new (o.bytes + kNameAt) std::string(Pick(rng, kObjectNames));
    w.constructed = true;

    w.stream.On(15, NoteString);
    for (unsigned s : {8u, 9u, 12u, 14u}) w.stream.Returns(s, 1u);

    // the face's transforms and scene nodes
    w.face.value[1] = 0;
    w.face.value[2] = Word(rng);
    w.face.On(53, Transform);
    w.face.On(44, NodeRange);

    // the skins
    w.skinCount = rng() % (kSkins + 1);
    for (unsigned n = 0; n < kSkins; ++n) {
        Fake &f = w.skins[n];
        f.value[0] = n;
        w.skinName[n] = Pick(rng, kSkinNames);
        f.Returns(13, drawfx::P(w.skinName[n]));
        f.Returns(14, Word(rng));
        w.mapCount[n] = int32_t(rng() % 4) - 1;
        if (rng() % 8 == 0) w.mapCount[n] = int32_t(0x80000000u | Word(rng));
        for (const char *&t : w.mapTexts[n]) t = Pick(rng, kMapTexts);
        f.On(16, MappedName);
        f.On(17, MappedKey);
        f.On(18, MapCount);
        if (n < w.skinCount) Reach(kReachSkin);
    }

    // the bones
    w.framework.On(3, GetClassObject);
    w.boneCount = rng() % (kBoneNodes + 1);
    w.bones.Returns(22, w.boneCount);
    w.bones.Returns(3, Word(rng));
    w.bones.On(21, BoneAt);
    for (const char *&t : w.tags) t = Pick(rng, kTags);
    for (Fake &f : w.boneNodes) {
        f.value[1] = 0;
        f.value[2] = Word(rng);
        f.On(53, Transform);
    }

    // the scene nodes
    w.nodeCount = rng() % (kNodeSlots + 1);
    for (unsigned &n : w.nodeOrder) n = rng() % kMorphNodes;
    w.nodeCursor = 0;
    w.nodeBegin = rng() % 4 != 0;
    w.nodeEnd = rng() % 4 != 0;
    w.nodeNoise = Word(rng);
    for (Fake &f : w.nodeIters) {
        f.On(4, NodeEqual);
        f.On(5, NodeGet);
        f.On(6, NodeNext);
    }

    // the morphs
    w.iterNoise = Word(rng);
    w.writes = Word(rng);
    w.attributeCalls = 0;
    w.weightSeed = Word(rng);
    w.seen.clear();
    w.decoy = {"decoyChannel", "decoyMorph"};
    for (unsigned n = 0; n < kMorphNodes; ++n) {
        w.morphNodes[n].On(51, MorphRange);
        w.morphNodes[n].On(10, GetAttribute);
        w.morphCount[n] = rng() % (kMorphNames + 1);
        for (MorphName &m : w.morphNames[n]) {
            m.channel = Pick(rng, kChannels);
            m.morph = Pick(rng, kMorphs);
        }
        w.hasBegin[n] = rng() % 4 != 0;
        w.hasEnd[n] = rng() % 4 != 0;
        w.cursor[n] = 0;
        for (Fake &f : w.morphIters[n]) {
            f.value[0] = n;
            f.On(4, MorphEqual);
            f.On(5, MorphGet);
            f.On(6, MorphNext);
        }
    }
}

void Clear()
{
    if (!gw.constructed) return;
    using String = std::string;
    Name().~String();
    gw.constructed = false;
}

void NoteWorld()
{
    World &w = gw;
    drawfx::Call c;
    c.note = "counts";
    for (const Fake *f : {&w.face, &w.stream, &w.framework, &w.bones}) c.words.push_back(uint32_t(f->refs));
    for (const Fake &f : w.nodeIters) c.words.push_back(uint32_t(f.refs));
    for (const auto &three : w.morphIters)
        for (const Fake &f : three) c.words.push_back(uint32_t(f.refs));
    c.words.push_back(w.attributeCalls);
    drawfx::gLog.push_back(std::move(c));
    drawfx::Call o;
    o.note = "object";
    for (uint32_t at = 0; at < kObjectSize; at += 4)
        if (at < kNameAt || at >= kNameEnd) o.words.push_back(At32<uint32_t>(w.object, at));
    drawfx::gLog.push_back(std::move(o));
    sgfx::NoteText("name", Name().c_str());
}

using WriteFn = uint8_t(__fastcall *)(void *, void *, void *);
difftest::Context *gCtx;

void RunCase(bool original, std::mt19937 &rng)
{
    gOurs = !original;
    Clear();
    Fill(rng);
    const WriteFn fn = original ? gCtx->Original<WriteFn>(0x264930) : reinterpret_cast<WriteFn>(&nTSSG::cObjectStreamAdapters::WriteToStream);
    const uint8_t answer = fn(gw.object.bytes, nullptr, &gw.stream); // al (callers through slot 100 may read it)
    drawfx::Note("answer", uint32_t(answer));
    NoteWorld();
    Clear();
}

} // namespace

// Verifies (lane 261126ab): cObject's WriteToStream 0x264930.
DIFF_TEST(SG_ObjectWriteToStream, 0x264930)
{
    gCtx = &ctx;
    gReached = 0;
    shape::StandIn tag{0xae7900u, &nGZSceneGraph::GetNodeTag, &StandTag};
    shape::StandIn nextSkin{0xaea060u, &nGZSceneGraph::NextSkinExtension, &StandNextSkin};
    shape::StandIn framework{0x1ae18du, &GZCOM, &StandFramework};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    sgfx::CheckSides(ctx, "cObject write to stream", 3000, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         RunCase(original, rng);
                         ++ctx.cases;
                     });
    Clear();
    for (unsigned i = 0; i < kReachCount; ++i)
        if (!(gReached & (1u << i))) {
            char text[64];
            std::snprintf(text, sizeof text, "branch %u was never reached", i);
            ctx.Fail(text);
        }
}
