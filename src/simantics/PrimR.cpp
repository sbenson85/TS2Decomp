#include "simantics/PrimR.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSRelationshipTable.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "gz/PadSlots.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "simantics/PrimRCommon.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSString.h"

#include <cstddef>
#include <cstring>
#include <string>

using namespace primr;

struct PrimRObjectRegistry {
    uint8_t mPrefix[0x1a24];
    void *const *mBegin;
    void *const *mEnd;
};
static_assert(offsetof(PrimRObjectRegistry, mBegin) == 0x1a24, "PrimRObjectRegistry layout");
static_assert(offsetof(PrimRObjectRegistry, mEnd) == 0x1a28, "PrimRObjectRegistry layout");

namespace {

#pragma pack(push, 1)
struct Prim1AParams {
    const void *mVptr;     // +0x00
    uint8_t mLimit;        // +0x04
    uint8_t mFlags;        // +0x05
    uint8_t mScopeA;       // +0x06
    uint16_t mIdA;         // +0x07
    uint8_t mScopeB;       // +0x09
    uint16_t mIdB;         // +0x0a
    uint8_t mDestScope;    // +0x0c
    uint16_t mDestId;      // +0x0d
};

struct Prim1CParams {
    const void *mVptr;     // +0x00
    uint8_t mReserved[2];  // +0x04
    uint16_t mFlags;       // +0x06
    uint8_t mStringIdLow;  // +0x08
    uint8_t mMode;         // +0x09
    uint8_t mArg0Scope;    // +0x0a
    uint16_t mArg0Id;      // +0x0b
    uint8_t mArg1Scope;    // +0x0d
    uint16_t mArg1Id;      // +0x0e
    uint8_t mArg2Scope;    // +0x10
    uint16_t mArg2Id;      // +0x11
};
#pragma pack(pop)
static_assert(offsetof(Prim1AParams, mDestId) == 0x0d, "Prim1AParams layout");
static_assert(offsetof(Prim1CParams, mArg2Id) == 0x11, "Prim1CParams layout");

// cITSTreeSim (iid 0x99c7f5a, at the object's +4) slot 15: runs a tree to its end.
struct TreeSimCallView : padslots::PadAfter<cIGZUnknown, 12> {
    virtual uint8_t CallTree(ifaces::cTSBehavior *tree, uint32_t ownerId, uint32_t treeId, uint32_t callerId,
                              uint32_t flags, uint16_t *args, uint32_t zero1, uint32_t zero2) = 0; // slot 15
};

// cITSBehavior slot 38: the GUID of the definition the behaviour belongs to, as GscObjectDefTable::FindRecord takes
// it.
struct BehaviorOwnerView : padslots::PadAfter<cIGZUnknown, 35> {
    virtual uint32_t GetOwner() = 0; // slot 38
};

// cITSObjectSelector slot 62 (0x4da9b0): keeps the definition's resources loaded.
struct SelectorKeepLoadedView : padslots::PadAfter<cIGZUnknown, 59> {
    virtual void SetKeepLoaded(uint32_t flag) = 0; // slot 62
};

// cTSObject slots 312 and 313: the GUID of the object in this Sim's hand inventory (Prim1C mode 3 clears one no
// definition is found for).
struct ObjectInventoryGuidView : padslots::PadAfter<cIGZUnknown, 309> {
    virtual uint32_t GetInventoryGuid() = 0;         // slot 312
    virtual void SetInventoryGuid(uint32_t v) = 0;  // slot 313
};

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x1a
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimRObject::Prim1A(void * /*frame*/, const PrimParamView *param)
{
    Prim1AParams p;
    std::memcpy(&p, param, sizeof(p));

    // The two ids (zero-extended words; later widened with sign extension, as the original does).
    uint32_t idA = static_cast<uint16_t>(Read(p.mScopeA, p.mIdA, nullptr, nullptr));
    uint32_t idB = static_cast<uint16_t>(Read(p.mScopeB, p.mIdB, nullptr, nullptr));

    ifaces::cITSNeighborManager *manager = As<ifaces::cITSGlobals>(mContext)->GetNeighborManager();
    const uint8_t flags = p.mFlags;
    ifaces::cITSRelationshipTable *target = nullptr;

    if (flags & 2) {
        ifaces::cITSNeighbor *a = manager->GetNeighbor(static_cast<int32_t>(static_cast<int16_t>(idA)), 1);
        ifaces::cITSNeighbor *b = manager->GetNeighbor(static_cast<int32_t>(static_cast<int16_t>(idB)), 1);
        // ORIGINAL-BUG: when only one of the two lookups finds an object, the handler throws without handing that
        // one back to the manager (slot 19), as it does on the success path.
        if (!a || !b) Raise(0x1c);
        target = As<ifaces::cITSRelationshipTable>(a->GetRelationshipTable());
        manager->MarkFamilyChanged(a);
        manager->MarkFamilyChanged(b);
    } else if (flags & 8) {
        Held first;
        auto *table = As<ifaces::GscObjectTable>(As<ifaces::cTSObject>(this)->GetObjectModule());
        first.Assign(table->FindObject(static_cast<int32_t>(static_cast<int16_t>(idA))));
        if (!first.Get()) Raise(0x17);
        target = As<ifaces::cITSRelationshipTable>(As<ifaces::cTSObject>(first.Get())->GetUseCounters());
    } else {
        Held first;
        Held second;
        auto *table = As<ifaces::GscObjectTable>(As<ifaces::cTSObject>(this)->GetObjectModule());
        first.Assign(table->FindObject(static_cast<int32_t>(static_cast<int16_t>(idA))));
        table = As<ifaces::GscObjectTable>(As<ifaces::cTSObject>(this)->GetObjectModule());
        second.Assign(table->FindObject(static_cast<int32_t>(static_cast<int16_t>(idB))));
        if (!first.Get()) Raise(0x17);
        if (!second.Get()) Raise(0x17);
        if (As<ifaces::cTSObject>(first.Get())->ObjectKind() == 2 && As<ifaces::cTSObject>(second.Get())->ObjectKind() == 2) {
            auto *firstOwner = As<ifaces::cITSObjectSelector>(As<ifaces::cTSObject>(first.Get())->GetObjectInfo());
            ifaces::cITSNeighbor *firstObject = manager->FindNeighborByKey(firstOwner->GetGUID());
            auto *secondOwner = As<ifaces::cITSObjectSelector>(As<ifaces::cTSObject>(second.Get())->GetObjectInfo());
            ifaces::cITSNeighbor *secondObject = manager->FindNeighborByKey(secondOwner->GetGUID());
            idA = firstObject->GetId();
            idB = secondObject->GetId();
            target = As<ifaces::cITSRelationshipTable>(firstObject->GetRelationshipTable());
            manager->MarkFamilyChanged(firstObject);
            manager->MarkFamilyChanged(secondObject);
        } else {
            target = As<ifaces::cITSRelationshipTable>(As<ifaces::cTSObject>(first.Get())->GetUseCounters());
        }
        // `second`, then `first`, are released here
    }

    if (!target) Raise(0x68);

    const int32_t b = static_cast<int32_t>(static_cast<int16_t>(idB));
    const uint8_t limit = p.mLimit;
    if (target->GetValueCount(b) <= limit) {
        if (flags & 1) return 0;
        target->SetValueCount(static_cast<int32_t>(static_cast<int16_t>(idA)), b, static_cast<uint32_t>(limit) + 1);
        if (target->GetValueCount(b) <= limit) return 0;
    }

    SimDataRef dest;
    dest.mLength = 0;
    dest.mIndex = 0;
    dest.mPtr = nullptr;
    dest.mMin = -32768; // the dword at +8 is 0x7fff8000
    dest.mMax = 32767;
    const int16_t value = Read(p.mDestScope, p.mDestId, &dest, nullptr);

    if (flags & 4) {
        if (!target->SetValue(b, static_cast<uint32_t>(limit), static_cast<int32_t>(value))) Raise(0x14);
        return 1;
    }
    if (!dest.mPtr) Raise(0x13);
    const int16_t stored = static_cast<int16_t>(target->GetValue(b, static_cast<uint32_t>(limit)));
    if (dest.mPtr && stored >= dest.mMin && stored <= dest.mMax) {
        *dest.mPtr = stored;
        return 1;
    }
    Raise(0x14);
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x1c
// ---------------------------------------------------------------------------------------------------------

void *PrimRObject::RegistryElement(void *frame)
{
    const int32_t number = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    if (number <= 0) return nullptr;
    const int32_t count = static_cast<int32_t>(mObjectRegistry->mEnd - mObjectRegistry->mBegin);
    if (static_cast<uint32_t>(number) > static_cast<uint32_t>(count)) return nullptr;
    return mObjectRegistry->mBegin[number - 1];
}

uint32_t PrimRObject::Prim1C(void *frame, const PrimParamView *param)
{
    Prim1CParams p;
    std::memcpy(&p, param, sizeof(p));

    ifaces::GscObjectDefTable *lookup = As<ifaces::cITSGlobals>(mContext)->GetObjectDefTable();
    if (As<ifaces::cTSTreeStackElem>(frame)->GetResumeState() == 1) {
        void *sub = &mSecondary;
        return As<ifaces::cTSTreeSim>(sub)->GetLastBranch() != 0 ? 1 : 0;
    }
    auto *keyOwner = As<BehaviorOwnerView>(As<ifaces::cTSTreeStackElem>(frame)->GetOwner());
    const uint32_t key = keyOwner->GetOwner();
    void *source = lookup->FindRecord(key);

    cRZString name;
    const int32_t flags = static_cast<int16_t>(p.mFlags);
    const uint32_t low = p.mStringIdLow;
    const uint32_t stringId = static_cast<uint16_t>(((flags >> 6) & 1) ? (low | 0x100) : low);

    // The string comes from the string-table loader (cTSString::Construct, 0x1d0df0), which builds a 0x34-byte
    // cRZString-derived object in place: table 0x12f, the id as the entry, a group (the default or the owner's), flags 1.
    {
        alignas(4) uint8_t loadedBytes[0x34];
        cTSString *const loaded = reinterpret_cast<cTSString *>(loadedBytes);
        constexpr uint16_t kTable = 0x12f;
        constexpr uint8_t kLoadFlags = 1;
        cTSString *result;
        if (flags & 1) {
            result = loaded->Construct(kTable, static_cast<uint16_t>(stringId), 0x7fd46cd0, kLoadFlags, cTSString::kStringTableType);
        } else if ((flags >> 1) & 1) {
            void *owner = reinterpret_cast<void *>(As<ifaces::cITSObjectSelector>(source)->GetFileRef());
            const uint32_t tableKey = As<cITSObjectFileRef>(owner)->GetGroup();
            result = loaded->Construct(kTable, static_cast<uint16_t>(stringId), tableKey, kLoadFlags, cTSString::kStringTableType);
        } else {
            auto *owner = As<ifaces::cTSBehavior>(As<ifaces::cITSObjectSelector>(source)->GetBehavior());
            const uint32_t tableKey = owner->GetPrivateGroup();
            result = loaded->Construct(kTable, static_cast<uint16_t>(stringId), tableKey, kLoadFlags, cTSString::kStringTableType);
        }
        const std::string &text = result->mString.mString;
        if (&name.mString != &text) name.mString.assign(text.data(), text.size());
        loaded->Destruct();
    }
    if (name.mString.empty()) return 0;
    rzini::TrimTrailing(name);

    // Who runs the tree (caller), the object found in the registry (owner), and the object that resolves the string
    // (tree).
    void *caller;
    void *owner = nullptr;
    ifaces::cTSBehavior *tree = nullptr;
    bool throughInterface;
    switch (p.mMode) {
    case 0:
    case 2: {
        caller = this;
        void *e = RegistryElement(frame);
        if (!e) Raise(0x15);
        owner = reinterpret_cast<void *>(As<ifaces::cTSObject>(e)->GetResolvedObject());
        if (!owner) Raise(0x15);
        tree = As<ifaces::cTSBehavior>(As<ifaces::cTSObject>(owner)->GetTreeOwner());
        throughInterface = p.mMode == 0;
        break;
    }
    case 1: {
        void *e = RegistryElement(frame);
        if (!e) Raise(0x15);
        owner = reinterpret_cast<void *>(As<ifaces::cTSObject>(e)->GetResolvedObject());
        if (!owner) Raise(0x15);
        caller = owner;
        tree = As<ifaces::cTSBehavior>(As<ifaces::cTSObject>(owner)->GetTreeOwner());
        throughInterface = true;
        break;
    }
    case 3: {
        caller = this;
        if (void *e = RegistryElement(frame)) {
            caller = reinterpret_cast<void *>(As<ifaces::cTSObject>(e)->GetResolvedObject());
            if (!caller) caller = this;
        }
        const int16_t high = As<ifaces::cTSObject>(this)->GetArgument(1u);
        const uint16_t lowWord = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(0u));
        const uint32_t treeKey = (static_cast<uint32_t>(static_cast<int32_t>(high)) << 16) | lowWord;
        void *entry = lookup->FindRecord(treeKey);
        if (!entry) {
            const uint32_t fallbackKey = As<ObjectInventoryGuidView>(this)->GetInventoryGuid();
            entry = lookup->FindRecord(fallbackKey);
            As<ObjectInventoryGuidView>(this)->SetInventoryGuid(0u);
            if (!entry) Raise(0x7a);
        }
        tree = As<ifaces::cTSBehavior>(As<ifaces::cITSObjectSelector>(entry)->GetBehavior());
        As<SelectorKeepLoadedView>(entry)->SetKeepLoaded(1u);
        throughInterface = false;
        break;
    }
    default:
        Raise(0x2c);
    }
    if (!caller) Raise(0x15);
    if (p.mMode == 3 && !tree) Raise(0x15);

    const int32_t treeFlags = static_cast<int16_t>(p.mFlags);
    const uint32_t treeId = static_cast<uint16_t>(static_cast<int16_t>(tree->FindTree(&name, static_cast<uint8_t>((treeFlags >> 2) & 1),
                                                                                     static_cast<uint8_t>((treeFlags >> 3) & 1))));
    if (treeId == 0) return 0;

    uint16_t words[4] = {0, 0, 0, 0};
    uint16_t *args = words;
    if ((treeFlags >> 5) & 1) {
        uint32_t count = As<ifaces::cTSTreeStackElem>(frame)->GetArgCount();
        if (count > 4) count = 4;
        for (uint32_t i = 0; i < count; ++i) words[i] = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetArg(i)));
    } else if ((treeFlags >> 4) & 1) {
        words[0] = static_cast<uint16_t>(Read(p.mArg0Scope, p.mArg0Id, nullptr, nullptr));
        words[1] = static_cast<uint16_t>(Read(p.mArg1Scope, p.mArg1Id, nullptr, nullptr));
        words[2] = static_cast<uint16_t>(Read(p.mArg2Scope, p.mArg2Id, nullptr, nullptr));
    } else {
        args = nullptr;
    }

    if (throughInterface) {
        Held ref;
        // Narrowing: guard null QueryInterface(0x99c7f5a) result by returning 0 (original ignores result and
        // dereferences iface; test exercises valid callers carrying 0x99c7f5a).
        if (!As<ifaces::cTSObject>(caller)->QueryInterface(0x99c7f5au, &ref.mRef.mObject) || !ref.Get()) return 0;
        uint8_t *iface = static_cast<uint8_t *>(ref.Get());
        // Slot 47 is the plain object-id getter (the arguments the decompiler shows on it belong to the call below,
        // which the compiler pushed early).
        const uint16_t callerId = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(caller)->GetObjectId()));
        const uint16_t ownerId = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(owner)->GetObjectId()));
        return As<TreeSimCallView>(iface + 4)
                           ->CallTree(tree, static_cast<uint32_t>(ownerId), treeId, static_cast<uint32_t>(callerId), 4, args,
                                       0, 0) != 0
                   ? 1
                   : 0;
    }

    if (caller == this) {
        const bool ok = owner
                            ? As<ifaces::cTSObject>(caller)->QueueTreeCall(static_cast<ifaces::cTSObject *>(owner), args, treeId, 0, 1)
                            : As<ifaces::cTSObject>(caller)->QueueTreeCallWithOwner(static_cast<ifaces::cTSObject *>(caller), args,
                                                                                   As<ifaces::TreeOwner>(tree), treeId, 0, 1);
        if (!ok) return 0;
        As<ifaces::cTSTreeStackElem>(frame)->SetResumeState(1u);
        return 3;
    }
    if (p.mMode != 3) return 0;
    const bool ok = As<ifaces::cTSObject>(this)->QueueTreeCallWithOwner(static_cast<ifaces::cTSObject *>(caller), args,
                                                                        As<ifaces::TreeOwner>(tree), treeId, 0, 1);
    if (!ok) return 0;
    As<ifaces::cTSTreeStackElem>(frame)->SetResumeState(1u);
    return 3;
}
