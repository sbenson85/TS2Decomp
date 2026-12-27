// Differential tests for cTSPerson slice 4 (src/ts/cTSPersonSlice4.cpp): the primary (+0) and cTSTreeSim (+4) overrides
// of cTSObject's simulation slots. Each case builds the slice-3 person world (tests/ts_person_slice3_world.h) twice
// from one seed, then BuildSlice4 adds the slice's state: the history queue, the reaction records (frames ascending,
// some setting the group object) over the 4 fake reaction objects (which answer their attribute word, object kind and
// ids from their own bytes), the search vectors OnDetach clears (records with embedded strings and held interactions),
// the Person Data words the bodies test, and the chains the slots walk (globals -> neighbour manager -> neighbour, the
// object's attribute table, tree owner, module and use counters, the framework's command line, the COM directory), each
// link sometimes null where the original checks it. It runs the original on one copy and ours on the other and compares
// the return value, every call the fakes recorded (slot, object, arguments) and every changed byte.
//
// Callees stood in for on both sides (shape::StandIn), each recording its object and arguments: the cTSObject bases
// SetPhaseTick (0x5456b0), HasStateFlags14 (0x541690), NotifyObjectEventA / B (0x5343d0 / 0x534160), the footprint
// builder (0x5426a0, which answers a fixed world address), TreeSimObject::RunToCompletion (0x5315a0),
// PrimPersonObject::ClearActionQueue (0x512c30) and StartInteraction (0x520360), RefCountedDeque::Clear (0x1d48f0,
// which empties the deque's range without freeing) and GZCOM (0x1ae18d, the world's COM fake). The image's operator new
// (0x824632) is patched to the CRT's and its deletes to shape::DeleteRecorder (not recording), for the curve-dump file
// name that outgrows the string's buffer.
//
// Arguments the fakes record are compared as world offsets where they are pointers (Rel) and as wide as the callee
// reads them (the low word of ids and attribute values, the low byte of bool arguments). Return values: the low byte
// for bool answers, the full eax for the class id and the state flag, the footprint as a world offset.
//
// Fix-ups after the call (both sides alike, or explained):
// - UnidentifiedSlot345 copies a cTSPersonObjectRecord into the reaction vector; ours writes its own compiler's vtable
//   for it where the original writes 0xdced38, so ours' new record gets the image's vtable written back.
// - OnDetach destroys the search records and strings in place; the element storage it leaves dead (0x1500..0x1920) is
//   zeroed on both sides, since the two string libraries leave different dead bytes. The calls those destructors make
//   (the held interactions' releases) stay in the trace.
//
// Narrowing (also in the status rows' notes): OnFramePopped and the group-setting reactions see a current interaction
// (or a selected one), as the original calls it unchecked; the COM directory always hands out an interaction; an
// object has 0..4 use counters; SetPersonData does not write the world (so the reset's weight check sees the planted
// words and both of its branches are reached); slot 345's object is non-null (the original dereferences it unchecked)
// and its flag's low byte is 0 or 1 (the original stores the byte raw where our record keeps a bool); the reaction
// vector has spare capacity (the game's growth path is the STL's). The queue fronts the cancels pop are sometimes null.
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "ts_person_slice3_world.h"
#include "vt_pairs.h"

#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "simantics/PrimPerson.h"
#include "simantics/RefCountedDeque.h"
#include "simantics/TreeSimObject.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFootprint.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <vector>

using namespace personworld;
using namespace personslice3;
using tsworld::Rel;
using tsworld::World;

namespace {

using FnPtr2 = void *(__thiscall *)(void *, const void *, const void *);

// ---- the slice-4 world ----

constexpr size_t kHistoryCell = kSub + 0x2d8;
constexpr size_t kHistoryMap = 0x1300;
constexpr size_t kHistoryBlocks = 0x1320;
constexpr size_t kText = 0x13a0;            // a name sink (only its address is passed)
constexpr size_t kPosition = 0x13c0;        // the footprint's position and facing (addresses only)
constexpr size_t kFacing = 0x13d0;
constexpr size_t kHistoryProxy = 0x13f0;   // the history's container proxy (its iterators reach the deque through it)
constexpr size_t kSource = 0x1400;          // the tree owner's private source (address only)
constexpr size_t kFootprintResult = 0x1410; // what the footprint builder answers
constexpr size_t kPendingElements = 0x1420; // mPending's counted interactions (up to 3, room for 4)
constexpr size_t kCandidates = 0x1500;      // ActionRecord buffers (up to 2 each)
constexpr size_t kRejected = 0x15c0;
constexpr size_t kChoices = 0x1680;
constexpr size_t kCandidateScores = 0x1740; // ScoreRecord buffers
constexpr size_t kRejectedScores = 0x17d0;
constexpr size_t kRecentActions = 0x1860;   // RecentAction buffer
constexpr size_t kMotiveIncs = 0x18c0;
constexpr size_t k5BC = 0x1900;
constexpr size_t kDeadBegin = kCandidates;  // the element storage OnDetach leaves dead
constexpr size_t kDeadEnd = 0x1920;

constexpr size_t kActionRecordSize = 0x58;
constexpr size_t kScoreRecordSize = 0x44;
constexpr size_t kRecentActionSize = 0x28;
constexpr size_t kRecordSize = 12; // cTSPersonObjectRecord
constexpr uint32_t kRecordVTable = 0xdced38;

// Face fields (kSub-relative).
constexpr size_t kReactionCountSelected = kSub + 0x328;
constexpr size_t kReactionCountCurrent = kSub + 0x32a;
constexpr size_t kFootprintWord = kSub + 0x5b8;
constexpr size_t kBaseFootprintBuilt = 0x293;

constexpr uint32_t kWeightFields[] = {0x5d, 0x65, 0x5e, 0x5f, 0x62, 0x63, 0x61, 0x60, 0x64, 0x6a};

inline size_t ReactionObjectAt(uint32_t i)
{
    return kReactionObjects + 0x10 * i;
}

inline uint32_t RecordCount(World &w)
{
    return static_cast<uint32_t>((w.Get<uint8_t *>(kReactionsCell + 4) - w.At(kReactionArray)) / kRecordSize);
}

// Per-case choices the fakes read.
inline size_t gComInteraction;          // the interaction COM hands out
inline bool gNeighborPresent;           // GetNeighbor answers the neighbour
inline uint32_t gSwitchAnswer;          // IsSwitchPresent's eax
inline uint32_t gBaseAnswer;            // the stood-in bases' eax
inline std::vector<uint32_t> gCounterIds; // the use counters' ids, in walk order
inline const void *gGameRecordVTable;   // the image's cTSPersonObjectRecord vtable

uint32_t Hash(const uint8_t *p, size_t n)
{
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 0x01000193u;
    return h ^ static_cast<uint32_t>(n);
}

uint32_t Garbage(uint32_t fake, uint32_t slot)
{
    return gAnswer[fake][slot] & 0xffffff00u;
}

// ---- the slice-4 fakes ----

// cITSInteraction: IsDefault (6) and GetFlag1 (33) answer the bytes at +9 and +0xa under garbage; GetStackObject (16)
// the reaction object the byte at +0xb names (4: none).
uint32_t __fastcall IsDefaultFake(void *self, void *)
{
    tsworld::Note(6 + kInteractionFake * 1000, self);
    return Garbage(kInteractionFake, 6) | Bytes(self)[9];
}
uint32_t __fastcall GetFlag1Fake(void *self, void *)
{
    tsworld::Note(33 + kInteractionFake * 1000, self);
    return Garbage(kInteractionFake, 33) | Bytes(self)[0xa];
}
void *__fastcall GetStackObjectFake(void *self, void *)
{
    tsworld::Note(16 + kInteractionFake * 1000, self);
    const uint32_t pick = Bytes(self)[0xb] % 5;
    return pick < kReactionObjectCount ? tsworld::gWorld->At(ReactionObjectAt(pick)) : nullptr;
}
void __fastcall SetFlag4Fake(void *self, void *, uint32_t on)
{
    tsworld::Note(42 + kInteractionFake * 1000, self, on & 0xff);
}
void __fastcall SetGroupObjectFake(void *self, void *, void *object)
{
    tsworld::Note(65 + kInteractionFake * 1000, self, Rel(object));
}
void __fastcall CancelLinkedFake(void *self, void *, void *exceptPerson)
{
    tsworld::Note(67 + kInteractionFake * 1000, self, Rel(exceptPerson));
}
void __fastcall SetLinkNextFake(void *self, void *, uint32_t id)
{
    tsworld::Note(70 + kInteractionFake * 1000, self, id & 0xffff);
}

// Reaction objects (cTSObject): GetAttribute (13) answers the word at +8 under garbage, ObjectKind (98) the dword at
// +0xc; SetAttribute (14) and NotifyObjectEvent (238) record their arguments as wide as the callee reads them.
uint32_t __fastcall GetAttributeFake(void *self, void *, uint32_t attribute)
{
    tsworld::Note(13 + kReactionFake * 1000, self, attribute & 0xffff);
    return (gAnswer[kReactionFake][13] & 0xffff0000u) | (WordAt(self, 8) & 0xffff);
}
uint32_t __fastcall SetAttributeFake(void *self, void *, uint32_t attribute, uint32_t value)
{
    tsworld::Note(14 + kReactionFake * 1000, self, attribute & 0xffff, value & 0xffff);
    return gAnswer[kReactionFake][14];
}
uint32_t __fastcall ObjectKindFake(void *self, void *)
{
    tsworld::Note(98 + kReactionFake * 1000, self);
    return WordAt(self, 0xc);
}
uint32_t __fastcall NotifyObjectEventFake(void *self, void *, uint32_t kind, uint32_t subject, void *args, uint32_t a3,
                                          uint32_t a4)
{
    tsworld::Note(238 + kReactionFake * 1000, self, kind, subject & 0xffff, Rel(args), a3, a4);
    return gAnswer[kReactionFake][238];
}

// GscObjectTable: DeleteObjectDeferred (18), FindObject (29: the reaction object (id >> 3) % 5 names, 4: none) and
// TryQueuedActionsWith (50).
void __fastcall DeleteDeferredFake(void *self, void *, uint32_t id, uint32_t immediate)
{
    tsworld::Note(18 + kTableFake * 1000, self, id & 0xffff, immediate & 0xff);
}
void *__fastcall FindObjectFake(void *self, void *, int32_t id)
{
    tsworld::Note(29 + kTableFake * 1000, self, static_cast<uint32_t>(id));
    const uint32_t pick = (static_cast<uint32_t>(id) >> 3) % 5;
    return pick < kReactionObjectCount ? tsworld::gWorld->At(ReactionObjectAt(pick)) : nullptr;
}
void __fastcall TryQueuedFake(void *self, void *, void *object)
{
    tsworld::Note(50 + kTableFake * 1000, self, Rel(object));
}

// The neighbourhood's copies (28, 29), the neighbour lookup (manager 16), the neighbour's and the info's names.
void __fastcall CopyNeighborToPersonFake(void *self, void *, void *person)
{
    tsworld::Note(28 + kHoodFake * 1000, self, Rel(person));
}
void __fastcall CopyPersonToNeighborFake(void *self, void *, void *person)
{
    tsworld::Note(29 + kHoodFake * 1000, self, Rel(person));
}
void *__fastcall GetNeighborFake(void *self, void *, int32_t id, uint32_t includeAll)
{
    tsworld::Note(16 + kNeighborManagerFake * 1000, self, static_cast<uint32_t>(id), includeAll & 0xff);
    return gNeighborPresent ? tsworld::gWorld->At(kNeighbor) : nullptr;
}
uint32_t __fastcall BuildDisplayNameFake(void *self, void *, void *sink)
{
    tsworld::Note(40 + kNeighborFake * 1000, self, Rel(sink));
    return gAnswer[kNeighborFake][40];
}
void __fastcall InfoNameFake(void *self, void *, void *text)
{
    tsworld::Note(49 + kInfoFake * 1000, self, Rel(text));
}

// The use counters (cITSRelationshipTable): a list of ids walked first to next, removals taking an id out.
uint32_t __fastcall RemoveCounterFake(void *self, void *, uint32_t id)
{
    tsworld::Note(7 + kCountersFake * 1000, self, id);
    const auto it = std::find(gCounterIds.begin(), gCounterIds.end(), id);
    if (it != gCounterIds.end()) gCounterIds.erase(it);
    return gAnswer[kCountersFake][7];
}
uint32_t __fastcall CounterCountFake(void *self, void *)
{
    tsworld::Note(11 + kCountersFake * 1000, self);
    return static_cast<uint32_t>(gCounterIds.size());
}
uint32_t __fastcall FirstCounterFake(void *self, void *)
{
    tsworld::Note(12 + kCountersFake * 1000, self);
    return gCounterIds.empty() ? gAnswer[kCountersFake][12] : gCounterIds.front();
}
uint32_t __fastcall NextCounterFake(void *self, void *, uint32_t id)
{
    tsworld::Note(13 + kCountersFake * 1000, self, id);
    const auto it = std::find(gCounterIds.begin(), gCounterIds.end(), id);
    if (it == gCounterIds.end() || it + 1 == gCounterIds.end()) return gAnswer[kCountersFake][13];
    return *(it + 1);
}

// The curve set: DumpToFile (3) records its file name by content, LoadFromObject (5) its source as an offset.
void __fastcall DumpToFileFake(void *self, void *, const char *name)
{
    tsworld::Note(3 + kCurveSetFake * 1000, self, Hash(reinterpret_cast<const uint8_t *>(name), std::strlen(name)));
}
void __fastcall LoadFromObjectFake(void *self, void *, void *source, uint32_t instance)
{
    tsworld::Note(5 + kCurveSetFake * 1000, self, Rel(source), instance);
}

// cIGZCmdLine::IsSwitchPresent (9): records the switch name by content (the cRZString's text: size at +0x14, capacity
// at +0x18, the buffer at +4 or the pointer there), answers the case's al.
uint32_t __fastcall IsSwitchPresentFake(void *self, void *, const uint8_t *name)
{
    const uint32_t size = WordAt(const_cast<uint8_t *>(name), 0x14);
    const uint32_t capacity = WordAt(const_cast<uint8_t *>(name), 0x18);
    const uint8_t *text = name + 4;
    if (capacity > 15) std::memcpy(&text, name + 4, sizeof text);
    tsworld::Note(9 + kCmdLineFake * 1000, self, Hash(text, size));
    return gSwitchAnswer;
}

// cIGZCOM::GetClassObject (3): hands out the case's interaction.
uint32_t __fastcall GetClassObjectFake(void *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    tsworld::Note(3 + kComFake * 1000, self, classId, iid);
    *out = tsworld::gWorld->At(gComInteraction);
    return Garbage(kComFake, 3) | 1;
}

// ---- stand-ins (both sides) ----

void Trace(uint32_t id, const void *self)
{
    tsworld::gTrace.push_back(id);
    tsworld::gTrace.push_back(Rel(self));
}
uint32_t __fastcall StandSetPhaseTick(void *self, void *, uint32_t tick)
{
    Trace(0x5456b0, self);
    tsworld::gTrace.push_back(tick);
    return gBaseAnswer;
}
uint32_t __fastcall StandHasStateFlags14(void *self, void *)
{
    Trace(0x541690, self);
    return gBaseAnswer;
}
uint32_t __fastcall StandNotifyA(void *self, void *)
{
    Trace(0x5343d0, self);
    return gBaseAnswer;
}
uint32_t __fastcall StandNotifyB(void *self, void *)
{
    Trace(0x534160, self);
    return gBaseAnswer;
}
void *__fastcall StandFootprint(void *self, void *, const float *position, const uint32_t *facing)
{
    Trace(0x5426a0, self);
    tsworld::gTrace.push_back(Rel(position));
    tsworld::gTrace.push_back(Rel(facing));
    return tsworld::gWorld->At(kFootprintResult);
}
uint32_t __fastcall StandRunToCompletion(void *self, void *, uint32_t actor, uint32_t reportSuccess,
                                         uint32_t announceStart)
{
    Trace(0x5315a0, self);
    tsworld::gTrace.push_back(actor);
    tsworld::gTrace.push_back(reportSuccess);
    tsworld::gTrace.push_back(announceStart);
    return gBaseAnswer;
}
void __fastcall StandClearActionQueue(void *self, void *)
{
    Trace(0x512c30, self);
}
void __fastcall StandStartInteraction(void *self, void *, void *interaction)
{
    Trace(0x520360, self);
    tsworld::gTrace.push_back(Rel(interaction));
}
void __fastcall StandDequeClear(void *self, void *)
{
    Trace(0x1d48f0, self);
    std::memset(Bytes(self) + 0xc, 0, 8); // the start offset and the size
}
cIGZCOM *__cdecl StandGZCOM()
{
    return reinterpret_cast<cIGZCOM *>(tsworld::gWorld->At(kCom));
}
void *__cdecl GameNew(size_t size)
{
    return ::operator new(size, std::nothrow);
}

struct Stands {
    shape::StandIn setPhaseTick{0x5456b0, shape::VirtualMemberCode(&cTSObject::SetLevel, vtpair::OurTable(cTSObject::kVTablePrimary)), &StandSetPhaseTick};
    shape::StandIn hasStateFlags14{0x541690, shape::VirtualMemberCode(&cTSObject::HasStateFlags14, vtpair::OurTable(cTSObject::kVTablePrimary)), &StandHasStateFlags14};
    shape::StandIn notifyA{0x5343d0, shape::VirtualMemberCode(&cTSObject::NotifyObjectEventA, vtpair::OurTable(cTSObject::kVTablePrimary)), &StandNotifyA};
    shape::StandIn notifyB{0x534160, shape::VirtualMemberCode(&cTSObject::NotifyObjectEventB, vtpair::OurTable(cTSObject::kVTablePrimary)), &StandNotifyB};
    shape::StandIn footprint{0x5426a0, &cTSObjectFootprintAdapters::GetFootprint, &StandFootprint};
    shape::StandIn runToCompletion{0x5315a0, &TreeSimObject::RunToCompletion, &StandRunToCompletion};
    shape::StandIn clearActionQueue{0x512c30, &PrimPersonObject::ClearActionQueue, &StandClearActionQueue};
    shape::StandIn startInteraction{0x520360, &PrimPersonObject::StartInteraction, &StandStartInteraction};
    shape::StandIn dequeClear{0x1d48f0, &RefCountedDeque::Clear, &StandDequeClear};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes; // not recording: the image's deletes free what GameNew handed out
    Stands() { gStands = this; }
    ~Stands() { gStands = nullptr; }
    Stands(const Stands &) = delete;
    Stands &operator=(const Stands &) = delete;
    static inline Stands *gStands = nullptr; // the live one, for a case that records deletes
};

// The slots the slice-4 bodies call. Call after the slice 1-3 installers.
void InstallSlice4Vtables()
{
    auto &interaction = gVtable[kInteractionFake];
    Use(interaction, 1, reinterpret_cast<void *>(&Rec0<kInteractionFake, 1>));   // AddRef
    Use(interaction, 2, reinterpret_cast<void *>(&Rec0<kInteractionFake, 2>));   // Release
    Use(interaction, 6, reinterpret_cast<void *>(&IsDefaultFake));
    Use(interaction, 10, reinterpret_cast<void *>(&Rec0<kInteractionFake, 10>)); // ClearObjectIds
    Use(interaction, 16, reinterpret_cast<void *>(&GetStackObjectFake));
    Use(interaction, 33, reinterpret_cast<void *>(&GetFlag1Fake));
    Use(interaction, 42, reinterpret_cast<void *>(&SetFlag4Fake));
    Use(interaction, 65, reinterpret_cast<void *>(&SetGroupObjectFake));
    Use(interaction, 66, reinterpret_cast<void *>(&Rec0<kInteractionFake, 66>)); // AssignLinkId
    Use(interaction, 67, reinterpret_cast<void *>(&CancelLinkedFake));
    Use(interaction, 70, reinterpret_cast<void *>(&SetLinkNextFake));
    Use(interaction, 72, reinterpret_cast<void *>(&Rec2<kInteractionFake, 72>)); // SetParameters
    auto &reaction = gVtable[kReactionFake];
    Use(reaction, 1, reinterpret_cast<void *>(&Rec0<kReactionFake, 1>)); // AddRef
    Use(reaction, 2, reinterpret_cast<void *>(&Rec0<kReactionFake, 2>)); // Release
    Use(reaction, 13, reinterpret_cast<void *>(&GetAttributeFake));
    Use(reaction, 14, reinterpret_cast<void *>(&SetAttributeFake));
    Use(reaction, 98, reinterpret_cast<void *>(&ObjectKindFake));
    Use(reaction, 238, reinterpret_cast<void *>(&NotifyObjectEventFake));
    auto &object = gVtable[kObjectFake];
    Use(object, 11, reinterpret_cast<void *>(&Rec1<kObjectFake, 11>));   // RemoveAggregateById
    Use(object, 36, reinterpret_cast<void *>(&Rec0<kObjectFake, 36>));   // GetCategory
    Use(object, 47, reinterpret_cast<void *>(&Rec0<kObjectFake, 47>));   // GetObjectId
    Use(object, 63, reinterpret_cast<void *>(&Rec0<kObjectFake, 63>));   // GetObjectModule
    Use(object, 64, reinterpret_cast<void *>(&Rec0<kObjectFake, 64>));   // GetAttributeTable
    Use(object, 89, reinterpret_cast<void *>(&Rec0<kObjectFake, 89>));   // GetTreeOwner
    Use(object, 109, reinterpret_cast<void *>(&Rec0<kObjectFake, 109>)); // GetUseCounters
    Use(object, 204, reinterpret_cast<void *>(&Rec2<kObjectFake, 204>)); // TryStartQueuedAction
    Use(gVtable[kRoutingFake], 3, reinterpret_cast<void *>(&Rec0<kRoutingFake, 3>)); // UnidentifiedSlot3
    Use(gVtable[kRoutingFake], 4, reinterpret_cast<void *>(&Rec0<kRoutingFake, 4>)); // ClearRouteFlagsAgain
    auto &table = gVtable[kTableFake];
    Use(table, 18, reinterpret_cast<void *>(&DeleteDeferredFake));
    Use(table, 29, reinterpret_cast<void *>(&FindObjectFake));
    Use(table, 50, reinterpret_cast<void *>(&TryQueuedFake));
    auto &globals = gVtable[kGlobalsFake];
    Use(globals, 10, reinterpret_cast<void *>(&Rec0<kGlobalsFake, 10>)); // GetNeighborManager
    Use(globals, 31, reinterpret_cast<void *>(&Rec0<kGlobalsFake, 31>)); // TestingCheatsEnabled
    Use(gVtable[kDefTableFake], 38, reinterpret_cast<void *>(&Rec0<kDefTableFake, 38>)); // GetTransientPersonSelector
    Use(gVtable[kHoodFake], 28, reinterpret_cast<void *>(&CopyNeighborToPersonFake));
    Use(gVtable[kHoodFake], 29, reinterpret_cast<void *>(&CopyPersonToNeighborFake));
    Use(gVtable[kNeighborManagerFake], 16, reinterpret_cast<void *>(&GetNeighborFake));
    Use(gVtable[kNeighborFake], 40, reinterpret_cast<void *>(&BuildDisplayNameFake));
    Use(gVtable[kInfoFake], 49, reinterpret_cast<void *>(&InfoNameFake));
    auto &counters = gVtable[kCountersFake];
    Use(counters, 7, reinterpret_cast<void *>(&RemoveCounterFake));
    Use(counters, 11, reinterpret_cast<void *>(&CounterCountFake));
    Use(counters, 12, reinterpret_cast<void *>(&FirstCounterFake));
    Use(counters, 13, reinterpret_cast<void *>(&NextCounterFake));
    Use(gVtable[kAttributeTableFake], 3, reinterpret_cast<void *>(&Rec1<kAttributeTableFake, 3>)); // GetFlags
    Use(gVtable[kOwnerFake], 16, reinterpret_cast<void *>(&Rec0<kOwnerFake, 16>)); // GetPrivateSource
    auto &curves = gVtable[kCurveSetFake];
    Use(curves, 3, reinterpret_cast<void *>(&DumpToFileFake));
    Use(curves, 5, reinterpret_cast<void *>(&LoadFromObjectFake));
    Use(curves, 6, reinterpret_cast<void *>(&Rec1<kCurveSetFake, 6>)); // LoadForAgeCategory
    Use(curves, 7, reinterpret_cast<void *>(&Rec1<kCurveSetFake, 7>)); // LoadFromGlobalStringTable
    Use(gVtable[kEffectsFake], 5, reinterpret_cast<void *>(&Rec0<kEffectsFake, 5>)); // DetachPerson
    Use(gVtable[kSnapshotFake], 8, reinterpret_cast<void *>(&Rec1<kSnapshotFake, 8>)); // SetPerson
    Use(gVtable[kMotivesFake], 2, reinterpret_cast<void *>(&Rec0<kMotivesFake, 2>));   // Release
    Use(gVtable[kMotivesFake], 8, reinterpret_cast<void *>(&Rec1<kMotivesFake, 8>));   // SetPerson
    Use(gVtable[kTreeSimFake], 23, reinterpret_cast<void *>(&Rec0<kTreeSimFake, 23>)); // GetFrameCount
    Use(gVtable[kFrameworkFake], 21, reinterpret_cast<void *>(&Rec0<kFrameworkFake, 21>)); // CommandLine
    Use(gVtable[kCmdLineFake], 9, reinterpret_cast<void *>(&IsSwitchPresentFake));
    Use(gVtable[kComFake], 3, reinterpret_cast<void *>(&GetClassObjectFake));
}

// A bool in al under garbage, zero often.
uint32_t PickBool(std::mt19937 &rng)
{
    return (rng() & 0xffffff00u) | PickFlagByte(rng);
}

// A vector's three pointers over `buffer`: `count` elements of `size`, room for `extra` more.
void PlantVector(World &w, size_t cell, size_t buffer, uint32_t count, uint32_t extra, size_t size)
{
    w.Link(cell, buffer);
    w.Link(cell + 4, buffer + count * size);
    w.Link(cell + 8, buffer + (count + extra) * size);
}

// An embedded cRZString at `at`: the image's vtable, a short text in its buffer (no heap block), a count.
void PlantString(World &w, std::mt19937 &rng, size_t at)
{
    const uint32_t size = (rng() >> 8) % 16;
    w.Put<const void *>(at, cRZString::GameVTable());
    for (uint32_t i = 0; i < 16; ++i) w.Put<uint8_t>(at + 4 + i, i < size ? static_cast<uint8_t>('a' + rng() % 26) : 0);
    w.Put<uint32_t>(at + 0x14, size);
    w.Put<uint32_t>(at + 0x18, 15);
    w.Put<uint32_t>(at + 0x1c, (rng() >> 8) % 3);
}

// ActionRecords: zeroed, a name, and the held interaction (sometimes none).
void PlantActionRecords(World &w, std::mt19937 &rng, size_t cell, size_t buffer)
{
    const uint32_t count = (rng() >> 8) % 3;
    PlantVector(w, cell, buffer, count, (rng() >> 8) % 2 == 0 && count < 2 ? 1 : 0, kActionRecordSize);
    for (uint32_t i = 0; i < 2; ++i) {
        const size_t at = buffer + i * kActionRecordSize;
        std::memset(w.At(at), 0, kActionRecordSize);
        PlantString(w, rng, at + 0x30);
        if ((rng() >> 8) % 4 == 0)
            w.Put<void *>(at + 0x54, nullptr);
        else
            w.Link(at + 0x54, PickInteraction(rng));
    }
}

// ScoreRecords: zeroed (their vectors hold no block), as many as `count`.
void PlantScoreRecords(World &w, size_t cell, size_t buffer, uint32_t count)
{
    PlantVector(w, cell, buffer, count, 0, kScoreRecordSize);
    std::memset(w.At(buffer), 0, 2 * kScoreRecordSize);
}

uint32_t CountOf(World &w, size_t cell, size_t size)
{
    return static_cast<uint32_t>((w.Get<uint8_t *>(cell + 4) - w.Get<uint8_t *>(cell)) / size);
}

// Slice-4 world: the slice-3 world, then the history, the reaction records, the search vectors, the Person Data words
// and the chains.
std::mt19937 BuildSlice4(difftest::Context &ctx, World &w, uint32_t seed)
{
    std::mt19937 rng = BuildSlice3(w, seed);
    for (const size_t at : {kSub + 0xbc, kSub + 0x174, kSub + 0x200}) w.Put<void *>(at, gVtable[kSnapshotFake]);
    *ctx.image.At<void *>(kFrameworkCell) = w.At(kFramework);
    *ctx.image.At<void *>(kGlobalsCache) = w.At(kGlobals);
    gGameRecordVTable = ctx.image.At<uint8_t>(kRecordVTable);
    gBaseAnswer = rng();

    // The history and the interactions' own answers.
    PlantQueue(w, rng, kHistoryCell, kHistoryMap, kHistoryBlocks, PickQueueSize(rng));
    w.Link(kHistoryCell, kHistoryProxy);
    w.Link(kHistoryProxy, kHistoryCell);
    for (uint32_t i = 0; i < kInteractionCount; ++i) {
        const size_t at = InteractionAt(i);
        w.Put<uint8_t>(at + 9, PickFlagByte(rng));
        w.Put<uint8_t>(at + 0xa, PickFlagByte(rng));
        w.Put<uint8_t>(at + 0xb, static_cast<uint8_t>((rng() >> 8) % 5));
    }

    // The reaction objects: their reaction-count attribute and object kind.
    static constexpr uint32_t kKinds[] = {2, 2, 3, 0x102, 0};
    for (uint32_t i = 0; i < kReactionObjectCount; ++i) {
        w.Put<uint16_t>(ReactionObjectAt(i) + 8, (rng() >> 8) % 4 == 0 ? static_cast<uint16_t>(rng()) : PickSmall(rng));
        w.Put<uint32_t>(ReactionObjectAt(i) + 0xc, kKinds[(rng() >> 8) % std::size(kKinds)]);
    }

    // The reaction records: the image's vtable, frames ascending from a small start, some setting the group object;
    // room for one more.
    const uint32_t records = RecordCount(w);
    w.Link(kReactionsCell + 8, kReactionArray + kRecordSize * (records + 1 + (rng() >> 8) % 2));
    int16_t frame = static_cast<int16_t>(static_cast<int32_t>((rng() >> 8) % 5) - 1);
    for (uint32_t i = 0; i < records; ++i) {
        const size_t at = kReactionArray + kRecordSize * i;
        w.Put<const void *>(at, gGameRecordVTable);
        w.Put<int16_t>(at + 8, frame);
        static constexpr uint8_t kSets[] = {0, 0, 1, 2};
        w.Put<uint8_t>(at + 0xa, kSets[(rng() >> 8) % std::size(kSets)]);
        frame = static_cast<int16_t>(frame + (rng() >> 8) % 3);
    }
    const int16_t backFrame = records != 0 ? w.Get<int16_t>(kReactionArray + kRecordSize * (records - 1) + 8) : 0;
    const uint32_t frameCount = static_cast<uint32_t>(backFrame + static_cast<int32_t>((rng() >> 8) % 4) - 2);
    gAnswer[kTreeSimFake][23] = (rng() >> 8) % 6 == 0 ? rng() : (rng() & 0xffff0000u) | (frameCount & 0xffff);
    for (const size_t cell : {kReactionCountSelected, kReactionCountCurrent}) {
        const int32_t nearby = static_cast<int32_t>(records) + static_cast<int32_t>((rng() >> 8) % 5) - 2;
        w.Put<uint16_t>(cell, (rng() >> 8) % 6 == 0 ? static_cast<uint16_t>(rng()) : static_cast<uint16_t>(nearby));
    }

    // The search vectors OnDetach clears.
    PlantActionRecords(w, rng, kSub + 0x8, kCandidates);
    PlantScoreRecords(w, kSub + 0x24, kCandidateScores, CountOf(w, kSub + 0x8, kActionRecordSize));
    PlantActionRecords(w, rng, kSub + 0x14c, kRejected);
    PlantScoreRecords(w, kSub + 0x168, kRejectedScores, CountOf(w, kSub + 0x14c, kActionRecordSize));
    PlantActionRecords(w, rng, kSub + 0x55c, kChoices);
    const uint32_t choices = CountOf(w, kSub + 0x55c, kActionRecordSize);
    if (choices == 0 || (rng() >> 8) % 3 == 0)
        w.Put<void *>(kSub + 0x578, nullptr);
    else
        w.Link(kSub + 0x578, kChoices + kActionRecordSize * ((rng() >> 8) % choices));
    const uint32_t recent = (rng() >> 8) % 3;
    PlantVector(w, kSub + 0x290, kRecentActions, recent, 0, kRecentActionSize);
    for (uint32_t i = 0; i < 2; ++i) {
        const size_t at = kRecentActions + i * kRecentActionSize;
        std::memset(w.At(at), 0, kRecentActionSize);
        w.Put<uint32_t>(at, rng());
        w.Put<uint32_t>(at + 4, rng());
        PlantString(w, rng, at + 8);
    }
    const uint32_t pending = (rng() >> 8) % 4;
    PlantVector(w, kSub + 0x550, kPendingElements, pending, (rng() >> 8) % 2, 4);
    for (uint32_t i = 0; i < 4; ++i) w.Link(kPendingElements + 4 * i, PickInteraction(rng));
    PlantVector(w, kSub + 0x2fc, kMotiveIncs, (rng() >> 8) % 3, (rng() >> 8) % 2, 8);
    PlantVector(w, kSub + 0x5bc, k5BC, (rng() >> 8) % 3, (rng() >> 8) % 2, 4);
    if ((rng() >> 8) % 5 == 0) w.Put<void *>(kMotivesCell, nullptr);

    // Person Data: the motive weights (all zero, or one of them set), flag 14, the curve flag, the footprint word.
    const uint32_t setWeight = (rng() >> 8) % (2 * std::size(kWeightFields));
    for (uint32_t i = 0; i < std::size(kWeightFields); ++i)
        w.Put<uint16_t>(PersonDataAt(kWeightFields[i]),
                        i == setWeight ? static_cast<uint16_t>(rng() | 1) : static_cast<uint16_t>(0));
    w.Put<uint16_t>(PersonDataAt(0x44), static_cast<uint16_t>((rng() & ~8u) | ((rng() >> 8) % 2 ? 8u : 0u)));
    w.Put<uint16_t>(PersonDataAt(0x54), static_cast<uint16_t>((rng() & ~0x200u) | ((rng() >> 8) % 2 ? 0x200u : 0u)));
    if ((rng() >> 8) % 2 == 0) w.Put<uint16_t>(kFootprintWord, w.Get<uint16_t>(PersonDataAt(0x49)));
    gAnswer[kPersonFake][20] = (rng() >> 8) % 5 == 0 ? rng() : (rng() >> 8) % 16; // GetLifeStage
    gAnswer[kGlobalsFake][31] = PickBool(rng);
    gSwitchAnswer = PickBool(rng);
    gAnswer[kAttributeTableFake][3] = (rng() >> 8) % 2 == 0 ? 0 : rng();

    // The chains.
    LinkAnswer(kGlobalsFake, 10, kNeighborManager, (rng() >> 8) % 4 != 0);
    gNeighborPresent = (rng() >> 8) % 4 != 0;
    LinkAnswer(kObjectFake, 61, kInfo, true);
    LinkAnswer(kObjectFake, 63, kTable, true);
    LinkAnswer(kObjectFake, 64, kAttributeTable, true);
    LinkAnswer(kObjectFake, 89, kOwner, true);
    LinkAnswer(kObjectFake, 109, kCounters, true);
    LinkAnswer(kOwnerFake, 16, kSource, true);
    LinkAnswer(kDefTableFake, 38, kSelector, true);
    LinkAnswer(kFrameworkFake, 21, kCmdLine, true);
    gCounterIds.clear();
    for (uint32_t i = (rng() >> 8) % 5; i != 0; --i) gCounterIds.push_back(rng());
    gComInteraction = PickInteraction(rng);
    return rng;
}

// tsworld::Compare, also naming the first differing trace word and changed byte of a failing case.
template <typename Prepare, typename Original, typename Ours>
void Compare4(difftest::Context &ctx, const char *name, Prepare prepare, Original original, Ours ours)
{
    static World a, b;
    for (uint32_t seed = 0; seed < kCases; ++seed) {
        const tsworld::Outcome oa = tsworld::Run(a, seed, prepare, original);
        const tsworld::Outcome ob = tsworld::Run(b, seed, prepare, ours);
        ++ctx.cases;
        if (oa == ob) continue;
        size_t t = 0;
        while (t < oa.trace.size() && t < ob.trace.size() && oa.trace[t] == ob.trace[t]) ++t;
        size_t c = 0;
        while (c < oa.changes.size() && c < ob.changes.size() && oa.changes[c] == ob.changes[c]) ++c;
        const auto word = [](const std::vector<uint32_t> &v, size_t i) { return i < v.size() ? v[i] : 0xdeadu; };
        const auto at = [](const auto &v, size_t i) { return i < v.size() ? v[i].first : size_t{0xdead}; };
        const auto value = [](const auto &v, size_t i) { return i < v.size() ? uint32_t{v[i].second} : 0u; };
        ctx.Fail("%s seed %u: returned 0x%x / 0x%x, %zu / %zu trace words (first difference at %zu: 0x%x / 0x%x, "
                 "after 0x%x), %zu / %zu bytes changed (first difference: +0x%zx=0x%x / +0x%zx=0x%x)",
                 name, seed, oa.ret, ob.ret, oa.trace.size(), ob.trace.size(), t, word(oa.trace, t), word(ob.trace, t),
                 t > 0 ? oa.trace[t - 1] : 0u, oa.changes.size(), ob.changes.size(), at(oa.changes, c),
                 value(oa.changes, c), at(ob.changes, c), value(ob.changes, c));
    }
}

// Ours' records carry our compiler's vtable where the original's carry the image's 0xdced38: the record ours pushes,
// and the dead storage of the records ours pops or clears (its destructor writes the vtable back, the original's
// inlined destructor does not). Both sides get the image's vtable back in those words.
void RestoreRecordVTables(World &w)
{
    static const cTSPersonObjectRecord probe;
    const void *ours = nullptr;
    std::memcpy(&ours, &probe, sizeof ours);
    for (size_t at = kReactionArray; at < kTokenList; at += kRecordSize)
        if (w.Get<const void *>(at) == ours) w.Put<const void *>(at, gGameRecordVTable);
}

OurPerson *Primary(World &w)
{
    return reinterpret_cast<OurPerson *>(w.At(0));
}

// One case per seed: the world is built, `tweak` adjusts it, and the original (`orig`, given the world) and ours
// (`ours`, given the world) are compared under `mask`.
template <typename Orig, typename Ours, typename Tweak>
void Run4(difftest::Context &ctx, const char *name, uint32_t mask, Orig orig, Ours ours, Tweak tweak)
{
    InstallVtables();
    InstallSlice2Vtables();
    InstallSlice3Vtables();
    InstallSlice4Vtables();
    Statics statics(ctx);
    Stands stands;
    PointerCellsScope pointerCells;
    Compare4(
        ctx, name,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = BuildSlice4(ctx, w, seed);
            tweak(w, rng);
        },
        [&](World &w) { return static_cast<uint32_t>(orig(w)) & mask; },
        [&](World &w) { return static_cast<uint32_t>(ours(w)) & mask; });
}

// A no-argument primary slot.
template <typename Ours, typename Tweak = decltype(NoTweak)>
void RunPrimary(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t mask, Ours ours, Tweak tweak = NoTweak)
{
    const auto orig = ctx.Original<Fn0>(rva);
    Run4(ctx, name, mask, [&](World &w) { return orig(w.At(0)); }, [&](World &w) { return ours(Primary(w)); }, tweak);
}

// Bool arguments: zero, one, set only above the low byte, and any.
uint32_t PickBoolArgument(std::mt19937 &rng)
{
    static constexpr uint32_t kValues[] = {0, 1, 1, 0x100, 0xffffff00u, 0x80};
    return (rng() >> 8) % 5 == 0 ? rng() : kValues[(rng() >> 8) % std::size(kValues)];
}

} // namespace

// ---- the class id, the phase tick, the footprint, flag 14, the routing notifications ----

DIFF_TEST(TSPerson_GetGZCLSID, 0x519480)
{
    RunPrimary(ctx, "0x519480", 0x519480, kDword, [](OurPerson *p) { return p->cTSPerson::GetGZCLSID(); });
}

DIFF_TEST(TSPerson_SetPhaseTick, 0x520a10)
{
    const auto orig = ctx.Original<Fn1>(0x520a10);
    uint32_t tick = 0;
    Run4(ctx, "0x520a10", 0, [&](World &w) { return orig(w.At(0), tick); },
         [&](World &w) { Primary(w)->cTSPerson::SetLevel(tick); return 0u; },
         [&](World &, std::mt19937 &rng) {
             // The category is an int16 answer under garbage; the tick's low word matches it, is next to it, or not.
             const uint16_t category = PickSmall(rng);
             gAnswer[kObjectFake][36] = (rng() & 0xffff0000u) | category;
             static constexpr int32_t kDeltas[] = {0, 0, 0, 1, -1, 0x10000};
             const int32_t delta = kDeltas[(rng() >> 8) % std::size(kDeltas)];
             tick = (rng() & 0xffff0000u) + category + static_cast<uint32_t>(delta);
             if ((rng() >> 8) % 6 == 0) tick = rng();
         });
}

DIFF_TEST(TSPerson_GetFootprintRects, 0x518e00)
{
    const auto orig = ctx.Original<FnPtr2>(0x518e00);
    Run4(ctx, "0x518e00", kDword, [&](World &w) { return Rel(orig(w.At(0), w.At(kPosition), w.At(kFacing))); },
         [&](World &w) {
             return Rel(Primary(w)->cTSPerson::GetFootprintRects(reinterpret_cast<const float *>(w.At(kPosition)),
                                                                 reinterpret_cast<const uint32_t *>(w.At(kFacing))));
         },
         NoTweak);
}

DIFF_TEST(TSPerson_HasStateFlags14, 0x512b30)
{
    RunPrimary(ctx, "0x512b30", 0x512b30, kByte, [](OurPerson *p) { return p->cTSPerson::HasStateFlags14(); });
}

DIFF_TEST(TSPerson_NotifyObjectEventA, 0x51db40)
{
    RunPrimary(ctx, "0x51db40", 0x51db40, 0, [](OurPerson *p) { p->cTSPerson::NotifyObjectEventA(); return 0u; });
}

DIFF_TEST(TSPerson_NotifyObjectEventB, 0x51d860)
{
    RunPrimary(ctx, "0x51d860", 0x51d860, 0, [](OurPerson *p) { p->cTSPerson::NotifyObjectEventB(); return 0u; });
}

// ---- naming, the neighbourhood copies ----

DIFF_TEST(TSPerson_GetNameInto, 0x518060)
{
    const auto orig = ctx.Original<Fn2>(0x518060);
    uint32_t flag = 0;
    Run4(ctx, "0x518060", 0,
         [&](World &w) { return orig(w.At(0), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(kText))), flag); },
         [&](World &w) { Primary(w)->cTSPerson::GetNameInto(reinterpret_cast<cIGZString *>(w.At(kText)), static_cast<uint8_t>(flag) != 0); return 0u; },
         [&](World &, std::mt19937 &rng) { flag = PickBoolArgument(rng); });
}

DIFF_TEST(TSPerson_UnidentifiedSlot341, 0x51dd10)
{
    RunPrimary(ctx, "0x51dd10", 0x51dd10, 0, [](OurPerson *p) { p->cTSPerson::UnidentifiedSlot341(); return 0u; });
}

// ---- the interaction queues: cancelling, detaching ----

DIFF_TEST(TSPerson_UnidentifiedSlot335, 0x522340)
{
    RunPrimary(ctx, "0x522340", 0x522340, 0, [](OurPerson *p) { p->cTSPerson::UnidentifiedSlot335(); return 0u; });
}

// One case in 4 leaves a null interaction at the queue's front, which the original skips past.
auto NullFrontSometimes(size_t cell, size_t blocks)
{
    return [cell, blocks](World &w, std::mt19937 &rng) {
        if ((rng() >> 8) % 4 != 0) return;
        const uint32_t offset = w.Get<uint32_t>(cell + 0xc);
        w.Put<void *>(blocks + 0x10 * ((offset >> 2) & (kMapSize - 1)) + 4 * (offset & 3), nullptr);
    };
}

DIFF_TEST(TSPerson_CancelFrontPending, 0x514d80)
{
    RunPrimary(ctx, "0x514d80", 0x514d80, 0, [](OurPerson *p) { p->CancelFrontPending(); return 0u; },
               NullFrontSometimes(kPendingCell, kPendingBlocks));
}

DIFF_TEST(TSPerson_CancelFrontAction, 0x514e90)
{
    RunPrimary(ctx, "0x514e90", 0x514e90, 0, [](OurPerson *p) { p->CancelFrontAction(); return 0u; },
               NullFrontSometimes(kActionCell, kActionBlocks));
}

DIFF_TEST(TSPerson_OnDetach, 0x51df90)
{
    const auto orig = ctx.Original<Fn0>(0x51df90);
    const auto clearDead = [](World &w) { std::memset(w.At(kDeadBegin), 0, kDeadEnd - kDeadBegin); };
    Run4(ctx, "0x51df90", 0, [&](World &w) { orig(w.At(0)); clearDead(w); RestoreRecordVTables(w); return 0u; },
         [&](World &w) { Primary(w)->cTSPerson::OnDetach(); clearDead(w); RestoreRecordVTables(w); return 0u; },
         NoTweak);
}

// ---- reset, phase advance, the motive curves ----

DIFF_TEST(TSPerson_ShouldSkipReset, 0x51dd40)
{
    const auto orig = ctx.Original<Fn1>(0x51dd40);
    uint32_t flag = 0;
    Run4(ctx, "0x51dd40", kByte, [&](World &w) { return orig(w.At(0), flag); },
         [&](World &w) { return static_cast<uint32_t>(Primary(w)->cTSPerson::ShouldSkipReset(flag)); },
         [&](World &, std::mt19937 &rng) { flag = rng(); });
}

DIFF_TEST(TSPerson_LoadMotiveCurves, 0x51c250)
{
    RunPrimary(ctx, "0x51c250", 0x51c250, 0, [](OurPerson *p) { p->LoadMotiveCurves(); return 0u; });
}

DIFF_TEST(TSPerson_OnPhaseAdvance, 0x51dbd0)
{
    const auto orig = ctx.Original<Fn1>(0x51dbd0);
    uint32_t phase = 0;
    Run4(ctx, "0x51dbd0", 0, [&](World &w) { return orig(w.At(0), phase); },
         [&](World &w) { Primary(w)->cTSPerson::OnPhaseAdvance(phase); return 0u; },
         [&](World &, std::mt19937 &rng) {
             static constexpr uint32_t kPhases[] = {0, 1, 49, 50, 51, 0xffffffffu, 0x80000000u, 0x7fffffffu, 0x10000u};
             phase = (rng() >> 8) % 5 == 0 ? rng() : kPhases[(rng() >> 8) % std::size(kPhases)];
             // The object is sometimes the transient person (its info is the def table's selector).
             if ((rng() >> 8) % 3 == 0) LinkAnswer(kObjectFake, 61, kSelector, true);
         });
}

// ---- the reaction stack ----

DIFF_TEST(TSPerson_UnidentifiedSlot345, 0x51d8f0)
{
    const auto orig = ctx.Original<Fn2>(0x51d8f0);
    size_t object = 0;
    uint32_t sets = 0;
    Run4(ctx, "0x51d8f0", 0,
         [&](World &w) {
             return orig(w.At(0), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(object))), sets);
         },
         [&](World &w) {
             Primary(w)->cTSPerson::UnidentifiedSlot345(reinterpret_cast<cTSObject *>(w.At(object)), sets);
             RestoreRecordVTables(w);
             return 0u;
         },
         [&](World &w, std::mt19937 &rng) {
             object = ReactionObjectAt((rng() >> 8) % kReactionObjectCount);
             // The flag is a bool its callers pass as 0 or 1 in the low byte (the original stores that byte as is).
             static constexpr uint32_t kSets[] = {0, 1, 0x100, 0xffffff01u, 0x101, 0x80000000u};
             sets = kSets[(rng() >> 8) % std::size(kSets)];
             w.PointerCell(kReactionArray + kRecordSize * RecordCount(w) + 4); // the new record's object
             // A group-setting record needs an interaction to give the group to (the original does not check).
             if (static_cast<uint8_t>(sets) != 0 && w.Get<void *>(kSelectedCell) == nullptr &&
                 w.Get<void *>(kCurrentCell) == nullptr)
                 w.Link(kCurrentCell, PickInteraction(rng));
         });
}

// The reaction vector's allocator boundary. The game builds and frees mReactions with std::allocator: its push_back's
// growth, 0x50db00, allocates through std::_Allocate_at_least_helper and frees the old storage through the image's
// operator delete, both on the process heap our std::allocator also uses, so storage either side grew the other may
// free. Here slot 345 pushes onto a full vector, so both sides grow it: the image's operator new is the fixture's
// GameNew (process heap), every delete goes through the fixture's DeleteRecorder, which keeps the world's own array
// (the old storage) and records whether it was freed, and after the call the grown block's records are copied
// back into the world's array and the block is freed. The new capacity is kept in the end pointer, so the growth policy
// is compared as well. A pushed record's padding byte (+0xb) is never written by either side: zeroed after the copy.
bool InWorld(void *block)
{
    const auto at = reinterpret_cast<uintptr_t>(block);
    const auto base = reinterpret_cast<uintptr_t>(tsworld::gWorld->data);
    return at >= base && at < base + tsworld::kBytes;
}

void ReturnGrownReactions(World &w)
{
    uint8_t *const first = w.Get<uint8_t *>(kReactionsCell);
    if (first == nullptr || first == w.At(kReactionArray)) return;
    const size_t count = static_cast<size_t>(w.Get<uint8_t *>(kReactionsCell + 4) - first) / kRecordSize;
    const size_t capacity = static_cast<size_t>(w.Get<uint8_t *>(kReactionsCell + 8) - first) / kRecordSize;
    std::memcpy(w.At(kReactionArray), first, count * kRecordSize);
    for (size_t i = 0; i < count; ++i) w.Put<uint8_t>(kReactionArray + kRecordSize * i + 0xb, 0);
    std::free(first);
    w.Link(kReactionsCell, kReactionArray);
    w.Link(kReactionsCell + 4, kReactionArray + kRecordSize * count);
    w.Link(kReactionsCell + 8, kReactionArray + kRecordSize * capacity);
}

DIFF_TEST(TSPerson_UnidentifiedSlot345Grows, 0x51d8f0)
{
    const auto orig = ctx.Original<Fn2>(0x51d8f0);
    size_t object = 0;
    uint32_t sets = 0;
    // Whether the old storage was freed (traced), then the grown records returned to the world.
    const auto record = [] { Stands::gStands->deletes.Begin(); };
    const auto settle = [&](World &w) {
        shape::DeleteRecorder &deletes = Stands::gStands->deletes;
        deletes.End();
        tsworld::gTrace.push_back(deletes.Deleted(w.At(kReactionArray)) ? 1u : 0u);
        deletes.Release();
        ReturnGrownReactions(w);
    };
    Run4(ctx, "0x51d8f0 grows", 0,
         [&](World &w) {
             record();
             orig(w.At(0), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(object))), sets);
             settle(w);
             return 0u;
         },
         [&](World &w) {
             record();
             Primary(w)->cTSPerson::UnidentifiedSlot345(reinterpret_cast<cTSObject *>(w.At(object)), sets);
             settle(w);
             RestoreRecordVTables(w);
             return 0u;
         },
         [&](World &w, std::mt19937 &rng) {
             Stands::gStands->deletes.Keep(&InWorld);
             object = ReactionObjectAt((rng() >> 8) % kReactionObjectCount);
             sets = (rng() >> 8) % 2;
             // Full: no room for the record pushed (an empty vector has no storage at all).
             const uint32_t records = RecordCount(w);
             w.PointerCell(kReactionArray + kRecordSize * records + 4); // the new record's object, once returned
             if (records == 0) {
                 for (size_t cell = 0; cell < 12; cell += 4) w.Put<uint8_t *>(kReactionsCell + cell, nullptr);
             } else {
                 w.Link(kReactionsCell + 8, kReactionArray + kRecordSize * records);
             }
             if (sets != 0 && w.Get<void *>(kSelectedCell) == nullptr && w.Get<void *>(kCurrentCell) == nullptr)
                 w.Link(kCurrentCell, PickInteraction(rng));
         });
}

DIFF_TEST(TSPerson_TreeSimRunToCompletion, 0x51b840)
{
    const auto orig = ctx.Original<Fn3>(0x51b840);
    uint32_t a = 0, b = 0, c = 0;
    Run4(ctx, "0x51b840", kByte, [&](World &w) { return orig(w.At(kTreeSim), a, b, c); },
         [&](World &w) { return static_cast<uint32_t>(Primary(w)->RunToCompletion(a, b, c)); },
         [&](World &, std::mt19937 &rng) {
             a = rng();
             b = PickBoolArgument(rng);
             c = PickBoolArgument(rng);
         });
}

DIFF_TEST(TSPerson_TreeSimOnFramePopped, 0x5213b0)
{
    const auto orig = ctx.Original<Fn0>(0x5213b0);
    Run4(ctx, "0x5213b0", 0, [&](World &w) { orig(w.At(kTreeSim)); RestoreRecordVTables(w); return 0u; },
         [&](World &w) { Primary(w)->OnFramePopped(); RestoreRecordVTables(w); return 0u; },
         [&](World &w, std::mt19937 &rng) {
             // The current interaction is there (the original calls it unchecked once the stack is back to it).
             if (w.Get<void *>(kCurrentCell) == nullptr) w.Link(kCurrentCell, PickInteraction(rng));
         });
}
