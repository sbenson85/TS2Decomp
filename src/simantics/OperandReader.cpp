#include "simantics/OperandReader.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscGate.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/GscPeopleTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSTreeStackElem.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStack.h"
#include "ifaces/cTSTreeStackElem.h"
#include "simantics/PrimSCommon.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"

#include <cstddef>
#include <cstring>
#include <emmintrin.h>

using primS::Held;
using primS::Raise;

namespace {

[[noreturn]] void RaiseNoFrame()
{
    throw cTSTreeStack::kStackErrorNoFrame;
}

// ---------------------------------------------------------------------------------------------------------
// Typed layout views for the SimAntics subobject (cTSObject + 4), stack element, and object table
// ---------------------------------------------------------------------------------------------------------

struct SimVectorRange {
    int16_t *mBegin;
    int16_t *mEnd;
    int16_t *mCap;
};
static_assert(sizeof(SimVectorRange) == 12, "SimVectorRange layout");

struct SimStackElemLayout {
    uint8_t mPrefix[0x0a];
    int16_t mStackObjectId; // +0x0a
};
static_assert(offsetof(SimStackElemLayout, mStackObjectId) == 0x0a, "SimStackElemLayout layout");

struct SimObjectTableLayout {
    uint8_t mPrefix[0x1a24];
    struct SimObjectLayout *const *mObjectsBegin; // +0x1a24
    struct SimObjectLayout *const *mObjectsEnd;   // +0x1a28
};
static_assert(offsetof(SimObjectTableLayout, mObjectsBegin) == 0x1a24, "SimObjectTableLayout layout");
static_assert(offsetof(SimObjectTableLayout, mObjectsEnd) == 0x1a28, "SimObjectTableLayout layout");

struct SimListNode {
    SimListNode *mNext; // +0x00
    uint8_t mReserved[4];
    void *mEntry;       // +0x08
};
static_assert(offsetof(SimListNode, mNext) == 0x00, "SimListNode layout");
static_assert(offsetof(SimListNode, mEntry) == 0x08, "SimListNode layout");

struct SimListLayout {
    SimListNode *mSentinel; // +0x00
};
static_assert(offsetof(SimListLayout, mSentinel) == 0x00, "SimListLayout layout");

// The tile (nTSWorld::TileQuadrant) PartitionManagerView::FirstTile fills in for a room; only its level is read here.
struct FirstTileResult {
    uint8_t mPrefix[8];
    int16_t mLevel;
    uint8_t mTail[22];
};
static_assert(offsetof(FirstTileResult, mLevel) == 8, "FirstTileResult layout");
static_assert(sizeof(FirstTileResult) == 32, "FirstTileResult size");

struct SimOperandSourceLayout {
    void *mSecondarySlotTable;           // +0x00 (cTSTreeSim)
    uint8_t mReservedA[0x14];            // +0x04..+0x17
    void *mStackCounterHeader;           // +0x18 embedded cTSTreeStack subobject header word
    void *const *mFramesBegin;           // +0x1c
    void *const *mFramesEnd;             // +0x20
    uint8_t mReservedB[0x18];            // +0x24..+0x3b
    ifaces::GscContext *mContext;        // +0x3c
    uint8_t mReservedC[0x44];            // +0x40..+0x83
    int16_t *mOwner0Table;               // +0x84
    int16_t mOwner0Length;               // +0x88
    int16_t *mOwner2Table;               // +0x8c
    int16_t mOwner2Length;               // +0x90
    int16_t mTemps[8];                   // +0x92..+0xa1
    int16_t mAttributes[0x72];           // +0xa2..+0x185
    uint8_t mReservedD[0x0e];            // +0x186..+0x193
    const SimVectorRange *mRangeVecBegin; // +0x194
    const SimVectorRange *mRangeVecEnd;   // +0x198
    uint8_t mReservedE[4];               // +0x19c..+0x19f
    const int16_t *mValueVecBegin;       // +0x1a0
    const int16_t *mValueVecEnd;         // +0x1a4
    uint8_t mReservedF[4];               // +0x1a8..+0x1ab
    int16_t mOwner39Values[10];          // +0x1ac..+0x1bf
    SimObjectTableLayout *mObjectTable;  // +0x1c0
    uint8_t mReservedG[4];               // +0x1c4..+0x1c7
    int16_t mOwner3NotifyId;             // +0x1c8
};
static_assert(offsetof(SimOperandSourceLayout, mStackCounterHeader) == 0x18, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mFramesBegin) == 0x1c, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mFramesEnd) == 0x20, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mContext) == 0x3c, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mOwner0Table) == 0x84, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mOwner0Length) == 0x88, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mOwner2Table) == 0x8c, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mOwner2Length) == 0x90, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mTemps) == 0x92, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mAttributes) == 0xa2, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mRangeVecBegin) == 0x194, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mRangeVecEnd) == 0x198, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mValueVecBegin) == 0x1a0, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mValueVecEnd) == 0x1a4, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mOwner39Values) == 0x1ac, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mObjectTable) == 0x1c0, "SimOperandSourceLayout layout");
static_assert(offsetof(SimOperandSourceLayout, mOwner3NotifyId) == 0x1c8, "SimOperandSourceLayout layout");

struct SimObjectLayout {
    void *mPrimarySlotTable;             // +0x00 (cTSObject)
    SimOperandSourceLayout mTreeSim;     // +0x04
};
static_assert(offsetof(SimObjectLayout, mTreeSim) == 0x04, "SimObjectLayout layout");

inline SimObjectLayout *ObjectFromSource(SimOperandSourceLayout *s)
{
    return reinterpret_cast<SimObjectLayout *>(reinterpret_cast<uint8_t *>(s) - offsetof(SimObjectLayout, mTreeSim));
}

// ---------------------------------------------------------------------------------------------------------
// Views of interfaces whose slots db/methods/ does not describe (or describes with other argument types)
// ---------------------------------------------------------------------------------------------------------

// cITSObjectDefinition: TryGetField, GetWordField and GetFieldAddress (owners 21 and 51, and BindObjectData
// 0x53f7d0).
struct ObjectDefinitionViewThrough5 : padslots::PadAfter<cIGZUnknown, 1> {
    virtual uint8_t TryGetField(int32_t id, uint32_t *out) = 0; // slot 4
    virtual uint16_t GetWordField(int32_t id) = 0;               // slot 5
};
struct ObjectDefinitionView : padslots::PadAfter<ObjectDefinitionViewThrough5, 1> {
    virtual int16_t *GetFieldAddress(int32_t id) = 0;               // slot 7
};

// cITSPerson: the person data table (0x51aa50, 0xe7 words), a motive's value (0x519d30) and the address of that
// motive (0x519d60), which the caller gets as the float destination.
struct PersonMotivesViewThrough13 : padslots::PadAfter<cIGZUnknown, 9> {
    virtual int16_t *GetPersonDataTable() = 0;          // slot 12
    virtual float GetMotive(int32_t id) = 0;   // slot 13
};
struct PersonMotivesView : padslots::PadAfter<PersonMotivesViewThrough13, 1> {
    virtual uint32_t GetMotivePtr(int32_t id) = 0; // slot 15
};

// cEdithObjectModule slot 72 (0x4253b0): before attribute 0x19 is read, an object whose state value was put aside
// gets it back.
struct ObjectModuleStateView : padslots::PadAfter<cIGZUnknown, 69> {
    virtual void RestoreObjectStateValue(int32_t id) = 0; // slot 72
};

// cITSSimulator slot 17 (0x480b40): the address of one of the 60 simulator globals.
struct SimulatorGlobalsView : padslots::PadAfter<cIGZUnknown, 14> {
    virtual int16_t *GetGlobalPtr(uint32_t id) = 0; // slot 17
};

// The containment slots of an object (cTSObject slot 68, 0x530740, gives cITSObjectSlot number `id`), whose slot 4
// (0x4db550) is the id of the object in it.
struct ObjectSlotView : padslots::PadAfter<cIGZUnknown, 1> {
    virtual uint16_t GetOccupantId() = 0; // slot 4
};
struct ObjectSlotsView : padslots::PadAfter<cIGZUnknown, 65> {
    virtual void *GetSlot(int32_t id) = 0; // slot 68
};

// cTSObject slot 185 (0x5400e0): the light the object's model gets.
struct ObjectLuminanceView : padslots::PadAfter<cIGZUnknown, 182> {
    virtual float GetModelSampleLuminance(uint32_t v) = 0; // slot 185
};

// nTSWorld::cWorldDB: slot 39 is its partition manager, whose slot 77 (0x815860) gives the first tile of a room; slot
// 58 (0xd0da60) is the foundation a deck tile belongs to.
struct WorldDBView : padslots::PadAfter<cIGZUnknown, 36> {
    virtual void *GetPartitions() = 0; // slot 39
};
struct WorldDBDeckView : padslots::PadAfter<cIGZUnknown, 55> {
    virtual uint32_t GetDeckFoundation(void *buf) = 0; // slot 58
};
struct PartitionManagerView : padslots::PadAfter<cIGZUnknown, 74> {
    virtual void FirstTile(void *buf, uint32_t v, int32_t two) = 0; // slot 77
};

// cEdithObjectModule slot 31: the lot's objects; cTSObject slots 13, 25 (0x530440) and 131 (0x542c10). Owner 23 case
// 5 counts the owned objects of one category.
struct ObjectModuleListView : padslots::PadAfter<cIGZUnknown, 28> {
    virtual SimListLayout *GetObjectList() = 0; // slot 31
};
struct ObjectAttributeView : padslots::PadAfter<cIGZUnknown, 10> {
    virtual uint16_t GetAttribute(uint32_t arg) = 0; // slot 13
};
struct ObjectFlagsView : padslots::PadAfter<cIGZUnknown, 22> {
    virtual uint8_t TestFlags(uint32_t mask) = 0; // slot 25
};
struct ObjectOwnerView : padslots::PadAfter<cIGZUnknown, 128> {
    virtual uint16_t GetOwnerId() = 0; // slot 131
};

// cITSNeighborManager slot 14 (0x4bcd30): one of eleven kinds of question about a neighbour (owner 24).
struct NeighborManagerQueryView : padslots::PadAfter<cIGZUnknown, 11> {
    virtual uint16_t QueryNeighbor(uint32_t objectId, uint32_t id, int16_t **out) = 0; // slot 14
};

// cITSBehavior (cTSBehavior.h): slot 29 (0x46a2a0) gives a table of constants, slot 37 the primitive set, whose slots
// 11 and 13 turn a constant's id into its table and index (owners 26 and 47).
struct BehaviorConstantsView : padslots::PadAfter<cIGZUnknown, 26> {
    virtual void GetConstants(uint32_t slotValue, uint32_t iid, void **out) = 0; // slot 29
};
struct BehaviorPrimitivesView : padslots::PadAfter<cIGZUnknown, 34> {
    virtual void *GetPrimitives() = 0; // slot 37
};
struct PrimitiveSetViewThrough11 : padslots::PadAfter<cIGZUnknown, 8> {
    virtual uint8_t ResolveConstant(uint32_t id, uint32_t *slotValue, int32_t *slotIndex) = 0;  // slot 11
};
struct PrimitiveSetView : padslots::PadAfter<PrimitiveSetViewThrough11, 1> {
    virtual uint8_t ResolveConstantOwner(uint32_t id, uint32_t *slotValue, uint32_t *slotOwner) = 0; // slot 13
};

// cITSBehaviorConstants (iid 0x5b267c89): the number of constants and one of them (0x46c2e0).
struct BehaviorConstantTableViewThrough9 : padslots::PadAfter<cIGZUnknown, 6> {
    virtual int32_t GetCount() = 0;               // slot 9
};
struct BehaviorConstantTableView : padslots::PadAfter<BehaviorConstantTableViewThrough9, 1> {
    virtual uint16_t GetConstant(int32_t index) = 0; // slot 11
};

// cITSNeighbor: slot 10 is the Sim's object definition record (cITSObjectSelector), slot 18 (0x4b80c0) its 231 person
// data words (owners 32 and 38).
struct NeighborViewThrough10 : padslots::PadAfter<cIGZUnknown, 7> {
    virtual void *GetPersonData() = 0;               // slot 10
};
struct NeighborView : padslots::PadAfter<NeighborViewThrough10, 7> {
    virtual int16_t *GetAttributeBlock(uint32_t arg7) = 0; // slot 18
};

// cITSNeighborhood slot 24 (0x475450): one of the neighbourhood's own words.
struct NeighborhoodCodeWordView : padslots::PadAfter<cIGZUnknown, 21> {
    virtual uint16_t GetCodeWord(int32_t id) = 0; // slot 24
};

// cTSObject slot 91 (0x52f9c0): the object's function table; its slot 8 (0x437d80) is the action tree of an entry, 0
// when there is none (owner 35).
struct ObjectFunctionTableView : padslots::PadAfter<cIGZUnknown, 88> {
    virtual void *GetFunctionTable() = 0; // slot 91
};
struct FunctionTableView : padslots::PadAfter<cIGZUnknown, 5> {
    virtual uint16_t GetTreeId(int32_t id) = 0; // slot 8
};

// cITSObjectSelector slots 46 and 47: the attributes shared by all objects of the definition (owners 36 and 37).
struct SelectorTypeAttributesView : padslots::PadAfter<cIGZUnknown, 43> {
    virtual int32_t GetTypeAttributeCount() = 0;  // slot 46
    virtual int16_t *GetTypeAttributeValues() = 0; // slot 47
};

// cTSObject's object arrays (owners 42, 44 and 46).
struct ObjectArraysViewThrough267 : padslots::PadAfter<cIGZUnknown, 263> {
    virtual uint16_t GetObjectArrayCount() = 0;                             // slot 266
    virtual int16_t *GetObjectArrayElementPtr(uint32_t id, uint32_t idx) = 0;    // slot 267
};
struct ObjectArraysViewThrough269 : padslots::PadAfter<ObjectArraysViewThrough267, 1> {
    virtual int16_t *GetObjectArrayCursorPtr(uint32_t id) = 0;                  // slot 269
};
struct ObjectArraysViewThrough271 : padslots::PadAfter<ObjectArraysViewThrough269, 1> {
    virtual int16_t *GetObjectArrayCursorElementPtr(uint32_t id) = 0;                  // slot 271
};
struct ObjectArraysView : padslots::PadAfter<ObjectArraysViewThrough271, 1> {
    virtual uint16_t GetObjectArraySize(uint32_t id) = 0;                  // slot 273
    virtual uint16_t GetObjectArrayCursor(uint32_t id) = 0;                  // slot 274
};

// cTSObject slot 23 (folded 0x4d9eb0): the number of the object's own (owner 2) words.
struct ObjectOwner2View : padslots::PadAfter<cIGZUnknown, 20> {
    virtual uint16_t GetOwner2Count() = 0; // slot 23
};

// ---------------------------------------------------------------------------------------------------------
// The stack
// ---------------------------------------------------------------------------------------------------------

// The element of the top stack frame: the embedded stack counter at +0x18 (slot 10 gives the depth), the frame
// vector at +0x1c/+0x20 (slot 41 of the frame gives the element). A missing frame throws the game's enum.
SimStackElemLayout *StackElement(SimOperandSourceLayout *s)
{
    const int32_t index = As<ifaces::cTSTreeStack>(&s->mStackCounterHeader)->Count() - 1;
    if (index < 0) RaiseNoFrame();
    const uint32_t count = static_cast<uint32_t>(s->mFramesEnd - s->mFramesBegin);
    if (static_cast<uint32_t>(index) >= count) RaiseNoFrame();
    return reinterpret_cast<SimStackElemLayout *>(As<ifaces::cTSTreeStackElem>(s->mFramesBegin[index])->Self());
}

// The stack object of the element (its 16-bit id at +0xa, 1-based into the table at +0x1c0), or null when the id is
// out of range or the entry empty.
SimObjectLayout *StackObjectOrNull(SimOperandSourceLayout *s, const SimStackElemLayout *element)
{
    const int32_t id = element->mStackObjectId;
    if (id <= 0) return nullptr;
    SimObjectTableLayout *table = s->mObjectTable;
    const uint32_t count = static_cast<uint32_t>(table->mObjectsEnd - table->mObjectsBegin);
    if (static_cast<uint32_t>(id) > count) return nullptr;
    return table->mObjectsBegin[id - 1];
}

// "P": the object the stack object's slot 280 gives. Any step failing throws `err`.
SimObjectLayout *StackPerson(SimOperandSourceLayout *s, int16_t err)
{
    SimStackElemLayout *element = StackElement(s);
    SimObjectLayout *object = StackObjectOrNull(s, element);
    if (!object) Raise(err);
    SimObjectLayout *p = reinterpret_cast<SimObjectLayout *>(As<ifaces::cTSObject>(object)->GetResolvedObject());
    if (!p) Raise(err);
    return p;
}

// Owners 22 and 50 look the person up the same way; callers guard null before dereferencing.
SimObjectLayout *StackPersonUnchecked(SimOperandSourceLayout *s, SimStackElemLayout *element)
{
    SimObjectLayout *object = StackObjectOrNull(s, element);
    if (!object) return nullptr;
    return reinterpret_cast<SimObjectLayout *>(As<ifaces::cTSObject>(object)->GetResolvedObject());
}

constexpr uint32_t kIidPerson = 0x5a69d3d5;
constexpr uint32_t kIidList = 0x5b267c89;
constexpr uint32_t kIidInterface = 0x5a6216f6;
constexpr int16_t kErrNoStackObject = 0xa;
constexpr int16_t kErrNoStackPerson = 0x15;

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------------------------------------

namespace {

// 0x53d9c0: the element pointer is stored as it is.
void BindRef(SimDataRef *r, int16_t *ptr, int32_t index, int32_t length)
{
    const uint16_t len16 = static_cast<uint16_t>(length);
    const bool usable = ptr != nullptr && static_cast<int16_t>(len16) > 0;
    r->mLength = usable ? static_cast<int16_t>(len16) : 0;
    const int16_t checkLen = usable ? static_cast<int16_t>(len16) : 0;
    const int16_t idx = static_cast<int16_t>(index);
    r->mIndex = (ptr != nullptr && idx > 0 && idx < checkLen) ? idx : 0;
    r->mPtr = ptr;
    r->mMin = INT16_MIN;
    r->mMax = INT16_MAX;
}

// 0x52ccc0: the run's start is given; a valid index selects the element.
void MakeRef(SimDataRef *r, int16_t *ptr, int32_t index, int32_t length)
{
    const uint16_t len16 = static_cast<uint16_t>(length);
    const bool usable = ptr != nullptr && static_cast<int16_t>(len16) > 0;
    const int16_t checkLen = usable ? static_cast<int16_t>(len16) : 0;
    r->mLength = usable ? static_cast<int16_t>(len16) : 0;
    const int16_t idx = static_cast<int16_t>(index);
    if (ptr != nullptr && idx > 0 && idx < checkLen) {
        r->mIndex = idx;
        r->mPtr = ptr + idx;
    } else {
        r->mIndex = 0;
        r->mPtr = ptr;
    }
    r->mMin = INT16_MIN;
    r->mMax = INT16_MAX;
}

} // namespace

void OperandRef::Bind(int16_t *ptr, int32_t index, int32_t length)
{
    BindRef(this, ptr, index, length);
}

SimDataRef *OperandRef::MakeFromBase(int16_t *ptr, int32_t index, int32_t length)
{
    MakeRef(this, ptr, index, length);
    return this;
}

int32_t __cdecl RoundHalfAway(float value)
{
    // Non-negative and NaN values add 0.5, negative values subtract 0.5, in double.
    const __m128d d = _mm_cvtps_pd(_mm_set_ss(value));
    const __m128d half = _mm_set_sd(0.5);
    const __m128d r = !(value < 0.0f) ? _mm_add_sd(d, half) : _mm_sub_sd(d, half);
    return _mm_cvttsd_si32(r);
}

namespace {

// The byte table of 0x53f7d0: ids (index = id - 1) whose slot-7 argument is id - 1 instead of id.
bool DecrementsId(int32_t idMinusOne)
{
    static const uint8_t kKeep[93] = {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                                      1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1,
                                      1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0};
    return static_cast<uint32_t>(idMinusOne) <= 0x5c && kKeep[idMinusOne] == 0;
}

} // namespace

void __cdecl BindObjectData(void *attrTable, int32_t id, SimDataRef *dest)
{
    int16_t si = static_cast<int16_t>(id);
    SimDataRef *d = dest;
    auto *const table = As<ObjectDefinitionView>(attrTable);
    if (si >= 0xc9) {
        int16_t *p = table->GetFieldAddress(static_cast<int32_t>(si));
        d->mLength = p ? 2 : 0;
        d->mIndex = 0;
        d->mPtr = p;
        d->mMin = INT16_MIN;
        d->mMax = INT16_MAX;
        return;
    }
    if (DecrementsId(static_cast<int32_t>(si) - 1)) si = static_cast<int16_t>(si - 1);
    int32_t wide = si;
    int16_t *p = table->GetFieldAddress(wide);
    int16_t index = 0;
    if (p) {
        d->mLength = 0x6c;
        if (si > 0 && si < 0x6c) index = si;
    } else {
        d->mLength = 0;
    }
    d->mIndex = index;
    d->mPtr = p;
    d->mMin = INT16_MIN;
    d->mMax = INT16_MAX;
}

// ---------------------------------------------------------------------------------------------------------
// The reader
// ---------------------------------------------------------------------------------------------------------

namespace {


// Owner 14, 15 and 17: the float attribute of the interface the QueryInterface found.
uint32_t FloatAttribute(RZAutoRef &ref, int32_t id, uint32_t *floatDest)
{
    auto *const person = As<PersonMotivesView>(ref.mObject);
    const float f = person->GetMotive(id);
    const uint32_t value = static_cast<uint16_t>(RoundHalfAway(f));
    if (floatDest) *floatDest = person->GetMotivePtr(id);
    return value;
}

} // namespace

uint32_t SimOperandSource::Read(int32_t ownerArg, uint32_t idArg, SimDataRef *destArg, uint32_t *floatDest, uint32_t *zeroed,
                                uint32_t clearFlag, uint32_t arg7)
{
    auto *const s = reinterpret_cast<SimOperandSourceLayout *>(this);
    SimObjectLayout *const object = ObjectFromSource(s);

    // The destination: the caller's, or a private one that nobody reads.
    SimDataRef local;
    SimDataRef *dest = destArg ? destArg : &local;
    SimDataRef *d = dest;
    dest->Reset();
    if (zeroed) *zeroed = 0;
    if (floatDest) *floatDest = 0;
    bool clearable = true;

    // Fetched on every read, whatever the owner.
    ifaces::GscContext *const context = s->mContext;
    ifaces::GscObjectTable *const objectTable = context->GetObjectTable();

    const int16_t id16 = static_cast<int16_t>(idArg);
    const uint16_t idu = static_cast<uint16_t>(idArg);
    const int32_t idSigned = id16;
    const int16_t owner = static_cast<int16_t>(ownerArg);
    uint32_t value = 0;
    SimDataRef tmp;

    // The error of a stack-object table lookup is 0xa for some owners and 0x15 for others (cases below).
    switch (owner) {
    case -1: Raise(0x5b); // [[noreturn]]

    case 0: {
        if (id16 < 0) Raise(6);
        const uint16_t len = static_cast<uint16_t>(s->mOwner0Length);
        if (id16 >= static_cast<int16_t>(len)) Raise(6);
        BindRef(dest, s->mOwner0Table + id16, idArg, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 1: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        if (id16 < 0) Raise(6);
        const uint16_t len = static_cast<uint16_t>(p->mTreeSim.mOwner0Length);
        if (id16 >= static_cast<int16_t>(len)) Raise(6);
        BindRef(dest, p->mTreeSim.mOwner0Table + id16, idArg, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 2: {
        if (id16 < 0) Raise(6);
        const uint16_t len = static_cast<uint16_t>(s->mOwner2Length);
        if (id16 >= static_cast<int16_t>(len)) Raise(6);
        // The original inlines the same binding as 0x53d9c0.
        BindRef(dest, s->mOwner2Table + id16, idArg, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 3: {
        if (idu >= 0x72) Raise(7);
        BindRef(dest, s->mAttributes + id16, idArg, 0x72);
        value = static_cast<uint16_t>(dest->Get());
        // Reading attribute 0x19 tells the context's object table about this object's value at +0x1c8.
        if (idu == 0x19) As<ObjectModuleStateView>(objectTable)->RestoreObjectStateValue(static_cast<int32_t>(s->mOwner3NotifyId));
        break;
    }
    case 4: {
        if (idu >= 0x72) Raise(7);
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        BindRef(dest, p->mTreeSim.mAttributes + id16, idArg, 0x72);
        value = static_cast<uint16_t>(dest->Get());
        if (idu == 0x19) {
            As<ObjectModuleStateView>(objectTable)->RestoreObjectStateValue(
                static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSObject>(p)->GetObjectId())));
        }
        break;
    }
    case 5: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        if (id16 < 0) Raise(6);
        const uint16_t len = static_cast<uint16_t>(p->mTreeSim.mOwner2Length);
        if (id16 >= static_cast<int16_t>(len)) Raise(6);
        BindRef(dest, p->mTreeSim.mOwner2Table + id16, idArg, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 6: {
        if (idu > 0x3b) Raise(0x3f);
        ifaces::GscGate *const o = context->GetGate();
        int16_t *p = As<SimulatorGlobalsView>(o)->GetGlobalPtr(idArg);
        BindRef(dest, p, idArg, 0x3c);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 7:
        value = idu;
        break;
    case 8: {
        if (idu > 7) Raise(2);
        BindRef(dest, s->mTemps + id16, idArg, 8);
        value = static_cast<uint16_t>(dest->Get());
        clearable = false;
        break;
    }
    case 9: {
        if (id16 < 0) Raise(8);
        SimStackElemLayout *e1 = StackElement(s);
        const uint32_t count = As<ifaces::cTSTreeStackElem>(e1)->GetArgCount();
        if (static_cast<uint32_t>(idSigned) >= count) Raise(8);
        SimStackElemLayout *e2 = StackElement(s);
        SimStackElemLayout *e3 = StackElement(s);
        const uint32_t len = As<ifaces::cTSTreeStackElem>(e2)->GetArgCount();
        int16_t *p = reinterpret_cast<int16_t *>(As<ifaces::cITSTreeStackElem>(e3)->GetArgAddress(idSigned));
        BindRef(dest, p, idArg, len);
        value = static_cast<uint16_t>(dest->Get());
        clearable = false;
        break;
    }
    case 10: {
        if (static_cast<uint16_t>(idArg) != 0) Raise(0xf);
        // Frame index depth + ~id (mod 2^16); for id 0 this is the top frame (depth - 1).
        const uint16_t depth = static_cast<uint16_t>(As<ifaces::cTSTreeSim>(s)->GetFrameCount());
        const uint32_t which = static_cast<uint16_t>(depth + static_cast<uint16_t>(~idArg));
        ifaces::cTSTreeStackElem *const entry = As<ifaces::cTSTreeSim>(s)->GetFrameAt(which);
        int16_t *p = reinterpret_cast<int16_t *>(entry->GetStackObjectIdAddress());
        d->mLength = p != nullptr ? 1 : 0;
        d->mIndex = 0;
        d->mPtr = p;
        d->mMin = INT16_MIN;
        d->mMax = INT16_MAX;
        value = static_cast<uint16_t>(dest->Get());
        clearable = false;
        break;
    }
    case 11: {
        if (idu > 7) Raise(2);
        const uint16_t t = static_cast<uint16_t>(s->mTemps[id16]);
        if (t > 7) Raise(2);
        BindRef(dest, s->mTemps + static_cast<int16_t>(t), t, 8);
        value = static_cast<uint16_t>(dest->Get());
        clearable = false;
        break;
    }
    case 13: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        if (idu > 7) Raise(2);
        BindRef(dest, p->mTreeSim.mTemps + id16, idArg, 8);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 14: {
        if (idu > 0xf) Raise(0x1a);
        if (As<ifaces::cTSObject>(object)->ObjectKind() != 2) Raise(0x1c);
        Held held;
        if (As<ifaces::cTSObject>(object)->QueryInterface(kIidPerson, &held.mRef.mObject)) value = FloatAttribute(held.mRef, idSigned, floatDest);
        break;
    }
    case 15: {
        if (idu > 0xf) Raise(0x1a);
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        if (As<ifaces::cTSObject>(p)->ObjectKind() != 2) Raise(0x1c);
        Held held;
        if (As<ifaces::cTSObject>(p)->QueryInterface(kIidPerson, &held.mRef.mObject)) value = FloatAttribute(held.mRef, idSigned, floatDest);
        break;
    }
    case 16: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        void *q = As<ObjectSlotsView>(p)->GetSlot(idSigned);
        if (!q) Raise(0x1b);
        value = As<ObjectSlotView>(q)->GetOccupantId();
        break;
    }
    case 17: {
        if (idu > 7) Raise(2);
        const int16_t t = s->mTemps[id16];
        if (t < 0 || t >= 0x10) Raise(0x1a);
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        if (As<ifaces::cTSObject>(p)->ObjectKind() != 2) Raise(0x1c);
        Held held;
        if (As<ifaces::cTSObject>(p)->QueryInterface(kIidPerson, &held.mRef.mObject)) {
            auto *const person = As<PersonMotivesView>(held.mRef.mObject);
            // The temps value is read again for each call.
            const float f = person->GetMotive(static_cast<int32_t>(s->mTemps[id16]));
            value = static_cast<uint16_t>(RoundHalfAway(f));
            if (floatDest) *floatDest = person->GetMotivePtr(static_cast<int32_t>(s->mTemps[id16]));
        }
        break;
    }
    case 19: {
        if (idu > 0xe6) Raise(0x21);
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        if (As<ifaces::cTSObject>(p)->ObjectKind() != 2) Raise(0x1c);
        Held held;
        if (As<ifaces::cTSObject>(p)->QueryInterface(kIidPerson, &held.mRef.mObject)) {
            int16_t *ptr = As<PersonMotivesView>(held.mRef.mObject)->GetPersonDataTable();
            MakeRef(&tmp, ptr, idArg, 0xe7);
            *dest = tmp;
            value = static_cast<uint16_t>(dest->Get());
        }
        break;
    }
    case 20: {
        void *q = As<ifaces::cTSObject>(object)->GetSlot(idSigned);
        if (!q) Raise(0x1b);
        value = As<ObjectSlotView>(q)->GetOccupantId();
        break;
    }
    case 21: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        auto *const q = As<ObjectDefinitionView>(As<ifaces::cTSObject>(p)->GetAttributeTable());
        uint32_t out = 0;
        if (!q->TryGetField(idSigned, &out)) Raise(0x23);
        BindObjectData(q, idArg, dest);
        value = q->GetWordField(idSigned);
        break;
    }
    case 22: {
        if (id16 < 0) Raise(8);
        SimStackElemLayout *e1 = StackElement(s);
        const uint32_t count = As<ifaces::cTSTreeStackElem>(e1)->GetArgCount();
        if (static_cast<uint32_t>(idSigned) >= count) Raise(8);
        SimStackElemLayout *e2 = StackElement(s);
        const uint32_t q = As<ifaces::cTSTreeStackElem>(e2)->GetArg(idSigned);
        SimStackElemLayout *e3 = StackElement(s);
        SimObjectLayout *p = StackPersonUnchecked(s, e3);
        if (!p) Raise(kErrNoStackObject);
        if (static_cast<int16_t>(q) >= p->mTreeSim.mOwner0Length) Raise(6);
        SimStackElemLayout *e4 = StackElement(s);
        int16_t *ptr = nullptr;
        if (static_cast<int16_t>(q) >= 0 && static_cast<int16_t>(q) < p->mTreeSim.mOwner0Length)
            ptr = p->mTreeSim.mOwner0Table + static_cast<int16_t>(q);
        const uint32_t len = As<ifaces::cTSTreeStackElem>(e4)->GetArgCount();
        BindRef(dest, ptr, q, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 23: {
        const uint32_t v = static_cast<uint16_t>(s->mTemps[0]);
        const auto cached = [] { return static_cast<void *>(worldsvc::GetWorldDB()); };
        switch (id16) {
        case 0: {
            const float f = As<ObjectLuminanceView>(object)->GetModelSampleLuminance(v);
            // single-precision arithmetic as the compiler emitted it
            float t = f - 0.25f;
            t = t * 100.0f;
            t = t * 4.0f;
            const uint16_t r = static_cast<uint16_t>(_mm_cvttss_si32(_mm_set_ss(t)));
            if (static_cast<int16_t>(r) < 0) value = 0;
            else value = static_cast<int16_t>(r) > 0x64 ? 0x64 : r;
            break;
        }
        case 1:
            value = (static_cast<uint16_t>(worldlot::RoomAtFirstTileCentre(static_cast<int16_t>(v), 2, 0)) == 0) ? 1 : 0;
            break;
        case 2: {
            void *service = cached();
            void *y = As<WorldDBView>(service)->GetPartitions();
            FirstTileResult buf = {};
            As<PartitionManagerView>(y)->FirstTile(&buf, v, 2);
            value = static_cast<uint16_t>(buf.mLevel);
            break;
        }
        case 3:
            value = static_cast<uint16_t>(worldheights::RoomAreaInTiles(static_cast<int32_t>(v), 2));
            break;
        case 4: {
            void *service = cached();
            void *y = As<WorldDBView>(service)->GetPartitions();
            uint8_t buf[32] = {};
            As<PartitionManagerView>(y)->FirstTile(buf, v, 2);
            uint32_t key = As<WorldDBDeckView>(service)->GetDeckFoundation(buf);
            value = static_cast<uint8_t>(worldcatalog::IsDeckFoundation(&key));
            break;
        }
        case 5: {
            // Count the entries of the table's slot-31 list whose slot-25(0x10000) is false, slot-13(0x3b) is 0x16 and
            // slot-131 equals the value. The list's sentinel is read again at each step.
            SimListLayout *list = As<ObjectModuleListView>(s->mObjectTable)->GetObjectList();
            SimListNode *node = list->mSentinel->mNext;
            uint32_t count = 0;
            if (node != list->mSentinel) {
                do {
                    void *entry = node->mEntry;
                    if (As<ObjectFlagsView>(entry)->TestFlags(0x10000u) == 0) {
                        if (As<ObjectAttributeView>(node->mEntry)->GetAttribute(0x3bu) == 0x16) {
                            if (As<ObjectOwnerView>(node->mEntry)->GetOwnerId() == static_cast<uint16_t>(v)) ++count;
                        }
                    }
                    node = node->mNext;
                } while (node != list->mSentinel);
            }
            value = static_cast<uint16_t>(count);
            break;
        }
        case 6:
            value = static_cast<uint8_t>(worldheights::RoomMostlyFlagged(static_cast<int32_t>(v)));
            break;
        case 7:
            value = (static_cast<uint16_t>(worldlot::RoomAtFirstTileCentre(static_cast<int16_t>(v), 2, 1)) == 0) ? 1 : 0;
            break;
        default:
            Raise(0x29);
        }
        break;
    }
    case 24: {
        ifaces::GscPeopleTable *const a = context->GetPeopleTable();
        SimStackElemLayout *e = StackElement(s);
        int16_t *p = nullptr;
        value = As<NeighborManagerQueryView>(a)->QueryNeighbor(
            static_cast<uint32_t>(static_cast<uint16_t>(e->mStackObjectId)), idArg, &p);
        d->mLength = p ? 0xb : 0;
        d->mIndex = (p && id16 > 0 && id16 < d->mLength) ? id16 : 0;
        d->mPtr = p;
        d->mMin = INT16_MIN;
        d->mMax = INT16_MAX;
        break;
    }
    case 25: {
        if (id16 < 0) Raise(8);
        SimStackElemLayout *e1 = StackElement(s);
        const uint32_t count = As<ifaces::cTSTreeStackElem>(e1)->GetLocalCount();
        if (static_cast<uint32_t>(idSigned) >= count) Raise(8);
        SimStackElemLayout *e2 = StackElement(s);
        SimStackElemLayout *e3 = StackElement(s);
        const uint32_t len = As<ifaces::cTSTreeStackElem>(e2)->GetLocalCount();
        int16_t *p = reinterpret_cast<int16_t *>(As<ifaces::cITSTreeStackElem>(e3)->GetLocalAddress(idSigned));
        BindRef(dest, p, idArg, len);
        value = static_cast<uint16_t>(dest->Get());
        clearable = false;
        break;
    }
    case 26: {
        SimStackElemLayout *e1 = StackElement(s);
        ifaces::TreeOwner *const x = As<ifaces::cTSTreeStackElem>(e1)->GetOwner();
        void *y = As<BehaviorPrimitivesView>(x)->GetPrimitives();
        // The two output slots start as the frame's argument slots: the context result and the id.
        uint32_t slotValue = 0;
        std::memcpy(&slotValue, &objectTable, sizeof(slotValue));
        int32_t slotIndex = static_cast<int32_t>(idArg);
        if (!As<PrimitiveSetView>(y)->ResolveConstant(idArg, &slotValue, &slotIndex)) Raise(0x2e);
        Held held;
        SimStackElemLayout *e2 = StackElement(s);
        ifaces::TreeOwner *const x2 = As<ifaces::cTSTreeStackElem>(e2)->GetOwner();
        As<BehaviorConstantsView>(x2)->GetConstants(slotValue, kIidList, &held.mRef.mObject);
        if (!held.mRef.mObject || slotIndex < 0) Raise(0x2e);
        auto *const intList = As<BehaviorConstantTableView>(held.mRef.mObject);
        const int32_t n = intList->GetCount();
        if (slotIndex >= n) Raise(0x2e);
        value = intList->GetConstant(slotIndex);
        break;
    }
    case 31: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        if (As<ifaces::cTSObject>(p)->ObjectKind() != 2) Raise(0x1c);
        if (idu > 7) Raise(2);
        const uint16_t t = static_cast<uint16_t>(s->mTemps[id16]);
        if (t > 0xe6) Raise(0x21);
        Held held;
        if (As<ifaces::cTSObject>(p)->QueryInterface(kIidPerson, &held.mRef.mObject)) {
            int16_t *ptr = As<PersonMotivesView>(held.mRef.mObject)->GetPersonDataTable();
            MakeRef(&tmp, ptr, t, 0xe7);
            *dest = tmp;
            value = static_cast<uint16_t>(dest->Get());
        }
        break;
    }
    case 32: {
        ifaces::GscPeopleTable *const a = context->GetPeopleTable();
        SimStackElemLayout *e = StackElement(s);
        void *obj = a->FindPerson(static_cast<int32_t>(e->mStackObjectId), 1);
        if (!obj) Raise(0x37);
        if (idu > 0xe6) Raise(0x21);
        int16_t *ptr = As<NeighborView>(obj)->GetAttributeBlock(arg7);
        MakeRef(&tmp, ptr, idArg, 0xe7);
        *dest = tmp;
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 33:
        Raise(0x3a); // [[noreturn]]
    case 34: {
        if (static_cast<uint16_t>(idArg - 1) > 0xe) Raise(0x3c);
        void *x = context->GetLookupList();
        value = As<NeighborhoodCodeWordView>(x)->GetCodeWord(idSigned);
        break;
    }
    case 35: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        void *q = As<ObjectFunctionTableView>(p)->GetFunctionTable();
        value = As<FunctionTableView>(q)->GetTreeId(idSigned) != 0 ? 1 : 0;
        break;
    }
    case 36: {
        if (id16 < 0) Raise(0x40);
        ifaces::TokenObjectInfo *const a1 = As<ifaces::cTSObject>(object)->GetObjectInfo();
        const int32_t count = As<SelectorTypeAttributesView>(a1)->GetTypeAttributeCount();
        if (idSigned >= count) Raise(0x40);
        ifaces::TokenObjectInfo *const a2 = As<ifaces::cTSObject>(object)->GetObjectInfo();
        ifaces::TokenObjectInfo *const a3 = As<ifaces::cTSObject>(object)->GetObjectInfo();
        const uint16_t len = static_cast<uint16_t>(As<SelectorTypeAttributesView>(a2)->GetTypeAttributeCount());
        int16_t *ptr = As<SelectorTypeAttributesView>(a3)->GetTypeAttributeValues();
        MakeRef(&tmp, ptr, idArg, len);
        *dest = tmp;
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 37: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        if (id16 < 0) Raise(0x40);
        ifaces::TokenObjectInfo *const a1 = As<ifaces::cTSObject>(p)->GetObjectInfo();
        const int32_t count = As<SelectorTypeAttributesView>(a1)->GetTypeAttributeCount();
        if (idSigned >= count) Raise(0x40);
        ifaces::TokenObjectInfo *const a2 = As<ifaces::cTSObject>(p)->GetObjectInfo();
        ifaces::TokenObjectInfo *const a3 = As<ifaces::cTSObject>(p)->GetObjectInfo();
        const uint32_t len = static_cast<uint32_t>(As<SelectorTypeAttributesView>(a2)->GetTypeAttributeCount());
        int16_t *ptr = As<SelectorTypeAttributesView>(a3)->GetTypeAttributeValues();
        MakeRef(&tmp, ptr, idArg, len);
        *dest = tmp;
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 38: {
        auto *const a = As<ifaces::GscPeopleTable>(As<ifaces::cITSNeighbor>(context)->GetPersonData());
        SimStackElemLayout *e = StackElement(s);
        void *obj = a->FindPerson(static_cast<int32_t>(e->mStackObjectId), 1);
        if (!obj) Raise(0x37);
        if (!As<NeighborView>(obj)->GetPersonData()) return 0;
        {
            auto *const x = As<ifaces::cITSNeighbor>(obj)->GetPersonData();
            if (!As<ifaces::cITSObjectSelector>(x)->GetDefinition()) Raise(0x23);
        }
        {
            void *x = As<NeighborView>(obj)->GetPersonData();
            auto *const y = As<ObjectDefinitionView>(As<ifaces::cITSObjectSelector>(x)->GetDefinition());
            uint32_t out = idArg;
            if (!y->TryGetField(idSigned, &out)) Raise(0x23);
        }
        void *x = As<NeighborView>(obj)->GetPersonData();
        auto *const y = As<ObjectDefinitionView>(As<ifaces::cITSObjectSelector>(x)->GetDefinition());
        value = y->GetWordField(idSigned);
        break;
    }
    case 39: {
        if (idu > 9) Raise(0x56);
        MakeRef(&tmp, s->mOwner39Values, idArg, 10);
        *dest = tmp;
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 40: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        if (idu > 9) Raise(0x56);
        MakeRef(&tmp, p->mTreeSim.mOwner39Values, idArg, 10);
        *dest = tmp;
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 41: {
        if (id16 < 0) Raise(0x6c);
        const int32_t len = static_cast<int32_t>(s->mValueVecEnd - s->mValueVecBegin);
        if (static_cast<uint32_t>(idSigned) >= static_cast<uint32_t>(len)) Raise(0x6c);
        BindRef(dest, const_cast<int16_t *>(s->mValueVecBegin) + id16, idArg, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 42: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        if (id16 < 0) Raise(0x6c);
        auto *const pSlots = As<ObjectArraysView>(p);
        const int16_t n = static_cast<int16_t>(pSlots->GetObjectArrayCount());
        if (id16 >= n) Raise(0x6c);
        int16_t *ptr = pSlots->GetObjectArrayCursorPtr(idArg);
        const uint32_t len = pSlots->GetObjectArrayCount();
        BindRef(dest, ptr, idArg, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 43: {
        if (id16 < 0) Raise(0x6c);
        const int32_t count = static_cast<int32_t>(s->mRangeVecEnd - s->mRangeVecBegin);
        if (static_cast<uint32_t>(idSigned) >= static_cast<uint32_t>(count)) Raise(0x6c);
        if (static_cast<uint32_t>(idSigned) >= static_cast<uint32_t>(s->mValueVecEnd - s->mValueVecBegin)) Raise(0x6c);
        const uint16_t v = static_cast<uint16_t>(s->mValueVecBegin[idSigned]);
        if (static_cast<int16_t>(v) < 0) Raise(0x6d);
        const SimVectorRange &range = s->mRangeVecBegin[idSigned];
        int16_t *begin = range.mBegin;
        const int32_t n = static_cast<int32_t>(range.mEnd - range.mBegin);
        const int32_t vi = static_cast<int16_t>(v);
        if (static_cast<uint32_t>(vi) >= static_cast<uint32_t>(n)) Raise(0x6d);
        const int16_t len = static_cast<int16_t>(static_cast<uint16_t>(n));
        dest->mLength = len;
        if (static_cast<int16_t>(v) > 0 && static_cast<int16_t>(v) < len) {
            dest->mIndex = static_cast<int16_t>(v);
            dest->mPtr = begin + vi;
        } else {
            dest->mIndex = 0;
            dest->mPtr = static_cast<int16_t>(v) < len ? begin + vi : nullptr;
        }
        dest->mMin = INT16_MIN;
        dest->mMax = INT16_MAX;
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 44: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        auto *const pSlots = As<ObjectArraysView>(p);
        const int16_t n = static_cast<int16_t>(pSlots->GetObjectArrayCount());
        if (id16 < 0) Raise(0x6c);
        if (id16 >= n) Raise(0x6c);
        const uint16_t a = pSlots->GetObjectArraySize(idArg);
        const uint16_t b = pSlots->GetObjectArrayCursor(idArg);
        if (static_cast<int16_t>(b) < 0) Raise(0x6d);
        if (static_cast<int16_t>(b) >= static_cast<int16_t>(a)) Raise(0x6d);
        int16_t *ptr = pSlots->GetObjectArrayCursorElementPtr(idArg);
        BindRef(dest, ptr, b, a);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 45: {
        if (id16 < 0) Raise(0x6c);
        const int32_t count = static_cast<int32_t>(s->mRangeVecEnd - s->mRangeVecBegin);
        if (static_cast<uint32_t>(idSigned) >= static_cast<uint32_t>(count)) Raise(0x6c);
        const uint16_t t = static_cast<uint16_t>(s->mTemps[0]);
        if (static_cast<int16_t>(t) < 0) Raise(0x6d);
        const SimVectorRange &range = s->mRangeVecBegin[idSigned];
        int16_t *begin = range.mBegin;
        const int32_t n = static_cast<int32_t>(range.mEnd - range.mBegin);
        const int32_t ti = static_cast<int16_t>(t);
        if (static_cast<uint32_t>(ti) >= static_cast<uint32_t>(n)) Raise(0x6d);
        BindRef(dest, begin + ti, t, n);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 46: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        if (id16 < 0) Raise(0x6c);
        auto *const pSlots = As<ObjectArraysView>(p);
        const int16_t n = static_cast<int16_t>(pSlots->GetObjectArrayCount());
        if (id16 >= n) Raise(0x6c);
        if (s->mTemps[0] <= -1) Raise(0x6d);
        const int16_t m = static_cast<int16_t>(pSlots->GetObjectArraySize(idArg));
        const uint16_t t = static_cast<uint16_t>(s->mTemps[0]);
        if (static_cast<int16_t>(t) >= m) Raise(0x6d);
        int16_t *ptr = pSlots->GetObjectArrayElementPtr(idArg, static_cast<uint32_t>(t));
        const uint32_t len = pSlots->GetObjectArraySize(idArg);
        BindRef(dest, ptr, t, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 47: {
        SimStackElemLayout *e1 = StackElement(s);
        ifaces::TreeOwner *const x = As<ifaces::cTSTreeStackElem>(e1)->GetOwner();
        void *y = As<BehaviorPrimitivesView>(x)->GetPrimitives();
        uint32_t slotValue = 0;
        std::memcpy(&slotValue, &objectTable, sizeof(slotValue));
        uint32_t slotOwner = static_cast<uint32_t>(ownerArg);
        if (!As<PrimitiveSetView>(y)->ResolveConstantOwner(idArg, &slotValue, &slotOwner)) Raise(0x2e);
        Held held;
        SimStackElemLayout *e2 = StackElement(s);
        ifaces::TreeOwner *const x2 = As<ifaces::cTSTreeStackElem>(e2)->GetOwner();
        As<BehaviorConstantsView>(x2)->GetConstants(slotValue, kIidList, &held.mRef.mObject);
        if (!held.mRef.mObject) Raise(0x2e);
        if (static_cast<uint16_t>(slotOwner) > 7) Raise(0x2e);
        if (s->mTemps[static_cast<int16_t>(slotOwner)] < 0) Raise(0x2e);
        auto *const intList = As<BehaviorConstantTableView>(held.mRef.mObject);
        const int32_t n = intList->GetCount();
        const int32_t index = s->mTemps[static_cast<int16_t>(slotOwner)];
        if (index >= n) Raise(0x2e);
        value = intList->GetConstant(index);
        break;
    }
    case 48: {
        if (idu > 7) Raise(2);
        void *q = As<ifaces::cTSObject>(object)->GetSlot(static_cast<int32_t>(s->mTemps[id16]));
        if (!q) Raise(0x1b);
        value = As<ObjectSlotView>(q)->GetOccupantId();
        break;
    }
    case 49: {
        if (idu > 7) Raise(2);
        SimObjectLayout *p = StackPerson(s, kErrNoStackPerson);
        void *q = As<ObjectSlotsView>(p)->GetSlot(static_cast<int32_t>(s->mTemps[id16]));
        if (!q) Raise(0x1b);
        value = As<ObjectSlotView>(q)->GetOccupantId();
        break;
    }
    case 50: {
        if (id16 < 0) Raise(8);
        SimStackElemLayout *e1 = StackElement(s);
        const uint32_t count = As<ifaces::cTSTreeStackElem>(e1)->GetArgCount();
        if (static_cast<uint32_t>(idSigned) >= count) Raise(8);
        SimStackElemLayout *e2 = StackElement(s);
        const uint32_t q = As<ifaces::cTSTreeStackElem>(e2)->GetArg(idSigned);
        SimStackElemLayout *e3 = StackElement(s);
        SimObjectLayout *p = StackPersonUnchecked(s, e3);
        if (!p) Raise(kErrNoStackObject);
        const int16_t n = static_cast<int16_t>(As<ObjectOwner2View>(p)->GetOwner2Count());
        if (static_cast<int16_t>(q) >= n) Raise(6);
        SimStackElemLayout *e4 = StackElement(s);
        int16_t *ptr = nullptr;
        if (static_cast<int16_t>(q) >= 0 && static_cast<int16_t>(q) < p->mTreeSim.mOwner2Length)
            ptr = p->mTreeSim.mOwner2Table + static_cast<int16_t>(q);
        const uint32_t len = As<ifaces::cTSTreeStackElem>(e4)->GetArgCount();
        BindRef(dest, ptr, q, len);
        value = static_cast<uint16_t>(dest->Get());
        break;
    }
    case 51: {
        SimObjectLayout *p = StackPerson(s, kErrNoStackObject);
        auto *q = As<ObjectDefinitionView>(As<ifaces::cTSObject>(p)->GetAttributeTable());
        if (As<ifaces::cTSObject>(p)->ForwardsPrimitives()) {
            Held held;
            if (As<ifaces::cTSObject>(p)->QueryInterface(kIidInterface, &held.mRef.mObject)) {
                auto *const a = As<ifaces::cTSObject>(p)->GetObjectInfo();
                auto *const b = a->GetLinkedInfo();
                q = As<ObjectDefinitionView>(As<ifaces::cITSObjectSelector>(b)->GetDefinition());
            }
        }
        uint32_t out = 0;
        if (!q->TryGetField(idSigned, &out)) Raise(0x23);
        BindObjectData(q, idArg, dest);
        value = q->GetWordField(idSigned);
        break;
    }
    case 12:
    case 18:
    case 27:
    case 28:
    case 29:
    case 30:
    default:
        Raise(9);
    }

    // Owners that read a value (not the writable ones) clear the destination again when the caller asked for the
    // value only.
    if (static_cast<uint8_t>(clearFlag) != 0 && clearable) {
        dest->Reset();
        if (floatDest) *floatDest = 0;
    }
    return value & 0xffff;
}
