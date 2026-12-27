// Differential tests for the seventh cTSObject slice (src/ts/cTSObjectSlice7.cpp): the state and owner-data notices
// (slots 56 / 210), the routing slots' catalog names (81 / 82), the own interaction table (88), the claim label (112),
// CancelAction (237), RunTreeByName (241), the tree-call queueing pair (247 / 248), the inventory guid (312 / 313) and
// FindMaterialAnimIndex (351). Slot 322 (NotifyPlaceablesOwnerChanged) is tested with its slice-5 siblings
// (tests/ts_object_slice5.cpp). Each case builds the same random world twice (tests/ts_object_world.h); every object
// the fields lead to is a recording fake in the world.
//
// Stood in on both sides: cTSString's loading constructor 0x1d0df0 (ours, verified) logs its key and loads the case's
// text; the message allocator (RZMemory::Malloc / Free) counts blocks. The message server and the sim system are
// world fakes put in the image's caches (0x10f519c, 0x10cc290) for a test's length.
//
// Fakes follow the game's own bodies where a case depends on their answers: GetObjectId gives the word at +0x1cc,
// the tree stack's Count (0x16db20) the size of its frame vector, a frame's Self (0x1413e0) the frame. Other answers
// are drawn; bool answers are 0 or 1 in al under random high bytes (the callees return bool).
//
// Narrowings (docs/verification.md):
// - Texts (catalog names, claim labels, anim table entries, model / subset / material names, the strings the bodies
//   build from them) stay within 15 characters: the image's string code would allocate from the game's heap otherwise.
// - QueueTreeCall / QueueTreeCallWithOwner: the context is always set (read unchecked).
// - LoadInteractionTable: the selector's behaviour and its sources are always there (0x534b60 calls through them
//   unchecked).
// - CancelAction: the sim system is always cached (0x530f50 calls through it unchecked).
// - FindMaterialAnimIndex: the object info is always there (0x52fd50 loads the anim table through it unchecked).
// - Byte and bool results compare by their low byte.
//
// Coverage (coverage_lines.py --selective): every line of cTSObjectSlice7.cpp but one, the compiler's exception-unwind
// copy of ~HeldSelf in CancelAction (no case throws through it); the normal path's Release is counted and compared.
#include "gz/cGZMessageServer2.h"
#include "vt_pairs.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"
#include "code_patch.h"
#include "rz_recording_string.h"
#include "shape.h"
#include "ts_object_world.h"
#include "ts/cTSString.h"

#include "hook/hooks.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;

uint32_t gRandom = 0; // the fakes' drawn answers, in call order
uint32_t NextRandom()
{
    gRandom = gRandom * 1664525u + 1013904223u;
    return gRandom;
}

uint32_t BoolAnswer()
{
    const uint32_t answer = NextRandom();
    return (answer & 0xffffff00u) | ((answer >> 8) & 1u);
}

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

// A text into the trace: its length, then its bytes.
void NoteText(uint32_t slot, const std::string &text)
{
    tsworld::gTrace.push_back(slot);
    tsworld::gTrace.push_back(static_cast<uint32_t>(text.size()));
    for (const char c : text) tsworld::gTrace.push_back(static_cast<uint8_t>(c));
}

const std::string &TextOf(const void *string)
{
    return static_cast<const cRZString *>(string)->mString;
}

// ---- The world ----

constexpr size_t kTreeVtable = 0x004;  // cTSObject::mTreeSim
constexpr size_t kStackVtable = 0x01c; // the tree sim's stack
constexpr size_t kFrames = 0x020;      // its frame vector
constexpr size_t kContext = 0x040;
constexpr size_t kDebugService = 0x044;
constexpr size_t kServiceC = 0x048;
constexpr size_t kData = 0x0a6;
constexpr size_t kRegistryField = 0x1c4;
constexpr size_t kObjectId = 0x1cc;
constexpr size_t kSnapshot56 = 0x1e0;
constexpr size_t kStateFlags = 0x230;
constexpr size_t kSelectorField = 0x240;
constexpr size_t kInteractionTable = 0x244;
constexpr size_t kOwnerData = 0x294;
constexpr size_t kAppliedOwnerData = 0x298;
constexpr size_t kInventoryGuid = 0x2ec;

constexpr size_t kStackObject = 0x1000;
constexpr size_t kGlobals = 0x1300;
constexpr size_t kObjectTable = 0x1310;
constexpr size_t kRegistry = 0x1320;
constexpr size_t kSimSystem = 0x1330;
constexpr size_t kServices = 0x1340;    // the service C fake
constexpr size_t kDebugObject = 0x1350;
constexpr size_t kTables = 0x1360;      // three tree tables, 0x10 apart
constexpr size_t kSelector = 0x1400;
constexpr size_t kBehavior = 0x1410;
constexpr size_t kSources = 0x1420;     // private, semi-global
constexpr size_t kInfo = 0x1440;
constexpr size_t kStringOwner = 0x1450;
constexpr size_t kTreeOwner = 0x1460;
constexpr size_t kSlot = 0x1470;
constexpr size_t kAnimTable = 0x1480;
constexpr size_t kArgs = 0x1490;
constexpr size_t kFrameObjects = 0x1500; // three, 0x10 apart
constexpr size_t kFrameStorage = 0x1540;

void *gObjVt[400];
void *gTreeVt[41];
void *gStackVt[11];
void *gFrameVt[42];
void *gCountedVt[3];
void *gGlobalsVt[32];
void *gObjectTableVt[73];
void *gSimSystemVt[30];
void *gServiceVt[73];
void *gSelectorVt[19];
void *gBehaviorVt[32];
void *gSourceVt[12];
void *gInfoVt[19];
void *gStringOwnerVt[12];
void *gSlotVt[10];
void *gAnimTableVt[12];

// The case's choices the fakes answer with.
struct CaseState {
    uint32_t slotFlags = 0;
    bool infoMissing = false;
    bool stringOwnerMissing = false;
    const char *loaded = ""; // the text cTSString's loader gives
    uint32_t tableAnswer = 0; // GetResource: 0 none, else 1 + table number
    bool animTableMissing = false;
    uint32_t animCount = 0;
} gCase;

// ---- Object fakes (gObjVt) ----

uint32_t __fastcall QueryInterfaceFake(void *self, void *, uint32_t iid, void **out)
{
    Note(0, self, iid);
    const uint32_t answer = BoolAnswer();
    if (answer % 3) *out = self;
    return answer;
}
uint32_t __fastcall AddRefFake(void *self, void *) { return Note(1, self), NextRandom(); }
uint32_t __fastcall ReleaseFake(void *self, void *) { return Note(2, self), NextRandom(); }
uint32_t __fastcall GetAttributeFake(void *self, void *, uint32_t index)
{
    Note(13, self, index);
    const uint32_t answer = NextRandom();
    static constexpr uint16_t kChoices[] = {0x68, 0x6d, 0x67};
    const uint32_t pick = (answer >> 8) % 4;
    return (answer & 0xffff0000u) | (pick < 3 ? kChoices[pick] : answer & 0xffffu);
}
uint32_t __fastcall GetObjectIdFake(void *self, void *)
{
    Note(47, self);
    uint16_t id;
    std::memcpy(&id, static_cast<uint8_t *>(self) + kObjectId, 2);
    return (NextRandom() & 0xffff0000u) | id;
}
uint32_t __fastcall SnapshotFake(void *self, void *) { return Note(55, self), NextRandom(); }
void *__fastcall GetObjectInfoFake(void *self, void *)
{
    Note(61, self);
    return gCase.infoMissing ? nullptr : tsworld::gWorld->At(kInfo);
}
void *__fastcall GetTreeOwnerFake(void *self, void *) { return Note(89, self), tsworld::gWorld->At(kTreeOwner); }
uint32_t __fastcall ObjectKindFake(void *self, void *)
{
    Note(98, self);
    const uint32_t answer = NextRandom();
    return answer % 2 ? 0x13u : answer % 4 == 0 ? 0x12u : answer;
}
void __fastcall TryStartQueuedActionFake(void *self, void *, void *other, uint32_t flag)
{
    Note(204, self, Rel(other), flag);
}
uint32_t __fastcall RunTreeFake(void *self, void *, void *owner, uint32_t subject, uint32_t tree, void *args,
                                uint32_t result, uint32_t flag, uint32_t keepTemps)
{
    Note(240, self, Rel(owner), subject, tree, Rel(args), result, flag, keepTemps);
    return NextRandom();
}
void __fastcall Slot335Fake(void *self, void *) { Note(335, self); }
uint32_t __fastcall ShowErrorReportFake(void *self, void *, uint32_t flag) {
    return Note(342, self, flag), NextRandom();
}
void __fastcall Slot345Fake(void *self, void *, void *stackObject, uint32_t word) {
    Note(345, self, Rel(stackObject), word);
}

// ---- Other fakes ----

uint32_t __fastcall PushTreeFake(void *self, void *, void *owner, void *args, uint32_t tree, uint32_t flag16,
                                 uint32_t word18, uint32_t word1a, uint32_t word1c)
{
    Note(1012, self, Rel(owner), Rel(args), tree, flag16, word18, word1a, word1c);
    return BoolAnswer();
}
uint32_t __fastcall GetErrorCodeFake(void *self, void *)
{
    Note(1017, self);
    const uint32_t answer = NextRandom();
    return answer % 3 ? answer : answer & 0xffff0000u;
}
void __fastcall TreeSlot40Fake(void *self, void *) { Note(1040, self); }
uint32_t __fastcall CountFake(void *self, void *)
{
    Note(2010, self);
    struct Frames { uint32_t vtable; void **begin; void **end; };
    const auto *const frames = static_cast<const Frames *>(self);
    return static_cast<uint32_t>(frames->end - frames->begin);
}
void __fastcall SetStackObjectIdFake(void *self, void *, uint32_t id) { Note(3013, self, id); }
void *__fastcall SelfFake(void *self, void *) { return Note(3041, self), self; }

void *__fastcall GetObjectTableFake(void *self, void *) { return Note(4026, self), tsworld::gWorld->At(kObjectTable); }
uint32_t __fastcall TestingCheatsFake(void *self, void *) { return Note(4031, self), BoolAnswer(); }
void __fastcall TryQueuedActionsWithFake(void *self, void *, void *object) { Note(5050, self, Rel(object)); }
void __fastcall ResetObjectFake(void *self, void *, uint32_t id) { Note(5072, self, id); }
void *__fastcall SetStringD4Fake(void *self, void *, const void *text)
{
    Note(6029, self);
    NoteText(6029, TextOf(text));
    return reinterpret_cast<void *>(static_cast<uintptr_t>(NextRandom()));
}
uint32_t __fastcall GetResourceFake(void *self, void *, const uint32_t *key, uint32_t iid, void **out)
{
    Note(7072, self, key[0], key[1], key[2], key[3], iid);
    if (gCase.tableAnswer) *out = tsworld::gWorld->At(kTables + 0x10 * (gCase.tableAnswer - 1));
    return BoolAnswer();
}
void *__fastcall GetBehaviorFake(void *self, void *) { return Note(8018, self), tsworld::gWorld->At(kBehavior); }
uint32_t __fastcall PrivateGroupFake(void *self, void *) { return Note(9011, self), NextRandom(); }
void *__fastcall SemiGlobalSourceFake(void *self, void *) {
    return Note(9015, self), tsworld::gWorld->At(kSources + 0x10);
}
void *__fastcall PrivateSourceFake(void *self, void *) { return Note(9016, self), tsworld::gWorld->At(kSources); }
uint32_t __fastcall FindTreeFake(void *self, void *, const void *name, uint32_t skipGlobal, uint32_t skipSemiGlobal)
{
    Note(9031, self, skipGlobal & 0xff, skipSemiGlobal & 0xff);
    NoteText(9031, TextOf(name));
    const uint32_t answer = NextRandom();
    return answer % 3 ? answer : answer & 0xffff0000u;
}
uint32_t __fastcall SourceGroupFake(void *self, void *) { return Note(10011, self), NextRandom(); }
void *__fastcall GetStringOwnerFake(void *self, void *)
{
    Note(11018, self);
    return gCase.stringOwnerMissing ? nullptr : tsworld::gWorld->At(kStringOwner);
}
void __fastcall LoadAnimTableFake(void *self, void *, void **out, uint32_t instance)
{
    Note(11016, self, instance);
    if (!gCase.animTableMissing) *out = tsworld::gWorld->At(kAnimTable);
}
uint32_t __fastcall OwnerGroupFake(void *self, void *) { return Note(12011, self), NextRandom(); }
uint32_t __fastcall SlotFlagsFake(void *self, void *) { return Note(13008, self), gCase.slotFlags; }
uint32_t __fastcall SlotUnidentified1CFake(void *self, void *) { return Note(13009, self), NextRandom(); }

// The anim table's entries: game strings outside the world, the same for both sides.
constexpr int kEntryCount = 6;
recstr::PlainString *gEntries[kEntryCount];

uint32_t __fastcall AnimReleaseFake(void *self, void *) { return Note(14002, self), NextRandom(); }
void *__fastcall AnimGetStringFake(void *self, void *, uint32_t index)
{
    Note(14008, self, index);
    return gEntries[index % kEntryCount]->s.AsInterface();
}
uint32_t __fastcall AnimCountFake(void *self, void *)
{
    Note(14011, self);
    return (NextRandom() & 0xffff0000u) | gCase.animCount;
}

struct Setup {
    Setup()
    {
        Set(gObjVt, 0, &QueryInterfaceFake);
        Set(gObjVt, 1, &AddRefFake);
        Set(gObjVt, 2, &ReleaseFake);
        Set(gObjVt, 13, &GetAttributeFake);
        Set(gObjVt, 47, &GetObjectIdFake);
        Set(gObjVt, 55, &SnapshotFake);
        Set(gObjVt, 61, &GetObjectInfoFake);
        Set(gObjVt, 89, &GetTreeOwnerFake);
        Set(gObjVt, 98, &ObjectKindFake);
        Set(gObjVt, 204, &TryStartQueuedActionFake);
        Set(gObjVt, 240, &RunTreeFake);
        Set(gObjVt, 335, &Slot335Fake);
        Set(gObjVt, 342, &ShowErrorReportFake);
        Set(gObjVt, 345, &Slot345Fake);
        Set(gTreeVt, 12, &PushTreeFake);
        Set(gTreeVt, 17, &GetErrorCodeFake);
        Set(gTreeVt, 40, &TreeSlot40Fake);
        Set(gStackVt, 10, &CountFake);
        Set(gFrameVt, 13, &SetStackObjectIdFake);
        Set(gFrameVt, 41, &SelfFake);
        Set(gCountedVt, 1, &AddRefFake);
        Set(gCountedVt, 2, &ReleaseFake);
        Set(gGlobalsVt, 26, &GetObjectTableFake);
        Set(gGlobalsVt, 31, &TestingCheatsFake);
        Set(gObjectTableVt, 50, &TryQueuedActionsWithFake);
        Set(gObjectTableVt, 72, &ResetObjectFake);
        Set(gSimSystemVt, 29, &SetStringD4Fake);
        Set(gServiceVt, 72, &GetResourceFake);
        Set(gSelectorVt, 18, &GetBehaviorFake);
        Set(gBehaviorVt, 11, &PrivateGroupFake);
        Set(gBehaviorVt, 15, &SemiGlobalSourceFake);
        Set(gBehaviorVt, 16, &PrivateSourceFake);
        Set(gBehaviorVt, 31, &FindTreeFake);
        Set(gSourceVt, 11, &SourceGroupFake);
        Set(gInfoVt, 16, &LoadAnimTableFake);
        Set(gInfoVt, 18, &GetStringOwnerFake);
        Set(gStringOwnerVt, 11, &OwnerGroupFake);
        Set(gSlotVt, 8, &SlotFlagsFake);
        Set(gSlotVt, 9, &SlotUnidentified1CFake);
        Set(gAnimTableVt, 2, &AnimReleaseFake);
        Set(gAnimTableVt, 8, &AnimGetStringFake);
        Set(gAnimTableVt, 11, &AnimCountFake);
    }
} const gSetup;

// ---- Stand-ins ----

cTSString *__fastcall StandLoad(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags,
                                uint32_t type)
{
    Note(20000, nullptr, table & 0xffff, entry & 0xffff, group, flags & 0xff, type);
    self->ConstructEmpty();
    self->mString.FromChar(gCase.loaded);
    return self;
}


// ---- The message ----

int gMessageBlocks = 0;

struct FakeServer final : cIGZMessageServer2 {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool MessageSend(cIGZMessage2 *message) override
    {
        const auto *const standard = static_cast<const cRZMessage2Standard *>(message);
        Note(17003, this, standard->mType, tsworld::RelWord(standard->mData[0]), tsworld::RelWord(standard->mData[1]),
             tsworld::RelWord(standard->mData[2]), tsworld::RelWord(standard->mData[3]), standard->mRefCount,
             standard->mFlags);
        return true;
    }
    bool MessagePost(cIGZMessage2 *, bool) override { return Note(17004, this), true; }
    bool AddNotification(cIGZMessageTarget2 *, uint32_t) override { return true; }
    bool RemoveNotification(cIGZMessageTarget2 *, uint32_t) override { return true; }
    int32_t GeneralMessagePostToTarget(cIGZMessage2 *, cIGZMessageTarget2 *) override { return 1; }
    int32_t CancelGeneralMessagePostsToTarget(cIGZMessageTarget2 *) override { return 0; }
    bool OnTick(uint32_t) override { return true; }
    uint32_t GetMessageQueueSize() override { return 0; }
    void SetAlwaysClearQueueOnTick(bool) override {}
    uint32_t RefCount() override { return 1; }
    bool CreateMessage(uint32_t, uint32_t, void **) override { return false; }
};

void *__cdecl MessageMalloc(uint32_t size)
{
    ++gMessageBlocks;
    return std::malloc(size);
}

void __cdecl MessageFree(void *block)
{
    --gMessageBlocks;
    std::free(block);
}

// ---- Image cells ----

// One image cell pointed at a world fake for a test's length (restored after).
struct ImageCell {
    void **cell;
    void *saved;
    ImageCell(difftest::Context &ctx, uint32_t rva) : cell(ctx.image.At<void *>(rva)), saved(*cell) {}
    ~ImageCell() { *cell = saved; }
    ImageCell(const ImageCell &) = delete;
    ImageCell &operator=(const ImageCell &) = delete;
};
ImageCell *gSimSystemCell = nullptr;

// Everything a test stands in for its length: the caches, the message server and allocator, the string loader.
struct Harness {
    FakeServer server;
    ImageCell serverCell;
    ImageCell simSystemCell;
    shape::StandIn mallocs{0x1be3b0, &RZMemory::Malloc, &MessageMalloc};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &MessageFree};
    shape::StandIn load{0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                            &cTSString::Construct),
                        &StandLoad};
    explicit Harness(difftest::Context &ctx) : serverCell(ctx, 0x10f519c), simSystemCell(ctx, 0x10cc290)
    {
        *serverCell.cell = &server;
        gSimSystemCell = &simSystemCell;
    }
    ~Harness() { gSimSystemCell = nullptr; }
};

// ---- Building ----

void PutWord(World &w, uint32_t index, uint16_t value) { w.Put<uint16_t>(kData + 2 * index, value); }

const char *const kCatalogTexts[] = {"", "a", "a,b", " seat , back ,", "x,,y", ",", "one,two,three"};
const char *const kLabels[] = {"", "", "rug", "tbl_big", "x y"};

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    tsworld::gPointerCells.clear();
    gCase = CaseState{};

    w.Put<void *>(0, gObjVt);
    w.Put<void *>(kStackObject, gObjVt);
    w.Put<void *>(kTreeVtable, gTreeVt);
    w.Put<void *>(kStackVtable, gStackVt);
    // One to three frames, sometimes none (a pushed tree with no frame throws the stack error 0x3ea).
    const uint32_t frames = r() % 8 ? 1 + r() % 3 : 0;
    for (uint32_t i = 0; i < frames; ++i) {
        w.Put<void *>(kFrameObjects + 0x10 * i, gFrameVt);
        w.Link(kFrameStorage + 4 * i, kFrameObjects + 0x10 * i);
    }
    w.Link(kFrames, kFrameStorage);
    w.Link(kFrames + 4, kFrameStorage + 4 * frames);
    w.Link(kFrames + 8, kFrameStorage + 4 * 4);

    w.Put<void *>(kGlobals, gGlobalsVt);
    w.Put<void *>(kObjectTable, gObjectTableVt);
    w.Put<void *>(kRegistry, gObjectTableVt);
    w.Put<void *>(kSimSystem, gSimSystemVt);
    w.Put<void *>(kServices, gServiceVt);
    w.Put<void *>(kDebugObject, gCountedVt);
    for (size_t i = 0; i < 3; ++i) w.Put<void *>(kTables + 0x10 * i, gCountedVt);
    w.Put<void *>(kSelector, gSelectorVt);
    w.Put<void *>(kBehavior, gBehaviorVt);
    w.Put<void *>(kSources, gSourceVt);
    w.Put<void *>(kSources + 0x10, gSourceVt);
    w.Put<void *>(kInfo, gInfoVt);
    w.Put<void *>(kStringOwner, gStringOwnerVt);
    w.Put<void *>(kTreeOwner, gBehaviorVt);
    w.Put<void *>(kSlot, gSlotVt);
    w.Put<void *>(kAnimTable, gAnimTableVt);

    w.Link(kContext, kGlobals);
    if (r() % 2) w.Link(kDebugService, kDebugObject);
    else w.Put<void *>(kDebugService, nullptr);
    w.Link(kServiceC, kServices);
    w.Link(kRegistryField, kRegistry);
    w.Link(kSelectorField, kSelector);
    if (r() % 4) w.Link(kInteractionTable, kTables + 0x10 * (r() % 3));
    else w.Put<void *>(kInteractionTable, nullptr);
    tsworld::gPointerCells.push_back(kInteractionTable);

    w.Put<uint16_t>(kObjectId, static_cast<uint16_t>(r() % 3 ? r() % 300 : r()));
    w.Put<uint16_t>(kStackObject + kObjectId, static_cast<uint16_t>(r()));
    w.Put<uint16_t>(kSnapshot56, static_cast<uint16_t>(r()));
    w.Put<uint32_t>(kStateFlags, r());
    const uint32_t owner = r() % 4 ? r() % 4 : r();
    w.Put<uint32_t>(kOwnerData, owner);
    w.Put<uint32_t>(kAppliedOwnerData, r() % 2 ? owner : r() % 4);
    PutWord(w, 0x62, static_cast<uint16_t>(r()));

    gCase.slotFlags = r() % 4 ? (r() & ~0x20000u) | 0x20000u : r() & ~0x20000u;
    gCase.infoMissing = r() % 5 == 0;
    gCase.stringOwnerMissing = r() % 5 == 0;
    gCase.loaded = r() % 2 ? kCatalogTexts[r() % std::size(kCatalogTexts)] : kLabels[r() % std::size(kLabels)];
    gCase.tableAnswer = r() % 4;
    gCase.animTableMissing = r() % 6 == 0;
    gCase.animCount = r() % 8 ? r() % (kEntryCount + 1) : r() % 2 ? 0xffffu : 0x8001u;

    *gSimSystemCell->cell = w.At(kSimSystem);
    gRandom = r();
}

using Fn0 = uint32_t(__thiscall *)(void *);

// Compares a no-argument slot; `mask` keeps the return bits the slot defines (0 for void).
void CompareNoArgs(difftest::Context &ctx, const char *name, uint32_t rva, Fn0 ours, uint32_t mask, uint32_t cases)
{
    Harness harness(ctx);
    const Fn0 original = ctx.Original<Fn0>(rva);
    auto run = [mask](Fn0 fn) {
        return [fn, mask](World &w) {
            gMessageBlocks = 0;
            const uint32_t ret = fn(w.data) & mask;
            tsworld::gTrace.push_back(static_cast<uint32_t>(gMessageBlocks));
            return ret;
        };
    };
    tsworld::Compare(ctx, name, cases, Build, run(original), run(ours));
}

// ---- The routing slot names ----

struct SlotArgs {
    bool nullSlot;
    uint32_t index;
    uint32_t throwOnFail;
    const char *initial;
} gSlotArgs;

void BuildSlotNames(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 91);
    gCase.loaded = kCatalogTexts[r() % std::size(kCatalogTexts)];
    gSlotArgs.nullSlot = r() % 12 == 0;
    gSlotArgs.index = r() % 5 ? r() % 4 : r();
    gSlotArgs.initial = kLabels[r() % std::size(kLabels)];
    // A failing case with throwOnFail set throws a short (0x1b / 0x5c / 0x5d); the upper bytes are junk.
    gSlotArgs.throwOnFail = (r() & ~0xffu) | r() % 2;
}

// What a body throws, noted: a SimAntics error code (a short) or the tree stack's error (cTSTreeStack's enum,
// ThrowInfo 0xf803fc); 0xdead stands for the return value it never gave.
template <class Call> uint32_t CatchError(Call call)
{
    try {
        return call();
    } catch (short code) {
        Note(30001, nullptr, static_cast<uint32_t>(static_cast<uint16_t>(code)));
        return 0xdead;
    } catch (decltype(cTSTreeStack::kStackErrorNoFrame) code) {
        Note(30002, nullptr, static_cast<uint32_t>(code));
        return 0xdead;
    }
}

// ---- The claim label, the material ----

const char *gLabelInitial = "";

void BuildLabel(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 93);
    gCase.loaded = kLabels[r() % std::size(kLabels)];
    gLabelInitial = kLabels[r() % std::size(kLabels)];
}

const char *const kModels[] = {"ch", "ch_cres", "CH_CRES", "tb", "_cres", ""};
const char *const kSubsets[] = {"st", "bk", ""};
// "_unlit" also holds "_lit" and "ch_st_dirty_clean" two suffixes: the first suffix in table order wins.
const char *const kMaterials[] = {"ch_st_dirty", "ch_st_lit", "ch_bk_unlit", "tb_st", "x_clean", "ch_st_clean",
                                  "ch_st_dirty_clean"};
// "chx_st_dirty" holds the model but not the model and "_"; "ch_bk_lit" only the shorter of "_lit" / "_unlit".
const char *const kEntryTexts[] = {"ch_st_dirty", "ch_st_clean", "ch_st", "x_ch_st_lit", "tb_st_dirty", "ch_bk_dirty",
                                   "", "_st_", "ch_st_unlit", "chx_st_dirty", "ch_bk_lit"};

struct MaterialArgs {
    const char *model, *subset, *material;
} gMaterial;

void BuildMaterial(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 94);
    gCase.infoMissing = false; // read unchecked (0x52fe5e)
    gMaterial.model = kModels[r() % std::size(kModels)];
    gMaterial.subset = kSubsets[r() % std::size(kSubsets)];
    gMaterial.material = kMaterials[r() % std::size(kMaterials)];
    for (recstr::PlainString *entry : gEntries) entry->s.mString = kEntryTexts[r() % std::size(kEntryTexts)];
}

// ---- The interaction table ----

struct TableArgs {
    uint32_t instance, groupSource, messageData;
} gTable;

void BuildTable(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 95);
    gTable.instance = r() % 4 ? r() & 0xff : r() & 0xffffff00u;
    gTable.groupSource = (r() % 4 ? r() % 3 : r() & 0xff) | (r() % 2 ? 0 : r() & 0xffffff00u);
    gTable.messageData = r();
}

// ---- Trees ----

struct TreeArgs {
    uint32_t subject, tree, word4, result, flag, keepTemps, flags;
    const char *name;
} gTree;

const char *const kTreeNames[] = {"", "Main", "Function - Init", "x"};

void BuildTree(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 96);
    gTree.subject = r();
    gTree.tree = r() % 3 ? r() % 0x2000 : r();
    gTree.word4 = r();
    gTree.result = r();
    gTree.flag = r() % 2 ? r() % 2 : r();
    gTree.keepTemps = r();
    gTree.flags = r();
    gTree.name = kTreeNames[r() % std::size(kTreeNames)];
}

uint32_t gCancelFlag = 0;

void BuildCancel(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 97);
    gCancelFlag = r() % 3 ? 0 : r() % 2 ? 1 : r();
}

} // namespace

// 0x534080: NotifyStateChanged, slot 56.
DIFF_TEST(TSObject_NotifyStateChanged, 0x534080)
{
    CompareNoArgs(ctx, "NotifyStateChanged", 0x534080, Ours<Fn0>(&cTSObject::NotifyStateChanged), 0, 2000);
}

// 0x534180: ApplyOwnerDataChange, slot 210.
DIFF_TEST(TSObject_ApplyOwnerDataChange, 0x534180)
{
    CompareNoArgs(ctx, "ApplyOwnerDataChange", 0x534180, Ours<Fn0>(&cTSObject::ApplyOwnerDataChange), 0, 2000);
}

// 0x5432f0: GetRoutingSlotSubCount, slot 81.
DIFF_TEST(TSObject_GetRoutingSlotSubCount, 0x5432f0)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x5432f0);
    const Fn ours = Ours<Fn>(&cTSObject::GetRoutingSlotSubCount);
    auto run = [](Fn fn) {
        return [fn](World &w) { return CatchError([&] { return fn(w.data, w.At(kSlot), gSlotArgs.throwOnFail); }); };
    };
    tsworld::Compare(ctx, "GetRoutingSlotSubCount", 3000, BuildSlotNames, run(original), run(ours));
}

// 0x543090: GetSlotName, slot 82.
DIFF_TEST(TSObject_GetSlotName, 0x543090)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t, void *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x543090);
    const Fn ours = Ours<Fn>(&cTSObject::GetSlotName);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            recstr::PlainString name(gSlotArgs.initial);
            const uint32_t ret = CatchError([&] {
                return fn(w.data, gSlotArgs.nullSlot ? nullptr : w.At(kSlot), gSlotArgs.index, name.s.AsInterface(),
                          gSlotArgs.throwOnFail) & 0xffu;
            });
            NoteText(30000, name.s.mString);
            return ret;
        };
    };
    tsworld::Compare(ctx, "GetSlotName", 4000, BuildSlotNames, run(original), run(ours));
}

// 0x534b60: LoadInteractionTable, slot 88.
DIFF_TEST(TSObject_LoadInteractionTable, 0x534b60)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x534b60);
    const Fn ours = Ours<Fn>(&cTSObject::LoadInteractionTable);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            gMessageBlocks = 0;
            const uint32_t ret = fn(w.data, gTable.instance, gTable.groupSource, gTable.messageData) & 0xffu;
            tsworld::gTrace.push_back(static_cast<uint32_t>(gMessageBlocks));
            return ret;
        };
    };
    tsworld::Compare(ctx, "LoadInteractionTable", 4000, BuildTable, run(original), run(ours));
}

// 0x530a50: GetClaimLabel, slot 112.
DIFF_TEST(TSObject_GetClaimLabel, 0x530a50)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x530a50);
    const Fn ours = Ours<Fn>(&cTSObject::GetClaimLabel);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            recstr::PlainString label(gLabelInitial);
            const uint32_t ret = fn(w.data, &label.s) & 0xffu;
            NoteText(30001, label.s.mString);
            return ret;
        };
    };
    tsworld::Compare(ctx, "GetClaimLabel", 3000, BuildLabel, run(original), run(ours));
}

// 0x530f50: CancelAction, slot 237.
DIFF_TEST(TSObject_CancelAction, 0x530f50)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x530f50);
    const Fn ours = Ours<Fn>(&cTSObject::CancelAction);
    auto run = [](Fn fn) { return [fn](World &w) { return fn(w.data, gCancelFlag) & 0xffu; }; };
    tsworld::Compare(ctx, "CancelAction", 4000, BuildCancel, run(original), run(ours));
}

// 0x53d460: RunTreeByName, slot 241.
DIFF_TEST(TSObject_RunTreeByName, 0x53d460)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t, const char *, void *, uint32_t, uint32_t, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x53d460);
    const Fn ours = Ours<Fn>(&cTSObject::RunTreeByName);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            return fn(w.data, w.At(kTreeOwner), gTree.subject, gTree.name, w.At(kArgs), gTree.result, gTree.flag,
                      gTree.keepTemps) &
                   0xffu;
        };
    };
    tsworld::Compare(ctx, "RunTreeByName", 3000, BuildTree, run(original), run(ours));
}

// 0x530da0: QueueTreeCallWithOwner, slot 247.
DIFF_TEST(TSObject_QueueTreeCallWithOwner, 0x530da0)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, void *, void *, uint32_t, uint32_t, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x530da0);
    const Fn ours = Ours<Fn>(&cTSObject::QueueTreeCallWithOwner);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            return CatchError([&] {
                return fn(w.data, w.At(kStackObject), w.At(kArgs), w.At(kTreeOwner), gTree.tree, gTree.word4,
                          gTree.flags) & 0xffu;
            });
        };
    };
    tsworld::Compare(ctx, "QueueTreeCallWithOwner", 3000, BuildTree, run(original), run(ours));
}

// 0x530cb0: QueueTreeCall, slot 248.
DIFF_TEST(TSObject_QueueTreeCall, 0x530cb0)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, void *, uint32_t, uint32_t, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x530cb0);
    const Fn ours = Ours<Fn>(&cTSObject::QueueTreeCall);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            return CatchError(
                [&] {
                    return fn(w.data, w.At(kStackObject), w.At(kArgs), gTree.tree, gTree.word4, gTree.flags) & 0xffu;
                });
        };
    };
    tsworld::Compare(ctx, "QueueTreeCall", 3000, BuildTree, run(original), run(ours));
}

// 0x52fbc0: GetInventoryGuid, slot 312.
DIFF_TEST(TSObject_GetInventoryGuid, 0x52fbc0)
{
    CompareNoArgs(ctx, "GetInventoryGuid", 0x52fbc0, Ours<Fn0>(&cTSObject::GetInventoryGuid), ~0u, 500);
}

// 0x53d770: SetInventoryGuid, slot 313.
DIFF_TEST(TSObject_SetInventoryGuid, 0x53d770)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x53d770);
    const Fn ours = Ours<Fn>(&cTSObject::SetInventoryGuid);
    auto run = [](Fn fn) { return [fn](World &w) { return fn(w.data, gTree.subject), 0u; }; };
    tsworld::Compare(ctx, "SetInventoryGuid", 500, BuildTree, run(original), run(ours));
}

// 0x52fd50: FindMaterialAnimIndex, slot 351.
DIFF_TEST(TSObject_FindMaterialAnimIndex, 0x52fd50)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, void *, void *);
    Harness harness(ctx);
    recstr::PlainString entries[kEntryCount];
    for (int i = 0; i < kEntryCount; ++i) gEntries[i] = &entries[i];
    struct ForgetEntries {
        ~ForgetEntries() { for (recstr::PlainString *&entry : gEntries) entry = nullptr; }
    } forget; // also when Compare throws
    const Fn original = ctx.Original<Fn>(0x52fd50);
    const Fn ours = Ours<Fn>(&cTSObject::FindMaterialAnimIndex);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            recstr::PlainString model(gMaterial.model), subset(gMaterial.subset), material(gMaterial.material);
            const uint32_t ret = fn(w.data, &model.s, &subset.s, &material.s);
            NoteText(30002, model.s.mString);
            NoteText(30003, subset.s.mString);
            NoteText(30004, material.s.mString);
            return ret;
        };
    };
    tsworld::Compare(ctx, "FindMaterialAnimIndex", 4000, BuildMaterial, run(original), run(ours));
}
