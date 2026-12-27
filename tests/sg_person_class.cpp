// Differential tests of nTSSG::cPerson's construction, tables, streams and small bodies (lane 261223zzf; src/sg/cPerson.*).
// What is compared of a body's run, and what is not, is in tests/sg_person_fx.h.
//
// SG_PersonClass_Tables: our object's ten faces hold the tables of those faces (registered with vtpair for every other
// test), its five vbptrs vbtables with the image's entries; each body of the class sits in the image's slot we gave it;
// and slot by slot our person overrides cLocomotable's body exactly where the game's does (each entry followed through
// its thunks). What the inherited slots do has its test in tests/sg_locomotable_class.cpp and the groups it names.
//
// SG_PersonClass_Lifetime: the constructor (0x28a660), whole or as a base with the vbptrs set, the counted members then
// drawn, and the destructor (0x28a960). Compared: every constructed word over 0x400 bytes (our tables as the image's of the
// same face, pointers by what they point at), the releases in order, every delete (which block, its size), the counts.
//
// SG_PersonClass_Counting: an object of the class factory (0x28c6f0) counted and asked for interfaces through every
// face's own slots 0-2, then let go by the last Release or by the deleting destructor (0x28abd0): the counts, the answers
// (which face), the object's words, the deletes.
//
// Narrowings:
//   - the word at +0x380, which the constructor (0x28a660) does not write, is only checked to be left alone, and the
//     object's memory is not compared after its destructor (0x28a960);
//   - no reference's Release throws, and memory never runs out: the factory answers null then (0x28c722), our operator new
//     throws;
//   - ReadFromStream's two words are given by every stream: the game reads its own unwritten locals otherwise (0x28d09d;
//     DEVIATION(init) in the source);
//   - what connects under a person is always a tree node: OnEvent uses it unchecked (0x28cb77, 0x28cba3).
// mPlacedTransform +0x17c: as tests/sg_person_fx.h says.
#include "heap_poison.h"
#include "sg_person_fx.h"
#include "vt_pairs.h"

#include "ifaces/cTSBehaviorNode.h"
#include "sg/cCompositionTreeNodeImpl.h"
#include "sg/cIAnimatable.h"
#include "sg/cILocomotable.h"
#include "sg/cObjectGraphNodeImpl.h"
#include "sg/cPersonInternals.h"
#include "sg/cTransformNodeImpl.h"

#define PC_TABLES(X)                                                                                                    \
    X(PcPrimary,                                                                                                        \
      "??_7cPerson@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIObjectV@nTSSG@@UcObjectBehaviorTraits@2@@nGZEvent@@@",        \
      0xdb2378)                                                                                                         \
    X(PcPersist, "??_7cPerson@nTSSG@@6BcIGZPersistSerializableReferent@@@", 0xdb249c)                                   \
    X(PcPlaceable, "??_7cPerson@nTSSG@@6BcIPlaceable@1@@", 0xdb24bc)                                                    \
    X(PcSpatial, "??_7cPerson@nTSSG@@6BcISpatialDataSource@1@@", 0xdb24e0)                                              \
    X(PcIllumination, "??_7cPerson@nTSSG@@6BcIIlluminationDataSource@1@@", 0xdb2508)                                    \
    X(PcAggregate, "??_7cPerson@nTSSG@@6BcIEdithObjectAggregate@@@", 0xdb2520)                                          \
    X(PcObject, "??_7cPerson@nTSSG@@6BcIBoundedNode@nGZSceneGraph@@@", 0xdb2574)                                        \
    X(PcAnimatable, "??_7cPerson@nTSSG@@6BcLocomotable@1@@", 0xdb2794)                                                  \
    X(PcLocomotable, "??_7cPerson@nTSSG@@6BcILocomotable@1@@", 0xdb2814)                                                \
    X(PcPerson, "??_7cPerson@nTSSG@@6BcIPerson@1@@", 0xdb2868)                                                          \
    X(PcVbtable, "??_8cPerson@nTSSG@@7BcIObjectV@1@@", 0xdb28bc)                                                        \
    X(PcObjectVbtable, "??_8cPerson@nTSSG@@7BcIObject@1@@", 0xdb28d4)                                                   \
    X(PcAnimatableVbtable, "??_8cPerson@nTSSG@@7BcIAnimatable@1@@", 0xdb28dc)                                           \
    X(PcLocomotableVbtable, "??_8cPerson@nTSSG@@7B@", 0xdb28e8)                                                         \
    X(PcPersonVbtable, "??_8cPerson@nTSSG@@7BcIPerson@1@@", 0xdb28f8)
VTFACES_TABLES(PC_TABLES);

namespace {

#define PC_PAIR(name, symbol, rva) {"cPerson " #name, rva, [] { return static_cast<const void *>(&VTF_##name); }},
const vtpair::Entry kPairs[] = {PC_TABLES(PC_PAIR)};
#undef PC_PAIR
REGISTER_VT_PAIRS(kPairs);

} // namespace

using namespace personfx;

namespace {

// ---- the class's layout ----
struct FaceFact {
    const char *name;
    uint32_t at, imageTable, baseAt, baseTable; // cLocomotable's face and table (0: a face of the person alone)
    unsigned slots, baseSlots;
    bool counted; // its slots 0-2 are cIGZUnknown's
};
using Loco = nTSSG::cLocomotable;
const FaceFact kFacts[] = {
    {"primary", 0, 0xdb2378, 0, 0xdb17ac, 72, 70, false},
    {"persist", 0xc, 0xdb249c, 0xc, 0xdb18c8, 7, 7, true},
    {"placeable", 0x70, 0xdb24bc, 0x70, 0xdb18e8, 8, 8, true},
    {"spatial", 0x74, 0xdb24e0, 0x74, 0xdb190c, 9, 9, true},
    {"illumination", 0x78, 0xdb2508, 0x78, 0xdb1934, 5, 5, true},
    {"aggregate", cPerson::kAggregateFace, 0xdb2520, Loco::kAggregateFace, 0xdb194c, 20, 20, true},
    {"cIObject", cPerson::kObjectFace, 0xdb2574, Loco::kObjectFace, 0xdb19a0, 135, 135, true},
    {"cIAnimatable", cPerson::kAnimatableFace, 0xdb2794, Loco::kAnimatableFace, 0xdb1bc0, 31, 31, false},
    {"cILocomotable", cPerson::kLocomotableFace, 0xdb2814, Loco::kLocomotableFace, 0xdb1c40, 20, 20, false},
    {"cIPerson", cPerson::kPersonFace, 0xdb2868, 0, 0, 21, 0, false},
};
constexpr unsigned kPrimaryFact = 0, kPersistFact = 1, kSpatialFact = 3, kAggregateFact = 5, kObjectFact = 6, kPersonFact = 9;

struct VbFact {
    uint32_t at, image;
    unsigned entries;
};
constexpr VbFact kVbFacts[] = {
    {4, 0xdb28bc, 6}, {0x394, 0xdb28d4, 2}, {0x3a0, 0xdb28dc, 3}, {0x3ac, 0xdb28e8, 4}, {0x3b8, 0xdb28f8, 1}};

// The class's own bodies by slot.
struct OwnBody {
    unsigned fact, slot;
    uint32_t rva;
};
constexpr OwnBody kOwnBodies[] = {
    {kPrimaryFact, 3, 0x28d010},    {kPrimaryFact, 4, 0x28e590},    {kPrimaryFact, 5, 0x28d9a0},
    {kPrimaryFact, 70, 0x28c300},   {kPrimaryFact, 71, 0x28c020},   {kPersistFact, 0, 0x28df70},
    {kPersistFact, 3, 0x28dff0},    {kPersistFact, 4, 0x290360},    {kSpatialFact, 8, 0x28fb00},
    {kAggregateFact, 6, 0x28d350},  {kAggregateFact, 7, 0x28d180},  {kAggregateFact, 8, 0x28d310},
    {kAggregateFact, 12, 0x28d290}, {kAggregateFact, 15, 0x28d380}, {kObjectFact, 3, 0x28caf0},
    {kObjectFact, 30, 0x28fb80},    {kObjectFact, 50, 0x28fc50},    {kObjectFact, 78, 0x28aea0},
    {kObjectFact, 89, 0x28d3e0},    {kPersonFact, 0, 0x28ee10},     {kPersonFact, 1, 0x28e230},
    {kPersonFact, 2, 0x290cb0},     {kPersonFact, 3, 0x28e720},     {kPersonFact, 4, 0x28b9a0},
    {kPersonFact, 5, 0x28b950},     {kPersonFact, 6, 0x28bb20},     {kPersonFact, 7, 0x28dee0},
    {kPersonFact, 8, 0x28b160},     {kPersonFact, 9, 0x28bf50},     {kPersonFact, 10, 0x28be70},
    {kPersonFact, 11, 0x28e060},    {kPersonFact, 12, 0x28f890},    {kPersonFact, 13, 0x28f720},
    {kPersonFact, 14, 0x28e450},    {kPersonFact, 15, 0x28e410},    {kPersonFact, 19, 0x28fa60},
    {kPersonFact, 20, 0x28cdf0},
};

uint32_t Word(const void *p, uint32_t at)
{
    uint32_t word;
    std::memcpy(&word, static_cast<const uint8_t *>(p) + at, 4);
    return word;
}

// ---- an object of the class outside a drawn world ----
constexpr uint32_t kNoted = 0x400, kHeapTag = 0x7a300000;

// Pointer words of a new person: its bases' lists and names, and its own references.
bool PointerAt(const uint8_t *self, uint32_t at)
{
    return at == 0x88 || at == 0x8c || at == 0x90 || (at == 0xa0 && Word(self, 0xb4) > 15) || (at >= 0xbc && at <= 0xd0) ||
           at == 0x100 || (at >= 0x138 && at <= 0x140) || (at == 0x15c && Word(self, 0x170) > 15) || at == 0x178 ||
           at == 0x1a0 || (at >= 0x1a8 && at <= 0x1c4) || (at >= 0x27c && at <= 0x298) || (at >= 0x358 && at <= 0x364) ||
           at == 0x36c;
}
void NoteObject(const char *label, const uint8_t *self, uint32_t size)
{
    for (uint32_t row = 0; row < size; row += 0x20) {
        drawfx::Call call;
        call.note = label;
        call.words.push_back(row);
        for (uint32_t at = row; at < row + 0x20 && at < size; at += 4) {
            const uint32_t word = Word(self, at), mapped = vtpair::ToGame(word);
            call.words.push_back(mapped != word ? mapped : PointerAt(self, at) ? Ptr(word) : word);
        }
        drawfx::gLog.push_back(std::move(call));
    }
}
// The deletes, each by the block's part in the object `self`.
void NoteDeletes(const shape::DeleteRecorder &deletes, const uint8_t *self, const uint32_t (&blocks)[3])
{
    drawfx::Call call;
    call.note = "deletes";
    for (int i = 0; i < deletes.Count(); ++i) {
        const uint32_t block = P(deletes.At(i).block);
        uint32_t part = block == P(self) ? 0 : 0xff;
        for (unsigned b = 0; b < 3; ++b)
            if (block == blocks[b]) part = 1 + b;
        call.words.push_back(part);
        call.words.push_back(deletes.At(i).size);
    }
    drawfx::gLog.push_back(std::move(call));
}
struct Blocks { // cObject's map head, the request list's, the name's text (if on the heap)
    uint32_t at[3];
    explicit Blocks(const uint8_t *self)
        : at{Word(self, 0x100), Word(self, 0x138), Word(self, 0x170) > 15 ? Word(self, 0x15c) : 0}
    {
    }
};

template <class T> void DrawRef(Rng &rng, cRZAutoRefCount<T> &ref, void *object)
{
    if (Coin(rng)) ref = reinterpret_cast<T *>(object);
}
void DrawRefs(Rng &rng, cPerson &p)
{
    DrawRef(rng, p.mOutfit, &gw.outfits[kWorn]);
    DrawRef(rng, p.mNextAgeOutfit, &gw.outfits[kNextAge]);
    DrawRef(rng, p.mShapeRef, &gw.unknown);
    DrawRef(rng, p.mSkeletonModel, &gw.keptModel);
    DrawRef(rng, p.mDynamics, &gw.dynamics.object);
}

void RunLifetime(bool original, Rng &rng, shape::DeleteRecorder &deletes)
{
    const uint8_t pattern = Coin(rng) ? 0xcd : 0x5a;
    heappoison::Scope poison(*gCtx, pattern);
    uint8_t *const self = gw.block;
    std::memset(self, pattern, sizeof gw.block);
    drawfx::AddRange(self, sizeof gw.block, kBlockTag);
    const bool whole = Coin(rng);
    if (!whole)
        for (const VbFact &v : kVbFacts) SetWord(self + v.at, GameAddress<void>(v.image));
    const Constructor make = original ? gCtx->Original<Constructor>(0x28a660)
                                      : reinterpret_cast<Constructor>(const_cast<uint8_t *>(&cPerson_Constructor));
    Note("the constructor returns this", make(self, nullptr, whole) == self);
    if (original) std::memset(self + 0x17c, 0, 0x1c);
    NoteObject("constructed", self, kNoted);
    DrawRefs(rng, *reinterpret_cast<cPerson *>(self));

    const Blocks blocks(self);
    deletes.Release();
    deletes.Begin();
    if (original)
        gCtx->Original<Destructor>(0x28a960)(self, nullptr);
    else
        reinterpret_cast<Destructor>(const_cast<uint8_t *>(&cPerson_Destructor))(self, nullptr);
    deletes.End();
    NoteDeletes(deletes, self, blocks.at);
    deletes.Release();
    Note("the word past the members", *reinterpret_cast<uint32_t *>(self + 0x380));
    NoteWorld();
}

constexpr uint32_t kIids[] = {nTSSG::cIPerson::kIid,       cPerson::kClassId, nTSSG::cILocomotable::kIid, Loco::kClassId,
                              nTSSG::cIAnimatable::kIid, 0x7d4f2bb8,        0x1d517d52,                 0x0df8ec21,
                              0xaae90adb,                0x7a365015,        0xfa1c39ed,                 0x00000001,
                              0x12345678,                0x7d14eb66};

void RunCounting(bool original, Rng &rng, shape::DeleteRecorder &deletes)
{
    using Query = bool(__fastcall *)(void *, void *, uint32_t, void **);
    using Count = uint32_t(__fastcall *)(void *, void *);
    using Delete = void *(__fastcall *)(void *, void *, uint32_t);
    const uint8_t pattern = Coin(rng) ? 0xcd : 0x5a;
    heappoison::Scope poison(*gCtx, pattern);
    using Create = void *(__cdecl *)();
    void *const node = original ? gCtx->Original<Create>(0x28c6f0)() : static_cast<void *>(cPersonAdapters::Create());
    auto *const self = static_cast<uint8_t *>(node) - cPerson::kObjectFace;
    drawfx::AddRange(self, cPerson::kSize, kHeapTag);
    if (original) std::memset(self + 0x17c, 0, 0x1c);
    NoteObject("made", self, cPerson::kSize);
    DrawRefs(rng, *reinterpret_cast<cPerson *>(self));

    uint32_t held = 0;
    for (unsigned step = 6 + rng() % 12; step != 0; --step) {
        const FaceFact &face = kFacts[1 + rng() % 6]; // the counted ones
        uint8_t *const at = self + face.at;
        const unsigned slot = held > 1 ? rng() % 3 : rng() % 2; // (the last Release is below)
        if (slot == 0) {
            const uint32_t iid = Pick(rng, kIids);
            void *out = nullptr;
            const bool found = reinterpret_cast<Query>(vtfaces::SlotOf(at, 0))(at, nullptr, iid, &out);
            Note("asked", {face.at, iid, found, Ptr(out)});
            held += found;
        } else {
            Note(slot == 1 ? "AddRef" : "Release", {face.at, reinterpret_cast<Count>(vtfaces::SlotOf(at, slot))(at, nullptr)});
            held += slot == 1 ? 1 : uint32_t(-1);
        }
    }
    NoteObject("counted", self, cPerson::kSize);

    const Blocks blocks(self);
    deletes.Release();
    deletes.Begin();
    if (Coin(rng)) { // let go of
        for (; held > 1; --held) reinterpret_cast<Count>(vtfaces::SlotOf(node, 2))(node, nullptr);
        if (held == 0) reinterpret_cast<Count>(vtfaces::SlotOf(node, 1))(node, nullptr);
        reinterpret_cast<Count>(vtfaces::SlotOf(node, 2))(node, nullptr);
    } else {
        const bool freed = Coin(rng);
        Delete destroy = reinterpret_cast<Delete>(vtfaces::SlotOf(self, 0));
        if (original)
            destroy = gCtx->Original<Delete>(0x28abd0);
        else if (Coin(rng))
            destroy = &cPersonAdapters::DeletingDestructor;
        Note("returns the object", destroy(self, nullptr, freed) == self);
        if (!freed) ::operator delete(self, size_t(cPerson::kSize));
    }
    deletes.End();
    NoteDeletes(deletes, self, blocks.at);
    deletes.Release();
    NoteWorld();
}

// ---- the small bodies ----
struct SmallWorld {
    Fake input, output, reader, behavior, grip, typeName, connected, connectedNode;
    uint32_t streamed[2];
    unsigned reads;
    const char *typeText;
    float place[7];
    uint8_t operands[16];
    int32_t answers[2]; // of the bases' bodies and of RunChangeAge
    bool hasTypeName;
};
SmallWorld gm;

uint32_t ReadWord(Fake &, const uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = gm.streamed[gm.reads++ % 2];
    return 1;
}
uint32_t ReadText(Fake &, const uint32_t *a)
{
    Note("the words read before the text", gm.reads);
    reinterpret_cast<cIGZString *>(uintptr_t(a[0]))->FromChar(gm.typeText);
    return 1;
}
uint32_t ReadTypeInfo(Fake &, const uint32_t *a)
{
    auto *const info = reinterpret_cast<cPersistTypeInfo *>(uintptr_t(a[0]));
    Note("the type record read", {});
    if (gm.hasTypeName) ++gm.typeName.refs;
    *info = {gm.hasTypeName ? reinterpret_cast<cIGZUnknown *>(&gm.typeName) : nullptr, 0, 3};
    return 0;
}

// The bases' bodies: `this` and the arguments noted, a drawn answer (its upper bits too).
uint32_t __fastcall StandRead(void *self, void *, void *stream) { return Note("cLocomotable read", {Ptr(self), Ptr(stream)}), gm.answers[0]; }
uint32_t __fastcall StandWrite(void *self, void *, void *stream) { return Note("cLocomotable write", {Ptr(self), Ptr(stream)}), gm.answers[0]; }
void __fastcall StandDetach(void *face, void *) { Note("cLocomotable::Detach", Ptr(face)); }
uint32_t __fastcall StandRemoved(void *face, void *, uint32_t object)
{
    return Note("cLocomotable::ObjectRemoved", {Ptr(face), object == P(&gw.owner) ? 1u : object}), gm.answers[0];
}
uint32_t __fastcall StandPlace(void *face, void *, uint32_t word) { return Note("cObject::PlaceAndApply", {Ptr(face), word}), gm.answers[0]; }
void __fastcall StandActivate(void *face, void *, uint32_t word) { Note("cAnimatable::Activate", {Ptr(face), word}); }
uint32_t __fastcall StandRunPrimitive(void *face, void *, void *elem, void *node, int32_t *result)
{
    Note("cLocomotable::RunPrimitive", {Ptr(face), Ptr(elem), Ptr(node), Ptr(result)});
    *result = gm.answers[1];
    return gm.answers[0];
}
// (the node's part, inside the inherited OnEvent and Write: the object has no listeners)
void __fastcall StandOnEvent(void *impl, void *, void *outer, uint32_t type, uint32_t arg, void *data, void *sender)
{
    Note("the node's OnEvent", {Ptr(impl), Ptr(outer), type, arg, Ptr(data), Ptr(sender)});
}
void __fastcall StandNodeWrite(void *impl, void *, void *outer, void *writer)
{
    Note("the node's Write", {Ptr(impl), Ptr(outer), Ptr(writer)});
}
uint32_t __fastcall StandLoadModel(void *face, void *, const char *name, uint32_t reload)
{
    Note("cAnimatable::LoadModel", {Ptr(face), reload & 0xff});
    sgfx::NoteText("model", name);
    NotePerson(); // (a reload has forgotten the outfit by now)
    return gm.answers[0];
}
uint32_t __fastcall StandQuery(void *persist, void *, uint32_t iid, void **out)
{
    Note("cLocomotable::QueryInterface", {Ptr(persist), iid, out != nullptr});
    if (out) *out = &gm.grip;
    return gm.answers[0];
}

// (its own test: tests/sg_person_scene.cpp; here only that it is called)
void __fastcall StandAddCensorBoxes(void *person) { Note("AddCensorBoxes", {Ptr(person)}); }

struct Stands {
    Services services;
    shape::StandIn censor{0x290380, shape::MemberCode(&cPerson::AddCensorBoxes), &StandAddCensorBoxes};
    BaseStandIn query{0x2876e0, kPersist0, 0, &StandQuery};
    BaseStandIn read{0x286530, kPrimary0, 3, &StandRead};
    BaseStandIn write{0x287820, kPrimary0, 4, &StandWrite};
    BaseStandIn detach{0x2873b0, kAggregate0, 6, &StandDetach};
    BaseStandIn removed{0x287050, kAggregate0, 7, &StandRemoved};
    BaseStandIn place{0x260f20, kAggregate0, 8, &StandPlace};
    BaseStandIn activate{0x272610, kAggregate0, 12, &StandActivate};
    BaseStandIn primitive{0x287460, kAggregate0, 15, &StandRunPrimitive};
    shape::StandIn event{0xa38160, shape::MemberCode(&nGZSceneGraph::cCompositionTreeNodeImpl::OnEvent), &StandOnEvent};
    shape::StandIn nodeWrite{0xa3ad50, shape::MemberCode(&nGZSceneGraph::cTransformNodeImpl::Write), &StandNodeWrite};
    BaseStandIn model{0x26dca0, kNode0, 78, &StandLoadModel};
};

void DrawSmall(Rng &rng)
{
    SmallWorld &w = gm;
    w.input.Reset<kIStream>(100);
    w.output.Reset<kOStream>(101);
    w.reader.Reset<kReader>(102);
    w.behavior.Reset<kBehavior>(103);
    w.grip.Reset<kNode>(104);
    w.typeName.Reset<animfx::kUnknown>(105);
    w.connected.Reset<animfx::kUnknown>(106);
    w.connectedNode.Reset<kNode>(107);
    w.reads = 0;
    w.streamed[0] = Mostly(rng) ? cPerson::kClassId : rng();
    w.streamed[1] = Mostly(rng) ? cPerson::kVersion : rng() % 0x20;
    w.typeText = Coin(rng) ? "cPerson" : "a type name too long for the buffer in the string";
    w.hasTypeName = Coin(rng);
    for (float &value : w.place) value = DrawFloat(rng);
    for (uint8_t &operand : w.operands) operand = uint8_t(rng());
    drawfx::AddRange(w.operands, sizeof w.operands, kHeapTag + 0x1000);
    drawfx::AddRange(w.answers, sizeof w.answers, kHeapTag + 0x2000);
    w.answers[0] = int32_t(rng() & (Coin(rng) ? 0xffffffffu : 0xffffff00u));
    w.answers[1] = int32_t(rng());
    w.input.On(9, &ReadWord);
    w.input.On(15, &ReadText);
    w.reader.On(26, &ReadTypeInfo);
    w.behavior.Returns(3, Half(rng, Coin(rng) ? cPerson::kChangeAgePrimitive : rng()));
    w.behavior.Returns(16, w.operands);
    w.grip.On(54, [](Fake &, const uint32_t *a) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gm.place, sizeof gm.place);
        return a[0];
    });
    const bool hasGrip = Often(rng);
    gw.node.On(91, [](Fake &self, const uint32_t *a) {
        sgfx::NoteText("the node", reinterpret_cast<const char *>(uintptr_t(a[0])));
        return self.ret[91];
    });
    gw.node.ret[91] = hasGrip ? P(&w.grip) : 0;
}

template <class T> T *As(Fake &fake) { return reinterpret_cast<T *>(&fake); }

} // namespace

DIFF_TEST(SG_PersonClass_Tables, 0x28a660)
{
    Services services;
    gCtx = &ctx;
    drawfx::ResetAll();
    gw.com.Reset<kClassObjects>(1);
    gw.steps.Reset<kNode>(2);
    gw.com.On(3, &GetClassObject);
    const auto person = reinterpret_cast<uint8_t *>(cPerson::Create()) - cPerson::kObjectFace;
    const auto walker = reinterpret_cast<uint8_t *>(Loco::Create()) - Loco::kObjectFace;
    for (const FaceFact &face : kFacts) {
        ++ctx.cases;
        if (vtpair::ToGame(Word(person, face.at)) != P(GameAddress<void>(face.imageTable)))
            ctx.Fail("%s +%#x holds 0x%08x, not the table of that face", face.name, face.at, Word(person, face.at));
        const auto *const image = GameAddress<void *const>(face.imageTable);
        for (unsigned slot = 0; slot < face.baseSlots; ++slot, ++ctx.cases) {
            const bool gameInherits =
                PastThunks(image[slot]) == PastThunks(GameAddress<void *const>(face.baseTable)[slot]);
            const bool oursInherits = PastThunks(vtfaces::SlotOf(person + face.at, slot)) ==
                                      PastThunks(vtfaces::SlotOf(walker + face.baseAt, slot));
            if (&face == &kFacts[kPersistFact] && slot == 5) continue; // Write, a jump on each: tested below
            if (gameInherits != oursInherits)
                ctx.Fail("%s slot %u: the game's %s cLocomotable's, ours %s", face.name, slot,
                         gameInherits ? "is" : "overrides", oursInherits ? "is" : "overrides it");
        }
    }
    for (const OwnBody &body : kOwnBodies) {
        ++ctx.cases;
        const FaceFact &face = kFacts[body.fact];
        const void *const reached = PastThunks(GameAddress<void *const>(face.imageTable)[body.slot]);
        if (reached != GameAddress<void>(body.rva))
            ctx.Fail("the image's %s slot %u does not reach %#x", face.name, body.slot, body.rva);
    }
    for (const VbFact &v : kVbFacts) {
        ++ctx.cases;
        const uint32_t word = Word(person, v.at);
        if (vtpair::ToGame(word) != P(GameAddress<void>(v.image)))
            ctx.Fail("vbptr +%#x holds 0x%08x, not that face's vbtable", v.at, word);
        const auto *const ours = reinterpret_cast<const int32_t *>(uintptr_t(word));
        const auto *const theirs = GameAddress<const int32_t>(v.image);
        for (unsigned i = 0; i < v.entries; ++i, ++ctx.cases)
            if (ours[i] != theirs[i]) ctx.Fail("vbtable +%#x entry %u: %d, the image's %d", v.at, i, ours[i], theirs[i]);
    }
    for (uint8_t *const object : {person, walker})
        reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t)>(vtfaces::SlotOf(object, 0))(object, nullptr, 1);
}

DIFF_TEST(SG_PersonClass_Lifetime, 0x28a960)
{
    Services services;
    gCtx = &ctx;
    sgfx::CheckSides(ctx, "lifetime", 300, &ResetWorld,
                     [&](bool original, Rng &rng) { RunLifetime(original, rng, services.deletes); });
}

DIFF_TEST(SG_PersonClass_Counting, 0x28c6f0)
{
    Services services;
    gCtx = &ctx;
    sgfx::CheckSides(ctx, "counting", 600, &ResetWorld,
                     [&](bool original, Rng &rng) { RunCounting(original, rng, services.deletes); });
}

// The person's own two answers, counted through the aggregate; everything else is cLocomotable's.
DIFF_TEST(SG_Person_QueryInterface, 0x28df70)
{
    Stands stands;
    const Body body{0x28df70, &cPersonAdapters::QueryInterface, kPersist0, 0};
    Check(ctx, "QueryInterface", 1000, &DrawSmall, [&](Rng &rng) {
        const uint32_t iid = Pick(rng, kIids);
        void *out = &gm.reader;
        const bool answered = body(iid, Mostly(rng) ? &out : nullptr);
        Note("answered", {answered, Ptr(out)});
    });
}

// ---- streams ----
DIFF_TEST(SG_Person_ReadFromStream, 0x28d010)
{
    Stands stands;
    const Body body{0x28d010, &cPersonAdapters::ReadFromStream, kPrimary0, 3};
    Check(ctx, "ReadFromStream", 500, &DrawSmall, [&](Rng &) {
        Note("read", body(As<ifaces::cIGZIStream>(gm.input)));
        Note("words read", gm.reads);
    });
}

DIFF_TEST(SG_Person_WriteToStream, 0x28e590)
{
    Stands stands;
    const Body body{0x28e590, &cPersonAdapters::WriteToStream, kPrimary0, 4};
    Check(ctx, "WriteToStream", 100, &DrawSmall,
          [&](Rng &) { Note("written", body(As<ifaces::cIGZOStream>(gm.output))); });
}

DIFF_TEST(SG_Person_Read, 0x28dff0)
{
    Stands stands;
    const Body body{0x28dff0, &cPersonAdapters::Read, kPersist0, 3};
    Check(ctx, "Read", 100, &DrawSmall, [&](Rng &) { body(As<ifaces::cIGZPersistReader>(gm.reader)); });
}

DIFF_TEST(SG_Person_GetTypeInfo, 0x290360)
{
    Stands stands;
    const Body body{0x290360, &cPersonAdapters::GetTypeInfo, kPersist0, 4};
    Check(ctx, "GetTypeInfo", 50, &DrawSmall, [&](Rng &) {
        cPersistTypeInfo info{};
        Note("returns the info", body(&info) == &info);
        sgfx::NoteTypeInfo("type info", &info);
    });
}

// ---- cISpatialDataSource, the aggregate ----
DIFF_TEST(SG_Person_GetHeadGrip, 0x28fb00)
{
    Stands stands;
    const Body body{0x28fb00, &cPersonAdapters::GetHeadGrip, kSpatial0, 8};
    Check(ctx, "GetHeadGrip", 300, &DrawSmall, [&](Rng &rng) {
        float position[4] = {-1.0f, -2.0f, -3.0f, -4.0f};
        Note("found", body(Often(rng) ? position : nullptr));
        for (const float value : position) Note("position", std::bit_cast<uint32_t>(value));
    });
}

DIFF_TEST(SG_Person_Detach, 0x28d350)
{
    Stands stands;
    const Body body{0x28d350, &cPersonAdapters::Detach, kAggregate0, 6};
    Check(ctx, "Detach", 50, &DrawSmall, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_ObjectRemoved, 0x28d180)
{
    Stands stands;
    const Body body{0x28d180, &cPersonAdapters::ObjectRemoved, kAggregate0, 7};
    Check(ctx, "ObjectRemoved", 1000,
          [](Rng &rng) {
              DrawSmall(rng);
              if (!Mostly(rng)) gw.node.Returns(120, 0u);
              if (!Mostly(rng)) gw.face.Returns(19, 0u);
              if (Coin(rng)) Person().mOutfitIndex = -1;
          },
          [&](Rng &rng) {
              const uint32_t objects[] = {0, P(&gw.owner), P(&gw.owner), 0x1234};
              Note("answer", body(Pick(rng, objects)));
          });
}

DIFF_TEST(SG_Person_PlaceAndApply, 0x28d310)
{
    Stands stands;
    const Body body{0x28d310, &cPersonAdapters::PlaceAndApply, kAggregate0, 8};
    Check(ctx, "PlaceAndApply", 200,
          [](Rng &rng) {
              DrawSmall(rng);
              gw.hasPerson = true;
          },
          [&](Rng &rng) { Note("answer", body(rng())); });
}

DIFF_TEST(SG_Person_Activate, 0x28d290)
{
    Stands stands;
    const Body body{0x28d290, &cPersonAdapters::Activate, kAggregate0, 12};
    Check(ctx, "Activate", 50, &DrawSmall, [&](Rng &rng) { body(rng()); });
}

// The simulator's own primitive goes to RunChangeAge (its own test: tests/sg_person_outfit.cpp), which reads the operands and
// answers -1 for ages it does not know; every other primitive to cLocomotable.
DIFF_TEST(SG_Person_RunPrimitive, 0x28d380)
{
    Stands stands;
    const Body body{0x28d380, &cPersonAdapters::RunPrimitive, kAggregate0, 15};
    Check(ctx, "RunPrimitive", 1000,
          [](Rng &rng) {
              DrawSmall(rng);
              gw.hasPerson = false; // ChangeAge ends at once
          },
          [&](Rng &) {
              Note("ran", body(&gm.connected, &gm.behavior, &gm.answers[1]));
              Note("the primitive's result", uint32_t(gm.answers[1]));
          });
}

// ---- cIObject ----
DIFF_TEST(SG_Person_OnEvent, 0x28caf0)
{
    Stands stands;
    const Body body{0x28caf0, &cPersonAdapters::OnEvent, kNode0, 3};
    Check(ctx, "OnEvent", 500, &DrawSmall, [&](Rng &rng) {
        using nGZSceneGraph::cGraphConnChanged;
        gm.connected.AddFace(nGZSceneGraph::cICompositionTreeNode::kIid, gm.connectedNode);
        cGraphConnChanged change(rng() % 3, nullptr, As<nGZSceneGraph::cIObjectGraphNode>(gm.connected), rng());
        drawfx::AddRange(&change, sizeof change, kHeapTag + 0x3000);
        const uint32_t type = Often(rng) ? cGraphConnChanged::kEventId : rng();
        body(type, rng(), &change, As<cIGZUnknown>(gw.unknown));
    });
}

DIFF_TEST(SG_Person_LoadModel, 0x28aea0)
{
    Stands stands;
    const Body body{0x28aea0, &cPersonAdapters::LoadModel, kNode0, 78};
    Check(ctx, "LoadModel", 500, &DrawSmall, [&](Rng &rng) { Note("loaded", body("a model's name", uint8_t(Coin(rng)))); });
}

// ---- cIPerson: what it knows ----
DIFF_TEST(SG_Person_GetSimPerson, 0x28fa60)
{
    Stands stands;
    const Body body{0x28fa60, &cPersonAdapters::GetSimPerson, kPerson0, 19};
    Check(ctx, "GetSimPerson", 50, &DrawSmall, [&](Rng &) { Note("the person", Ptr(body())); });
}

// cIPerson 16-18 are folded one-line getters in the image: called there and in our table.
DIFF_TEST(SG_Person_OutfitGetters, 0x28a660)
{
    Stands stands;
    Check(ctx, "outfit getters", 50, &DrawSmall, [&](Rng &) {
        using Getter = uint32_t(__fastcall *)(void *, void *);
        void *const face = Self() + kFaceAt[kPerson0];
        const auto get = [&](unsigned slot) {
            return reinterpret_cast<Getter>(static_cast<void *const *>(gw.tables[kPerson0])[slot])(face, nullptr);
        };
        Note("the outfit", Ptr(get(16)));
        Note("its index and special id", {get(17), get(18)});
    });
}

// Write (persist 5) is a jump (0x290fd0) to the node's own: called through each side's table.
DIFF_TEST(SG_Person_Write, 0x28a660)
{
    Stands stands;
    Check(ctx, "Write", 20, &DrawSmall, [&](Rng &) {
        using Write = void(__fastcall *)(void *, void *, void *);
        void *const face = Self() + kFaceAt[kPersist0];
        reinterpret_cast<Write>(static_cast<void *const *>(gw.tables[kPersist0])[5])(face, nullptr, &gm.output);
    });
}
