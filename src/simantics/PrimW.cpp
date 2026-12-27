#include "simantics/PrimW.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSInventory.h"
#include "ifaces/cITSInventoryToken.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "gz/PadSlots.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"

#include <cstddef>
#include <cstring>

namespace {

#pragma pack(push, 1)
struct ManageInventoryParam {
    const void *mVptr;    // +0x00
    uint8_t mSelector;    // +0x04 bits 0..2 kind, bit 3 mode, bits 4..5/4..6 number/type, bit 7 flag
    uint8_t mScopeA;      // +0x05
    uint16_t mIdA;        // +0x06
    uint8_t mOpcode;      // +0x08
    union {
        uint32_t mToken; // +0x09
        struct {
            uint8_t mPadBeforeScopeD;
            uint8_t mScopeD; // +0x0a (also second selector byte)
            uint16_t mIdD;   // +0x0b
        };
    };
    uint8_t mCategory;    // +0x0d
    uint8_t mScopeB;      // +0x0e
    uint16_t mIdB;        // +0x0f
    uint8_t mScopeC;      // +0x11
    uint16_t mIdC;        // +0x12
};
#pragma pack(pop)
static_assert(offsetof(ManageInventoryParam, mToken) == 0x09, "ManageInventoryParam layout");
static_assert(offsetof(ManageInventoryParam, mScopeD) == 0x0a, "ManageInventoryParam layout");
static_assert(offsetof(ManageInventoryParam, mCategory) == 0x0d, "ManageInventoryParam layout");
static_assert(offsetof(ManageInventoryParam, mScopeB) == 0x0e, "ManageInventoryParam layout");
static_assert(offsetof(ManageInventoryParam, mScopeC) == 0x11, "ManageInventoryParam layout");

[[noreturn]] inline void Raise(int16_t code)
{
    throw code;
}

// The small parameter accessors the original calls (0x57e7a0, 0x57e7d0, 0x57e540): two 5-bit numbers and a 3-bit
// type spread over byte +4 and byte +0xd.
inline uint16_t NumberA(const ManageInventoryParam &p)
{
    return static_cast<uint16_t>(((p.mCategory & 3) << 3) | ((p.mSelector >> 4) & 3));
}

inline uint16_t NumberB(const ManageInventoryParam &p)
{
    return static_cast<uint16_t>((p.mCategory >> 2) & 0x1f);
}

inline uint8_t TypeBits(const ManageInventoryParam &p)
{
    return static_cast<uint8_t>((p.mSelector >> 4) & 7);
}

// A reference the original keeps in its frame. While the frame is in the state that has an unwind action, a throw
// releases it (0x145d50); the explicit releases the code writes out move the frame to a state without one.
struct Held {
    RZAutoRef mRef{nullptr};
    bool mArmed = false;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held() noexcept
    {
        if (mArmed) mRef.ReleaseUnguarded();
    }
    // The explicit release (null check, then slot 2).
    void ReleaseNow()
    {
        mArmed = false;
        if (mRef.mObject) As<cIGZUnknown>(mRef.mObject)->Release();
    }
};

// cITSInventory (src/ts/cTSInventory.h), with the argument widths Prim33 (0x598ac0) pushes.
struct InventoryViewThrough16 : padslots::PadAfter<cIGZUnknown, 13> {
    virtual int16_t CreateToken(uint32_t token, uint32_t a, uint32_t b) = 0; // slot 16
};
struct InventoryViewThrough21 : padslots::PadAfter<InventoryViewThrough16, 3> {
    virtual uint8_t RemoveTokenAt(uint32_t index) = 0;                           // slot 20
    virtual void TokenAt(uint32_t *out, uint32_t index) = 0;                   // slot 21
};
struct InventoryViewThrough24 : padslots::PadAfter<InventoryViewThrough21, 2> {
    virtual void FindTokenByFlags(uint32_t *out, uint32_t r, uint32_t a, uint32_t b, uint32_t flagBit, uint32_t zero) = 0; // slot 24
};
struct InventoryViewThrough31 : padslots::PadAfter<InventoryViewThrough24, 5> {
    virtual uint32_t CountTokens(uint32_t a, uint32_t b, uint32_t zero) = 0;   // slot 30
    virtual uint32_t TokenCount() = 0;                                        // slot 31
};
struct InventoryViewThrough39 : padslots::PadAfter<InventoryViewThrough31, 1> {
    virtual uint8_t AddEntryCount(uint32_t token, uint32_t cat, uint32_t type, uint32_t count) = 0; // slot 33
    virtual uint8_t RemoveEntryCount(uint32_t token, uint32_t cat, uint32_t count) = 0;                // slot 34
    virtual uint8_t RemoveEntry(uint32_t token, uint32_t cat) = 0;                                // slot 35
    virtual uint8_t RemoveEntryAt(uint32_t position) = 0;                                           // slot 36
    virtual void FindEntry(uint32_t *out, uint32_t token, uint32_t cat) = 0;                       // slot 37
    virtual void FindEntryByKey(uint32_t *out, uint32_t cat, uint32_t index) = 0;                       // slot 38
    virtual void EntryAt(uint32_t *out, uint32_t index) = 0;                                      // slot 39
};
struct InventoryViewThrough46 : padslots::PadAfter<InventoryViewThrough39, 6> {
    virtual int32_t GetOwnerGroup() = 0;                                                             // slot 46
};
struct InventoryView : padslots::PadAfter<InventoryViewThrough46, 1> {
    virtual uint8_t TransferToken(void *target, int32_t index, uint32_t a, uint32_t b) = 0;          // slot 48
    virtual uint8_t MergeEntryFrom(void *target, int32_t index) = 0;                                  // slot 49
};

// cITSInventoryToken (src/ts/cTSInventory.h). Slot 21 takes one argument (the property's index): the other two
// declared here are the trailing arguments of the enclosing AddEntryCount call, which the original pushes first.
struct InventoryTokenViewThrough21 : padslots::PadAfter<cIGZUnknown, 16> {
    virtual uint8_t PopProperty(uint16_t *out) = 0;                                                   // slot 19
    virtual void AddProperty(uint32_t value) = 0;                                                     // slot 20
    virtual uint16_t GetProperty(uint32_t one, uint32_t a, uint32_t b) = 0;                           // slot 21 (3 args)
};
struct InventoryTokenViewThrough24 : padslots::PadAfter<InventoryTokenViewThrough21, 2> {
    virtual void PropertyAt(const uint16_t **out, uint32_t index) = 0;                           // slot 24
};
struct InventoryTokenViewThrough26 : padslots::PadAfter<InventoryTokenViewThrough24, 1> {
    virtual const uint16_t *const *PropertiesEnd(uint32_t *hidden) = 0;                             // slot 26
};
struct InventoryTokenView : padslots::PadAfter<InventoryTokenViewThrough26, 2> {
    virtual void CopyFrom(void *other) = 0;                                                          // slot 29
};

// cITSInventoryToken again, for opcodes 1 and 3. Slot 6 takes no argument and slot 21 one: the rest belongs to the
// enclosing call here too.
struct InventoryEntryViewThrough6 : padslots::PadAfter<cIGZUnknown, 3> {
    virtual uint32_t GetGuid(uint32_t v) = 0; // slot 6
};
struct InventoryEntryView : padslots::PadAfter<InventoryEntryViewThrough6, 14> {
    virtual uint16_t GetProperty(uint32_t one, uint32_t a) = 0; // slot 21 (2 args)
};

// cEdithObjectModule slots 87 and 88: an object put away as records of the inventory's group, and an object made from
// such records again.
struct ObjectModuleRecordsView : padslots::PadAfter<cIGZUnknown, 84> {
    virtual int32_t StoreObjectRecords(uint32_t objId, uint32_t ownerGroup, uint32_t zero, uint32_t isNew) = 0; // slot 87
    virtual int16_t LoadObjectFromRecords(int32_t what, uint32_t ownerGroup, uint32_t zero, uint16_t *block) = 0;   // slot 88
};

// cTSTreeStackElem slot 13.
struct FrameStackObjectView : padslots::PadAfter<cIGZUnknown, 10> {
    virtual void SetStackObjectId(uint32_t id) = 0; // slot 13
};

// cITSObjectDefinition slot 3; field 9 is the object type (opcode 0x11).
struct ObjectDefinitionView : padslots::PadAfter<cIGZUnknown, 0> {
    virtual int32_t GetField(uint32_t arg) = 0; // slot 3
};

// cITSObjectSelector slots 4 and 27: the definition's data, and the selector of its multi-tile master.
struct SelectorDefinitionView : padslots::PadAfter<cIGZUnknown, 1> {
    virtual ObjectDefinitionView *GetDefinition() = 0; // slot 4
};

struct SelectorMasterView : padslots::PadAfter<cIGZUnknown, 24> {
    virtual SelectorDefinitionView *GetMaster() = 0; // slot 27
};

// An iterator getter (begin/end): the hidden result slot is a local, the value is read through the returned pointer.
inline uint32_t IterBegin(ifaces::cITSInventory *inv, bool mode1)
{
    uint32_t hidden = 0;
    return *static_cast<const uint32_t *>(mode1 ? inv->EntriesBegin(&hidden) : inv->TokensBegin(&hidden));
}

inline uint32_t IterEnd(ifaces::cITSInventory *inv, bool mode1)
{
    uint32_t hidden = 0;
    return *static_cast<const uint32_t *>(mode1 ? inv->EntriesEnd(&hidden) : inv->TokensEnd(&hidden));
}

// The position of iterator `it` from the begin iterator, in elements.
inline int32_t IndexOf(ifaces::cITSInventory *inv, bool mode1, uint32_t it)
{
    return static_cast<int32_t>(it - IterBegin(inv, mode1)) >> 2;
}

// Inventory vector iterator points to a pointer-sized element slot (vector<cTSInventoryToken *>).
struct InventoryNode {
    void *element;
};

inline void *ElementAt(uint32_t it)
{
    InventoryNode node;
    std::memcpy(&node, reinterpret_cast<const void *>(it), sizeof(node));
    return node.element;
}

constexpr uint32_t kHelperClass = 0x4aba86f3;
constexpr uint32_t kHelperInterface = 0x4aba86dd;

// Reads the length of the inventory's list through its begin/end getters (the original computes the count and never
// uses it; the getters are still called, begin first).
inline void CallListGetters(ifaces::cITSInventory *inv, bool mode1)
{
    (void)IterBegin(inv, mode1);
    (void)IterEnd(inv, mode1);
}

} // namespace

int16_t PrimWObject::ReadOperand(ManageInventoryOperand op, SimDataRef *dest)
{
    void *sub = &mSecondary;
    return static_cast<int16_t>(As<ifaces::cTSTreeSim>(sub)->ReadOperand(static_cast<uint32_t>(op.mScope),
                                                                       static_cast<uint32_t>(op.mId), dest,
                                                                       static_cast<float **>(nullptr),
                                                                       static_cast<uint32_t *>(nullptr), 0u, 0u));
}

ifaces::cITSInventory *PrimWObject::ResolveInventory(uint32_t kind, uint32_t id)
{
    auto *globals = As<ifaces::cITSGlobals>(mContextHolder);
    switch (kind) {
    case 0: return globals->GetNeighborhood()->GetStateHelper();
    case 1: return globals->GetNeighborhood()->GetLotInventory(static_cast<int32_t>(id));
    case 2: return globals->GetNeighborhood()->GetFamilyInventory(id);
    case 3: return globals->GetNeighborhood()->GetSimInventory(id);
    case 4: return globals->GetGlobalInventory();
    default: return nullptr;
    }
}

uint32_t PrimWObject::Prim33(void *frame, const PrimParamView *param)
{
    ManageInventoryParam p;
    std::memcpy(&p, param, sizeof(p));

    const ManageInventoryOperand opA{p.mScopeA, p.mIdA};
    const ManageInventoryOperand opB{p.mScopeB, p.mIdB};
    const ManageInventoryOperand opC{p.mScopeC, p.mIdC};
    const ManageInventoryOperand opD{p.mScopeD, p.mIdD};

    const uint32_t opcode = p.mOpcode;
    uint32_t kind = p.mSelector & 7;
    int32_t flag = (p.mSelector & 8) >> 3;
    uint16_t id;
    if (flag == 1 || opcode != 9) {
        id = static_cast<uint16_t>(ReadOperand(opA));
    } else {
        // Opcode 9 in mode 0 reuses the selector the last remembered entry was found with.
        kind = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(mSelKind)));
        flag = static_cast<int16_t>(mSelFlag);
        id = mSelId;
    }

    ifaces::cITSInventory *inv = ResolveInventory(kind, id);
    if (!inv) Raise(0x57);
    auto *invExtra = As<InventoryView>(inv);

    // The token: the dword at +9, or (for some operations) the id of the stack object's owner data.
    uint32_t token = 0;
    const uint32_t tokenField = p.mToken;
    if (tokenField == 0) {
        if ((flag == 0 && (opcode == 0 || opcode == 2 || opcode == 3)) ||
            (flag == 1 && (opcode == 0 || opcode == 2 || opcode == 4 || opcode == 6 || opcode == 7))) {
            auto *table = As<ifaces::GscObjectTable>(As<ifaces::cTSObject>(this)->GetObjectModule());
            const int16_t stackId = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
            void *owner = table->FindObject(static_cast<int32_t>(stackId));
            if (!owner) Raise(0x15);
            ifaces::cITSObjectSelector *ownerData = As<ifaces::cITSObjectSelector>(As<ifaces::cTSObject>(owner)->GetObjectInfo());
            token = ownerData->GetGUID();
        }
    } else {
        token = tokenField;
    }
    const uint32_t cat = p.mCategory;

    // ---- mode 0 -------------------------------------------------------------------------------------------------
    if (flag == 0) {
        CallListGetters(inv, false);
        switch (opcode) {
        case 0: {
            const int16_t r = invExtra->CreateToken(token, static_cast<uint32_t>(NumberA(p)), 0u);
            if (r < 0) return 0;
            break;
        }
        case 1: {
            const int16_t r = ReadOperand(opB);
            const uint32_t index = static_cast<uint16_t>(r - 1);
            if (invExtra->RemoveTokenAt(index) == 0) return 0;
            break;
        }
        case 2: {
            const uint32_t a = NumberA(p);
            const uint32_t b = NumberB(p);
            if (inv->RemoveTokens(token, static_cast<int16_t>(a), static_cast<int16_t>(b), 0) == 0) return 0;
            break;
        }
        case 3: {
            SimDataRef dest;
            dest.Reset();
            const uint16_t r = static_cast<uint16_t>(ReadOperand(opB, &dest));
            if (!dest.HasData()) Raise(0x13);
            const uint32_t a = NumberA(p);
            const uint32_t b = NumberB(p);
            const uint32_t flagBit = (p.mSelector & 0x80) != 0;
            uint32_t found = 0;
            inv->FindToken(&found, token, static_cast<int32_t>(r), a, b, static_cast<uint8_t>(flagBit), 0);
            if (found == IterEnd(inv, false)) return 0;
            const int32_t position = IndexOf(inv, false, found);
            if (!dest.Set(static_cast<int16_t>(position) + 1)) Raise(0x14);
            break;
        }
        case 4: {
            const int16_t r1 = ReadOperand(opB);
            const int16_t r2 = ReadOperand(opC);
            const uint32_t index = static_cast<uint16_t>(r1 - 1);
            uint32_t it = 0;
            invExtra->TokenAt(&it, index);
            if (it == IterEnd(inv, false)) return 0;
            As<InventoryTokenView>(ElementAt(it))->AddProperty(static_cast<uint32_t>(static_cast<uint16_t>(r2)));
            break;
        }
        case 5: {
            const int16_t r1 = ReadOperand(opB);
            SimDataRef dest;
            dest.Reset();
            uint16_t value = static_cast<uint16_t>(ReadOperand(opC, &dest));
            const uint32_t index = static_cast<uint16_t>(r1 - 1);
            uint32_t it = 0;
            invExtra->TokenAt(&it, index);
            if (it == IterEnd(inv, false)) return 0;
            if (As<InventoryTokenView>(ElementAt(it))->PopProperty(&value) == 0) return 0;
            if (!dest.HasData()) Raise(0x59);
            if (!dest.Set(static_cast<int32_t>(value))) Raise(0x14);
            break;
        }
        case 6: {
            const int16_t r1 = ReadOperand(opB);
            const uint16_t index = static_cast<uint16_t>(r1 - 1);
            uint32_t it = 0;
            invExtra->TokenAt(&it, static_cast<uint32_t>(index));
            if (it == IterEnd(inv, false)) return 0;
            As<InventoryTokenView>(mCursor)->CopyFrom(ElementAt(it));
            mSelKind = static_cast<uint16_t>(kind);
            mSelId = id;
            mSelFlag = static_cast<uint16_t>(flag);
            mSelIndex = index;
            auto *entry = As<ifaces::cITSInventoryToken>(ElementAt(it));
            const uint32_t value = entry->GetGuid();
            mEntryHigh = static_cast<uint16_t>(value >> 16);
            mEntryLow = static_cast<uint16_t>(value);
            mEntryWord = entry->GetFlags();
            mEntryWord2 = static_cast<uint16_t>(entry->GetPropertyCount());
            break;
        }
        case 7: {
            const int16_t r1 = ReadOperand(opB);
            const uint32_t index = static_cast<uint16_t>(r1 - 1);
            SimDataRef dest;
            dest.Reset();
            (void)ReadOperand(opC, &dest);
            const uint16_t *at = nullptr;
            As<InventoryTokenView>(mCursor)->PropertyAt(&at, index);
            uint32_t hidden = 0;
            const uint16_t *const *end = As<InventoryTokenView>(mCursor)->PropertiesEnd(&hidden);
            if (at == *end) return 0;
            if (!dest.HasData()) Raise(0x59);
            if (!dest.Set(static_cast<int32_t>(*at))) Raise(0x14);
            break;
        }
        case 8: {
            const int16_t r1 = ReadOperand(opB);
            const uint32_t index = static_cast<uint16_t>(r1 - 1);
            const int16_t r2 = ReadOperand(opC);
            const uint16_t *at = nullptr;
            As<InventoryTokenView>(mCursor)->PropertyAt(&at, index);
            uint32_t hidden = 0;
            const uint16_t *const *end = As<InventoryTokenView>(mCursor)->PropertiesEnd(&hidden);
            if (at == *end) return 0;
            As<ifaces::cITSInventoryToken>(mCursor)->SetProperty(static_cast<int32_t>(index),
                                                                 static_cast<uint32_t>(static_cast<uint16_t>(r2)));
            break;
        }
        case 9: {
            uint32_t it = 0;
            invExtra->TokenAt(&it, static_cast<uint32_t>(mSelIndex));
            if (it == IterEnd(inv, false)) return 0;
            void *entry = ElementAt(it);
            const int32_t cursorValue = static_cast<int32_t>(As<ifaces::cITSInventoryToken>(mCursor)->GetObjectId());
            const int32_t entryValue = static_cast<int32_t>(As<ifaces::cITSInventoryToken>(entry)->GetObjectId());
            if (entryValue != cursorValue) {
                if (As<ifaces::cITSInventoryToken>(mCursor)->GetObjectId() == 0) Raise(0x9c);
                if (As<ifaces::cITSInventoryToken>(entry)->GetObjectId() == 0) Raise(0x9d);
                return 0;
            }
            As<InventoryTokenView>(entry)->CopyFrom(mCursor);
            break;
        }
        case 10: {
            SimDataRef dest;
            dest.Reset();
            (void)ReadOperand(opC, &dest);
            if (!dest.HasData()) Raise(0x59);
            const uint32_t value = invExtra->TokenCount();
            if (!dest.Set(static_cast<int32_t>(value))) Raise(0x14);
            break;
        }
        case 0xb: {
            Held helper;
            helper.mArmed = true;
            cIGZCOM *framework = GZCOM();
            const bool got = static_cast<uint8_t>(As<ifaces::cIGZCOM>(framework)->GetClassObject(
                                 kHelperClass, kHelperInterface, &helper.mRef.mObject)) != 0;
            if (got && helper.mRef.mObject) { // Narrowing: guard null helper even when GetClassObject returns nonzero.
                if (As<ifaces::cITSInventoryToken>(mCursor)->GetObjectId() != 0) {
                    if (As<ifaces::cITSInventoryToken>(mCursor)->GetObjectId() != 0) Raise(0x9c);
                    helper.ReleaseNow();
                    return 0;
                }
                As<InventoryTokenView>(helper.mRef.mObject)->CopyFrom(mCursor);
                As<ifaces::cITSInventoryToken>(helper.mRef.mObject)->SetFlags(static_cast<uint32_t>(mEntryWord));
                const int16_t r = inv->AddToken(helper.mRef.mObject);
                if (r < 0) {
                    helper.ReleaseNow();
                    return 0;
                }
            }
            helper.ReleaseNow();
            break;
        }
        case 0xc: {
            SimDataRef dest;
            dest.Reset();
            const uint16_t r = static_cast<uint16_t>(ReadOperand(opB, &dest));
            if (!dest.HasData()) Raise(0x13);
            const uint32_t a = NumberA(p);
            const uint32_t b = NumberB(p);
            const uint32_t flagBit = (p.mSelector & 0x80) != 0;
            uint32_t found = 0;
            invExtra->FindTokenByFlags(&found, static_cast<uint32_t>(r), a, b, flagBit, 0u);
            if (found == IterEnd(inv, false)) return 0;
            const int32_t position = IndexOf(inv, false, found);
            if (!dest.Set(static_cast<int16_t>(position) + 1)) Raise(0x14);
            break;
        }
        case 0xd: {
            SimDataRef dest;
            dest.Reset();
            (void)ReadOperand(opC, &dest);
            if (!dest.HasData()) Raise(0x59);
            const uint32_t a = NumberA(p);
            const uint32_t b = NumberB(p);
            const uint32_t value = invExtra->CountTokens(a, b, 0u);
            if (!dest.Set(static_cast<int32_t>(value))) Raise(0x14);
            break;
        }
        case 0xe: {
            const int16_t r1 = ReadOperand(opB);
            const int16_t r2 = ReadOperand(opC);
            const int16_t r3 = ReadOperand(opD);
            const uint32_t first = static_cast<uint16_t>(r1 - 1);
            const uint32_t index = static_cast<uint16_t>(r3 - 1);
            uint32_t it = 0;
            invExtra->TokenAt(&it, index);
            if (it == IterEnd(inv, false)) return 0;
            As<ifaces::cITSInventoryToken>(ElementAt(it))->SetProperty(static_cast<int32_t>(first),
                                                                       static_cast<uint32_t>(static_cast<uint16_t>(r2)));
            break;
        }
        case 0xf: {
            const int16_t r1 = ReadOperand(opD);
            const int16_t r2 = ReadOperand(opB);
            const uint32_t second = static_cast<uint16_t>(r2 - 1);
            const uint32_t first = static_cast<uint16_t>(r1 - 1);
            SimDataRef dest;
            dest.Reset();
            (void)ReadOperand(opC, &dest);
            uint32_t it = 0;
            invExtra->TokenAt(&it, first);
            if (it == IterEnd(inv, false)) return 0;
            const uint16_t value = As<ifaces::cITSInventoryToken>(ElementAt(it))->GetProperty(static_cast<int32_t>(second));
            if (!dest.HasData()) Raise(0x59);
            if (!dest.Set(static_cast<int32_t>(value))) Raise(0x14);
            break;
        }
        case 0x10:
        case 0x11:
        case 0x12:
        case 0x13: {
            ifaces::GscObjectTable *const table = As<ifaces::cITSGlobals>(mContextHolder)->GetObjectTable();
            const int16_t stackId = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
            void *stackObject = table->FindObject(static_cast<int32_t>(stackId));
            // The result of the cached service getter is not used; the call fills its cache.
            (void)CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
            const int32_t ownerGroup = invExtra->GetOwnerGroup();
            if (ownerGroup == 0) return 0;
            switch (opcode - 0x10) {
            case 0:
            case 3: {
                if (!stackObject) return 0;
                const uint32_t isNew = opcode == 0x13;
                // The stack object's slot 47 takes nothing (cTSObject 0x52fbe0: a word getter, plain ret); the table's
                // slot 87 takes all four words, pushed before the getter runs.
                const uint16_t w = static_cast<uint16_t>(As<ifaces::cTSObject>(stackObject)->GetObjectId());
                const int32_t newEntry = As<ObjectModuleRecordsView>(table)->StoreObjectRecords(
                    static_cast<uint32_t>(w), static_cast<uint32_t>(ownerGroup), 0u, isNew);
                if (newEntry != 0) {
                    const uint32_t number = NumberA(p);
                    Held helper;
                    helper.mArmed = true;
                    cIGZCOM *framework = GZCOM();
                    (void)As<ifaces::cIGZCOM>(framework)->GetClassObject(
                        kHelperClass, kHelperInterface, &helper.mRef.mObject);
                    // Narrowing: guard null helper from GetClassObject(0x4aba86f3, 0x4aba86dd) by returning 0 (original
                    // ignores result and dereferences; test exercises valid COM helper objects).
                    if (!helper.mRef.mObject) {
                        helper.ReleaseNow();
                        return 0;
                    }
                    ifaces::cITSObjectSelector *ownerData = As<ifaces::cITSObjectSelector>(As<ifaces::cTSObject>(stackObject)->GetObjectInfo());
                    const uint32_t ownerId = ownerData->GetGUID();
                    As<ifaces::cITSInventoryToken>(helper.mRef.mObject)->SetGuid(ownerId);
                    As<ifaces::cITSInventoryToken>(helper.mRef.mObject)->SetFlags(number);
                    As<ifaces::cITSInventoryToken>(helper.mRef.mObject)->SetObjectId(static_cast<uint32_t>(newEntry));
                    const int16_t r = inv->AddToken(helper.mRef.mObject);
                    if (r >= 0) {
                        helper.ReleaseNow();
                        return 1;
                    }
                    table->DeleteObjectRecords(static_cast<uint32_t>(newEntry), static_cast<uint32_t>(ownerGroup), nullptr);
                    helper.ReleaseNow();
                }
                return 0;
            }
            case 1: {
                const int16_t r = ReadOperand(opB);
                const uint16_t index = static_cast<uint16_t>(r - 1);
                uint32_t it = 0;
                invExtra->TokenAt(&it, static_cast<uint32_t>(index));
                if (it == IterEnd(inv, false)) return 0;
                Held entry;
                entry.mRef.mObject = ElementAt(it);
                if (entry.mRef.mObject) As<cIGZUnknown>(entry.mRef.mObject)->AddRef();
                entry.mArmed = true;
                if (!entry.mRef.mObject) {
                    entry.ReleaseNow();
                    return 0;
                }
                ifaces::GscObjectTable *ctx = As<ifaces::cITSGlobals>(mContextHolder)->GetObjectTable();
                int16_t made = 0;
                if (As<ifaces::cITSInventoryToken>(entry.mRef.mObject)->GetObjectId() == 0) {
                    cITSGlobals *singleton = TSGlobals();
                    ifaces::GscObjectDefTable *lookup = As<ifaces::cITSGlobals>(singleton)->GetObjectDefTable();
                    const uint32_t entryId = As<ifaces::cITSInventoryToken>(entry.mRef.mObject)->GetGuid();
                    void *thing = lookup->FindRecord(entryId);
                    if (thing != nullptr) {
                        SelectorDefinitionView *inner = As<SelectorMasterView>(thing)->GetMaster();
                        if (inner != nullptr && inner->GetDefinition() != nullptr) {
                            ObjectDefinitionView *typed = inner->GetDefinition();
                            const int32_t type = typed->GetField(9u);
                            if (type != 0x10 && type != 0x11 && type != 2) made = ctx->CreateObject(inner, 0u, 0u, 0u);
                        }
                    }
                } else {
                    uint16_t block[4] = {1, static_cast<uint16_t>(kind), id, index};
                    const int32_t what = static_cast<int32_t>(As<ifaces::cITSInventoryToken>(entry.mRef.mObject)->GetObjectId());
                    made = As<ObjectModuleRecordsView>(ctx)->LoadObjectFromRecords(what, static_cast<uint32_t>(ownerGroup), 0u, block);
                }
                if (made == 0 || ctx->FindObject(static_cast<int32_t>(made)) == nullptr) {
                    entry.ReleaseNow();
                    return 0;
                }
                As<FrameStackObjectView>(frame)->SetStackObjectId(static_cast<uint32_t>(static_cast<uint16_t>(made)));
                entry.ReleaseNow();
                return 1;
            }
            case 2: {
                const uint32_t kind2 = p.mScopeD & 7;
                const int32_t flag2 = (p.mScopeD & 8) >> 3;
                if (flag2 != 0) return 0;
                const uint16_t id2 = static_cast<uint16_t>(ReadOperand(opC));
                ifaces::cITSInventory *target = ResolveInventory(kind2, id2);
                if (!target) Raise(0x57);
                const int16_t r = ReadOperand(opB);
                return invExtra->TransferToken(target, static_cast<int32_t>(r) - 1, 1u, 1u) != 0 ? 1 : 0;
            }
            default: break;
            }
            break;
        }
        default: return 0;
        }
        return 1;
    }

    // ---- mode 1 -------------------------------------------------------------------------------------------------
    CallListGetters(inv, true);
    switch (opcode) {
    case 0: {
        const uint32_t type = TypeBits(p);
        const int16_t r = ReadOperand(opC);
        if (invExtra->AddEntryCount(token, cat, type, static_cast<uint32_t>(static_cast<uint16_t>(r))) == 0) return 0;
        break;
    }
    case 1: {
        const uint32_t type = TypeBits(p);
        const int16_t r1 = ReadOperand(opB);
        const int16_t r2 = ReadOperand(opC);
        const uint32_t index = static_cast<uint16_t>(r1 - 1);
        uint32_t it = 0;
        invExtra->EntryAt(&it, index);
        if (it == IterEnd(inv, true)) return 0;
        const uint16_t v = As<InventoryTokenView>(ElementAt(it))->GetProperty(1u, type, static_cast<uint32_t>(static_cast<uint16_t>(r2)));
        const uint32_t w = As<InventoryEntryView>(ElementAt(it))->GetGuid(static_cast<uint32_t>(v));
        // Deviation: slot 33 takes four arguments (token, category, type, count; ret 0x10) but the original pushes
        // only this one; zeros are passed here instead of reading uninitialized stack words.
        (void)invExtra->AddEntryCount(w, 0u, 0u, 0u);
        break;
    }
    case 2: {
        const int16_t r = ReadOperand(opC);
        if (invExtra->RemoveEntryCount(token, cat, static_cast<uint32_t>(static_cast<uint16_t>(r))) == 0) return 0;
        break;
    }
    case 3: {
        const int16_t r1 = ReadOperand(opB);
        const int16_t r2 = ReadOperand(opC);
        const uint32_t index = static_cast<uint16_t>(r1 - 1);
        uint32_t it = 0;
        invExtra->EntryAt(&it, index);
        if (it == IterEnd(inv, true)) return 0;
        const uint16_t v = As<InventoryEntryView>(ElementAt(it))->GetProperty(1u, static_cast<uint32_t>(static_cast<uint16_t>(r2)));
        const uint32_t w = As<InventoryEntryView>(ElementAt(it))->GetGuid(static_cast<uint32_t>(v));
        // Deviation: slot 34 takes three arguments (token, category, count; ret 0xc), the original pushes one;
        // zeros are passed here instead of reading uninitialized stack words.
        (void)invExtra->RemoveEntryCount(w, 0u, 0u);
        break;
    }
    case 4: {
        if (invExtra->RemoveEntry(token, cat) == 0) return 0;
        break;
    }
    case 5: {
        const int16_t r = ReadOperand(opB);
        const int16_t position = static_cast<int16_t>(r - 1);
        if (position < 0) Raise(0x74);
        if (invExtra->RemoveEntryAt(static_cast<uint32_t>(static_cast<uint16_t>(position))) == 0) return 0;
        break;
    }
    case 6: {
        SimDataRef first;
        first.Reset();
        (void)ReadOperand(opC, &first);
        SimDataRef second;
        second.Reset();
        (void)ReadOperand(opB, &second);
        uint32_t it = 0;
        invExtra->FindEntry(&it, token, cat);
        if (it == IterEnd(inv, true)) return 0;
        if (!first.HasData()) Raise(0x59);
        if (!second.HasData()) Raise(0x59);
        const uint16_t v = As<ifaces::cITSInventoryToken>(ElementAt(it))->GetProperty(0);
        if (!first.Set(static_cast<int32_t>(v))) Raise(0x14);
        const int32_t position = IndexOf(inv, true, it);
        if (!second.Set(position + 1)) Raise(0x14);
        break;
    }
    case 7: {
        uint32_t it = 0;
        invExtra->FindEntry(&it, token, cat);
        if (it == IterEnd(inv, true)) return 0;
        As<InventoryTokenView>(mCursor)->CopyFrom(ElementAt(it));
        mSelKind = static_cast<uint16_t>(kind);
        mSelId = id;
        mSelFlag = static_cast<uint16_t>(flag);
        mSelIndex = static_cast<uint16_t>(IndexOf(inv, true, it));
        auto *entry = As<ifaces::cITSInventoryToken>(ElementAt(it));
        mEntryHigh = static_cast<uint16_t>(entry->GetGuid() >> 16);
        mEntryLow = static_cast<uint16_t>(entry->GetGuid());
        mEntryWord = entry->GetFlags();
        mEntryWord2 = static_cast<uint16_t>(entry->GetPropertyCount());
        break;
    }
    case 8: {
        const int16_t r1 = ReadOperand(opB);
        const uint16_t index = static_cast<uint16_t>(r1 - 1);
        uint32_t it = 0;
        invExtra->EntryAt(&it, static_cast<uint32_t>(index));
        if (it == IterEnd(inv, true)) return 0;
        As<InventoryTokenView>(mCursor)->CopyFrom(ElementAt(it));
        mSelKind = static_cast<uint16_t>(kind);
        mSelId = id;
        mSelFlag = static_cast<uint16_t>(flag);
        mSelIndex = index;
        auto *entry = As<ifaces::cITSInventoryToken>(ElementAt(it));
        mEntryHigh = static_cast<uint16_t>(entry->GetGuid() >> 16);
        mEntryLow = static_cast<uint16_t>(entry->GetGuid());
        mEntryWord = entry->GetFlags();
        mEntryWord2 = static_cast<uint16_t>(entry->GetPropertyCount());
        break;
    }
    case 9: {
        SimDataRef first;
        first.Reset();
        const int16_t r1 = ReadOperand(opB, &first);
        const uint16_t index = static_cast<uint16_t>(r1 - 1);
        SimDataRef second;
        second.Reset();
        (void)ReadOperand(opC, &second);
        uint32_t it = 0;
        invExtra->FindEntryByKey(&it, cat, static_cast<uint32_t>(index));
        if (it == IterEnd(inv, true)) return 0;
        if (!first.HasData()) Raise(0x59);
        if (!second.HasData()) Raise(0x78);
        if (!second.HasNext()) Raise(0x78);
        const int32_t position = IndexOf(inv, true, it);
        if (!first.Set(static_cast<int16_t>(position) + 1)) Raise(0x14);
        const uint32_t value = As<ifaces::cITSInventoryToken>(ElementAt(it))->GetGuid();
        second.Set(static_cast<int32_t>(value & 0xffff));
        second.Advance();
        second.Set(static_cast<int32_t>(value >> 16));
        break;
    }
    case 10: {
        SimDataRef dest;
        dest.Reset();
        (void)ReadOperand(opC, &dest);
        if (!dest.HasData()) Raise(0x59);
        const uint32_t begin = IterBegin(inv, true);
        const uint32_t end = IterEnd(inv, true);
        const int32_t count = static_cast<int32_t>(end - begin) >> 2;
        if (!dest.Set(count)) Raise(0x14);
        break;
    }
    case 0xb: {
        const uint32_t kind2 = p.mScopeD & 7;
        const int32_t flag2 = (p.mScopeD & 8) >> 3;
        if (flag2 != 1) return 0;
        const uint16_t id2 = static_cast<uint16_t>(ReadOperand(opC));
        ifaces::cITSInventory *target = ResolveInventory(kind2, id2);
        if (!target) Raise(0x57);
        const int16_t r = ReadOperand(opB);
        return As<InventoryView>(target)->MergeEntryFrom(inv, static_cast<int32_t>(r) - 1) != 0 ? 1 : 0;
    }
    default: return 0;
    }
    return 1;
}
