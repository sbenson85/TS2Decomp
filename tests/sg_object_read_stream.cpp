// nTSSG::cObject's ReadFromStream (primary slot 3, 0x25dd70; lane 261126t, src/sg/cObjectStream.cpp) against the
// original, called directly on an object both sides build alike, reading a scripted stream written for one version.
//
// The stream (cIGZIStream fake): GetSint32 (8), GetUint32 (9), GetFloat32 (12) each write the next tape token's word,
// GetGZStr (15) the next token's text (through the string's FromChar, slot 4). The tape is written by the format for a
// drawn version (0xc-0x11; sometimes a bad magic, or a version just outside or far outside), with drawn counts (signed
// ones from -1), names drawn so that every branch is taken, and sometimes cut short. QueryInterface (0) for the record
// id 0x3b2271c0: nothing, the record written and true, or written and false; the record (counted) answers slot 6 an
// object whose slot 3 is a key whose second word is a group (0 or not).
// The object: 0x180 bytes laid out as cObject (sg/cObject.h cObjectMembers): its vbptr at +4 ({-4, 0x138, 0x140}), the
// cIObject face fake at +0x144, +0x88 an owner fake (slot 50: writes a group or not, a byte answer) or null, a real
// cRZString name at +0x9c, a real cutout map at +0x100 (0-3 entries); every other word random.
// The face: LoadModel (78: notes the name and flag; its answer drawn; it attaches 0-2 skins for FindSkinExtension),
// SetTranslation (64) / SetRotation (65) (the floats), ApplySkinMaterial (103: skin, material, subset, flag).
// Stand-ins (both sides; each ours): GetNodeTag 0xae7900, FindSkinExtension 0xae9f70 (the attached skins, last first),
// UndoSkin 0xaea360 (one fewer attached), FindSkinExtensionByName 0xaea100 / LoadObjectModel 0xae8a20 (a skin fake or
// null by the name), FindNodeByName 0xae7490 (a transform node fake, slot 63 SetTransform's floats noted, or null),
// ParseKey 0xae6e60 (the key noted, a result from its text), ResolveResourceName 0xae7340 (notes the text and group,
// writes "#<group>!<text>" or the text), GZCOM 0x1ae18d (the framework fake: GetClassObject writes
// the traversal, counted). The persist system at cell 0x10faf6c (slot 3: the resource manager, whose slot 15 answers the
// drawn existence of each key, its four words noted). The traversal (16, 17, 3 noted; 20 a node count 0-3; 21 a morph
// node): each node's slot 51 writes a counted iterator range over 0-4 drawn (channel, morph) names (begin and end
// sometimes null), slot 7 the event (its vtable and float noted). The game's operator new / delete (0x824632 /
// 0x824624) are patched to ours. Each case notes the result, every fake's count, the tape position, the object's words,
// its name and its cutout map.
//
// Narrowings (docs/subsystems/scenegraph.md, lane 261126t):
//   - a word read past the tape's end is written 0 (the original reads its uninitialised local: undetermined);
//   - GetClassObject writes the traversal (the original calls it unchecked); a node's slot 51 writes the cursor (its
//     IsEqual is called unchecked); the record's QueryInterface answering true has written the record (read unchecked).
//   - (lane 261209n) the morph event the traversal sends is our nGZEvent::cFloatEvent (its own vtable, a vtable pair
//     with the game's 0xdb07f4 in tests/vt_pairs.cpp): the vtable note accepts either vtable, the float is compared.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "game/game.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cObject.h"
#include "gz/cFloatEvents.h"
#include "sg/cObjectStream.h"
#include "sg/cTextureManager.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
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

constexpr At kFaceAt[] = {{64, {1, Ret::Int, true, "SetTranslation", "F3"}},
                          {65, {1, Ret::Int, true, "SetRotation", "F4"}},
                          {78, {2, Ret::Int, true, "LoadModel", "sb"}},
                          {103, {4, Ret::Int, true, "ApplySkinMaterial", "assb"}}};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
constexpr At kStreamAt[] = {{0, {2, Ret::Int, true, "QueryInterface", "ua"}},
                            {8, {1, Ret::Int, true, "GetSint32", "a"}},
                            {9, {1, Ret::Int, true, "GetUint32", "a"}},
                            {12, {1, Ret::Int, true, "GetFloat32", "a"}},
                            {15, {1, Ret::Int, true, "GetGZStr", "a"}}};
constexpr auto kStreamSlots = Plain<16>(kStreamAt);
constexpr drawfx::Iface kStream{"cIGZIStream", 16, kStreamSlots.data(), false, kDeclared};
constexpr At kRecordAt[] = {{2, kRelease}, {6, {0, Ret::Int, true, "Slot6", ""}}};
constexpr auto kRecordSlots = Plain<7>(kRecordAt);
constexpr drawfx::Iface kRecord{"Record3b2271c0", 7, kRecordSlots.data(), false, kDeclared};
constexpr At kKeyHolderAt[] = {{3, {0, Ret::Int, true, "Key", ""}}};
constexpr auto kKeyHolderSlots = Plain<4>(kKeyHolderAt);
constexpr drawfx::Iface kKeyHolder{"RecordSlot6", 4, kKeyHolderSlots.data(), false, kDeclared};
constexpr At kOwnerAt[] = {{50, {1, Ret::Int, true, "Slot50", "a"}}};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
constexpr At kPersistAt[] = {{3, {0, Ret::Int, true, "GetResourceManager", ""}}};
constexpr auto kPersistSlots = Plain<4>(kPersistAt);
constexpr drawfx::Iface kPersist{"cITSPersistSystem", 4, kPersistSlots.data(), false, kDeclared};
constexpr At kResourcesAt[] = {{15, {1, Ret::Int, true, "Slot15", "W4"}}};
constexpr auto kResourcesSlots = Plain<16>(kResourcesAt);
constexpr drawfx::Iface kResources{"PersistResourceManager", 16, kResourcesSlots.data(), false, kDeclared};
constexpr At kSkinAt[] = {{0, {0, Ret::Int, false, "", ""}}};
constexpr auto kSkinSlots = Plain<1>(kSkinAt);
constexpr drawfx::Iface kSkin{"cISkinExtension", 1, kSkinSlots.data(), false, kDeclared};
constexpr At kTransformAt[] = {{63, {1, Ret::Int, true, "SetTransform", "F7"}}};
constexpr auto kTransformSlots = Plain<64>(kTransformAt);
constexpr drawfx::Iface kTransform{"cITransformNode", 64, kTransformSlots.data(), false, kDeclared};
constexpr At kFrameworkAt[] = {{3, {3, Ret::Int, true, "GetClassObject", "uua"}}};
constexpr auto kFrameworkSlots = Plain<4>(kFrameworkAt);
constexpr drawfx::Iface kFramework{"cIGZCOM", 4, kFrameworkSlots.data(), false, kDeclared};
constexpr At kTraversalAt[] = {{2, kRelease},
                               {3, {1, Ret::Int, true, "Slot3", "a"}},
                               {16, {1, Ret::Int, true, "Slot16", "u"}},
                               {17, {1, Ret::Int, true, "Slot17", "u"}},
                               {20, {0, Ret::Int, true, "Count", ""}},
                               {21, {1, Ret::Int, true, "At", "u"}}};
constexpr auto kTraversalSlots = Plain<22>(kTraversalAt);
constexpr drawfx::Iface kTraversal{"Traversal9d054f52", 22, kTraversalSlots.data(), false, kDeclared};
constexpr At kMorphNodeAt[] = {{7, {3, Ret::Int, true, "SendEvent", "uua"}},
                               {51, {2, Ret::Int, true, "AttributeRange", "au"}}};
constexpr auto kMorphNodeSlots = Plain<52>(kMorphNodeAt);
constexpr drawfx::Iface kMorphNode{"MorphNode", 52, kMorphNodeSlots.data(), false, kDeclared};
constexpr At kIterAt[] = {{2, kRelease},
                          {4, {1, Ret::Int, true, "IsEqual", "a"}},
                          {5, {1, Ret::Int, true, "Get", "a"}},
                          {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kIterSlots = Plain<7>(kIterAt);
constexpr drawfx::Iface kIter{"AttributeIterator", 7, kIterSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180, kFaceOffset = 0x144, kAggregateAt = 0x13c;
constexpr uint32_t kNameAt = 0xa0, kNameEnd = 0xb8, kMapAt = 0x100, kMapEnd = 0x108;
constexpr uint32_t kPersistCell = 0x10faf6c, kMagic = 0xfa1c39f7, kRecordIid = 0x3b2271c0;
constexpr unsigned kSkins = 4, kNodes = 3, kMorphNodes = 3, kMorphNames = 4;
using CutoutMap = decltype(nTSSG::cObjectMembers::mCutouts);

constexpr const char *kObjectNames[] = {"chair", "Chair_Body", "", "lamp"};
constexpr const char *kSkinNames[] = {"CHAIR", "chair", "chair_body", "body", "", "hair_long", "lamp"};
constexpr const char *kAttributes[] = {"matA",       "#matB",          "#",          "",
                                       "matC-cutout-cutX", "#matD-cutout-cutY", "-cutout-onlyCut", "a-Cutout-b",
                                       "x-cutout-", "##deep!name"};
constexpr const char *kSubsets[] = {"sub1", "SUB1", "", "sub2"};
constexpr const char *kMapKeys[] = {"sub1", "Sub2", "other"};
constexpr const char *kNodeNames[] = {"root", "joint", ""};
constexpr const char *kChannels[] = {"chan", "CHAN", "other"};
constexpr const char *kMorphs[] = {"fat", "Fat", "thin"};

struct Token {
    uint32_t word;
    std::string text;
};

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
    Fake face, stream, record, keyHolder, owner, persist, resources, framework, traversal;
    Fake skins[kSkins], nodes[kNodes], morphNodes[kMorphNodes], iters[kMorphNodes][3];
    std::vector<Token> tape;
    size_t position;
    // the face's LoadModel: the skins it attaches; FindSkinExtension's attached count
    unsigned loadSkins, attached;
    uint32_t loadAnswer;
    // the record's QueryInterface: 0 nothing, 1 written and true, 2 written and false
    int recordMode;
    uint32_t recordAnswer, recordKey[3];
    // the owner's slot 50
    bool ownerWrites;
    uint32_t ownerGroup, ownerAnswer;
    // the resource manager's answers (bit k for its k-th call), and the calls so far
    uint32_t exists, existsCalls, existsNoise;
    uint32_t salt;
    // the morphs
    uint32_t traversalNodes;
    unsigned morphCount[kMorphNodes], cursor[kMorphNodes];
    MorphName morphNames[kMorphNodes][kMorphNames];
    bool hasBegin[kMorphNodes], hasEnd[kMorphNodes];
    uint32_t iterNoise;
    bool constructed;
};
World gw;
bool gOurs;
uint32_t gReached;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
uint32_t *Out(uint32_t word) { return reinterpret_cast<uint32_t *>(uintptr_t(word)); }
uint32_t Hash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; s && *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
void Reach(unsigned bit)
{
    if (gOurs) gReached |= 1u << bit;
}
enum : unsigned {
    kReachBadHeader,
    kReachV0c,
    kReachV0d,
    kReachV0e,
    kReachV0f,
    kReachV10,
    kReachV11,
    kReachApply,
    kReachExistsFirst,  // a '#' name whose definition exists as named
    kReachOwnerGroup,   // the owner's slot 50 answered a group
    kReachRecordGroup,  // the record's group asked for
    kReachExistsSecond, // a second check answered true
    kReachExistsThird,  // a third check made
    kReachLoadObjectModel,
    kReachFindByName,
    kReachSetTransform,
    kReachMorphEvent,
    kReachUndo,
    kReachTruncated,
    kReachCount
};

// The string's FromChar (slot 4 of the cRZString table it points at).
void SetText(uint32_t string, const char *text)
{
    using FromChar = void(__thiscall *)(void *, const char *);
    void *const s = reinterpret_cast<void *>(uintptr_t(string));
    (*reinterpret_cast<FromChar *const *>(s))[4](s, text);
}

// ---- the stream ----
const Token *Take()
{
    if (gw.position >= gw.tape.size()) {
        ++gw.position;
        Reach(kReachTruncated);
        return nullptr;
    }
    return &gw.tape[gw.position++];
}
uint32_t GetWord(Fake &, const uint32_t *args)
{
    const Token *t = Take();
    *Out(args[0]) = t ? t->word : 0u; // the narrowing: past the end, 0
    return t != nullptr;
}
uint32_t GetText(Fake &, const uint32_t *args)
{
    const Token *t = Take();
    if (t) SetText(args[0], t->text.c_str());
    return t != nullptr;
}
uint32_t StreamQuery(Fake &, const uint32_t *args)
{
    if (args[0] != kRecordIid) drawfx::gErrors.emplace_back("the stream asked for another interface");
    if (gw.recordMode) {
        *reinterpret_cast<void **>(uintptr_t(args[1])) = &gw.record;
        ++gw.record.refs;
        Reach(kReachRecordGroup);
    }
    return gw.recordAnswer;
}
uint32_t OwnerGroup(Fake &, const uint32_t *args)
{
    if (gw.ownerWrites) *Out(args[0]) = gw.ownerGroup;
    if ((gw.ownerAnswer & 0xff) && gw.ownerWrites && gw.ownerGroup) Reach(kReachOwnerGroup);
    return gw.ownerAnswer;
}
uint32_t Exists(Fake &, const uint32_t *)
{
    const uint32_t k = gw.existsCalls++;
    const bool answer = (gw.exists >> (k % 32)) & 1;
    return (gw.existsNoise & ~0xffu) | uint32_t(answer);
}

// ---- the face ----
uint32_t LoadModel(Fake &, const uint32_t *)
{
    gw.attached = gw.loadSkins;
    return gw.loadAnswer;
}
uint32_t Apply(Fake &, const uint32_t *)
{
    Reach(kReachApply);
    return 0;
}

// ---- the morphs ----
uint32_t GetClassObject(Fake &, const uint32_t *args)
{
    *reinterpret_cast<void **>(uintptr_t(args[2])) = &gw.traversal;
    ++gw.traversal.refs;
    return 1;
}
uint32_t TraversalAt(Fake &, const uint32_t *args) { return drawfx::P(&gw.morphNodes[args[0] % kMorphNodes]); }
uint32_t AttributeRange(Fake &self, const uint32_t *args)
{
    const unsigned n = unsigned(&self - gw.morphNodes);
    uint32_t *const range = Out(args[0]);
    gw.cursor[n] = 0;
    range[0] = drawfx::P(&gw.iters[n][0]);
    ++gw.iters[n][0].refs;
    range[1] = gw.hasBegin[n] ? drawfx::P(&gw.iters[n][1]) : 0u;
    if (gw.hasBegin[n]) ++gw.iters[n][1].refs;
    range[2] = gw.hasEnd[n] ? drawfx::P(&gw.iters[n][2]) : 0u;
    if (gw.hasEnd[n]) ++gw.iters[n][2].refs;
    return 0;
}
uint32_t IterEqual(Fake &self, const uint32_t *)
{
    const unsigned n = self.value[0];
    return (gw.iterNoise & ~0xffu) | uint32_t(gw.cursor[n] >= gw.morphCount[n]);
}
uint32_t IterGet(Fake &self, const uint32_t *)
{
    const unsigned n = self.value[0];
    return drawfx::P(&gw.morphNames[n][gw.cursor[n] % kMorphNames]);
}
uint32_t IterNext(Fake &self, const uint32_t *)
{
    ++gw.cursor[self.value[0]];
    return 0;
}
uint32_t SendEvent(Fake &, const uint32_t *args)
{
    const uint32_t *event = Out(args[2]);
    drawfx::Note("event", {uint32_t((event[0] == drawfx::P(GameAddress(0xdb07f4)) || event[0] == drawfx::P(nGZEvent::cFloatEvent::OwnVTable()))), event[1]});
    Reach(kReachMorphEvent);
    return 0;
}

// ---- stand-ins (both sides) ----
const char *StandTag(nGZSceneGraph::cICompositionTreeNode *node)
{
    drawfx::Note("tag of", drawfx::Ptr(node));
    return "tag";
}
nGZSceneGraph::cITransformNode *StandFindNode(const char *name, nGZSceneGraph::cICompositionTreeNode *node, int32_t skip)
{
    sgfx::NoteText("find node", name);
    drawfx::Note("find node in", {drawfx::Ptr(node), uint32_t(skip)});
    const uint32_t h = (Hash(name) + gw.salt) % (kNodes + 1);
    return h < kNodes ? reinterpret_cast<nGZSceneGraph::cITransformNode *>(&gw.nodes[h]) : nullptr;
}
nGZSceneGraph::cISkinExtension *StandFindSkin(nGZSceneGraph::cIObjectGraphNode *node, uint32_t word,
                                              nGZSceneGraph::cISkinExtension *after)
{
    drawfx::Note("find skin", {drawfx::Ptr(node), word, drawfx::Ptr(after)});
    return gw.attached ? reinterpret_cast<nGZSceneGraph::cISkinExtension *>(&gw.skins[gw.attached - 1]) : nullptr;
}
void StandUndo(nGZSceneGraph::cISkinExtension *skin)
{
    drawfx::Note("undo skin", drawfx::Ptr(skin));
    if (gw.attached) --gw.attached;
    Reach(kReachUndo);
}
nGZSceneGraph::cISkinExtension *SkinByName(const char *name, uint32_t salt)
{
    const uint32_t h = (Hash(name) + salt) % (kSkins + 1);
    return h < kSkins ? reinterpret_cast<nGZSceneGraph::cISkinExtension *>(&gw.skins[h]) : nullptr;
}
nGZSceneGraph::cISkinExtension *StandFindSkinByName(nGZSceneGraph::cIObjectGraphNode *node, const char *name,
                                                    nGZSceneGraph::cISkinExtension *after)
{
    sgfx::NoteText("find skin named", name);
    drawfx::Note("find skin named in", {drawfx::Ptr(node), drawfx::Ptr(after)});
    Reach(kReachFindByName);
    return SkinByName(name, gw.salt);
}
nGZSceneGraph::cISkinExtension *StandLoadObjectModel(nGZSceneGraph::cICompositionTreeNode *node, const char *name,
                                                     nGZSceneGraph::cIResourceNode *resource, uint32_t word, int32_t filter)
{
    sgfx::NoteText("load object model", name);
    drawfx::Note("load object model in", {drawfx::Ptr(node), drawfx::Ptr(resource), word, uint32_t(filter)});
    Reach(kReachLoadObjectModel);
    return SkinByName(name, gw.salt >> 8);
}
bool StandParseKey(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    sgfx::NoteText("parse key", key);
    drawfx::Note("parse key preset", {preset, ext != nullptr});
    out->value = preset;
    out->id = Hash(key);
    out->hash24 = Hash(key) >> 8 | 0xff000000u;
    out->crc32 = gw.salt;
    return gw.salt & 1;
}
bool __cdecl StandResolve(cIGZString *out, const char *text, uint32_t group, const char *groupName)
{
    sgfx::NoteText("resolve", text);
    drawfx::Note("resolve group", {group, groupName != nullptr});
    char prefix[16];
    std::snprintf(prefix, sizeof prefix, "#%08x!", group);
    const std::string resolved = group ? prefix + std::string(text ? text : "") : std::string(text ? text : "");
    SetText(drawfx::P(out), resolved.c_str());
    return true;
}
void *StandFramework() { return &gw.framework; }
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- the tape ----
float Finite(std::mt19937 &rng) { return float(int(rng() % 4001) - 2000) / 64.0f; }
void Put(uint32_t word) { gw.tape.push_back({word, std::string()}); }
void PutFloat(float f) { Put(std::bit_cast<uint32_t>(f)); }
void PutText(const char *text) { gw.tape.push_back({uint32_t(std::strlen(text)), text}); }
template <size_t N> void PutText(std::mt19937 &rng, const char *const (&from)[N]) { PutText(from[rng() % N]); }
int32_t Count(std::mt19937 &rng, int32_t most) { return rng() % 8 == 0 ? -1 : int32_t(rng() % uint32_t(most + 1)); }

void WriteTape(std::mt19937 &rng, uint32_t version)
{
    Put(rng() % 12 ? kMagic : rng() % 2 ? Word(rng) : kMagic ^ 1u);
    Put(version);
    PutText(rng() % 2 ? "header" : "");
    if (version < 0xd) {
        PutText(rng, kSkinNames);
        Put(Word(rng));
    }
    if (version > 0xd) PutText(rng, kSkinNames);
    const int32_t skins = Count(rng, 3);
    Put(uint32_t(skins));
    for (int32_t i = 0; i < skins; ++i) {
        PutText(rng, kSkinNames);
        if (version > 0x10) Put(rng() % 3 ? 0xcu : rng() % 2 ? 0xdu : Word(rng));
        const int32_t attributes = Count(rng, 3);
        Put(uint32_t(attributes));
        for (int32_t k = 0; k < attributes; ++k) {
            PutText(rng, kAttributes);
            PutText(rng, kSubsets);
        }
    }
    if (version > 0xe)
        for (unsigned k = 0; k < 7; ++k) PutFloat(Finite(rng));
    const uint32_t nodes = rng() % 4;
    Put(nodes);
    for (uint32_t i = 0; i < nodes; ++i) {
        PutText(rng, kNodeNames);
        for (unsigned k = 0; k < 7; ++k) PutFloat(Finite(rng));
        if (version < 0xf) PutFloat(Finite(rng));
    }
    if (version >= 0x10) {
        const uint32_t morphs = rng() % 4;
        Put(morphs);
        for (uint32_t i = 0; i < morphs; ++i) {
            PutText(rng, kChannels);
            PutText(rng, kMorphs);
            PutFloat(Finite(rng));
        }
    }
    // sometimes cut short
    if (rng() % 8 == 0 && !gw.tape.empty()) gw.tape.resize(rng() % gw.tape.size());
}

void Build(uint32_t, drawfx::Cells &cells)
{
    World &w = gw;
    uint32_t id = 100;
    w.face.Reset<kFace>(id++);
    w.stream.Reset<kStream>(id++);
    w.record.Reset<kRecord>(id++);
    w.keyHolder.Reset<kKeyHolder>(id++);
    w.owner.Reset<kOwner>(id++);
    w.persist.Reset<kPersist>(id++);
    w.resources.Reset<kResources>(id++);
    w.framework.Reset<kFramework>(id++);
    w.traversal.Reset<kTraversal>(id++);
    for (Fake &f : w.skins) f.Reset<kSkin>(id++);
    for (Fake &f : w.nodes) f.Reset<kTransform>(id++);
    for (Fake &f : w.morphNodes) f.Reset<kMorphNode>(id++);
    for (auto &three : w.iters)
        for (Fake &f : three) f.Reset<kIter>(id++);
    drawfx::AddRange(&w.object, sizeof(w.object), 0x7a000000);
    cells.Set(kPersistCell, drawfx::P(&w.persist));
}

CutoutMap &Map() { return At32<CutoutMap>(gw.object, kMapAt); }
std::string &Name() { return At32<std::string>(gw.object, kNameAt); }

void Fill(std::mt19937 &rng, uint32_t version)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 0; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateAt) - 4;
    o.vbtable[2] = int32_t(kFaceOffset) - 4;
    At32<const int32_t *>(o, 4) = o.vbtable;
    w.face.Embed(o.bytes + kFaceOffset);
    At32<void *>(o, 0x88) = rng() % 3 ? static_cast<void *>(&w.owner) : nullptr;
    At32<const void *>(o, 0x9c) = cRZString::VTable();
    new (o.bytes + kNameAt) std::string(kObjectNames[rng() % std::size(kObjectNames)]);
    new (o.bytes + kMapAt) CutoutMap();
    w.constructed = true;
    const unsigned entries = rng() % 4;
    for (unsigned k = 0; k < entries; ++k) {
        nTSWorld::cMapString key;
        key.mString = kMapKeys[rng() % std::size(kMapKeys)];
        Map()[key].mString = rng() % 2 ? "oldCut" : "";
    }

    // the stream
    w.tape.clear();
    w.position = 0;
    WriteTape(rng, version);
    w.stream.On(0, StreamQuery);
    w.stream.On(8, GetWord);
    w.stream.On(9, GetWord);
    w.stream.On(12, GetWord);
    w.stream.On(15, GetText);
    w.recordMode = int(rng() % 3);
    // the narrowing: an answer of true has written the record
    w.recordAnswer = ByteWord(rng, w.recordMode == 1 ? (rng() % 4 ? 1u : AnyBool(rng) | 1u) : 0u);
    w.record.Returns(6, drawfx::P(&w.keyHolder));
    w.recordKey[0] = Word(rng);
    w.recordKey[1] = rng() % 3 ? Word(rng) | 1u : 0u;
    w.recordKey[2] = Word(rng);
    w.keyHolder.Returns(3, drawfx::P(w.recordKey));

    // the face
    w.loadSkins = rng() % 3;
    w.attached = rng() % 3;
    w.loadAnswer = ByteWord(rng, AnyBool(rng));
    w.face.On(78, LoadModel);
    w.face.On(103, Apply);

    // the owner, the persist system
    w.ownerWrites = rng() % 4 != 0;
    w.ownerGroup = rng() % 3 ? Word(rng) | 1u : 0u;
    w.ownerAnswer = ByteWord(rng, AnyBool(rng));
    w.owner.On(50, OwnerGroup);
    w.persist.Returns(3, drawfx::P(&w.resources));
    w.resources.On(15, Exists);
    w.exists = Word(rng);
    w.existsCalls = 0;
    w.existsNoise = Word(rng);
    w.salt = Word(rng);

    // the morphs
    w.framework.On(3, GetClassObject);
    w.traversalNodes = rng() % 4;
    w.traversal.Returns(20, w.traversalNodes);
    w.traversal.On(21, TraversalAt);
    w.iterNoise = Word(rng);
    for (unsigned n = 0; n < kMorphNodes; ++n) {
        w.morphNodes[n].On(51, AttributeRange);
        w.morphNodes[n].On(7, SendEvent);
        w.morphCount[n] = rng() % (kMorphNames + 1);
        for (MorphName &m : w.morphNames[n]) {
            m.channel = kChannels[rng() % std::size(kChannels)];
            m.morph = kMorphs[rng() % std::size(kMorphs)];
        }
        w.hasBegin[n] = rng() % 4 != 0;
        w.hasEnd[n] = rng() % 4 != 0;
        w.cursor[n] = 0;
        for (Fake &f : w.iters[n]) {
            f.value[0] = n;
            f.On(4, IterEqual);
            f.On(5, IterGet);
            f.On(6, IterNext);
        }
    }
}

void Clear()
{
    if (!gw.constructed) return;
    Map().~CutoutMap();
    using String = std::string;
    Name().~String();
    gw.constructed = false;
}

void NoteWorld()
{
    World &w = gw;
    drawfx::Call c;
    c.note = "counts";
    for (const Fake *f : {&w.face, &w.stream, &w.record, &w.keyHolder, &w.owner, &w.traversal})
        c.words.push_back(uint32_t(f->refs));
    for (const auto &three : w.iters)
        for (const Fake &f : three) c.words.push_back(uint32_t(f.refs));
    c.words.push_back(uint32_t(w.position));
    c.words.push_back(w.attached);
    c.words.push_back(w.existsCalls);
    drawfx::gLog.push_back(std::move(c));
    drawfx::Call o;
    o.note = "object";
    for (uint32_t at = 0; at < kObjectSize; at += 4)
        if ((at < kNameAt || at >= kNameEnd) && (at < kMapAt || at >= kMapEnd)) o.words.push_back(At32<uint32_t>(w.object, at));
    drawfx::gLog.push_back(std::move(o));
    sgfx::NoteText("name", Name().c_str());
    drawfx::Note("map size", uint32_t(Map().size()));
    for (const auto &[key, value] : Map()) {
        sgfx::NoteText("map key", key.mString.c_str());
        sgfx::NoteText("map value", value.mString.c_str());
        drawfx::Note("map counts", {key.mRefCount, value.mRefCount});
    }
}

using ReadFn = uint8_t(__fastcall *)(void *, void *, void *);
difftest::Context *gCtx;

uint32_t DrawVersion(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0: return rng() % 2 ? 0xbu : 0x12u;
    case 1: return rng() % 2 ? Word(rng) : 0u;
    default: return 0xcu + rng() % 6;
    }
}

void RunCase(bool original, std::mt19937 &rng)
{
    gOurs = !original;
    Clear();
    const uint32_t version = DrawVersion(rng);
    Fill(rng, version);
    const ReadFn fn = original ? gCtx->Original<ReadFn>(0x25dd70) : reinterpret_cast<ReadFn>(&nTSSG::cObjectStreamAdapters::ReadFromStream);
    const uint8_t r = fn(gw.object.bytes, nullptr, &gw.stream);
    drawfx::Note("result", uint32_t(r));
    if (r && version >= 0xc && version <= 0x11) Reach(kReachV0c + (version - 0xc));
    if (!r) Reach(kReachBadHeader);
    if (gw.existsCalls && (gw.exists & 1)) Reach(kReachExistsFirst);
    if (gw.existsCalls >= 2 && (gw.exists >> 1 & 1)) Reach(kReachExistsSecond);
    if (gw.existsCalls >= 3) Reach(kReachExistsThird);
    for (const Fake &n : gw.nodes) drawfx::Note("transform node count", uint32_t(n.refs));
    NoteWorld();
    Clear();
}

uint32_t SetTransformSeen(Fake &, const uint32_t *)
{
    Reach(kReachSetTransform);
    return 0;
}

} // namespace

// Verifies (lane 261126t): cObject's ReadFromStream 0x25dd70.
DIFF_TEST(SG_ObjectReadFromStream, 0x25dd70)
{
    gCtx = &ctx;
    gReached = 0;
    shape::StandIn tag{0xae7900u, &nGZSceneGraph::GetNodeTag, &StandTag};
    shape::StandIn findNode{0xae7490u, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    shape::StandIn findSkin{0xae9f70u, &nGZSceneGraph::FindSkinExtension, &StandFindSkin};
    shape::StandIn findSkinByName{0xaea100u, &nGZSceneGraph::FindSkinExtensionByName, &StandFindSkinByName};
    shape::StandIn undo{0xaea360u, &nGZSceneGraph::UndoSkin, &StandUndo};
    shape::StandIn loadObjectModel{0xae8a20u, &nGZSceneGraph::LoadObjectModel, &StandLoadObjectModel};
    shape::StandIn parse{0xae6e60u, &StringKeyParser::ParseKey, &StandParseKey};
    shape::StandIn resolve{0xae7340u, &nGZSceneGraph::ResolveResourceName, &StandResolve};
    shape::StandIn framework{0x1ae18du, &GZCOM, &StandFramework};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    sgfx::CheckSides(ctx, "cObject read from stream", 4000,
                     [&](uint32_t seed, drawfx::Cells &cells) {
                         Build(seed, cells);
                         for (Fake &n : gw.nodes) n.On(63, SetTransformSeen);
                     },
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
