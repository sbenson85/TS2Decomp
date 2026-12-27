// Differential tests for the attribute outlet. The extension's base event handling and the layer evaluation have
// independent stand-ins; Bind's owner, receiver and entry range are fakes; the names' and the targets' heap blocks go
// through the logged operator new.
#include "anim_channels_fixture.h"
#include "anim_channels_outlet_fixture.h"
#include "game/vtable.h"
#include "sg/AnimChannels.h"
#include "sg/cChannelUberOutletAttribute.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cExtension.h"
#include "sg/cNullArrayAttributeEntryIterator.h"

#include <algorithm>
#include <array>
#include <bit>

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;
using namespace outfx;

using A = cChannelUberOutletAttributeAdapters;

// The class's own members after the base's part, as the tests write them.
struct AttributeFields : OutletView {
    uint32_t attributeId;          // +0xe0
    std::string attributeName;     // +0xe4
    std::string scopeName;         // +0xfc
    uint32_t componentCount;       // +0x114
    float value[4];                // +0x118
    void *receiver;                // +0x128
    std::vector<uint32_t> targets; // +0x12c
};
static_assert(offsetof(AttributeFields, attributeId) == offsetof(cChannelUberOutletAttribute, attributeId) &&
              offsetof(AttributeFields, attributeName) == offsetof(cChannelUberOutletAttribute, attributeName) &&
              offsetof(AttributeFields, scopeName) == offsetof(cChannelUberOutletAttribute, scopeName) &&
              offsetof(AttributeFields, componentCount) == offsetof(cChannelUberOutletAttribute, componentCount) &&
              offsetof(AttributeFields, value) == offsetof(cChannelUberOutletAttribute, value) &&
              offsetof(AttributeFields, receiver) == offsetof(cChannelUberOutletAttribute, receiver) &&
              offsetof(AttributeFields, targets) == offsetof(cChannelUberOutletAttribute, targets));
using AttributeView =
    LifetimeView<AttributeFields, cChannelUberOutletAttribute, A, &AN_cChannelUberOutletAttribute_Constructor>;

struct Layout {
    AttributeView outlet{};
    uint32_t faces[10]{};
};
static_assert(sizeof(Layout) == cChannelUberOutletAttribute::kSize);

Layout world;
alignas(cChannelUber) uint8_t channelStorage[12][cChannelUber::kSize];
cChannelUber *const channels = reinterpret_cast<cChannelUber *>(channelStorage);
int32_t offsets[] = {-4, 0x158, 0x138, 0x140, 0x14c};
int32_t faceOffsets[] = {-4, -12};void *unknownTable[3];
void *outletTable[30];
void *attributeTable[8];
void *extensionTable[27];
void *queryOut;
void **observedOut;

void *At(size_t offset) { return reinterpret_cast<uint8_t *>(&world) + offset; }

// The slots test (AnimOutletAttribute_Slots) runs the tests below with our side calling through our compiler's whole
// table of the face (as our constructor stores it, outfaces) instead of the image's table with the one slot replaced.
bool gOwnTables;

void *const *OwnTable(uint32_t tableRva)
{
    if (tableRva == 0xe6421c) return reinterpret_cast<void *const *>(&VTF_OutAttrVtFace);
    if (tableRva == 0xe64240) return reinterpret_cast<void *const *>(&VTF_OutAttrVtExtension);
    if (tableRva == 0xe64170) return reinterpret_cast<void *const *>(&VTF_OutAttrVtPersist);
    if (tableRva == 0xe641a0) return reinterpret_cast<void *const *>(&VTF_OutAttrVtOutlet);
    if (tableRva == 0xe64190) return reinterpret_cast<void *const *>(&VTF_OutAttrVtUnknown);
    return GameAddress<void *>(tableRva);
}

// Fills a test's copy of a face's table: the image's, with our replacement in `slot` on our side; or, in the slots
// test, our compiler's whole table on our side. Stand-ins a test writes afterwards apply to either.
void LoadFace(void **table, uint32_t tableRva, size_t size, unsigned side, int slot = -1, void *ours = nullptr)
{
    std::copy_n(side && gOwnTables ? OwnTable(tableRva) : GameAddress<void *>(tableRva), size, table);
    if (side && !gOwnTables && slot >= 0) table[slot] = ours;
}

void SetUp(uint32_t seed)
{
    StartSide();
    svcfx::AddRange(&world, sizeof(world), 0x06000000);
    svcfx::AddRange(channels, sizeof(channels), 0x07000000);
    auto &self = world.outlet;
    self.primaryVtable = GameAddress<void>(0xe64168);
    self.vbtable = offsets;
    self.referenceCount = 60;
    self.persistVtable = GameAddress<void>(0xe64170);
    self.owner = nullptr;
    self.nextExtension = nullptr;
    self.binding = nullptr;
    self.firstWeights = nullptr;
    self.secondWeights = nullptr;
    self.channels.clear();
    self.additiveChannels.clear();
    self.layerWeights.fill(0.0f);
    self.layerScales.fill(0.0f);
    self.activeLayers.fill(-1);
    self.firstChannelSpecial = seed % 3 ? 0xff : 0;
    self.reverseComposition = seed & 1 ? 0x80 : 0;
    self.weight = -100.0f;
    self.firstWeight = 0.0f;
    self.target = nullptr;
    self.attributeId = 0x51000000u + seed;
    self.componentCount = seed % 6;
    for (unsigned i = 0; i < 4; ++i) self.value[i] = float(i) - 7.5f;
    self.receiver = nullptr;
    self.targets.clear();
    std::fill(std::begin(world.faces), std::end(world.faces), 0);
    PutP(At(0x13c), unknownTable);
    PutP(At(0x144), outletTable);
    // The outlet face's vbptr, as the game's objects carry it: the base QueryInterface (C++) reaches the counted
    // cIGZUnknown through it.
    PutP(At(0x148), faceOffsets);
    PutP(At(0x150), attributeTable);    PutP(At(0x15c), extensionTable);
    queryOut = reinterpret_cast<void *>(0x5e5e5e5e);
    observedOut = &queryOut;
}

uint32_t __fastcall LogRef(void *face, void *)
{
    Ev(0xb5000000);
    Ev(P(face));
    Ev(P(*observedOut));
    return ++F(face == At(0x13c) ? 0 : 1).refs;
}

// ---- the names ----
// Lengths around the small-buffer limit (15) and the big-block limit (0x1000 bytes with the terminator).
constexpr uint32_t kLengths[] = {0, 1, 7, 15, 16, 31, 47, 0xfff, 0x1005};

char sourceA[0x1100];
char sourceB[0x1100];

const char *Fill(char *to, uint32_t length, char first)
{
    for (uint32_t i = 0; i < length; ++i) to[i] = char(first + i % 23);
    to[length] = 0;
    return to;
}

// A name buffer's place. A big block's buffer sits at the first 32-byte boundary past its raw block's header, so its
// offset in the block follows malloc's address: compared are the block, the alignment and the raw pointer kept before it.
uint32_t Where(const char *data)
{
    const uint32_t at = Norm(P(data));
    const int index = int(at >> 24) - 1;
    if (index < 0 || index >= int(gBlockCount) || (at & 0xffffff) < 4) return at; // the small buffer, or a block's start
    const uint32_t start = P(gBlocks[index]);
    if (reinterpret_cast<const uint32_t *>(data)[-1] != start) return at;
    return (at & 0xff000000u) | 0x800000u | (P(data) == ((start + 0x23) & ~0x1fu));
}

// The string's state: size, capacity, whether its buffer is on the heap, its text packed four bytes a word.
void RecordString(Blob &out, const std::string &text)
{
    out.push_back(uint32_t(text.size()));
    out.push_back(uint32_t(text.capacity()));
    out.push_back(Where(text.data()));
    for (size_t i = 0; i < text.size(); i += 4) {
        uint32_t word = 0;
        std::memcpy(&word, text.data() + i, std::min<size_t>(4, text.size() - i));
        out.push_back(word);
    }
}

// Forgets the names without releasing them: their blocks are the logged ones, which EndSide frees unless the call did.
void ResetNames()
{
    auto &self = world.outlet;
    ::new (&self.attributeName) std::string;
    ::new (&self.scopeName) std::string;
}

// The starting names, allocated (armed, so their blocks are logged and indexed) before the call.
void StartNames(std::mt19937 &rng, uint32_t first, uint32_t second)
{
    auto &self = world.outlet;
    gArmed = true;
    self.attributeName.assign(kLengths[first], 'q');
    self.scopeName.assign(kLengths[second], 'r');
    gArmed = false;
    if (rng() % 2) self.attributeName.resize(self.attributeName.size() / 2);
}

} // namespace

DIFF_TEST(AnimOutletAttribute_SetNames, 0x9eeb60)
{
    const char *const names[] = {"small to small", "small to heap", "heap kept", "heap grown", "big block",
                                 "scope from own name", "attribute from own name", "first allocation fails",
                                 "second allocation fails", "empty"};
    Paths<std::size(names)> paths{names};
    Scope allocations;
    for (uint32_t seed = 0; seed < 2430; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            ResetNames();
            std::mt19937 rng(seed);
            const uint32_t startA = seed % 9, startB = seed / 9 % 9;
            StartNames(rng, startA, startB);
            const uint32_t lengthA = kLengths[rng() % 9], lengthB = kLengths[rng() % 9];
            const char *argA = Fill(sourceA, lengthA, 'a');
            const char *argB = Fill(sourceB, lengthB, 'A');
            auto &self = world.outlet;
            const unsigned alias = seed / 81 % 5;
            if (alias == 3) argB = self.attributeName.c_str();
            if (alias == 4) argA = self.attributeName.c_str() + std::min<size_t>(self.attributeName.size(), rng() % 5);
            gFailAt = seed / 405 % 6 >= 2 ? int(gNews + 1 + (seed & 1)) : 0;
            LoadFace(attributeTable, 0xe6421c, 8, side, 0, Addr(&A::SetNames));
            const size_t oldCapA = self.attributeName.capacity(), oldCapB = self.scopeName.capacity();
            const int news = gNews;
            ctx.Mark(side ? "replacement" : "image");
            const int how = Ended([&] { RawSlot<0, void>(At(0x150), argA, argB); });
            if (side == 0) {
                const int made = gNews - news;
                if (how == 2) paths.Hit(made <= 1 ? 7 : 8);
                if (alias == 3) paths.Hit(5);
                if (alias == 4) paths.Hit(6);
                if (how == 0) {
                    const size_t capA = self.attributeName.capacity(), capB = self.scopeName.capacity();
                    if (oldCapA <= 15 && capA <= 15) paths.Hit(0);
                    if (oldCapA <= 15 && capA > 15) paths.Hit(1);
                    if (oldCapB > 15 && capB == oldCapB) paths.Hit(2);
                    if (oldCapB > 15 && capB > oldCapB) paths.Hit(3);
                    if (capA >= 0xfff || capB >= 0xfff) paths.Hit(4);
                    if (self.attributeName.empty() || self.scopeName.empty()) paths.Hit(9);
                }
            }
            outcomes[side].push_back(how);
            RecordString(outcomes[side], self.attributeName);
            RecordString(outcomes[side], self.scopeName);
            outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
            ResetNames();
            EndSide(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute names", seed)) return;
    }
    paths.Check(ctx, "attribute names");
}

namespace {

void NameSlot(difftest::Context &ctx, unsigned slot, void *ours, const char *label)
{
    Scope allocations;
    for (uint32_t seed = 0; seed < 162; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            ResetNames();
            std::mt19937 rng(seed);
            StartNames(rng, seed % 9, seed / 9 % 9);
            auto &self = world.outlet;
            LoadFace(attributeTable, 0xe6421c, 8, side, int(slot), ours);
            if (rng() % 2) std::swap(self.attributeName, self.scopeName);
            const auto *const result = slot == 4 ? RawSlot<4, const char *>(At(0x150)) : RawSlot<5, const char *>(At(0x150));
            outcomes[side].push_back(Where(result));
            RecordString(outcomes[side], self.attributeName);
            RecordString(outcomes[side], self.scopeName);
            ResetNames();
            EndSide(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], label, seed)) return;
    }
}

} // namespace

DIFF_TEST(AnimOutletAttribute_GetAttributeName, 0x9ee830)
{
    NameSlot(ctx, 4, Addr(&A::GetAttributeName), "attribute name");
}

DIFF_TEST(AnimOutletAttribute_GetScopeName, 0x9ee790)
{
    NameSlot(ctx, 5, Addr(&A::GetScopeName), "scope name");
}

namespace {

// cExtension::OnEvent 0xa3bd10 and Bind 0x9ee500 as the event handler reaches them.
void __fastcall RecordEvent(void *face, void *, uint32_t type, uint32_t argument, void *data, uint32_t extra)
{
    Ev(0x3bd10);
    Ev(P(face));
    Ev(type);
    Ev(argument);
    Ev(P(data));
    Ev(extra);
}

// ---- Bind's partners (0x9ee500), derived from the producers Bind meets in the game ----
// The owner's QueryInterface (slot 0): the cICompositionTreeNode face 0x4512dd13 the receiver F(10), the
// cITransformNode face (the base SetOwner's query) F(11) when value[0] says the owner has one; each answer counted, as a
// node's QueryInterface counts it. Anything else: false, the out left alone. The out argument is not logged ('x': a
// local of the caller, or the base outlet's target field, compared with the object).
uint32_t OwnerQuery(svcfx::Obj *self, uint32_t *args)
{
    svcfx::Obj *answer = nullptr;
    if (args[0] == nGZSceneGraph::cICompositionTreeNode::kIid) answer = &F(10);
    else if (args[0] == nGZSceneGraph::cITransformNode::kIid && self->value[0]) answer = &F(11);
    if (!answer) return 0;
    *reinterpret_cast<void **>(args[1]) = answer;
    ++answer->refs;
    return 1;
}

// The receiver's entries, as a node's name list hands them out (cLightRefAttributeNameIterator::Get: the entry's first
// word the scope, the second the name). Names and scopes differ in case and by a character from the outlet's.
struct Entry {
    const char *scope;
    const char *name;
};
constexpr const char *kEntryScopes[] = {"body", "BODY", "head", "", "*"};
constexpr const char *kEntryNames[] = {"alpha", "Alpha", "beta", "", "alphas"};
constexpr const char *kOutletNames[] = {"alpha", "ALPHA", "beta", "", "alph"};
constexpr const char *kOutletScopes[] = {"*", "body", "Body", "head", "", "**"};
Entry gEntries[24];
uint32_t gEntryCount;

// The receiver's slot 51 (the range of the entries under an attribute id, by hidden pointer): a cursor F(12) and the
// ends F(13) / F(14), each counted (the image's producers hand out counted clones). value[0] is the position.
uint32_t MakeRange(svcfx::Obj *, uint32_t *args)
{
    auto *const range = reinterpret_cast<nGZSceneGraph::cArrayAttributeEntryRange *>(args[0]);
    F(12).value[0] = 0;
    F(13).value[0] = 0;
    F(14).value[0] = gEntryCount;
    range->mCurrent = reinterpret_cast<nGZSceneGraph::cIArrayAttributeEntryIterator *>(&F(12));
    range->mBegin = reinterpret_cast<nGZSceneGraph::cIArrayAttributeEntryIterator *>(&F(13));
    range->mEnd = reinterpret_cast<nGZSceneGraph::cIArrayAttributeEntryIterator *>(&F(14));
    for (unsigned i = 12; i < 15; ++i) ++F(i).refs;
    return args[0];
}
// Slot 4: the same position (the producers' shared IsEqual 0x17b680 / 0x178550).
uint32_t SamePlace(svcfx::Obj *self, uint32_t *args)
{
    return self->value[0] == reinterpret_cast<svcfx::Obj *>(uintptr_t(args[0]))->value[0];
}
// Slot 5 (hidden out, 'x': a local of the caller): the entry at the position.
uint32_t EntryHere(svcfx::Obj *self, uint32_t *args)
{
    if (self->value[0] >= gEntryCount) std::abort(); // a read past the end: the loop's test is wrong on this side
    auto *const out = reinterpret_cast<nGZSceneGraph::cArrayAttributeEntryName *>(args[0]);
    out->mGroup = reinterpret_cast<const char *>(uintptr_t(P(gEntries[self->value[0]].scope)));
    out->mName = reinterpret_cast<const char *>(uintptr_t(P(gEntries[self->value[0]].name)));
    return args[0];
}
// Slot 6.
uint32_t StepPlace(svcfx::Obj *self, uint32_t *)
{
    ++self->value[0];
    return 0;
}

// The owners F(8) and F(9) (transform face when value[0]), the receiver F(10), its range F(12)..F(14), `count` entries
// drawn from the lists above.
void ArmReceiver(std::mt19937 &rng, uint32_t count)
{
    for (unsigned owner = 8; owner < 10; ++owner) {
        F(owner).Set(0, "dx", 0, &OwnerQuery);
        F(owner).value[0] = rng() % 2;
    }
    F(10).Set(26, "", 0u);
    F(10).Set(51, "xd", 0, &MakeRange);
    F(12).Set(4, "p", 0, &SamePlace);
    F(12).Set(5, "x", 0, &EntryHere);
    F(12).Set(6, "", 0, &StepPlace);
    gEntryCount = count;
    for (uint32_t i = 0; i < count; ++i) {
        gEntries[i] = {kEntryScopes[rng() % std::size(kEntryScopes)], kEntryNames[rng() % std::size(kEntryNames)]};
    }
}

// The outlet's names (short: they stay in the small buffers, no allocation).
void OutletNames(std::mt19937 &rng)
{
    ResetNames();
    world.outlet.attributeName = kOutletNames[rng() % std::size(kOutletNames)];
    world.outlet.scopeName = kOutletScopes[rng() % std::size(kOutletScopes)];
}

// The targets and the receiver Bind leaves, and the words around them (the names' small buffers keep earlier sides'
// bytes: their sizes are compared; the targets' three pointers are compared as the vector's block, size and contents).
// `head`: the words before the names too (a test whose sides store different vbtables records them itself).
void RecordBound(Blob &out, bool head = true)
{
    const auto &self = world.outlet;
    if (head) Words(out, &world, 0xe4);
    Words(out, At(0x114), 0x12c - 0x114);
    Words(out, At(0x138), sizeof(world) - 0x138);
    out.push_back(uint32_t(self.attributeName.size()));
    out.push_back(uint32_t(self.scopeName.size()));
    out.push_back(self.targets.data() ? svcfx::Norm(P(self.targets.data())) : 0);
    out.push_back(uint32_t(self.targets.capacity()));
    out.push_back(uint32_t(self.targets.size()));
    for (const uint32_t target : self.targets) out.push_back(target);
    for (unsigned i = 5; i < 15; ++i) out.push_back(uint32_t(F(i).refs));
    out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

} // namespace

// The event handler: an attribute change (0xe9dd42cf) binds again (Bind 0x9ee500, the real one on both sides: with no
// owner it only clears the targets and the receiver, which the test fills beforehand), anything else goes to cExtension's
// handler (a logging stand-in).
DIFF_TEST(AnimOutletAttribute_OnEvent, 0x9ee7b0)
{
    shape::StandIn extension(0xa3bd10, &nGZSceneGraph::cExtensionAdapters::OnEvent, &RecordEvent);
    constexpr uint32_t types[] = {0xe9dd42cf, 0x5b51e806, 0xe9dd42ce, 0x69dd42cf, 0};
    const char *const names[] = {"bound", "not bound"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            std::mt19937 rng(seed);
            LoadFace(extensionTable, 0xe64240, 27, side, 3, Addr(&A::OnEvent));
            const uint32_t type = seed % 6 == 5 ? rng() : types[seed % 6];
            const uint32_t argument = rng(), extra = rng();
            void *const data = seed % 3 ? At(rng() % 0x160 & ~3u) : nullptr;
            // Three targets fit the block the first side allocated, so neither Bind nor this allocates afterwards.
            world.outlet.targets.assign(seed % 4, seed);
            world.outlet.receiver = seed % 5 ? &F(10) : nullptr;
            ctx.Mark(side ? "replacement" : "image");
            RawSlot<3, void>(At(0x15c), type, argument, data, extra);
            if (side == 0) paths.Hit(type == 0xe9dd42cf ? 0 : 1);
            outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
            // The names' small buffers (+0xe4 .. +0x114) keep earlier sides' bytes; their sizes are compared below.
            Words(outcomes[side], &world, 0xe4);
            Words(outcomes[side], At(0x114), sizeof(world) - 0x114);
            outcomes[side].push_back(uint32_t(world.outlet.attributeName.size()));
            outcomes[side].push_back(uint32_t(world.outlet.scopeName.size()));
            outcomes[side].push_back(uint32_t(world.outlet.targets.size()));
            for (const uint32_t target : world.outlet.targets) outcomes[side].push_back(target);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute event", seed)) return;
    }
    paths.Check(ctx, "attribute event");
}

// Bind, called directly (it is no slot): the owner (extension slot 18, the image's cExtension::GetOwner) asked for its
// cICompositionTreeNode face, the receiver's tag read (GetNodeTag 0xae7900), then the entries of the outlet's attribute
// id walked and the indices of those whose name (and scope, unless the outlet's is "*") match case-blind kept. Narrowing:
// an owner always answers the 0x4512dd13 query (the image's Bind calls through the null receiver otherwise).
DIFF_TEST(AnimOutletAttribute_Bind, 0x9ee500)
{
    using BindFn = void(__fastcall *)(void *, void *);
    const BindFn image = ctx.Original<BindFn>(0x9ee500);
    const char *const names[] = {"no owner",       "any scope",          "scope matched", "scope differs",
                                 "name differs",   "case-blind match",   "no entries",    "grown past the old block",
                                 "old targets kept a block"};
    Paths<std::size(names)> paths{names};
    Scope allocations;
    std::vector<uint32_t>().swap(world.outlet.targets);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            std::mt19937 rng(seed * 13 + 1);
            auto &self = world.outlet;
            LoadFace(extensionTable, 0xe64240, 27, side);
            OutletNames(rng);
            const uint32_t count = seed % 7 == 0 ? 0 : 1 + rng() % (seed % 3 ? 6 : std::size(gEntries));
            ArmReceiver(rng, count);
            const bool owned = seed % 11 != 0;
            self.owner = owned ? reinterpret_cast<nGZSceneGraph::cIObjectGraphNode *>(&F(8 + seed % 2)) : nullptr;
            self.receiver = &F(rng() % 2 ? 10 : 11);
            const uint32_t old = rng() % 4;
            gArmed = true;
            if (old) self.targets.assign(old, 0x7700 + old);
            gArmed = false;
            ctx.Mark(side ? "replacement" : "image");
            Ended([&] {
                if (side) A::Bind(reinterpret_cast<cChannelUberOutletAttribute *>(&world), nullptr);
                else image(&world, nullptr);
            });
            if (side == 0) {
                const bool any = _stricmp(self.scopeName.c_str(), "*") == 0;
                if (!owned) paths.Hit(0);
                else {
                    if (any) paths.Hit(1);
                    if (!count) paths.Hit(6);
                    if (self.targets.size() > old) paths.Hit(7);
                    if (old) paths.Hit(8);
                    for (uint32_t i = 0; i < count; ++i) {
                        const bool name = _stricmp(self.attributeName.c_str(), gEntries[i].name) == 0;
                        if (!name) paths.Hit(4);
                        else if (std::strcmp(self.attributeName.c_str(), gEntries[i].name) != 0) paths.Hit(5);
                        if (name && !any) paths.Hit(_stricmp(self.scopeName.c_str(), gEntries[i].scope) ? 3 : 2);
                    }
                }
            }
            RecordBound(outcomes[side]);
            ::new (&self.targets) std::vector<uint32_t>; // its block is a side block: EndSide lets it go
            ResetNames();
            EndSide(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute bind", seed)) return;
    }
    paths.Check(ctx, "attribute bind");
}

DIFF_TEST(AnimOutletAttribute_QueryInterface, 0x9ee8b0)
{
    constexpr uint32_t iids[] = {cChannelUberOutletAttribute::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
    void *table[7];
    for (uint32_t seed = 0; seed < 640; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(table, 0xe64170, 7, side, 0, Addr(&A::QueryInterface));
            unknownTable[1] = reinterpret_cast<void *>(&LogRef);
            extensionTable[1] = reinterpret_cast<void *>(&LogRef);
            if (seed / 20 % 2) observedOut = &world.outlet.binding;
            PutP(At(0xc), table);
            const bool found = RawSlot<0, bool>(At(0xc), iids[seed % std::size(iids)], seed / 5 % 4 ? observedOut : nullptr);
            outcomes[side].push_back(found);
            outcomes[side].push_back(P(*observedOut));
            outcomes[side].push_back(F(0).refs);
            outcomes[side].push_back(F(1).refs);
            outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
            Words(outcomes[side], &world, 0xe4);
            Words(outcomes[side], At(0x114), sizeof(world) - 0x114);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute query interface", seed)) return;
    }
}

DIFF_TEST(AnimOutletAttribute_IsKindOf, 0x9eebe0)
{
    shape::StandIn adapters(0xa3c130, const_cast<uint8_t *>(&OUTFACES_cExtension_IsKindOf), &RecordKind);
    constexpr uint32_t iids[] = {cChannelUberOutletAttribute::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
    for (uint32_t seed = 0; seed < 320; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(extensionTable, 0xe64240, 27, side, 23, Addr(&A::IsKindOf));
            const bool isKind = RawSlot<23, bool>(At(0x15c), iids[seed % std::size(iids)]);
            outcomes[side].push_back(isKind);
            outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute extension kind", seed)) return;
    }
}

namespace {

const PoolSpec kPool{0x9edbf0, 0x9edc70, 0x9ee700, {0x10648f4, 0x10648f8, 0x10648fc, 0x1064900},
                     cChannelUberOutletAttribute::kSize, "attribute outlet pool"};
const LifetimeSpec kLifetime{0x9ed870, 0x9eda40, 0xe64168, 0x148, 0xe642c0, 0x154, 0xe642c8,
                             0x150, 0x15c, 0x144, cChannelUberOutletAttribute::kPoolHead, "attribute outlet lifetime"};

// The members a destructor meets: names small, at the small limit, on the heap and in a big block; targets null,
// allocated but empty, one, many and a big block. Their blocks come from the logged operator new.
uint32_t releasedNames[2];

void Members(AttributeView *self, uint8_t *, uint32_t seed)
{
    constexpr uint32_t lengths[] = {0, 3, 15, 22, 0x1003};
    std::mt19937 rng(seed * 31 + 5);
    self->attributeId = rng();
    self->componentCount = rng() % 6;
    for (auto &component : self->value) component = float(int(rng() % 2001) - 1000) / 8.0f;
    self->receiver = reinterpret_cast<void *>(uintptr_t(rng()));
    gArmed = true;
    self->attributeName.assign(lengths[seed % 5], 'n');
    self->scopeName.assign(lengths[seed / 5 % 5], 's');
    const unsigned targets = seed / 25 % 5;
    if (targets == 1) self->targets.reserve(3);
    const uint32_t count = targets == 2 ? 1 : targets == 3 ? 7 : targets == 4 ? 0x401 : 0;
    if (count) self->targets.reserve(count);
    gArmed = false;
    for (uint32_t i = 0; i < count; ++i) self->targets.push_back(rng());
    releasedNames[0] = self->attributeName.capacity() > 15 ? P(self->attributeName.data()) & 0xffffff00u : 0;
    releasedNames[1] = self->scopeName.capacity() > 15 ? P(self->scopeName.data()) & 0xffffff00u : 0;
}

// A released name keeps its old pointer's upper three bytes under the cleared first byte (the strings' final stores).
void Settle(uint8_t *object)
{
    for (unsigned i = 0; i < 2; ++i) {
        if (!releasedNames[i]) continue;
        uint8_t *const at = object + (i ? 0xfc : 0xe4);
        uint32_t word;
        std::memcpy(&word, at, 4);
        if ((word & 0xffffff00u) == releasedNames[i]) Put(at, word & 255u);
    }
}

void Lifetime(difftest::Context &ctx, unsigned operation)
{
    TestLifetime<AttributeView, cChannelUberOutletAttribute::kSize>(ctx, operation, kLifetime, &SetUp, offsets, channels,
                                                              &Members, &Settle);
}

} // namespace

DIFF_TEST(AnimOutletAttribute_PoolAllocate, 0x9edbf0) { TestPool<cChannelUberOutletAttribute>(ctx, 0, kPool, &SetUp); }
DIFF_TEST(AnimOutletAttribute_PoolFree, 0x9edc70) { TestPool<cChannelUberOutletAttribute>(ctx, 1, kPool, &SetUp); }
DIFF_TEST(AnimOutletAttribute_Create, 0x9ee700) { TestPool<cChannelUberOutletAttribute>(ctx, 2, kPool, &SetUp); }
DIFF_TEST(AnimOutletAttribute_Construct, 0x9ed870) { Lifetime(ctx, 0); }
DIFF_TEST(AnimOutletAttribute_Destruct, 0x9eda40) { Lifetime(ctx, 1); }
DIFF_TEST(AnimOutletAttribute_DeletingDestructor, 0x9edc90) { Lifetime(ctx, 2); }

namespace {

void TestExtensionTypeName(difftest::Context &ctx)
{
    SetUp(0);
    LoadFace(extensionTable, 0xe64240, 27, 0);
    const char *const original = RawSlot<25, const char *>(At(0x15c));
    LoadFace(extensionTable, 0xe64240, 27, 1, 25, Addr(&A::GetTypeName));
    const char *const ours = RawSlot<25, const char *>(At(0x15c));
    ++ctx.cases;
    // Narrowed from raw pointer identity to std::strcmp on "outlet_uber_Attribute": 0xe642f0 is referenced only by
    // GetTypeName (0x9ee4e1), so no game caller compares the returned pointer by identity.
    if (!original || !ours || std::strcmp(original, ours) != 0)
        ctx.Fail("attribute extension type name: orig '%s' ours '%s'", original ? original : "(null)", ours ? ours : "(null)");
}

void TestTypeInfo(difftest::Context &ctx)
{
    outfx::TestTypeInfo(ctx, At(0xc), 0xe64170, Addr(&A::GetTypeInfo), &SetUp, "attribute type info",
                        gOwnTables ? OwnTable(0xe64170) : nullptr);
}

} // namespace

DIFF_TEST(AnimOutletAttribute_GetExtensionTypeName, 0x9ee4e0) { TestExtensionTypeName(ctx); }

DIFF_TEST(AnimOutletAttribute_ClassId, 0x9ee780)
{
    using Fn = uint32_t(__cdecl *)();
    svcfx::Same(ctx, {ctx.Original<Fn>(0x9ee780)()}, {cChannelUberOutletAttribute::ClassId()}, "attribute class id", 0);
}

DIFF_TEST(AnimOutletAttribute_GetTypeInfo, 0x9eec10)
{
    TestTypeInfo(ctx);
}

// ---- the sampler and Apply ----
namespace {

constexpr float threshold = 0.00075f;
constexpr uint32_t kCounts[] = {0, 1, 2, 3, 4, 5, 7, 16, 17, 20};
float output[24];
void *uber[9];
void *receiverTable[8];
struct Receiver {
    void **vtable;
    uint32_t pad[3];
} receivers[2];
float layerTotal;
std::array<float, 9> laterScales;
bool rescale;
uint32_t laterCount;
unsigned layerCalls;
float additiveWeight[6];
float additiveAttribute[6][4];
unsigned nanCount;

// The layer evaluation: sets the total and, on some seeds, rewrites the layer scales or the component count the
// sampler reads afterwards.
void __fastcall WeightLayers(void *face, void *, uint32_t time)
{
    Ev(0x84000000 + layerCalls++);
    Ev(P(face));
    Ev(time);
    Ev(Bits(world.outlet.weight));
    world.outlet.weight = layerTotal;
    if (rescale) world.outlet.layerScales = laterScales;
    if (laterCount != ~0u) world.outlet.componentCount = laterCount;
}

// The Uber channel's weighted sample: answers per record and writes the record's attribute words the sampler reads
// next; on some seeds it also changes the count (the sampler keeps the one it read before the records).
float __fastcall SampleAdditive(cChannelUber *channel, void *, uint32_t time, cChannelUberOutlet::Sample *row)
{
    const unsigned index = unsigned(channel - channels) - 6;
    Ev(0xaa000000 + index);
    Ev(P(row->channel));
    Ev(row->layer);
    Ev(time);
    for (unsigned i = 0; i < 4; ++i) Ev(Bits(output[i]));
    std::copy_n(additiveAttribute[index], 4, row->attribute);
    world.outlet.componentCount ^= 0x40u;
    return additiveWeight[index];
}

// One value of the list (zeros of both signs, a negative, a denormal, infinities), or about one in six a NaN of its own
// payload: two NaNs of different payloads meet in the scale * weight product and the weighted sums.
float Weight(std::mt19937 &rng, uint32_t mark)
{
    constexpr float weights[] = {0.0f, threshold, 0.03125f, 0.25f, 0.75f, 1.0f, 2.0f, -0.0f, -0.5f,
                                 std::bit_cast<float>(1u), std::bit_cast<float>(0x80000003u),
                                 std::bit_cast<float>(0x7f800000u), std::bit_cast<float>(0xff800000u)};
    if (rng() % 6 == 0) {
        ++nanCount;
        return Nan(rng, mark);
    }
    if (rng() % 4 == 0) return 0.001f + float(rng() % 100000) / 50000.0f;
    return weights[rng() % std::size(weights)];
}

void Attribute(std::mt19937 &rng, float *to, uint32_t mark)
{
    constexpr float values[] = {0.0f, -0.0f, 1.0f, -3.5f, 1e30f, -1e30f, 0.1f, std::bit_cast<float>(5u),
                                std::bit_cast<float>(0x80000005u), std::bit_cast<float>(0x7f800000u),
                                std::bit_cast<float>(0xff800000u), 7.25e-3f};
    for (unsigned i = 0; i < 4; ++i) {
        to[i] = rng() % 3 ? float(int(rng() % 20001) - 10000) / 64.0f : values[rng() % std::size(values)];
        if (rng() % 8 == 0) {
            ++nanCount;
            to[i] = Nan(rng, mark + i);
        }
    }
}

// Twelve rows written in each vector, then cut to the case's count: a count above four reads on past a row's attribute
// words into the next row (and past the last row into the cut ones), as the image does.
void MakeRecords(uint32_t seed)
{
    std::mt19937 rng(seed);
    auto &self = world.outlet;
    const unsigned normal = seed / 4 % 6;
    const unsigned additive = seed / 24 % 5;
    nanCount = 0;
    layerTotal = seed % 7 ? (seed % 13 == 5 ? Nan(rng, 0x12) : seed % 13 == 6 ? -0.25f : 0.25f)
                          : (seed % 11 == 0 ? -0.0f : 0.0f);
    for (unsigned i = 0; i < 9; ++i) self.layerScales[i] = Weight(rng, 0x20 + i);
    rescale = seed % 5 == 2;
    for (unsigned i = 0; i < 9; ++i) laterScales[i] = Weight(rng, 0x40 + i);
    self.componentCount = kCounts[seed / 120 % std::size(kCounts)];
    laterCount = seed % 9 == 4 ? kCounts[rng() % std::size(kCounts)] : ~0u;
    self.channels.resize(12);
    self.additiveChannels.resize(12);
    for (unsigned i = 0; i < 12; ++i) {
        self.channels[i] = {&channels[i % 6], 8 - i % 9, Weight(rng, 0x30 + i)};
        for (auto &word : self.channels[i].rotation) word = float(rng() % 64);
        for (auto &word : self.channels[i].translation) word = float(rng() % 64);
        Attribute(rng, self.channels[i].attribute, 0x100 + i * 8);
        self.additiveChannels[i] = {&channels[6 + i % 6], 8 - i % 9, Weight(rng, 0x50 + i)};
        for (auto &word : self.additiveChannels[i].rotation) word = float(rng() % 64);
        for (auto &word : self.additiveChannels[i].translation) word = float(rng() % 64);
        Attribute(rng, self.additiveChannels[i].attribute, 0x180 + i * 8);
    }
    self.channels.resize(normal);
    self.additiveChannels.resize(additive);
    for (unsigned i = 0; i < 6; ++i) {
        const void *vt = uber;
        std::memcpy(&channels[i + 6], &vt, sizeof(vt));
        additiveWeight[i] = Weight(rng, 0x60 + i);
        Attribute(rng, additiveAttribute[i], 0x200 + i * 8);
    }
}

void RecordWorld(Blob &out)
{
    const auto &self = world.outlet;
    // The names' small buffers (+0xe4 .. +0x114) keep earlier tests' bytes; their sizes are compared instead.
    Words(out, &world, 0xe4);
    Words(out, At(0x114), sizeof(world) - 0x114);
    out.push_back(uint32_t(self.attributeName.size()));
    out.push_back(uint32_t(self.scopeName.size()));
    for (const auto &rows : {&self.channels, &self.additiveChannels}) {
        out.push_back(static_cast<uint32_t>(rows->size()));
        for (const auto &row : *rows) Words(out, &row, sizeof(row));
    }
    out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

} // namespace

DIFF_TEST(AnimOutletAttribute_SampleAttribute, 0x9edf90)
{
    // Each case under a drawn x87 precision and rounding mode (the Uber fake's float return passes the x87 stack); the
    // control word is compared after the call. Some cases write the result over a record's attribute words.
    const char *const names[] = {"empty",          "zero total",       "nothing above threshold", "blended",
                                 "additive",       "no additive",      "x87 24",                  "x87 53",
                                 "x87 64",         "round nearest",    "round down",              "round up",
                                 "round toward zero", "NaN pairs",     "aliased out",             "rescaled layers",
                                 "count 0",        "count 1 to 4",     "count 5 to 15",           "count 16 and up",
                                 "count changed by the layers"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 4800; ++seed) {
        Blob outcomes[2];
        std::mt19937 drawn(seed * 2654435761u + 7);
        const uint16_t cw = DrawCw(drawn);
        const float outputNan = Nan(drawn, 0x300);
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            MakeRecords(seed);
            auto &self = world.outlet;
            svcfx::AddRange(output, sizeof(output), 0x08000000);
            LoadFace(outletTable, 0xe641a0, 30, side);
            LoadFace(attributeTable, 0xe6421c, 8, side, 3, Addr(&A::SampleAttribute));
            outletTable[8] = reinterpret_cast<void *>(&WeightLayers);
            uber[8] = reinterpret_cast<void *>(&SampleAdditive);
            layerCalls = 0;
            for (unsigned i = 0; i < std::size(output); ++i) output[i] = float(seed % 17) - 8.0f + float(i);
            output[1] = -0.0f;
            output[2] = std::bit_cast<float>(0x7f800000u);
            if (seed % 4 == 1) output[seed / 4 % 4] = outputNan;
            const unsigned count = laterCount != ~0u ? laterCount : self.componentCount;
            const bool aliased = seed % 5 == 0 && self.channels.size() >= 2 && count <= 4;
            auto *const destination = aliased ? self.channels[seed / 5 % 2].attribute : output;
            bool ok;
            uint16_t after;
            const uint16_t saved = GetCw();
            ctx.Mark(side ? "replacement" : "image");
            SetCw(cw);
            ok = RawSlot<3, bool>(At(0x150), uint32_t(seed * 0x1a91367u), destination);
            after = GetCw();
            SetCw(saved);
            if (side == 0) {
                paths.Hit(6 + (cw >> 8 & 3) / 2 + (cw >> 8 & 3) / 3);
                paths.Hit(9 + (cw >> 10 & 3));
                if (nanCount >= 2) paths.Hit(13);
                if (aliased) paths.Hit(14);
                if (self.channels.empty()) paths.Hit(0);
                else if (!layerTotal) paths.Hit(1);
                else {
                    if (rescale) paths.Hit(15);
                    if (laterCount != ~0u) paths.Hit(20);
                    paths.Hit(count == 0 ? 16 : count <= 4 ? 17 : count < 16 ? 18 : 19);
                    if (!ok) paths.Hit(2);
                    else paths.Hit(3), paths.Hit(self.additiveChannels.empty() ? 5 : 4);
                }
            }
            outcomes[side].push_back(ok);
            outcomes[side].push_back(after);
            Words(outcomes[side], output, sizeof(output));
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute sampler", seed)) return;
    }
    paths.Check(ctx, "attribute sampler");
}

namespace {

uint32_t samplerCount;
bool acceptSample;
float sampled[4];
unsigned receiveCalls;
unsigned switchReceiverAt;

// The attribute face's sampler as Apply reaches it: writes the value and, on some seeds, changes the count Apply reads
// after it.
bool __fastcall SampleFake(void *face, void *, uint32_t time, float *out)
{
    Ev(0x10000000);
    Ev(P(face));
    Ev(P(out));
    Ev(time);
    for (unsigned i = 0; i < 4; ++i) {
        Ev(Bits(out[i]));
        out[i] = sampled[i];
    }
    if (samplerCount != ~0u) world.outlet.componentCount = samplerCount;
    return acceptSample;
}

// The receiver's slot 7: one entry per target with the event's type (its vtable) and the components that type carries.
// On some seeds it switches the outlet to the other receiver, changes the id and the value mid-loop: Apply reads the
// receiver and the id per target, the event once.
void __fastcall Receive(Receiver *self, void *, uint32_t id, uint32_t target, const uint32_t *event)
{
    Ev(0x70000000 + receiveCalls++);
    Ev(P(self));
    Ev(id);
    Ev(target);
    Ev(event[0]);
    const uint32_t vtables[] = {0xdb07f4, 0xdb2bc8, 0xdb5e70, 0xdb07d4};
    for (unsigned n = 0; n < 4; ++n) {
        if (event[0] != uint32_t(reinterpret_cast<uintptr_t>(GameAddress<void>(vtables[n])))) continue;
        for (unsigned i = 0; i <= n; ++i) Ev(event[1 + i]);
    }
    if (receiveCalls == switchReceiverAt) {
        world.outlet.receiver = &receivers[1];
        world.outlet.attributeId ^= 0x00ff0000u;
        world.outlet.value[0] = -1234.5f;
        world.outlet.targets.back() ^= 0x100u; // read per target: a later entry's new value is the one sent
        if (switchReceiverAt != 2 && world.outlet.targets.size() > 1) world.outlet.targets.pop_back(); // the end is not reread
    }
}

} // namespace

DIFF_TEST(AnimOutletAttribute_ApplyAttribute, 0x9edd00)
{
    const char *const names[] = {"no targets", "no count", "no channels", "no receiver", "refused",  "count 1",
                                 "count 2",    "count 3",  "count 4",     "count 0 or above 4 after sampling",
                                 "receiver switched", "count changed by the sampler", "many targets"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            std::mt19937 rng(seed * 7 + 3);
            auto &self = world.outlet;
            LoadFace(outletTable, 0xe641a0, 30, side, 2, Addr(&A::Apply));
            LoadFace(attributeTable, 0xe6421c, 8, side);
            attributeTable[3] = reinterpret_cast<void *>(&SampleFake);
            receiverTable[7] = reinterpret_cast<void *>(&Receive);
            receivers[0].vtable = receiverTable;
            receivers[1].vtable = receiverTable;
            svcfx::AddRange(receivers, sizeof(receivers), 0x08000000);
            const bool gate = rng() % 4 != 0;
            const unsigned targets = gate ? 1 + rng() % 6 : rng() % 3;
            for (unsigned i = 0; i < targets; ++i) self.targets.push_back(rng() % 50);
            self.componentCount = gate || rng() % 2 ? 1 + rng() % 6 : 0;
            const unsigned rows = gate || rng() % 2 ? 1 + rng() % 3 : 0;
            for (unsigned i = 0; i < rows; ++i) self.channels.push_back({&channels[i], 8 - i});
            self.receiver = gate || rng() % 2 ? &receivers[0] : nullptr;
            acceptSample = rng() % 5 != 0;
            samplerCount = rng() % 5 == 0 ? rng() % 7 : ~0u;
            for (auto &component : sampled) {
                component = rng() % 6 ? float(int(rng() % 2001) - 1000) / 16.0f : Nan(rng, 0x40);
            }
            receiveCalls = 0;
            switchReceiverAt = rng() % 3 == 0 ? 1 + rng() % 3 : ~0u;
            const uint32_t time = rng();
            const bool hasCount = self.componentCount != 0, hasReceiver = self.receiver != nullptr;
            ctx.Mark(side ? "replacement" : "image");
            RawSlot<2, void>(At(0x144), time);
            if (side == 0) {
                const uint32_t count = self.componentCount;
                if (!targets) paths.Hit(0);
                else if (!hasCount) paths.Hit(1);
                else if (!rows) paths.Hit(2);
                else if (!hasReceiver) paths.Hit(3);
                else if (!acceptSample) paths.Hit(4);
                else {
                    paths.Hit(5 + (std::min)(count - 1, 4u));
                    if (samplerCount != ~0u) paths.Hit(11);
                    if (receiveCalls > 1) paths.Hit(12);
                    if (switchReceiverAt < receiveCalls) paths.Hit(10);
                }
            }
            RecordWorld(outcomes[side]);
            outcomes[side].push_back(uint32_t(self.targets.size()));
            for (const uint32_t target : self.targets) outcomes[side].push_back(target);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute apply", seed)) return;
    }
    paths.Check(ctx, "attribute apply");
}

namespace {

// The framework's slot 5 (GetSystemService(id, iid, out)): F(6) when value[0] says the service exists.
uint32_t FindService(svcfx::Obj *self, uint32_t *args)
{
    if (!self->value[0]) return 0;
    *reinterpret_cast<void **>(args[2]) = &F(6);
    return 1;
}

} // namespace

// Extension-face slot 21, 0x9ee9a0 (behind the thunk 0x9ee996; lane 261123b found a table that inherits the base's
// SetOwner 0xa27be0 instead, which skips the attribute-change unsubscription and subscription and Bind). Everything runs
// for real on both sides: the base's SetOwner (the owner stored, its cITransformNode face queried) and Bind (the
// partners above). Fakes: the framework F(5) (service F(6) or none), the service's manager F(7) (slot 12 says whether
// the old owner was subscribed), the old owner F(8) and the new owner F(9) (slots 8 and 9 the subscription calls, slot 0
// the queries). The answer is not compared: the image's eax is what Bind left (callers ignore it).
DIFF_TEST(AnimOutletAttribute_SetOwner, 0x9ee9a0)
{
    const char *const names[] = {"old owner, subscribed", "old owner, not subscribed", "old owner, no service",
                                 "no old owner", "new owner bound", "no new owner"};
    Paths<std::size(names)> paths{names};
    Scope allocations;
    std::vector<uint32_t>().swap(world.outlet.targets);
    for (uint32_t seed = 0; seed < 480; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            svcfx::Globals globals;
            SetUp(seed);
            std::mt19937 rng(seed * 5 + 2);
            globals.Set(0x10c9378, &F(5));
            LoadFace(extensionTable, 0xe64240, 27, side, 21, Addr(&A::SetOwner));
            OutletNames(rng);
            ArmReceiver(rng, rng() % 8);
            // The vbtable the body reads cIExtension's place through (entry 1): the image's, or our compiler's.
            world.outlet.vbtable =
                side ? reinterpret_cast<const int32_t *>(&VTF_OutAttrVbt) : GameAddress<const int32_t>(0xe642ac);
            const bool hasService = seed / 4 % 3 != 2, subscribed = seed / 12 % 2;
            F(5).value[0] = hasService;
            F(5).Set(5, "ddp", 0, &FindService);
            F(6).Set(3, "", &F(7));
            F(7).Set(12, "pdpd", subscribed);
            for (unsigned owner = 8; owner < 10; ++owner) {
                F(owner).Set(8, "dpd");
                F(owner).Set(9, "dpd");
            }
            world.outlet.owner = seed % 2 ? reinterpret_cast<nGZSceneGraph::cIObjectGraphNode *>(&F(8)) : nullptr;
            void *const newOwner = seed / 2 % 2 ? &F(9) : nullptr;
            world.outlet.receiver = &F(10);
            world.outlet.target = rng() % 2 ? reinterpret_cast<decltype(world.outlet.target)>(&F(11)) : nullptr;
            const uint32_t old = rng() % 3;
            gArmed = true;
            if (old) world.outlet.targets.assign(old, 0x6600 + old);
            gArmed = false;
            ctx.Mark(side ? "our table" : "image table");
            Ended([&] { RawSlot<21, uint32_t>(At(0x15c), newOwner); });
            if (side == 0) {
                paths.Hit(!(seed % 2) ? 3 : !hasService ? 2 : subscribed ? 0 : 1);
                paths.Hit(newOwner ? 4 : 5);
            }
            outcomes[side].push_back(svcfx::Norm(P(world.outlet.owner)));
            // +0 and +4 the sides' own table pointers; +0x10 the owner, compared normalised above.
            Words(outcomes[side], At(8), 8);
            Words(outcomes[side], At(0x14), 0xe4 - 0x14);
            RecordBound(outcomes[side], false);
            ::new (&world.outlet.targets) std::vector<uint32_t>; // its block is a side block: EndSide lets it go
            ResetNames();
            EndSide(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute extension set owner", seed)) return;
    }
    paths.Check(ctx, "attribute extension set owner");
}

namespace {

// The slots test only: QueryInterface through slot 0 of the cIGZUnknown face (+0x13c) and the extension face (+0x15c),
// the image's tables against ours (each slot 0 a thunk to 0x9ee8b0, own slots of the class with no hook row of their
// own; tools/slotaudit.py lists them). The face's AddRef (slot 1) is the logging stand-in on both sides.
void TestFaceQuery(difftest::Context &ctx)
{
    struct Face { size_t offset; uint32_t table; size_t size; };
    static constexpr Face kFaces[] = {{0x13c, 0xe64190, 3}, {0x15c, 0xe64240, 27}};
    constexpr uint32_t iids[] = {cChannelUberOutletAttribute::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
    void *table[27];
    for (uint32_t seed = 0; seed < 320; ++seed) {
        const Face &face = kFaces[seed % std::size(kFaces)];
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(table, face.table, face.size, side);
            unknownTable[1] = reinterpret_cast<void *>(&LogRef);
            extensionTable[1] = reinterpret_cast<void *>(&LogRef);
            table[1] = reinterpret_cast<void *>(&LogRef);
            if (seed / 20 % 2) observedOut = &world.outlet.binding;
            PutP(At(face.offset), table);
            const bool found = RawSlot<0, bool>(At(face.offset), iids[seed / 2 % std::size(iids)],
                                                seed / 5 % 4 ? observedOut : nullptr);
            outcomes[side].push_back(found);
            outcomes[side].push_back(P(*observedOut));
            outcomes[side].push_back(F(0).refs);
            outcomes[side].push_back(F(1).refs);
            outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
            Words(outcomes[side], &world, 0xe4);
            Words(outcomes[side], At(0x114), sizeof(world) - 0x114);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute face query interface", seed)) return;
    }
}

// The slots test only: SetTag through slot 3 of the outlet face (+0x144), the image's table (its vtordisp thunk
// 0x9ee980 to 0xa27bc0) against ours, on a drawn tag.
void TestSetTag(difftest::Context &ctx)
{
    for (uint32_t seed = 0; seed < 64; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(outletTable, 0xe641a0, 30, side);
            RawSlot<3, void>(At(0x144), reinterpret_cast<void *>(uintptr_t(seed * 0x9e3779b9u)));
            outcomes[side].push_back(world.outlet.tag);
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "attribute outlet set tag", seed)) return;
    }
}

} // namespace

// The vtable route of the attribute outlet (lane 261122s: real C++ inheritance, src/sg/cChannelUberOutletAttribute.h):
// the slot tests above again, with our side calling through our compiler's whole table of the face the slot belongs to
// (the attribute face, the outlet face, the persist referent and the extension face: the tables our constructor stores,
// AnimOutletAttribute_Construct) instead of the image's with the one slot replaced. `this` is the face's place in the
// object, so a slot order mistake, a dropped override or a wrong thunk adjustment calls the wrong body or the right one
// on the wrong place. Also extension slot 21 (AnimOutletAttribute_SetOwner) and QueryInterface through the cIGZUnknown and extension faces (TestFaceQuery): which slots are the class's own comes from tools/slotaudit.py, not from the hook rows (lane
// 261123b: slot 21 was taken for inherited and our table ran the base's SetOwner). Left out: the primary table (the
// deleting destructor: AnimOutletAttribute_DeletingDestructor) and the slots slotaudit finds inherited unchanged from
// cChannelUberOutlet and cExtension (AnimOutlet_Slots and those classes' tests).
DIFF_TEST(AnimOutletAttribute_Slots, 0x9ed870)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_AnimOutletAttribute_SetNames(ctx);
    DiffTest_AnimOutletAttribute_GetAttributeName(ctx);
    DiffTest_AnimOutletAttribute_GetScopeName(ctx);
    DiffTest_AnimOutletAttribute_OnEvent(ctx);
    DiffTest_AnimOutletAttribute_QueryInterface(ctx);
    DiffTest_AnimOutletAttribute_IsKindOf(ctx);
    TestExtensionTypeName(ctx);
    TestTypeInfo(ctx);
    DiffTest_AnimOutletAttribute_SampleAttribute(ctx);
    DiffTest_AnimOutletAttribute_ApplyAttribute(ctx);
    DiffTest_AnimOutletAttribute_SetOwner(ctx);
    TestFaceQuery(ctx);
    TestSetTag(ctx);
}
