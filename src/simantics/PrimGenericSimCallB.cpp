#include "game/original.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscEntryTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/GscPeopleTable.h"
#include "ifaces/TokenFamilyEntry.h"
#include "ifaces/TokenPerson.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimXCommon.h"

using primX::HeldRef;

// GenericSimCall (opcode 0x01) cases, group B: cases about a neighbor (PeopleTable) or a family (EntryTable), and the
// attribute-check cases. Every case ends with the value the original leaves in eax (1 unless it says otherwise).

namespace {
constexpr uint32_t kDefaultResult = 1;

inline Key16 MakeKey(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return Key16{{a, b, c, d}};
}

// cITSSimulator (the object's +0x2c8) slot 15 (0x480b30); global 0x28 is the current neighbourhood's number.
struct SimulatorGlobalView : padslots::PadAfter<cIGZUnknown, 12> {
    virtual int16_t GetGlobal(uint32_t selector) = 0; // slot 15
};

// cITSFamily: slots 10 and 12 add and look up a key in the family's clothing (0x49bab0, 0x49d870; cases 82 and 83),
// slot 46 is the lot the family is on holiday at (AttributeTail).
struct FamilyClothingViewThrough10 : padslots::PadAfter<cIGZUnknown, 7> {
    virtual void InsertKeyIntoGroup1(const Key16 *key) = 0;     // slot 10
};
struct FamilyClothingView : padslots::PadAfter<FamilyClothingViewThrough10, 1> {
    virtual uint32_t HasObjectInGroup1(const Key16 *key) = 0; // slot 12
};
struct FamilyVacationLotView : padslots::PadAfter<cIGZUnknown, 43> {
    virtual int32_t GetVacationLot() = 0; // slot 46
};

// cITSNeighborhoodManager slot 9 (0x4a5140) and cITSNeighborhoodInfo slot 31 (0x4a6b70: the neighbourhood's kind is
// 5, 6 or 7).
struct NeighborhoodManagerView : padslots::PadAfter<cIGZUnknown, 6> {
    virtual void *GetById(int32_t attr) = 0; // slot 9
};
struct NeighborhoodInfoView : padslots::PadAfter<cIGZUnknown, 28> {
    virtual uint8_t IsKind567() = 0; // slot 31
};

// cITSGameStateController slot 9 (the current cITSLotInfo) and slot 24 (0xc3c264); cITSLotInfo slot 18 is the lot's
// number.
struct GameStateLotInfoView : padslots::PadAfter<cIGZUnknown, 6> {
    virtual void *GetCurrentLotInfo() = 0; // slot 9
};
struct GameStatePendingSaveView : padslots::PadAfter<cIGZUnknown, 21> {
    virtual uint8_t HasPendingSaveTransition() = 0; // slot 24
};
struct LotInfoView : padslots::PadAfter<cIGZUnknown, 15> {
    virtual int32_t GetLotNumber() = 0; // slot 18
};

// cITSFamilyRelationshipArray (src/ts/cTSFamilyRelationshipArray.h, at cITSGlobals +0x84 / slot 29):
// slot 8 Unrelate(sim, other), slot 9 Relate(sim, other, role) (role 4 in case 21, role 2 in case 22).
struct FamilyRelationshipArrayView : padslots::PadAfter<cIGZUnknown, 5> {
    virtual void Unrelate(uint32_t sim, uint32_t other) = 0;                // slot 8
    virtual void Relate(uint32_t sim, uint32_t other, uint32_t role) = 0;   // slot 9
};

// cEdithObjectModule slot 40 (0x42b700): the selected person, or none (case 25).
struct ObjectModuleSelectionView : padslots::PadAfter<cIGZUnknown, 37> {
    virtual void SetSelectedPerson(void *personIface) = 0; // slot 40
};

// Case 27 walks cITSNeighborhoodGroupData / cITSLotInfoProvider at cITSGlobals +0x34 (slot 7), whose items answer
// as cITSLotInfo: slot 4 the base lot info, whose slot 8 is the lot type.
struct LotListView : padslots::PadAfter<cIGZUnknown, 16> {
    virtual void *First() = 0; // slot 19
    virtual void *Next() = 0; // slot 20
};
struct LotInfoBaseView : padslots::PadAfter<cIGZUnknown, 1> {
    virtual void *GetBaseLotInfo() = 0; // slot 4
};
struct BaseLotInfoTypeView : padslots::PadAfter<cIGZUnknown, 5> {
    virtual int32_t GetLotType() = 0; // slot 8
};

// cITSWantSimulator (src/ts/cTSWantSimulator.h): slots 17 and 50 read (0x48d940) and set (0x496010) how many want and
// fear slots a Sim has, slots 19 and 51 the number at +0x48 of its record (0x48da10, 0x4962c0).
struct WantCountsViewThrough17 : padslots::PadAfter<cIGZUnknown, 14> {
    virtual void Counts(uint32_t id, int32_t *x, int32_t *y) = 0; // slot 17
};
struct WantCountsView : padslots::PadAfter<WantCountsViewThrough17, 1> {
    virtual void Value48(uint32_t id, int32_t *z) = 0;             // slot 19
};
struct WantCountSettersView : padslots::PadAfter<cIGZUnknown, 47> {
    virtual void SetSlotCounts(uint32_t id, uint32_t x, uint32_t y) = 0; // slot 50
    virtual void SetValue48(uint32_t id, uint32_t z) = 0;             // slot 51
};
} // namespace

// Cases 19 and 20 share a tail after the id of the entry is known (Entry(id) finds it in the prologue's list).
// Returns once argument 2 has been set.
void GenericSimCall::AttributeTail(void *holder, int32_t id, bool refetchAttribute)
{
    if (id < 1 || id > 0x7cff) Throw(0x9a);
    void *const entry = EntryTable()->FindEntry(id);
    if (!entry) Throw(0x9a);
    const int32_t key = static_cast<int32_t>(As<ifaces::TokenFamilyEntry>(entry)->GetLotHandle());
    const int32_t ref = As<FamilyVacationLotView>(entry)->GetVacationLot();
    const int32_t attr = As<SimulatorGlobalView>(Simulator())->GetGlobal(0x28u);
    auto *const svc = As<ifaces::cITSGlobals>(TSGlobals());
    void *const list = svc->GetNeighborhoodManager();
    void *const info = As<NeighborhoodManagerView>(list)->GetById(attr);
    if (ref != 0) {
        void *const sub = As<GameStateLotInfoView>(holder)->GetCurrentLotInfo();
        if (As<LotInfoView>(sub)->GetLotNumber() != ref &&
            As<NeighborhoodInfoView>(info)->IsKind567() != 0) {
            if (CheckAttribute(ref, attr)) SetArg(2, 1);
            return;
        }
    }
    // Case 19 asks the +0x2c8 object again for the word it passes; case 20 reuses the first answer.
    const int32_t second = refetchAttribute
                               ? static_cast<int32_t>(As<SimulatorGlobalView>(Simulator())->GetGlobal(0x28u))
                               : attr;
    if (CheckAttribute(key, second)) SetArg(2, 1);
}

// Case 19: argument 2 = -1; when a save transition is pending: the attribute tail for the family (property 0x3d) of the
// neighbor in argument 0 (none throws 0x37).
uint32_t GenericSimCall::Case19()
{
    SetArg(2, 0xffffffffu);
    void *const holder = ContextView()->GetHolder();
    if (As<GameStatePendingSaveView>(holder)->HasPendingSaveTransition() == 0) return kDefaultResult;
    void *const person = PeopleTable()->FindPerson(static_cast<int32_t>(Arg(0)), 1u);
    if (!person) Throw(0x37);
    const int32_t id = As<ifaces::TokenPerson>(person)->GetProperty(0x3du);
    AttributeTail(holder, id, true);
    return kDefaultResult;
}

// Cases 21, 22, 23: both arguments must name neighbors (else throws 0x37; case 21 reads both arguments first, 22 and 23 check
// each right after reading it); then the service at cITSGlobals +0x84, when there is one, gets the two ids as unsigned
// words: slot 9 with 4 (case 21), slot 9 with 2 (22), slot 8 (23).
uint32_t GenericSimCall::Case21()
{
    const int32_t a = Arg(0);
    const int32_t b = Arg(1);
    if (!PeopleTable()->FindPerson(a, 1u)) Throw(0x37);
    if (!PeopleTable()->FindPerson(b, 1u)) Throw(0x37);
    void *const target = ContextSlot(29);
    if (target) As<FamilyRelationshipArrayView>(target)->Relate(uint32_t(uint16_t(a)), uint32_t(uint16_t(b)), 4u);
    return kDefaultResult;
}

uint32_t GenericSimCall::Case22()
{
    const int32_t a = Arg(0);
    if (!PeopleTable()->FindPerson(a, 1u)) Throw(0x37);
    const int32_t b = Arg(1);
    if (!PeopleTable()->FindPerson(b, 1u)) Throw(0x37);
    void *const target = ContextSlot(29);
    if (target) As<FamilyRelationshipArrayView>(target)->Relate(uint32_t(uint16_t(a)), uint32_t(uint16_t(b)), 2u);
    return kDefaultResult;
}

uint32_t GenericSimCall::Case23()
{
    const int32_t a = Arg(0);
    if (!PeopleTable()->FindPerson(a, 1u)) Throw(0x37);
    const int32_t b = Arg(1);
    if (!PeopleTable()->FindPerson(b, 1u)) Throw(0x37);
    void *const target = ContextSlot(29);
    if (target) As<FamilyRelationshipArrayView>(target)->Unrelate(uint32_t(uint16_t(a)), uint32_t(uint16_t(b)));
    return kDefaultResult;
}

// Case 25: selects the person in argument 0, or nobody when it is 0. Throws 0xa when there is no such object, 0x1c when it
// is no person.
uint32_t GenericSimCall::Case25()
{
    if (Arg(0) == 0) {
        As<ObjectModuleSelectionView>(ObjectTable())->SetSelectedPerson(nullptr);
        return kDefaultResult;
    }
    void *const obj = ObjectTable()->FindObject(static_cast<int32_t>(Arg(0)));
    if (!obj) Throw(0xa);
    HeldRef iface;
    if (As<ifaces::cTSObject>(obj)->QueryInterface(0x5a69d3d5u, &iface.mObject)) {
        As<ObjectModuleSelectionView>(ObjectTable())->SetSelectedPerson(iface.mObject);
    } else {
        Throw(0x1c);
    }
    return kDefaultResult;
}

// Case 27: argument 0 = how many lots of the list are of type 1.
uint32_t GenericSimCall::Case27()
{
    uint16_t count = 0;
    void *const list = ContextView()->GetItemList();
    if (list) {
        auto *const listView = As<LotListView>(list);
        void *item = listView->First();
        while (item) {
            void *const inner = As<LotInfoBaseView>(item)->GetBaseLotInfo();
            if (As<BaseLotInfoTypeView>(inner)->GetLotType() == 1) ++count;
            item = listView->Next();
        }
    }
    SetArg(0, count);
    return kDefaultResult;
}

// Cases 54..58: the neighbor in argument 0 must exist (else throws 0x37); then the want store, when there is one, is read
// and/or written for that id (an unsigned word). It keeps two slot counts (4 and 3 unless set) and a value (+0x48, 1 unless
// set).
//   54: one more of the first count    55: one more of the second count    56: the value plus 1
//   57: all three back to 4, 3 and 1    58: arguments 1..3 = the three, 0 without a store
void GenericSimCall::RequirePerson(int32_t id)
{
    if (!PeopleTable()->FindPerson(id, 1u)) Throw(0x37);
}

uint32_t GenericSimCall::Case54()
{
    const int32_t id = Arg(0);
    RequirePerson(id);
    void *const target = ContextView()->GetStore();
    if (target) {
        int32_t x = 4, y = 3;
        As<WantCountsView>(target)->Counts(uint32_t(uint16_t(id)), &x, &y);
        As<WantCountSettersView>(target)->SetSlotCounts(uint32_t(uint16_t(id)), static_cast<uint32_t>(x + 1),
                                                                   static_cast<uint32_t>(y));
    }
    return kDefaultResult;
}

uint32_t GenericSimCall::Case55()
{
    const int32_t id = Arg(0);
    RequirePerson(id);
    void *const target = ContextView()->GetStore();
    if (target) {
        int32_t x = 4, y = 3;
        As<WantCountsView>(target)->Counts(uint32_t(uint16_t(id)), &x, &y);
        As<WantCountSettersView>(target)->SetSlotCounts(uint32_t(uint16_t(id)), static_cast<uint32_t>(x),
                                                                   static_cast<uint32_t>(y + 1));
    }
    return kDefaultResult;
}

uint32_t GenericSimCall::Case56()
{
    const int32_t id = Arg(0);
    RequirePerson(id);
    void *const target = ContextView()->GetStore();
    if (target) {
        int32_t x = 1;
        As<WantCountsView>(target)->Value48(uint32_t(uint16_t(id)), &x);
        As<WantCountSettersView>(target)->SetValue48(uint32_t(uint16_t(id)), static_cast<uint32_t>(x + 1));
    }
    return kDefaultResult;
}

uint32_t GenericSimCall::Case57()
{
    const int32_t id = Arg(0);
    RequirePerson(id);
    void *const target = ContextView()->GetStore();
    if (target) {
        As<WantCountSettersView>(target)->SetSlotCounts(uint32_t(uint16_t(id)), 4u, 3u);
        As<WantCountSettersView>(target)->SetValue48(uint32_t(uint16_t(id)), 1u);
    }
    return kDefaultResult;
}

uint32_t GenericSimCall::Case58()
{
    const int32_t id = Arg(0);
    RequirePerson(id);
    void *const target = ContextView()->GetStore();
    if (target) {
        int32_t x = 4, y = 3, z = 1;
        auto *const store = As<WantCountsView>(target);
        store->Counts(uint32_t(uint16_t(id)), &x, &y);
        store->Value48(uint32_t(uint16_t(id)), &z);
        SetArg(1, uint16_t(x));
        SetArg(2, uint16_t(y));
        SetArg(3, uint16_t(z));
    } else {
        SetArg(1, 0);
        SetArg(2, 0);
        SetArg(3, 0);
    }
    return kDefaultResult;
}

// Cases 82 and 83: build a four-dword key from arguments 7,6 / 5,4 / 3,2 (each pair: low word | high word << 16, last
// dword 0); the person-list object for argument 1 (none throws 0x37) names, through its slot 16 with 0x3d, an entry of the
// prologue's list (a value in 1..0x7cff, unsigned compare; no entry throws 0x9a). Case 82 calls slot 10 of the entry
// with the key, case 83 slot 12 (its answer is dropped).
void *GenericSimCall::KeyedEntry(Key16 &key)
{
    // The original reads the words in this order (the last pair first, each pair low word first); the order of C++ call arguments
    // is unspecified, so each read is its own statement.
    const int16_t a3 = Arg(3);
    const int16_t a2 = Arg(2);
    const uint32_t third = PackWords(a3, a2);
    const int16_t a5 = Arg(5);
    const int16_t a4 = Arg(4);
    const uint32_t second = PackWords(a5, a4);
    const int16_t a7 = Arg(7);
    const int16_t a6 = Arg(6);
    const uint32_t first = PackWords(a7, a6);
    key = MakeKey(first, second, third, 0);
    void *const person = PeopleTable()->FindPerson(static_cast<int32_t>(Arg(1)), 1u);
    if (!person) Throw(0x37);
    void *entry = nullptr;
    const int32_t id = As<ifaces::TokenPerson>(person)->GetProperty(0x3du);
    if (static_cast<uint32_t>(id) >= 1 && static_cast<uint32_t>(id) <= 0x7cff) entry = EntryTable()->FindEntry(id);
    if (!entry) Throw(0x9a);
    return entry;
}

uint32_t GenericSimCall::Case82()
{
    Key16 key;
    void *const entry = KeyedEntry(key);
    As<FamilyClothingView>(entry)->InsertKeyIntoGroup1(&key);
    return kDefaultResult;
}

uint32_t GenericSimCall::Case83()
{
    Key16 key;
    void *const entry = KeyedEntry(key);
    // The branch result is the entry's answer (1 when its low byte is nonzero, else 0).
    return (As<FamilyClothingView>(entry)->HasObjectInGroup1(&key) & 0xff) != 0 ? 1u : 0u;
}
