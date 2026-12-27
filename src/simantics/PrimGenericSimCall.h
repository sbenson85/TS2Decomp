#pragma once
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscEntryTable.h"
#include "ifaces/GscFrame.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/GscPeopleTable.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/PrimHandlers.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cRZRandom;
struct cGZPersistResourceKey;
struct Key16;

namespace gscref {
struct VBaseRef;
}

namespace primX {
struct Text;
}

// SimAntics opcode 0x01, GenericSimCall (0x58bc50; ~52 KB, __thiscall, ret 8): `handler(this = the object, frame,
// param)`. A switch on the param word +4 (0..0x54) through the jump table at 0x5986f8 (85 entries, 79 distinct targets;
// the map is in docs/subsystems/simantics.md). Each case is its own member of GenericSimCall below.
//
// Every case value of the jump table (0..0x54) is ported; 7, 8, 9, 15, 16 and everything above 0x54 throw 0x2a as the original's default does.

// The object as the case bodies see it (the same shape as the other lanes' PrimXObject): two vtables, the context holder
// at +0x40 and the pointer at +0x2c8.
struct PrimGscObject {
    void **mPrimaryFace;    // +0x00 primary vtable (cTSObject, 0xdd2f0c): slot 19 reads argument word i (i < 8), 20 writes it
    void **mSecondary;      // +0x04 vtable of the cTSTreeSim subobject
    uint8_t mPad[0x38];     // +0x08..+0x3f
    void *mContext;         // +0x40 the context holder (slots 3, 6, 9, 10, 23, 24, 26, ... return the sub-objects/lists)
    uint8_t mDebugService[4]; // +0x44 the debugger service of the tree sim, not used here
    void *mSimSystem;       // +0x48 cITSSimSystem (cTSTreeSim::mServiceC)
    uint8_t mObjectFields4c[0x1f4]; // +0x4c..+0x23f other cTSObject fields (ts/cTSObject.h), not used here
    void *mSelector;        // +0x240 the object's definition record (cITSObjectSelector)
    uint8_t mObjectFields244[0x84]; // +0x244..+0x2c7 likewise
    void *mSimulator;       // +0x2c8 cITSSimulator (ts/cTSSimulator.h)

    // 0x58bc50 (opcode 0x01). Returns the branch code (1 true, 0 false, 2, ...); bad operands throw a 16-bit code.
    uint32_t GenericSimCall(void *frame, const PrimParamView *param);
};
static_assert(offsetof(PrimGscObject, mContext) == 0x40, "PrimGscObject layout");
static_assert(offsetof(PrimGscObject, mSimSystem) == 0x48, "PrimGscObject layout");
static_assert(offsetof(PrimGscObject, mSelector) == 0x240, "PrimGscObject layout");
static_assert(offsetof(PrimGscObject, mSimulator) == 0x2c8, "PrimGscObject layout");

// A four-dword block 0x57c700 fills from its arguments in order (a resource-key shaped value).
struct Key16 {
    uint32_t w[4];
};

// The state of one call: the object, the frame, the param, and the four sub-objects the function fetches from the
// context holder before it switches (prologue order: slots 9, 10, 26, 24).
class GenericSimCall {
public:
    GenericSimCall(PrimGscObject *self, void *frame, const PrimParamView *param);

    // The prologue's four calls, then the switch. Returns the value the original leaves in eax.
    uint32_t Run();

    // The switch value, as the original reads it: the word at param +4, sign-extended; anything outside 0..0x54 (as an
    // unsigned number) goes to the default.
    uint32_t Dispatch(int32_t which);

private:
    // ---- shared helpers -------------------------------------------------------------------------------------------
    int16_t Arg(int32_t i);                  // slot 19 of the object: argument word i (0..7, else 0)
    void SetArg(int32_t i, uint32_t value);  // slot 20: stores the low word of value into argument i
    void *Context();                         // the pointer at this+0x40, read afresh each time
    void *ContextSlot(int slot);             // slot `slot` of the context holder, called now
    ifaces::GscContext *ContextView() { return static_cast<ifaces::GscContext *>(Context()); }
    ifaces::GscEntryTable *EntryTable() const { return static_cast<ifaces::GscEntryTable *>(mEntryTable); }
    ifaces::GscPeopleTable *PeopleTable() const { return static_cast<ifaces::GscPeopleTable *>(mPeopleTable); }
    ifaces::GscObjectTable *ObjectTable() const { return static_cast<ifaces::GscObjectTable *>(mObjectTable); }
    ifaces::GscObjectDefTable *ObjectDefTable() const { return static_cast<ifaces::GscObjectDefTable *>(mObjectDefTable); }
    void *SimSystem() const { return mSelf->mSimSystem; }
    void *Selector() const { return mSelf->mSelector; }
    void *Simulator() const { return mSelf->mSimulator; }
    void QueryGraphInterface(void *object, gscref::VBaseRef &ref);
    static bool IsMarkedObject(void *object);
    ifaces::cTSObject *StackObject();        // the object the frame's id word names: throws 0xa when there is none
    [[noreturn]] void Throw(int16_t code);
    bool CheckAttribute(int32_t a, int32_t b); // 0x57ee10 (original call): does the attribute word match
    void AttributeTail(void *holder, int32_t id, bool refetchAttribute); // the shared end of cases 19 and 20
    void RequirePerson(int32_t id);            // the person-list object for id must exist, else throws 0x37
    void *KeyedEntry(Key16 &key);
    bool LoadObjectText(primX::Text &text, uint32_t table, uint32_t entry, void *object); // the shared start of cases 46 and 53
    void LookupByKeys(const uint32_t *firstWords, int keyCount, uint32_t lookupId, int slot); // cases 48, 74, 75
    // (low word of lo) | (hi << 16), both words sign-extended first as the original does.
    static uint32_t PackWords(int16_t lo, int16_t hi)
    {
        return (static_cast<uint32_t>(static_cast<int32_t>(lo)) & 0xffffu) | (static_cast<uint32_t>(static_cast<int32_t>(hi)) << 16);
    }

    // ---- cases (the number is the param word +4) -----------------------------------------------------------------
    uint32_t Case00();
    uint32_t Case41();
    uint32_t Case42();
    uint32_t Case76();
    uint32_t Case49();
    uint32_t Case62();
    uint32_t Case66();
    uint32_t Case68();
    uint32_t Case34();
    uint32_t Case45();
    uint32_t Case24();
    uint32_t Case30();
    uint32_t Case47();
    uint32_t Case48();
    uint32_t Case67();
    uint32_t Case74();
    uint32_t Case75();
    uint32_t Case84();
    uint32_t Case28();
    uint32_t Case37();
    uint32_t Case40();
    uint32_t Case44();
    uint32_t Case51();
    uint32_t Case72();
    uint32_t Case78();
    uint32_t Case79();
    uint32_t Case01_03();     // 1, 3
    uint32_t Case02();
    uint32_t Case05();
    uint32_t Case10();
    uint32_t Case11();
    uint32_t Case12();
    uint32_t Case13();
    uint32_t Case14();
    uint32_t Case17();
    uint32_t Case18();
    uint32_t Case19();
    uint32_t Case20();
    uint32_t Case21();
    uint32_t Case22();
    uint32_t Case23();
    uint32_t Case25();
    uint32_t Case27();
    uint32_t Case26_80();     // 26, 80
    uint32_t Case33();
    uint32_t Case35();
    uint32_t Case36();
    uint32_t Case38();
    uint32_t Case54();
    uint32_t Case55();
    uint32_t Case56();
    uint32_t Case57();
    uint32_t Case58();
    uint32_t Case82();
    uint32_t Case83();
    uint32_t Case63();
    uint32_t Case64();
    uint32_t Case65();
    uint32_t Case69();
    uint32_t Case71();
    uint32_t Case73();
    uint32_t Case77();
    uint32_t Case04();
    uint32_t Case06();
    uint32_t Case43();
    uint32_t Case52();
    uint32_t Case59();
    uint32_t Case60();
    uint32_t Case70();
    uint32_t Case81();
    void NotifyAppearanceChange(void *iface, int32_t mode); // the end of cases 59 and 60
    uint32_t Case29();
    uint32_t Case31();
    uint32_t Case32();
    uint32_t Case39();
    uint32_t Case46();
    uint32_t Case50();
    uint32_t Case53();
    uint32_t Case61();

    PrimGscObject *mSelf;
    void *mFrame;
    const PrimParamView *mParam;
    void *mEntryTable = nullptr;     // context slot 9 at entry
    void *mPeopleTable = nullptr;    // context slot 10 at entry
    void *mObjectTable = nullptr;    // context slot 26 at entry: the object table (slot 29 finds an object by id)
    void *mObjectDefTable = nullptr; // context slot 24 at entry
};

// Shared view interfaces for GenericSimCall cases across PrimGenericSimCall{D,G,H,I,K,L}.cpp.
namespace gscview {

inline ifaces::GscFrame *Frame(void *frame)
{
    return As<ifaces::GscFrame>(frame);
}

// 0xb38ea0: the cached CAS body-part system (cTSCASBodyPartSystem*: slot 3 flag, slot 5 match+name, slot 12 tag, slot 48 name+weight+flag).
inline void *CASBodyPartSystem()
{
    return CachedServiceGetter<ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
}

// 0xb38e50: the cached bin catalog (cTSBinCatalog*: slot 44 has tag, slot 45 set tag resource).
inline void *BinCatalog()
{
    return CachedServiceGetter<ts2_rva_10faf78, 0x0c4f252f, 0x2c4f2954>();
}

// 0x259c20: the cached CAS system (cTSCASSystem*: slots 8, 19, 25, 26, 36).
inline void *CASSystem()
{
    return CachedServiceGetter<ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
}

// cTSCASSystem (0x259c20; src/cas/cTSCASSystem.h): RunOutfitJob 0x50b750, FindBinByName 0x501dd0, FilterFragments
// 0x50a590, GetCosmetics 0x50a0c0, ShowFace 0x501730. FilterFragments is declared here with the three arguments case
// 59 passes directly; its other five are the ones written against GetGenders and GetAges (see case 59).
struct CASSystemViewThrough8 : padslots::PadAfter<cIGZUnknown, 5> {
    virtual uint8_t RunOutfitJob(void *tag, uint32_t kind, uint32_t a, const uint8_t *guid, uint32_t b) = 0; // slot 8
};
struct CASSystemViewThrough19 : padslots::PadAfter<CASSystemViewThrough8, 10> {
    virtual void FindBinByName(const char *name, uint32_t typeId, void **out) = 0; // slot 19
};
struct CASSystemViewThrough26 : padslots::PadAfter<CASSystemViewThrough19, 5> {
    virtual void FilterFragments(void *table, void *rows, uint32_t group) = 0; // slot 25
    virtual void GetCosmetics(void *table, void *rows, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e,
                                    uint32_t f, uint32_t g, uint32_t h) = 0; // slot 26
};
struct CASSystemView : padslots::PadAfter<CASSystemViewThrough26, 9> {
    virtual void ShowFace(void *property, uint32_t flag) = 0; // slot 36
};

// cITSPerson slot 8: the cTSObject the person belongs to (cases 67 and 70).
struct PersonSimObjectView : padslots::PadAfter<cIGZUnknown, 5> {
    virtual void *GetSimObject() = 0; // slot 8
};

// cITSSimSystem (the object's +0x48): slot 28 stores the case 61 text in the sim system's +0xd4 string (0x41a860),
// slot 55 is the simulation's random generator (0x418c30).
struct SimSystemViewThrough28 : padslots::PadAfter<cIGZUnknown, 25> {
    virtual void SetStringD4Text(const char *text) = 0; // slot 28
};
struct SimSystemView : padslots::PadAfter<SimSystemViewThrough28, 26> {
    virtual cRZRandom *GetRandom() = 0; // slot 55
};

struct ObjectPointerRange {
    void **first;
    void **last;
};

// cEdithObjectModule::GetPersons (slot 45, 0x4283e0): the {begin, end} of the lot's cITSPerson pointers (cases 6 and
// 43).
struct ObjectModulePersonsView : padslots::PadAfter<cIGZUnknown, 42> {
    virtual ObjectPointerRange *GetPersons() = 0; // slot 45
};

// The object's routing aggregate (class 0xbc66baec, iid 0x3c66baf1; the same face src/ts asks for a Sim's route).
struct RoutingAggregateViewThrough0 {
    virtual uint8_t HasRoute() = 0; // slot 0
};
struct RoutingAggregateViewThrough6 : padslots::PadAfter<RoutingAggregateViewThrough0, 5> {
    virtual uint32_t CurrentRoute() = 0; // slot 6
};
struct RoutingAggregateViewThrough13 : padslots::PadAfter<RoutingAggregateViewThrough6, 5> {
    virtual uint8_t SetTargetIfRouting(uint16_t *block) = 0; // slot 12
    virtual float SecondsSinceStart() = 0;                  // slot 13
};
struct RoutingAggregateView : padslots::PadAfter<RoutingAggregateViewThrough13, 8> {
    virtual uint32_t GetKeptRoute() = 0; // slot 22
};

// cITSFamilyManager (src/ts/cTSFamilyManager.h): 0x4b5c00, 0x4b6920, 0x4b4a40, 0x4b6b10 and 0x4b55e0 (cases 4, 6 and
// 50).
struct FamilyManagerViewThrough14 : padslots::PadAfter<cIGZUnknown, 10> {
    virtual void CreateFamily(void **out, int32_t id) = 0; // slot 13
    virtual void RemoveFamily(void *entry) = 0;             // slot 14
};
struct FamilyManagerView : padslots::PadAfter<FamilyManagerViewThrough14, 2> {
    virtual int32_t AddNeighborToFamily(void *person, void *record, void *entry) = 0; // slot 17
    virtual int32_t RemoveNeighborFromFamily(void *person, void *entry) = 0;               // slot 18
    virtual void GetFamilyIds(std::vector<int16_t> *ids) = 0;                  // slot 19
};

// cITSFamily (src/ts/cTSFamily.h) as cases 4, 32, 50, 61, 70 and 81 use it. Group 1 is the family's clothing.
struct FamilyViewThrough12 : padslots::PadAfter<cIGZUnknown, 7> {
    virtual void InsertKeyIntoGroup1(const Key16 *key) = 0;    // slot 10
    virtual void InsertObjectIntoGroup1(void *resource) = 0;      // slot 11
    virtual uint8_t HasObjectInGroup1(const Key16 *key) = 0; // slot 12
};
struct FamilyViewThrough15 : padslots::PadAfter<FamilyViewThrough12, 2> {
    virtual uint32_t CountOutfitCombinations(int32_t bandMask, int32_t polarityMask, uint32_t categoryBit, uint32_t zero) = 0; // slot 15
};
struct FamilyViewThrough24 : padslots::PadAfter<FamilyViewThrough15, 8> {
    virtual int32_t CountMembers(uint32_t arg) = 0; // slot 24
};
struct FamilyViewThrough29 : padslots::PadAfter<FamilyViewThrough24, 4> {
    virtual uint8_t HasMemberId(void *tag) = 0; // slot 29
};
struct FamilyViewThrough43 : padslots::PadAfter<FamilyViewThrough29, 11> {
    virtual int32_t GetFamilyId() = 0;           // slot 41
    virtual uint32_t GetHomeLot() = 0;          // slot 42
    virtual void SetHomeLot(uint32_t zero) = 0; // slot 43
};
struct FamilyView : padslots::PadAfter<FamilyViewThrough43, 9> {
    virtual uint32_t GetFunds() = 0; // slot 53
};

// cITSSimOutfitData (iid 0xac598ea8, src/cas/cTSSimOutfitData.h) in cases 32, 61, 70 and 76. SetPartKey is declared
// with the one argument case 70 passes directly; see there.
struct SimOutfitDataViewThrough3 : padslots::PadAfter<cIGZUnknown, 0> {
    virtual const cGZPersistResourceKey *GetResourceKey(uint8_t *scratch) = 0; // slot 3
};
struct SimOutfitDataViewThrough23 : padslots::PadAfter<SimOutfitDataViewThrough3, 18> {
    virtual uint32_t GetAges() = 0; // slot 22 (0-arg mask getter)
    virtual uint32_t GetGenders() = 0; // slot 23 (0-arg mask getter)
};
struct SimOutfitDataViewThrough42 : padslots::PadAfter<SimOutfitDataViewThrough23, 18> {
    virtual const uint32_t *FindPartKeys(uint32_t range, uint32_t categoryBit) = 0; // slot 42
};
struct SimOutfitDataViewThrough73 : padslots::PadAfter<SimOutfitDataViewThrough42, 30> {
    virtual void SetPartKey(uint32_t value) = 0; // slot 73
};
struct SimOutfitDataView : padslots::PadAfter<SimOutfitDataViewThrough73, 27> {
    virtual uint8_t ArePartsAvailable(const uint32_t *span) = 0; // slot 101
};

// cITSSimOutfitData again, as cases 59 and 60 call it. GetAges and GetGenders really take no arguments: the ones
// declared here are the trailing arguments of the enclosing FilterFragments call (case 59), which the original pushes
// first.
struct SimOutfitDataFilterViewThrough24 : padslots::PadAfter<cIGZUnknown, 19> {
    virtual uint32_t GetAges(uint32_t mask) = 0;                                   // slot 22
    virtual uint32_t GetGenders(uint32_t a, uint32_t b, uint32_t c, uint32_t d) = 0; // slot 23 (4-arg mask query)
    virtual int32_t GetSpecies() = 0;                                                 // slot 24
};
struct SimOutfitDataFilterViewThrough28 : padslots::PadAfter<SimOutfitDataFilterViewThrough24, 3> {
    virtual const uint8_t *GetSkinTone() = 0; // slot 28
};
struct SimOutfitDataFilterViewThrough55 : padslots::PadAfter<SimOutfitDataFilterViewThrough28, 26> {
    virtual void SetSkinTone(const uint8_t *guid) = 0; // slot 55
};
struct SimOutfitDataFilterView : padslots::PadAfter<SimOutfitDataFilterViewThrough55, 40> {
    virtual uint32_t SelectSkinToneParts() = 0; // slot 96
};

// cITSObjectSelector (cTSObject's definition record): slot 28 is the definition GUID, slot 67 the package file it
// comes from.
struct ObjectSelectorViewThrough28 : padslots::PadAfter<cIGZUnknown, 25> {
    virtual void *GetGUID() = 0; // slot 28
};
struct ObjectSelectorView : padslots::PadAfter<ObjectSelectorViewThrough28, 38> {
    virtual void *GetSourceFileRef() = 0; // slot 67
};

// cITSObjectFileRef slot 11: the resource group of the object's package file (cases 59 and 61).
struct FileRefGroupView : padslots::PadAfter<cIGZUnknown, 8> {
    virtual uint32_t GetGroup() = 0; // slot 11
};

// cITSGameStateController: slots 9 and 10 both return the current lot info (+0x18), slot 11 its resource group
// (0xc37538).
struct GameStateControllerView : padslots::PadAfter<cIGZUnknown, 6> {
    virtual uint32_t HasCurrentLotInfo() = 0;  // slot 9
    virtual void *GetCurrentLotInfo() = 0;    // slot 10
    virtual uint32_t GetCurrentLotGroupId() = 0; // slot 11
};

} // namespace gscview
