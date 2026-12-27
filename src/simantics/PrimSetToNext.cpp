#include "simantics/PrimSetToNext.h"

#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSFamilyRelationshipArray.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectGroup.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRelationshipTable.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/StaticGetters.h"
#include "simantics/SimGeometry.h"
#include "simantics/cEdithObjectIterator.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSObjectFolder.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <algorithm>

// Opcode 0x1f, handler 0x5a12c0. Every virtual call is made in the order the original makes it.
//
// Modes:
//   0x00 0x02 0x06 0x0c 0x19 0x1b 0x21 0x25 (and any unlisted one, which throws 0x1e): the std::list of all
//        objects (mObjectRegistry->GetObjectList()), starting after the object whose id is in the destination.
//        0x00 any; 0x02 not ObjectKind() == 2; 0x06 attr 0x3b == frame->GetArg(0); 0x0c attr 0x3b == self->GetArgument(0);
//        0x19 GetOwnerId() == self->GetArgument(0); 0x1b attr 0x4c or 0x4d nonzero; 0x21 definition field 0x1c nonzero;
//        0x25 definition field 0x2f == self->GetArgument(0). All also apply the common filter.
//   0x01 0x28..0x2d: entries of the person vector (self->GetObjectModule()->GetPersonsVector()), filtered by species.
//   0x03 multi-tile host chain (IID 0x5a6216f6) -> related main object id.
//   0x04 0x12: objects of a definition selector.
//   0x05 0x2e..0x33: neighbour manager indices, filtered by species.
//   0x07 neighbour manager indices until a neighbour's person definition matches the GUID key.
//   0x08 the objects at one tile (cEdithObjectIterator).
//   0x09 0x22: the neighbour tiles (4 / 8) of a target object.
//   0x0a always false.
//   0x0b 0x0d 0x0e 0x0f 0x10 0x11 0x13..0x18 0x1a 0x1c..0x20 0x23 0x24 0x26 0x27: see the methods below.

namespace {

constexpr uint32_t kFlagDeleted = 0x10000;
constexpr uint32_t kFlagHidden = 0x20000;

constexpr uint32_t kAttrPlacementFlags = 0x2a;
constexpr uint32_t kAttrStateFlags = 0x38; // matches kObjectAttributeState in FindBestActionGather.cpp
constexpr uint32_t kAttrCategory = 0x3b;
constexpr uint32_t kAttrPortalA = 0x4c;
constexpr uint32_t kAttrPortalB = 0x4d;
// The object's own interaction table, when it has one in place of its definition's (cTSObject reads it as group source << 8
// | instance). Such objects are passed over unless the node's filter bit 2 is set.
constexpr uint32_t kAttrInteractionTableOverride = 0x6b;

constexpr uint32_t kDefFieldType = 9;
constexpr uint32_t kDefHauntable = 0x1c;           // mode 0x21: any object ghosts may haunt
constexpr uint32_t kDefWantCategory = 0x2f;        // mode 0x25: compared with argument 0
constexpr uint32_t kDefSelectorCategory = 0x4b;    // mode 0x26: compared with arguments 0 and 1
constexpr uint32_t kDefSelectorSubCategory = 0x4c;
constexpr uint32_t kDefFallbackGuid = 0xcb; // OBJD fallback/original GUID (also cITSObjectSelector::FindDefinitionRecord)

constexpr uint32_t kPersonDataGuidLow = 0x59;
constexpr uint32_t kPersonDataGuidHigh = 0x5a;
constexpr uint32_t kPersonDataSpecies = 0xba;

constexpr int32_t kNeighborAttrFamily = 0x3d;
constexpr int32_t kNeighborAttrGuidLow = 0x59;
constexpr int32_t kNeighborAttrGuidHigh = 0x5a;
constexpr int32_t kNeighborAttrSpecies = 0xba;

constexpr uint32_t kIidMultiTileHost = 0x5a6216f6;
constexpr uint32_t kIidPerson = 0x5a69d3d5;

[[noreturn]] void Throw(int code)
{
    throw static_cast<short>(code);
}

// Slot 15 of cITSNeighborManager (0x4bd130) takes an int16_t in the real game, but the original pushes
// zero-extended 32-bit values in some modes and sign-extended 32-bit values in others; this local view
// preserves the exact 32-bit argument width pushed on the stack for difftest trace fidelity.
struct NeighborManagerNextView : padslots::PadAfter<cIGZUnknown, 12> {
    virtual uint16_t NextNeighborIdRaw(uint32_t after, uint32_t includeAll) = 0; // slot 15
};

// cEdithObjectModule slot 47 (0x4284b0): the {begin, end} vector of the lot's objects of kinds 0x0d and 0x12, which the
// module keeps apart when they are added (cEdithObjectModule.h, +0x1a88). Mode 0x10 walks it.
struct ObjectModuleExtraView : padslots::PadAfter<cIGZUnknown, 44> {
    virtual void *GetKind0dAnd12Objects() = 0; // slot 47
};

// cTSPerson +0x2f0 face slots 25 (0x519d90, next nearby object with distance and relative facing angle)
// and 26 (0x51a020, next object within tile radius), not yet listed in ifaces::cITSPerson.
struct PersonNearbyView : padslots::PadAfter<cIGZUnknown, 22> {
    virtual bool GetNextNearbyObject(int16_t *inOutObjectId, float *outDistance, float *outRelativeAngle) = 0; // slot 25
    virtual uint8_t GetNextObjectInRadius(int16_t *inOutObjectId, uint32_t radius) = 0;                        // slot 26
};

// A reference-counted object held by a stack local: AddRef is slot 1, Release slot 2.
template <class T> class AutoRef {
public:
    AutoRef() = default;
    explicit AutoRef(T *q) : mObject(q)
    {
        if (mObject) As<cIGZUnknown>(mObject)->AddRef();
    }
    AutoRef(const AutoRef &) = delete;
    AutoRef &operator=(const AutoRef &) = delete;
    ~AutoRef()
    {
        if (mObject) As<cIGZUnknown>(mObject)->Release();
    }
    // Clears the reference (releasing the old object); returns the address for an out-parameter.
    void **Reset()
    {
        void *old = mObject;
        mObject = nullptr;
        if (old) As<cIGZUnknown>(old)->Release();
        return &mObject;
    }
    // AddRef the new object, store it, release the old one.
    void Assign(T *q)
    {
        if (q == mObject) return;
        void *old = mObject;
        if (q) As<cIGZUnknown>(q)->AddRef();
        mObject = q;
        if (old) As<cIGZUnknown>(old)->Release();
    }
    T *Get() const { return static_cast<T *>(mObject); }
    T *operator->() const { return Get(); }
    explicit operator bool() const { return mObject != nullptr; }

private:
    void *mObject = nullptr;
};

// The destination operand (12-byte SimDataRef layout filled by cTSTreeSim::ReadOperand, 0x531700).
struct SetToNextDest {
    int16_t mLength = 0;
    int16_t mIndex = 0;
    int16_t *mTarget = nullptr;
    int16_t mMin = -32768;
    int16_t mMax = 32767;

    // The current value clamped to [mMin, mMax], 0 without a target (0x512030).
    int16_t Get() const
    {
        const int16_t value = mTarget ? *mTarget : int16_t{0};
        return std::min(std::max(value, mMin), mMax);
    }
    // Stores the low word of v when there is a target and it is in range, else throws 0x14.
    void Store(uint32_t v) const
    {
        int16_t s = static_cast<int16_t>(v);
        if (!mTarget || s < mMin || s > mMax) Throw(0x14);
        *mTarget = s;
    }
    // Clamps the value at the target in place (min, then max).
    void ClampInPlace() const
    {
        if (mTarget) *mTarget = Get();
    }
    // What a callee stored at the target directly must be in range: else the bound is stored and 0x14 thrown.
    void CheckInPlace() const
    {
        if (!mTarget) Throw(0x14);
        if (*mTarget < mMin) {
            *mTarget = mMin;
            Throw(0x14);
        }
        if (*mTarget > mMax) {
            *mTarget = mMax;
            Throw(0x14);
        }
    }
};
static_assert(sizeof(SetToNextDest) == 12, "SetToNextDest layout");

// Container header views for the void* returns of ifaces::GscObjectTable (GetObjectList, GetPersonsVector,
// GetObjectsOfDefinition; GscObjectTable.jsonl is shared outside this lane's scope). ModeAll also post-increments
// end() to wrap back to begin(), which would be UB on std::list::iterator, and the test fakes provide minimal
// 1-pointer list / 2-pointer vector headers.
struct ObjectListNode {
    ObjectListNode *next;
    ObjectListNode *prev;
    ifaces::cTSObject *value;
};
struct ObjectListHead {
    ObjectListNode *head;
};
template <class T> struct PtrVec {
    T **first;
    T **last;
};

// Reads an object's 3-byte tile coordinates via slot 101 (copying from the returned pointer, not necessarily scratch).
inline EdithTilePos ReadTilePos(ifaces::cTSObject *o)
{
    uint8_t scratch[4]{};
    const uint8_t *p = o->GetTileBytes(scratch);
    return EdithTilePos{{p[0], p[1], p[2]}};
}

// Three signed tile bytes -> WorldTile (y, x, level - 1, segments = 0).
inline nTSWorld::WorldTile WorldTileFromPos(const uint8_t pos[3])
{
    nTSWorld::WorldTile tile{};
    simgeom::TileFromBytes(&tile.x, pos);
    return tile;
}

inline nTSWorld::cIWorldDB *TileService()
{
    return As<nTSWorld::cIWorldDB>(GetWorldDB());
}

// Mode 9's rotation over the four neighbours: (dx, dy) in bl/bh. False when the sweep is over.
bool Rotate4(uint8_t &bl, uint8_t &bh)
{
    if (static_cast<int8_t>(bl) > 0) {
        bl = 0;
        bh = 1;
    } else if (static_cast<int8_t>(bl) < 0) {
        bl = 0;
        bh = 0xff;
    } else {
        if (static_cast<int8_t>(bh) <= 0) return false;
        bl = 0xff;
        bh = 0;
    }
    return true;
}

// Mode 0x22's rotation over the eight neighbours and the tile itself: (bh, bl).
bool Rotate8(uint8_t &bh, uint8_t &bl)
{
    if (bh == 1) {
        if (bl == 0) bl = bh;
        else if (bl == 1) bh = 0;
        else if (bl == 0xff) {
            bh = 0;
            bl = 0;
        } else return false;
    } else if (bh == 0) {
        if (bl == 1) bh = 0xff;
        else if (bl == 0xff) bh = 1;
        else return false;
    } else if (bh == 0xff) {
        if (bl == 1) bl = 0;
        else if (bl == 0) bl = 0xff;
        else if (bl == 0xff) {
            bh = 0;
            bl = 0xff;
        } else return false;
    } else {
        return false;
    }
    return true;
}

struct Run {
    SetToNextObject *self;
    ifaces::cTSObject *selfObj;
    ifaces::cTSTreeStackElem *frame;
    SetToNextParam prm;
    ifaces::cITSNeighborManager *neighborMgr;
    cITSObjectFolder *objectFolder;
    ifaces::GscObjectTable *objectTable;
    ifaces::cITSFamilyRelationshipArray *familyRelArray;
    SetToNextDest dest{};
    uint8_t mode = 0;
    bool bit0 = false;
    uint8_t flags = 0;
    uint32_t idx = 0;
    uint32_t cmpVal = 0;

    Run(SetToNextObject *s, ifaces::cTSTreeStackElem *f, const SetToNextParam *p);

    static bool Flag(ifaces::cTSObject *o, uint32_t mask) { return o->TestFlags(mask) != 0; }
    static uint8_t Attr8(ifaces::cTSObject *o, uint32_t a) { return static_cast<uint8_t>(o->GetAttribute(a)); }
    static int16_t Attr16(ifaces::cTSObject *o, uint32_t a) { return static_cast<int16_t>(o->GetAttribute(a)); }
    static uint16_t Id(ifaces::cTSObject *o) { return o->GetObjectId(); }
    static bool Flagged(ifaces::cTSObject *o) { return Flag(o, kFlagDeleted) || Flag(o, kFlagHidden); }

    // The filter the iterating modes apply to a candidate: true when it is rejected.
    bool Rejects(ifaces::cTSObject *o) const
    {
        if (Flag(o, kFlagDeleted)) return true;
        if (Flag(o, kFlagHidden)) return true;
        if (!bit0 && (Attr8(o, kAttrStateFlags) & 5)) return true;
        if (!(flags & 4) && Attr16(o, kAttrInteractionTableOverride) != 0) return true;
        if (static_cast<int16_t>(idx) > -1 && Attr16(o, idx) != static_cast<int16_t>(cmpVal)) return true;
        return false;
    }

    bool FailZero()
    {
        dest.Store(0);
        return false;
    }

    ifaces::cTSObject *ObjectById(int32_t id) { return As<ifaces::cTSObject>(objectTable->FindObject(id)); }
    int16_t SelfParam(uint32_t n) { return selfObj->GetArgument(n); }
    uint16_t SelfParamU(uint32_t n) { return static_cast<uint16_t>(selfObj->GetArgument(n)); }
    // cITSNeighborManager slot 15: next neighbour id after a position (zero- or sign-extended as in the original).
    uint16_t NextIndexZ()
    {
        return As<NeighborManagerNextView>(neighborMgr)
            ->NextNeighborIdRaw(static_cast<uint32_t>(static_cast<uint16_t>(dest.Get())), 0);
    }
    uint16_t NextIndexS()
    {
        return As<NeighborManagerNextView>(neighborMgr)
            ->NextNeighborIdRaw(static_cast<uint32_t>(static_cast<int32_t>(dest.Get())), 0);
    }
    ifaces::cITSNeighbor *EntryAt(int32_t v, uint8_t includeAll)
    {
        return neighborMgr->GetNeighbor(v, includeAll);
    }

    bool Execute();
    bool ModeAll();
    bool ModeEntries();
    bool Mode03();
    bool Mode04();
    bool Mode05();
    bool Mode07();
    bool Mode08();
    bool Mode09();
    bool Mode0B();
    bool Mode0D();
    bool Mode0E();
    bool Mode0F();
    bool Mode10();
    bool Mode11();
    bool Mode13();
    bool Mode14();
    bool Mode15();
    bool Mode16(bool siblings);
    bool Mode18();
    bool Mode1A();
    bool Mode1C();
    bool Mode1D();
    bool Mode1E();
    bool Mode1F();
    bool Mode20();
    bool Mode22();
    bool Mode23();
    bool Mode24();
    bool Mode26();
    bool Mode27();
};

Run::Run(SetToNextObject *s, ifaces::cTSTreeStackElem *f, const SetToNextParam *p)
    : self(s), selfObj(As<ifaces::cTSObject>(s)), frame(f), prm(*p)
{
    // Four getters on the globals service (self->mGlobals is re-read for each).
    neighborMgr = self->mGlobals->GetNeighborManager();
    objectFolder = As<cITSObjectFolder>(self->mGlobals->GetObjectDefTable());
    objectTable = self->mGlobals->GetObjectTable();
    familyRelArray = As<ifaces::cITSFamilyRelationshipArray>(self->mGlobals->GetUnidentified84());

    const bool hasOperand = static_cast<int8_t>(prm.mModeAndDest) < 0;
    const uint32_t operandId = hasOperand ? prm.mDestId : 0;
    const uint32_t operandScope = hasOperand ? prm.mDestScope : 10;
    auto *treeSim = As<ifaces::cTSTreeSim>(self->mTreeSimSubobject);
    treeSim->ReadOperand(operandScope, operandId, &dest, nullptr, nullptr, 0, 0);
    if (!dest.mTarget) Throw(0x13);

    mode = prm.mModeAndDest & 0x7f;
    idx = (prm.mFilterFlags & 2) ? static_cast<uint32_t>(prm.mFilterAttr) : 0xffffffffu;
    cmpVal = static_cast<uint32_t>(prm.mFilterValue);
    bit0 = (prm.mFilterFlags & 1) != 0;
    flags = prm.mFilterFlags;
}

bool Run::Execute()
{
    switch (mode) {
    case 0x01:
    case 0x28:
    case 0x29:
    case 0x2a:
    case 0x2b:
    case 0x2c:
    case 0x2d:
        return ModeEntries();
    case 0x03: return Mode03();
    case 0x04:
    case 0x12: return Mode04();
    case 0x05:
    case 0x2e:
    case 0x2f:
    case 0x30:
    case 0x31:
    case 0x32:
    case 0x33: return Mode05();
    case 0x07: return Mode07();
    case 0x08: return Mode08();
    case 0x09: return Mode09();
    case 0x0a: return false;
    case 0x0b: return Mode0B();
    case 0x0d: return Mode0D();
    case 0x0e: return Mode0E();
    case 0x0f: return Mode0F();
    case 0x10: return Mode10();
    case 0x11: return Mode11();
    case 0x13: return Mode13();
    case 0x14: return Mode14();
    case 0x15: return Mode15();
    case 0x16: return Mode16(true);
    case 0x17: return Mode16(false);
    case 0x18: return Mode18();
    case 0x1a: return Mode1A();
    case 0x1c: return Mode1C();
    case 0x1d: return Mode1D();
    case 0x1e: return Mode1E();
    case 0x1f: return Mode1F();
    case 0x20: return Mode20();
    case 0x22: return Mode22();
    case 0x23: return Mode23();
    case 0x24: return Mode24();
    case 0x26: return Mode26();
    case 0x27: return Mode27();
    default: return ModeAll(); // 0x00 0x02 0x06 0x0c 0x19 0x1b 0x21 0x25, and everything else (which throws 0x1e)
    }
}

// --- the std::list of all objects ---------------------------------------------------------------------

bool Run::ModeAll()
{
    auto *list = static_cast<ObjectListHead *>(self->mObjectRegistry->GetObjectList());
    ObjectListNode *cur = nullptr;
    ifaces::cTSObject *found = nullptr;
    if (dest.Get() == 0) {
        cur = list->head->next; // begin
    } else {
        found = ObjectById(dest.Get());
        ObjectListNode *end = list->head;
        ObjectListNode *n = list->head->next;
        while (n != end && n->value != found) n = n->next; // std::find of the object
        // The original post-increments the find result even when it is end (then it wraps to begin).
        cur = n->next;
    }
    // A zero or unknown id only continues when the position is begin.
    const bool proceed = found != nullptr || cur == list->head->next;
    if (proceed) {
        switch (mode) {
        case 0x00:
            while (cur != list->head) {
                ifaces::cTSObject *o = cur->value;
                if (o) {
                    if (!Rejects(o)) break;
                }
                cur = cur->next;
            }
            break;
        case 0x02:
            while (cur != list->head) {
                if (cur->value->ObjectKind() != 2) {
                    ifaces::cTSObject *o = cur->value;
                    if (o) {
                        if (!Rejects(o)) break;
                    }
                }
                cur = cur->next;
            }
            break;
        case 0x06: {
            uint16_t want = frame->GetArg(0);
            while (cur != list->head) {
                if (Attr16(cur->value, kAttrCategory) == static_cast<int16_t>(want)) {
                    ifaces::cTSObject *o = cur->value;
                    if (o) {
                        if (!Rejects(o)) break;
                    }
                }
                cur = cur->next;
            }
            break;
        }
        case 0x0c: {
            uint16_t want = SelfParamU(0);
            while (cur != list->head) {
                if (Attr16(cur->value, kAttrCategory) == static_cast<int16_t>(want)) {
                    ifaces::cTSObject *o = cur->value;
                    if (o) {
                        if (!Rejects(o)) break;
                    }
                }
                cur = cur->next;
            }
            break;
        }
        case 0x19: {
            uint16_t want = SelfParamU(0);
            while (cur != list->head) {
                if (static_cast<int16_t>(cur->value->GetOwnerId()) == static_cast<int16_t>(want)) {
                    ifaces::cTSObject *o = cur->value;
                    if (o) {
                        if (!Rejects(o)) break;
                    }
                }
                cur = cur->next;
            }
            break;
        }
        case 0x1b:
            while (cur != list->head) {
                bool take = Attr16(cur->value, kAttrPortalA) != 0;
                if (!take) take = Attr16(cur->value, kAttrPortalB) != 0;
                if (take) {
                    ifaces::cTSObject *o = cur->value;
                    if (o) {
                        if (!Rejects(o)) break;
                    }
                }
                cur = cur->next;
            }
            break;
        case 0x21:
            while (cur != list->head) {
                ifaces::cTSObject *x = cur->value;
                auto *sel = As<ifaces::cITSObjectSelector>(x->GetObjectInfo());
                ifaces::cITSObjectDefinition *def = sel->GetDefinition();
                int32_t v = def->GetField(kDefHauntable);
                if (v != 0) {
                    ifaces::cTSObject *o = cur->value;
                    if (o) {
                        if (!Rejects(o)) break;
                    }
                }
                cur = cur->next;
            }
            break;
        case 0x25: {
            uint16_t want = SelfParamU(0);
            while (cur != list->head) {
                ifaces::cTSObject *o = cur->value; // not null-checked
                if (o->GetObjectInfo() == nullptr) break;
                auto *d1 = As<ifaces::cITSObjectSelector>(o->GetObjectInfo());
                if (d1->GetDefinition() == nullptr) break;
                auto *d2 = As<ifaces::cITSObjectSelector>(o->GetObjectInfo());
                ifaces::cITSObjectDefinition *def = d2->GetDefinition();
                int32_t v = def->GetField(kDefWantCategory);
                if (v == static_cast<int16_t>(want)) {
                    if (!Rejects(o)) break;
                }
                cur = cur->next;
            }
            break;
        }
        default: Throw(0x1e);
        }
    }
    if (cur == list->head) return false;
    uint16_t id = Id(cur->value);
    dest.Store(id);
    return true;
}

// --- modes 1, 0x28..0x2d: entries of the person vector -----------------------------------------------

bool Run::ModeEntries()
{
    auto *objectModule = As<ifaces::GscObjectTable>(selfObj->GetObjectModule());
    auto *cont = static_cast<PtrVec<ifaces::cITSPerson> *>(objectModule->GetPersonsVector());
    uint16_t cur = static_cast<uint16_t>(dest.Get());
    ifaces::cITSPerson **it = cont->first;
    if (cur != 0) {
        it = cont->first;
        while (it != cont->last) {
            ifaces::cITSPerson *x = *it;
            ifaces::cTSObject *o = x->GetSimObject();
            if (Id(o) == cur) {
                ++it;
                break;
            }
            ++it;
        }
    }
    while (it != cont->last) {
        ifaces::cITSPerson *x = *it;
        bool take = true;
        if (mode != 0x28) {
            uint16_t st = x->GetPersonData(kPersonDataSpecies, 1);
            switch (mode) {
            case 0x01: take = st == 0; break;
            case 0x29: take = st != 0; break;
            case 0x2a: take = st == 1 || st == 2; break;
            case 0x2b: take = st == 1; break;
            case 0x2c: take = st == 2; break;
            case 0x2d: take = st == 3; break;
            default: take = false; break;
            }
        }
        if (take) {
            ifaces::cTSObject *o = (*it)->GetSimObject();
            if (o) {
                if (!Rejects(o)) break;
            }
        }
        ++it;
    }
    uint32_t id = (it == cont->last) ? 0 : Id((*it)->GetSimObject());
    dest.Store(id);
    return dest.Get() != 0;
}

// --- mode 3: multi-tile object part chain -------------------------------------------------------------

bool Run::Mode03()
{
    int16_t id = dest.Get();
    ifaces::cTSObject *o = ObjectById(id);
    if (o && o->ForwardsPrimitives() != 0) {
        bool ok = true;
        if (Flag(o, kFlagDeleted) || Flag(o, kFlagHidden)) ok = selfObj->SharesGroupWith(o);
        if (ok) {
            AutoRef<ifaces::ObjectTrackerHost> r;
            o->QueryInterface(kIidMultiTileHost, r.Reset()); // result is not checked
            ifaces::ObjectTrackerHost *first = r->GetNextHost();
            ifaces::ObjectTrackerHost *sel = nullptr;
            if (first != nullptr) sel = r->GetNextHost();
            else sel = r->GetLeadHost();
            r.Assign(sel);
            ifaces::cTSObject *rel = r->GetMainObject();
            uint16_t v = Id(rel);
            dest.Store(v);
            return true;
        }
    }
    return FailZero();
}

// --- modes 4, 0x12: objects of a definition selector --------------------------------------------------

bool Run::Mode04()
{
    uint32_t key = 0;
    if (mode == 4) {
        key = prm.mKey;
    } else {
        int16_t hi = SelfParam(1);
        uint16_t lo = SelfParamU(0);
        key = lo | (static_cast<uint32_t>(static_cast<int32_t>(hi)) << 16);
    }
    void *so = objectFolder->FindObject(key);
    if (!so) return false;
    auto *objectModule = As<ifaces::GscObjectTable>(selfObj->GetObjectModule());
    auto *cont = static_cast<PtrVec<ifaces::cTSObject> *>(
        objectModule->GetObjectsOfDefinition(As<ifaces::NbrPersonData>(so)));
    ifaces::cTSObject **it = nullptr;
    if (dest.Get() == 0) {
        it = cont->first;
    } else {
        it = cont->first;
        while (it != cont->last) {
            ifaces::cTSObject *x = *it;
            int16_t c = dest.Get();
            if (Id(x) == static_cast<uint16_t>(c)) {
                ++it;
                break;
            }
            ++it;
        }
    }
    while (it != cont->last) {
        ifaces::cTSObject *x = *it;
        if (x) {
            if (!Rejects(x)) break;
        }
        ++it;
    }
    uint32_t id = (it == cont->last) ? 0 : Id(*it);
    dest.Store(id);
    return dest.Get() != 0;
}

// --- modes 5, 0x2e..0x33: neighbour manager indices filtered by species -------------------------------

bool Run::Mode05()
{
    uint16_t n = NextIndexS();
    dest.Store(n);
    for (;;) {
        int16_t v = dest.Get();
        if (v == 0) break;
        ifaces::cITSNeighbor *obj = EntryAt(v, 1);
        bool advance = false;
        if (mode != 0x2e) {
            uint16_t st = obj->GetAttribute(kNeighborAttrSpecies);
            switch (mode) {
            case 0x05: advance = st != 0; break;
            case 0x2f: advance = st == 0; break;
            case 0x30: advance = !(st == 1 || st == 2); break;
            case 0x31: advance = st != 1; break;
            case 0x32: advance = st != 2; break;
            case 0x33: advance = st != 3; break;
            default: advance = true; break;
            }
        }
        if (!advance) {
            uint32_t ref = obj->GetPersonDataId();
            ifaces::cTSObject *o2 = objectTable->FindObjectWithGuid(ref);
            if (!o2) break;
            if (!Rejects(o2)) break;
        }
        n = NextIndexS();
        dest.Store(n);
    }
    return dest.Get() != 0;
}

// --- mode 7: scan neighbour manager indices for a matching definition GUID ----------------------------

bool Run::Mode07()
{
    uint16_t n = NextIndexZ();
    dest.Store(n);
    const uint32_t key = prm.mKey;
    auto *so = As<ifaces::cITSObjectSelector>(objectFolder->FindObject(key));
    if (!so) return false;
    ifaces::cITSObjectDefinition *def = so->GetDefinition();
    int32_t type = def->GetField(kDefFieldType);
    for (;;) {
        if (dest.Get() == 0) return false;
        ifaces::cITSNeighbor *e = EntryAt(dest.Get(), 1);
        if (e) {
            auto *x = As<ifaces::cITSObjectSelector>(e->GetPersonData());
            int32_t v = 0;
            if (type == 0x10) {
                if (!x) {
                    v = 0;
                } else {
                    ifaces::cITSObjectDefinition *y = x->GetDefinition();
                    v = y->GetField(kDefFallbackGuid);
                }
            } else {
                if (!x) v = 0;
                else v = static_cast<int32_t>(x->GetGUID());
            }
            if (v == static_cast<int32_t>(key)) return true;
        }
        n = NextIndexS();
        dest.Store(n);
    }
}

// --- mode 8: the objects at the tile of the destination object ----------------------------------------

bool Run::Mode08()
{
    if (dest.Get() == 0) return false;
    ifaces::cTSObject *o = ObjectById(dest.Get());
    if (!o) return false;
    if (o->IsAvailable() == 0) return false;
    if (Flag(o, kFlagDeleted)) return false;
    if (Flag(o, kFlagHidden)) return false;
    if (!bit0 && (Attr8(o, kAttrStateFlags) & 5)) return false;
    if (static_cast<int16_t>(idx) > -1 && Attr16(o, idx) != static_cast<int16_t>(cmpVal)) return false;
    if (o->GetAttribute(kAttrPlacementFlags) & 0x2000) Throw(0x17);

    EdithTilePos pos = ReadTilePos(o);
    cEdithObjectIterator it(&pos);
    while (!it.IsEmpty()) {
        ifaces::cTSObject *cur = it.GetObject();
        int16_t c = dest.Get();
        if (Id(cur) == static_cast<uint16_t>(c)) break;
        it.Advance();
    }
    if (it.IsEmpty()) return false;
    bool again = false;
    do {
        it.Advance();
        if (it.IsEmpty()) {
            EdithTilePos pos2 = ReadTilePos(o);
            it.InitFromTile(&pos2);
        }
        ifaces::cTSObject *cur = it.GetObject();
        int16_t c = dest.Get();
        if (Id(cur) == static_cast<uint16_t>(c)) {
            again = false;
        } else {
            again = true;
            if (!Flag(cur, kFlagDeleted) && !Flag(cur, kFlagHidden)) {
                bool rej = false;
                if (!bit0 && (Attr8(cur, kAttrStateFlags) & 5)) rej = true;
                if (!rej && static_cast<int16_t>(idx) > -1 && Attr16(cur, idx) != static_cast<int16_t>(cmpVal)) {
                    rej = true;
                }
                if (!rej) {
                    EdithTilePos a = ReadTilePos(cur);
                    EdithTilePos b = ReadTilePos(o);
                    if (a == b) again = false;
                }
            }
        }
    } while (again);
    uint16_t id = Id(it.GetObject());
    dest.Store(id);
    return true;
}

// --- modes 9 and 0x22: neighbour tiles of a target object ---------------------------------------------

bool Run::Mode09()
{
    ifaces::cTSObject *cmpObj = ObjectById(dest.Get());
    const uint32_t k = prm.mLocalIndex;
    const uint32_t count = frame->GetLocalCount();
    if (k >= count) Throw(8);
    int16_t id = static_cast<int16_t>(frame->GetLocal(static_cast<int32_t>(k)));
    ifaces::cTSObject *o = ObjectById(id);
    if (!o) Throw(0xa);
    if (Flagged(o)) Throw(0x17);
    uint8_t a3[4]{};
    o->GetTileBytes(a3);

    uint8_t bl = 0;
    uint8_t bh = 0;
    bool first = false;
    if (!cmpObj) {
        first = true;
        bl = 1;
        bh = 0;
    } else {
        first = false;
        uint8_t b3[4]{};
        const uint8_t *q = cmpObj->GetTileBytes(b3);
        bl = static_cast<uint8_t>(q[0] - a3[0]);
        bh = static_cast<uint8_t>(q[1] - a3[1]);
    }
    for (;;) {
        if (!first) {
            if (!Rotate4(bl, bh)) return false;
        }
        first = false;
        uint8_t pos[3] = {static_cast<uint8_t>(a3[0] + bl), static_cast<uint8_t>(a3[1] + bh), a3[2]};
        nTSWorld::WorldTile tile = WorldTileFromPos(pos);
        nTSWorld::cIWorldDB *service = TileService();
        if (!service->IsInside(&tile)) continue;
        ifaces::cTSObject *cand = worldobjects::LastObjectOnTile(&tile, 0);
        if (!cand) continue;
        int16_t lo = static_cast<int16_t>(o->GetOwnerId());
        int16_t lc = static_cast<int16_t>(cand->GetOwnerId());
        if (lc != lo) continue;
        uint16_t cid = Id(cand);
        dest.Store(cid);
        return true;
    }
}

bool Run::Mode22()
{
    ifaces::cTSObject *cmpObj = ObjectById(dest.Get());
    const uint32_t k = prm.mLocalIndex;
    const uint32_t count = frame->GetLocalCount();
    if (k >= count) Throw(8);
    int16_t id = static_cast<int16_t>(frame->GetLocal(static_cast<int32_t>(k)));
    ifaces::cTSObject *o = ObjectById(id);
    if (!o) Throw(0xa);
    if (Flagged(o)) Throw(0x17);
    uint8_t a3[4]{};
    o->GetTileBytes(a3);

    uint8_t bl = 0;
    uint8_t bh = 0;
    bool first = false;
    if (!cmpObj) {
        first = true;
        bl = 0;
        bh = 1;
    } else {
        first = false;
        EdithTilePos b3{};
        cmpObj->GetTileBytes(b3.mBytes);
        nTSWorld::WorldTile tile = WorldTileFromPos(b3.mBytes);
        nTSWorld::cIWorldDB *service = TileService();
        if (service->IsInside(&tile)) {
            cEdithObjectIterator it(&b3);
            while (!it.IsEmpty()) {
                ifaces::cTSObject *cur = it.GetObject();
                int16_t c = dest.Get();
                if (Id(cur) == static_cast<uint16_t>(c)) break;
                it.Advance();
            }
            if (!it.IsEmpty()) {
                it.Advance();
                if (!it.IsEmpty()) {
                    for (;;) {
                        ifaces::cTSObject *cur = it.GetObject();
                        uint16_t oid = Id(o);
                        uint16_t cid = Id(cur);
                        if (cid != oid && !Flag(cur, kFlagDeleted) && !Flag(cur, kFlagHidden)) {
                            uint16_t nid = Id(cur);
                            dest.Store(nid);
                            return true;
                        }
                        it.Advance();
                        if (it.IsEmpty()) break;
                    }
                }
            }
        }
        bh = static_cast<uint8_t>(b3.mBytes[0] - a3[0]);
        bl = static_cast<uint8_t>(b3.mBytes[1] - a3[1]);
    }
    for (;;) {
        if (!first) {
            if (!Rotate8(bh, bl)) return false;
        }
        first = false;
        uint8_t pos[3] = {static_cast<uint8_t>(a3[0] + bh), static_cast<uint8_t>(a3[1] + bl), a3[2]};
        nTSWorld::WorldTile tile = WorldTileFromPos(pos);
        nTSWorld::cIWorldDB *service = TileService();
        if (!service->IsInside(&tile)) continue;
        ifaces::cTSObject *cand = worldobjects::FirstObjectOnTile(&tile, 0);
        if (!cand) continue;
        int16_t lo = static_cast<int16_t>(o->GetOwnerId());
        int16_t lc = static_cast<int16_t>(cand->GetOwnerId());
        if (lc != lo) continue;
        uint16_t oid = Id(o);
        uint16_t cid = Id(cand);
        if (cid == oid) {
            // The tile's own object: step to the next unflagged object in its list.
            EdithTilePos candPos{};
            cand->GetTileBytes(candPos.mBytes);
            cEdithObjectIterator it(&candPos);
            while (!it.IsEmpty()) {
                ifaces::cTSObject *cur = it.GetObject();
                uint16_t a = Id(cur);
                uint16_t b = Id(cand);
                if (a == b) break;
                it.Advance();
            }
            cand = nullptr;
            if (!it.IsEmpty()) {
                it.Advance();
                if (!it.IsEmpty()) {
                    for (;;) {
                        ifaces::cTSObject *cur = it.GetObject();
                        if (!Flag(cur, kFlagDeleted) && !Flag(cur, kFlagHidden)) break;
                        it.Advance();
                        if (it.IsEmpty()) break;
                    }
                    if (!it.IsEmpty()) cand = it.GetObject();
                }
            }
        }
        if (!cand) continue;
        uint16_t nid = Id(cand);
        dest.Store(nid);
        return true;
    }
}

// --- mode 0x0b: next neighbourhood lot key ------------------------------------------------------------

bool Run::Mode0B()
{
    auto *neighborhood = As<ifaces::cITSNeighborhood>(self->mGlobals->GetNeighborhood());
    auto *groupData = As<cITSNeighborhoodGroupData>(neighborhood->GetGroupData());
    int16_t g = dest.Get();
    uint16_t v = static_cast<uint16_t>(groupData->NextKey(static_cast<int32_t>(g)));
    dest.Store(v);
    return dest.Get() != 0;
}

// --- modes 0x0d and 0x18: person nearby-object queries (cITSPerson slots 25 and 26) -------------------

bool Run::Mode0D()
{
    AutoRef<ifaces::GscObjectTable> world(As<ifaces::GscObjectTable>(selfObj->GetObjectModule()));
    AutoRef<ifaces::cTSObject> so(As<ifaces::cTSObject>(world->FindObject(static_cast<int32_t>(self->mTemps[0]))));
    if (!so) Throw(0x17);
    AutoRef<PersonNearbyView> walker;
    so->QueryInterface(kIidPerson, walker.Reset()); // result is not checked
    if (!walker) Throw(0x1c);
    float distance = 0.0f;
    float relativeAngle = 0.0f;
    for (;;) {
        dest.ClampInPlace();
        const bool found = walker->GetNextNearbyObject(dest.mTarget, &distance, &relativeAngle);
        dest.CheckInPlace();
        if (!found) return false;
        int16_t c = dest.Get();
        if (c == 0) break;
        ifaces::cTSObject *o = ObjectById(c);
        if (!o) return false;
        if (!Rejects(o)) break;
    }
    self->mTemps[4] = static_cast<int16_t>(static_cast<int32_t>(distance));
    self->mTemps[5] = worldmath::AngleToFacing(relativeAngle); // 0x7dcfe0
    return true;
}

bool Run::Mode18()
{
    AutoRef<PersonNearbyView> walker;
    selfObj->QueryInterface(kIidPerson, walker.Reset()); // QueryInterface on the object itself
    if (!walker) Throw(0x1c);
    const uint32_t radius = static_cast<uint16_t>(self->mTemps[0]);
    for (;;) {
        dest.ClampInPlace();
        const bool found = walker->GetNextObjectInRadius(dest.mTarget, radius) != 0;
        dest.CheckInPlace();
        if (!found) return false;
        int16_t c = dest.Get();
        if (c == 0) return true;
        ifaces::cTSObject *o = ObjectById(c);
        if (!o) return false;
        if (!Rejects(o)) return true;
    }
}

// --- mode 0x0e: person's first object by definition GUID ----------------------------------------------

bool Run::Mode0E()
{
    AutoRef<ifaces::GscObjectTable> world(As<ifaces::GscObjectTable>(selfObj->GetObjectModule()));
    int16_t g = dest.Get();
    AutoRef<ifaces::cTSObject> so(As<ifaces::cTSObject>(world->FindObject(static_cast<int32_t>(g))));
    AutoRef<ifaces::cITSPerson> person;
    // ORIGINAL-BUG: 0x5a12c0 does not null-check FindObject before calling QueryInterface.
    so->QueryInterface(kIidPerson, person.Reset()); // result is not checked
    if (!person) Throw(0x1c);
    ifaces::cTSObject *z = person->GetSimObject();
    if (Flagged(z)) Throw(0x17);
    int16_t hi = static_cast<int16_t>(person->GetPersonData(kPersonDataGuidHigh, 1));
    uint16_t lo = person->GetPersonData(kPersonDataGuidLow, 1);
    uint32_t key = lo | (static_cast<uint32_t>(static_cast<int32_t>(hi)) << 16);
    void *sobj = objectFolder->FindObject(key);
    if (!sobj) return false;
    auto *objectModule = As<ifaces::GscObjectTable>(selfObj->GetObjectModule());
    auto *cont = static_cast<PtrVec<ifaces::cTSObject> *>(
        objectModule->GetObjectsOfDefinition(As<ifaces::NbrPersonData>(sobj)));
    ifaces::cTSObject **it = cont->first;
    uint32_t id = (it == cont->last) ? 0 : Id(*it);
    dest.Store(id);
    return true;
}

// --- mode 0x0f: neighbour's first unflagged object by definition GUID ---------------------------------

bool Run::Mode0F()
{
    int16_t g = dest.Get();
    ifaces::cITSNeighbor *o = EntryAt(g, 1);
    if (!o) Throw(0x37);
    int16_t hi = static_cast<int16_t>(o->GetAttribute(kNeighborAttrGuidHigh));
    uint16_t lo = o->GetAttribute(kNeighborAttrGuidLow);
    uint32_t key = lo | (static_cast<uint32_t>(static_cast<int32_t>(hi)) << 16);
    void *sobj = objectFolder->FindObject(key);
    if (!sobj) return false;
    auto *objectModule = As<ifaces::GscObjectTable>(selfObj->GetObjectModule());
    auto *cont = static_cast<PtrVec<ifaces::cTSObject> *>(
        objectModule->GetObjectsOfDefinition(As<ifaces::NbrPersonData>(sobj)));
    ifaces::cTSObject **it = cont->first;
    while (it != cont->last) {
        ifaces::cTSObject *x = *it;
        if (!Flagged(x)) break;
        ++it;
    }
    uint32_t id = (it == cont->last) ? 0 : Id(*it);
    dest.Store(id);
    return true;
}

// --- mode 0x10: objects in the object module's slot-47 vector -----------------------------------------

bool Run::Mode10()
{
    auto *objectModule = As<ObjectModuleExtraView>(selfObj->GetObjectModule());
    auto *cont = static_cast<PtrVec<ifaces::cTSObject> *>(objectModule->GetKind0dAnd12Objects());
    ifaces::cTSObject **it = nullptr;
    if (dest.Get() == 0) {
        it = cont->first;
    } else {
        it = cont->first;
        while (it != cont->last) {
            ifaces::cTSObject *x = *it;
            int16_t c = dest.Get();
            if (Id(x) == static_cast<uint16_t>(c)) {
                ++it;
                break;
            }
            ++it;
        }
    }
    while (it != cont->last) {
        ifaces::cTSObject *x = *it;
        if (!Flagged(x)) break;
        ++it;
    }
    uint32_t id = (it == cont->last) ? 0 : Id(*it);
    dest.Store(id);
    return dest.Get() != 0;
}

// --- mode 0x11: neighbours of a given family id -------------------------------------------------------

bool Run::Mode11()
{
    uint16_t n = NextIndexZ();
    dest.Store(n);
    ifaces::cITSNeighbor *o = EntryAt(dest.Get(), 1);
    const uint16_t t = SelfParamU(0);
    for (;;) {
        if (dest.Get() == 0) return false;
        uint16_t u = o->GetAttribute(kNeighborAttrFamily);
        const bool differ = t != u;
        uint32_t ref = o->GetPersonDataId();
        ifaces::cTSObject *p = objectTable->FindObjectWithGuid(ref);
        bool stop;
        if (!differ && p != nullptr) stop = Rejects(p);
        else stop = differ;
        if (!stop) return true;
        n = NextIndexS();
        dest.Store(n);
        o = EntryAt(dest.Get(), 1);
    }
}

// --- modes 0x13 and 0x14: forward and backward over an object group's member ids ----------------------

bool Run::Mode13()
{
    ifaces::cTSObject *so = ObjectById(self->mTemps[0]);
    if (!so || Flagged(so)) return FailZero();
    int32_t k = so->GetGroupIndex();
    if (k < 0) return false;
    ifaces::cITSObjectGroup *group = objectTable->GetObjectGroup(static_cast<uint32_t>(k));
    if (!group) return false;
    if (group->GetMemberCount() == 0) return false;
    int32_t j = 0;
    uint16_t found = 0;
    bool haveFound = false;
    if (dest.Get() == 0) {
        int32_t n = group->GetMemberCount();
        if (n > 0) {
            for (;;) {
                uint16_t id = static_cast<uint16_t>(group->GetMemberId(static_cast<uint32_t>(j)));
                ifaces::cTSObject *o = ObjectById(static_cast<int16_t>(id));
                if (o && !Flagged(o)) {
                    found = id;
                    haveFound = true;
                    break;
                }
                ++j;
                if (!(j < group->GetMemberCount())) break;
            }
        }
    } else {
        int32_t n = group->GetMemberCount();
        if (n > 0) {
            for (;;) {
                uint16_t id = static_cast<uint16_t>(group->GetMemberId(static_cast<uint32_t>(j)));
                int16_t c = dest.Get();
                if (id == static_cast<uint16_t>(c)) {
                    dest.Store(0);
                    ++j;
                    if (!(j < group->GetMemberCount())) break;
                    for (;;) {
                        uint16_t id2 = static_cast<uint16_t>(group->GetMemberId(static_cast<uint32_t>(j)));
                        ifaces::cTSObject *o = ObjectById(static_cast<int16_t>(id2));
                        if (o && !Flagged(o)) {
                            found = id2;
                            haveFound = true;
                            break;
                        }
                        ++j;
                        if (!(j < group->GetMemberCount())) break;
                    }
                    break;
                }
                ++j;
                if (!(j < group->GetMemberCount())) break;
            }
        }
    }
    if (haveFound) dest.Store(found);
    return dest.Get() != 0;
}

bool Run::Mode14()
{
    ifaces::cTSObject *so = ObjectById(self->mTemps[0]);
    if (!so) return FailZero();
    int32_t k = so->GetGroupIndex();
    if (k < 0) return false;
    ifaces::cITSObjectGroup *group = objectTable->GetObjectGroup(static_cast<uint32_t>(k));
    if (!group) return false;
    if (group->GetMemberCount() == 0) return false;
    uint16_t found = 0;
    bool haveFound = false;
    if (dest.Get() == 0) {
        int32_t i = group->GetMemberCount() - 1;
        while (i >= 0) {
            uint16_t id = static_cast<uint16_t>(group->GetMemberId(static_cast<uint32_t>(i)));
            ifaces::cTSObject *o = ObjectById(static_cast<int16_t>(id));
            if (o && !Flagged(o)) {
                found = id;
                haveFound = true;
                break;
            }
            --i;
        }
    } else {
        int32_t i = group->GetMemberCount() - 1;
        bool at = false;
        while (i >= 0) {
            uint16_t id = static_cast<uint16_t>(group->GetMemberId(static_cast<uint32_t>(i)));
            int16_t c = dest.Get();
            if (id == static_cast<uint16_t>(c)) {
                at = true;
                break;
            }
            --i;
        }
        if (at) {
            dest.Store(0);
            // ORIGINAL-BUG: 0x5a12c0 mode 0x14 restarts backward scan at i - 2 after finding the current id
            // at index i, skipping i - 1 and potentially calling GetMemberId(-1).
            i -= 1;
            if (i >= 0) {
                for (;;) {
                    int32_t j = i - 1;
                    i = j;
                    uint16_t id = static_cast<uint16_t>(group->GetMemberId(static_cast<uint32_t>(j)));
                    ifaces::cTSObject *o = ObjectById(static_cast<int16_t>(id));
                    if (o && !Flagged(o)) {
                        found = id;
                        haveFound = true;
                        break;
                    }
                    if (!(i >= 0)) break;
                }
            }
        }
    }
    if (haveFound) dest.Store(found);
    return dest.Get() != 0;
}

// --- mode 0x15: parents of a neighbour (family ties 0 and 1) ------------------------------------------

bool Run::Mode15()
{
    bool flagA = false;
    int16_t t = SelfParam(0);
    ifaces::cITSNeighbor *o = EntryAt(t, 1);
    if (!o) Throw(0x77);
    uint16_t id = o->GetId();
    auto *familyRel = As<cITSFamilyRelationship>(familyRelArray->GetRelationship(id));
    if (!familyRel) return flagA;
    uint16_t parentA = 0;
    uint16_t parentB = 0;
    bool ok0 = familyRel->GetTie(kFamilyTieMother, &parentA);
    bool ok1 = familyRel->GetTie(kFamilyTieFather, &parentB);
    if (ok0) {
        ifaces::cITSNeighbor *r = EntryAt(static_cast<int32_t>(parentA), 0);
        ok0 = r != nullptr;
    }
    if (ok1) {
        ifaces::cITSNeighbor *r = EntryAt(static_cast<int32_t>(parentB), 0);
        ok1 = r != nullptr;
    }
    flagA = ok1;
    int16_t c = dest.Get();
    if (c == static_cast<int32_t>(parentA)) {
        dest.Store(parentB);
    } else if (dest.Get() == static_cast<int32_t>(parentB) && dest.Get() != 0) {
        dest.Store(0);
        flagA = false;
    } else {
        dest.Store(parentA);
        flagA = ok0;
    }
    return flagA;
}

// --- modes 0x16, 0x17: siblings or children of a neighbour --------------------------------------------

bool Run::Mode16(bool siblings)
{
    int16_t t = SelfParam(0);
    ifaces::cITSNeighbor *o = EntryAt(t, 1);
    if (!o) Throw(0x77);
    uint16_t id = o->GetId();
    auto *familyRel = As<cITSFamilyRelationship>(familyRelArray->GetRelationship(id));
    if (!familyRel) return FailZero();
    SimIdVector ids;
    bool ok = siblings ? familyRel->GetSiblings(&ids) : familyRel->GetChildren(&ids);
    if (!ok) return FailZero();
    const uint32_t count = static_cast<uint32_t>(ids.size());
    uint32_t sel = count;
    uint32_t j = 0;
    bool foundCur = false;
    if (count != 0) {
        for (;;) {
            int16_t c = dest.Get();
            if (static_cast<int32_t>(c) == static_cast<int32_t>(ids[j])) {
                int16_t c2 = dest.Get();
                ifaces::cITSNeighbor *r = EntryAt(c2, 0);
                if (r) {
                    foundCur = true;
                    break;
                }
            }
            ++j;
            if (!(j < count)) break;
        }
    }
    if (!foundCur) j = 0xffffffffu;
    ++j;
    if (j < count) {
        for (;;) {
            ifaces::cITSNeighbor *r = EntryAt(static_cast<int32_t>(static_cast<uint32_t>(ids[j])), 0);
            if (r) {
                sel = j;
                break;
            }
            ++j;
            if (!(j < count)) break;
        }
    }
    if (sel >= count) {
        dest.Store(0);
        return false;
    }
    dest.Store(ids[sel]);
    return true;
}

// --- modes 0x1a, 0x1d, 0x1e: stack-object existence / person checks -----------------------------------

bool Run::Mode1A()
{
    int16_t id = static_cast<int16_t>(frame->GetStackObjectId());
    ifaces::cTSObject *o = ObjectById(id);
    if (!o) return false;
    if (Flag(o, kFlagDeleted)) return false;
    return !Flag(o, kFlagHidden);
}

bool Run::Mode1D()
{
    int16_t id = static_cast<int16_t>(frame->GetStackObjectId());
    ifaces::cITSNeighbor *e = EntryAt(id, 0);
    return e != nullptr;
}

bool Run::Mode1E()
{
    int16_t id = static_cast<int16_t>(frame->GetStackObjectId());
    ifaces::cTSObject *o = ObjectById(id);
    if (!o) return false;
    if (Flag(o, kFlagDeleted)) return false;
    if (Flag(o, kFlagHidden)) return false;
    AutoRef<cIGZUnknown> r;
    return o->QueryInterface(kIidPerson, r.Reset()) != 0;
}

// --- modes 0x1c, 0x23, 0x24, 0x27: neighbour scans guided by a relationship table ---------------------

bool Run::Mode1C()
{
    int16_t t = SelfParam(0);
    ifaces::cITSNeighbor *o = EntryAt(t, 1);
    if (!o) Throw(0x77);
    uint16_t id = o->GetId();
    ifaces::cITSNeighbor *e = EntryAt(static_cast<int16_t>(id), 1);
    auto *relTable = As<ifaces::cITSRelationshipTable>(e->GetRelationshipTable());
    if (!relTable) Throw(0x68);
    uint16_t n = NextIndexZ();
    dest.Store(n);
    for (;;) {
        if (dest.Get() == 0) return false;
        ifaces::cITSNeighbor *e2 = EntryAt(dest.Get(), 1);
        if (e2) {
            int16_t c2 = dest.Get();
            uint32_t r = relTable->GetValue(static_cast<uint32_t>(static_cast<int32_t>(c2)), 3);
            if (r != 0) return true;
        }
        n = NextIndexS();
        dest.Store(n);
    }
}

bool Run::Mode23()
{
    int16_t t = SelfParam(0);
    ifaces::cITSNeighbor *o = EntryAt(t, 1);
    const uint16_t k = SelfParamU(1);
    if (!o) Throw(0x77);
    uint16_t id = o->GetId();
    ifaces::cITSNeighbor *e = EntryAt(static_cast<int16_t>(id), 1);
    auto *relTable = As<ifaces::cITSRelationshipTable>(e->GetRelationshipTable());
    if (!relTable) Throw(0x68);
    uint16_t n = NextIndexZ();
    dest.Store(n);
    for (;;) {
        if (dest.Get() == 0) return false;
        ifaces::cITSNeighbor *e2 = EntryAt(dest.Get(), 1);
        if (e2) {
            int16_t c2 = dest.Get();
            uint32_t has = relTable->GetValueCount(static_cast<uint32_t>(static_cast<int32_t>(c2)));
            if (has != 0) {
                int16_t c3 = dest.Get();
                int16_t v = static_cast<int16_t>(relTable->GetValue(static_cast<uint32_t>(static_cast<int32_t>(c3)), 0));
                if (v > static_cast<int16_t>(k)) return true;
            }
        }
        n = NextIndexS();
        dest.Store(n);
    }
}

bool Run::Mode24()
{
    int16_t t = SelfParam(0);
    ifaces::cITSNeighbor *o = EntryAt(t, 1);
    if (!o) Throw(0x77);
    uint16_t id = o->GetId();
    ifaces::cITSNeighbor *e = EntryAt(static_cast<int16_t>(id), 1);
    auto *relTable = As<ifaces::cITSRelationshipTable>(e->GetRelationshipTable());
    if (!relTable) Throw(0x68);
    uint16_t n = NextIndexZ();
    dest.Store(n);
    for (;;) {
        if (dest.Get() == 0) return false;
        ifaces::cITSNeighbor *e2 = EntryAt(dest.Get(), 1);
        if (e2) {
            int16_t c2 = dest.Get();
            uint32_t m = relTable->GetValue(static_cast<uint32_t>(static_cast<int32_t>(c2)), 1);
            int16_t mask = SelfParam(1);
            if ((m & static_cast<uint32_t>(static_cast<int32_t>(mask))) != 0) return true;
        }
        n = NextIndexS();
        dest.Store(n);
    }
}

bool Run::Mode27()
{
    int16_t t = SelfParam(0);
    ifaces::cITSNeighbor *o = EntryAt(t, 1);
    if (!o) Throw(0x77);
    auto *relTable = As<ifaces::cITSRelationshipTable>(o->GetRelationshipTable());
    if (!relTable) Throw(0x68);
    uint16_t n = NextIndexZ();
    dest.Store(n);
    for (;;) {
        if (dest.Get() == 0) return false;
        ifaces::cITSNeighbor *p = EntryAt(dest.Get(), 1);
        if (!p) return true;
        int16_t c = dest.Get();
        uint16_t q = o->GetId();
        // The entry that is the anchor itself, or one whose record has bit 15 set, is stepped over.
        if (static_cast<int16_t>(c) != static_cast<int16_t>(q)) {
            int16_t c3 = dest.Get();
            uint32_t s = relTable->GetValue(static_cast<uint32_t>(static_cast<int32_t>(c3)), 1);
            if (!(s & 0x8000)) {
                uint32_t ref = p->GetPersonDataId();
                ifaces::cTSObject *r = objectTable->FindObjectWithGuid(ref);
                if (!r) return true;
                if (!Rejects(r)) return true;
            }
        }
        n = NextIndexS();
        dest.Store(n);
    }
}

// --- mode 0x1f: spouse of a neighbour (family tie 2) --------------------------------------------------

bool Run::Mode1F()
{
    int16_t t = SelfParam(0);
    ifaces::cITSNeighbor *o = EntryAt(t, 1);
    if (!o) Throw(0x77);
    uint16_t id = o->GetId();
    auto *familyRel = As<cITSFamilyRelationship>(familyRelArray->GetRelationship(id));
    if (!familyRel) return false;
    uint16_t spouseId = 0;
    if (!familyRel->GetTie(kFamilyTieSpouse, &spouseId)) return false;
    ifaces::cITSNeighbor *r = EntryAt(static_cast<int32_t>(spouseId), 0);
    if (!r) return false;
    dest.Store(spouseId);
    return true;
}

// --- mode 0x20: relationship table walk on stack object -----------------------------------------------

bool Run::Mode20()
{
    ifaces::cTSObject *so = ObjectById(self->mTemps[0]);
    if (!so) return false;
    if (Flagged(so)) Throw(0x17);
    auto *useCounters = As<ifaces::cITSRelationshipTable>(so->GetUseCounters());
    if (!useCounters) return false;
    uint16_t v = 0;
    if (dest.Get() < 1) {
        v = static_cast<uint16_t>(useCounters->GetFirstPerson());
    } else {
        v = static_cast<uint16_t>(useCounters->GetNextPerson(static_cast<uint32_t>(static_cast<uint16_t>(dest.Get()))));
    }
    dest.Store(v);
    for (;;) {
        const int16_t cur = dest.Get();
        if (cur == -1) break;
        uint32_t cnt = useCounters->GetValueCount(static_cast<uint32_t>(static_cast<uint16_t>(dest.Get())));
        if (cnt > 1) {
            uint32_t u = useCounters->GetValue(static_cast<uint32_t>(static_cast<uint16_t>(dest.Get())), 1);
            if (u >= static_cast<uint32_t>(static_cast<int32_t>(self->mTemps[1]))) break;
        }
        v = static_cast<uint16_t>(useCounters->GetNextPerson(static_cast<uint32_t>(static_cast<uint16_t>(dest.Get()))));
        dest.Store(v);
    }
    return dest.Get() != -1;
}

// --- mode 0x26: scan object folder selectors by definition fields 0x4b / 0x4c -------------------------

bool Run::Mode26()
{
    const int32_t a = SelfParam(0);
    const int32_t b = SelfParam(1);
    const int32_t count = objectFolder->GetObjectCount();
    int32_t i = std::max<int32_t>(dest.Get(), 0);
    for (; i < count; ++i) {
        auto *selector = As<ifaces::cITSObjectSelector>(objectFolder->GetObjectAt(i));
        if (selector) {
            ifaces::cITSObjectDefinition *def = selector->GetDefinition();
            if (def) {
                int32_t x = def->GetField(kDefSelectorCategory);
                int32_t y = def->GetField(kDefSelectorSubCategory);
                bool accept = false;
                if (a < 0) accept = true;
                else if (x == a) {
                    if (b < 0) accept = true;
                    else if (y == b) accept = true;
                }
                if (accept) {
                    uint32_t v = selector->GetGUID();
                    dest.Store(static_cast<uint16_t>(i + 1));
                    selfObj->SetArgument(2, v);
                    selfObj->SetArgument(3, static_cast<uint32_t>(static_cast<int32_t>(v) >> 16));
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace

// 0x5a12c0
uint32_t SetToNextObject::SetToNext(void *frame, const void *param)
{
    Run run(this, As<ifaces::cTSTreeStackElem>(frame), static_cast<const SetToNextParam *>(param));
    return run.Execute() ? 1 : 0;
}
