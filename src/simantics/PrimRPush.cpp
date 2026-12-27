#include "simantics/PrimR.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/InteractionTable.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "gz/PadSlots.h"
#include "rz/StaticGetters.h"
#include "simantics/EdithObjectTestSim.h"
#include "simantics/PrimRCommon.h"

#include <cstddef>
#include <cstring>

using namespace primr;

namespace {

#pragma pack(push, 1)
struct Prim0DParams {
    const void *mVptr;          // +0x00
    uint8_t mInteractionIndex;  // +0x04
    uint8_t mFlags5;            // +0x05
    uint8_t mPriorityKind;      // +0x06
    uint8_t mFlags7;            // +0x07
    uint8_t mLocalSlot;         // +0x08
    uint8_t mIndexScope;        // +0x09
    uint16_t mIndexId;          // +0x0a
    uint8_t mEntryScope;        // +0x0c
    uint16_t mEntryId;          // +0x0d
    uint8_t mResultScope;       // +0x0f
    uint16_t mResultId;         // +0x10
    uint8_t mExtraFlags;        // +0x12
    uint8_t mDefaultValue;      // +0x13
};
#pragma pack(pop)
static_assert(offsetof(Prim0DParams, mDefaultValue) == 0x13, "Prim0DParams layout");

// cTSObject slot 13; attribute 0x14 is the chosen entry of the interaction table.
struct ObjectAttributeView : padslots::PadAfter<cIGZUnknown, 10> {
    virtual int16_t GetAttribute(uint32_t kind) = 0; // slot 13
};

// cITSInteraction slots 19 and 47 (bit 10: autonomous), asked of a person's current interaction.
struct CurrentInteractionViewThrough19 : padslots::PadAfter<cIGZUnknown, 16> {
    virtual int16_t GetAllowSubQueue() = 0; // slot 19
};
struct CurrentInteractionView : padslots::PadAfter<CurrentInteractionViewThrough19, 27> {
    virtual uint8_t IsAutonomous() = 0; // slot 47
};

// cITSPerson slots 147 (0x519c00) and 148 (0x519c30): the parameters and the arguments the autonomy search left for
// the interaction it chose (+0x5e8 and +0x5f4).
struct PersonActionView : padslots::PadAfter<cIGZUnknown, 144> {
    virtual void GetActionParameters(uint32_t *value, uint32_t *pair, uint32_t *objId) = 0; // slot 147
    virtual uint16_t *GetActionArguments() = 0;                                             // slot 148
};

// cITSSimSystem slots 53 (folded 0x418a40) and 63 (0x418aa0: the interaction table entry whose check tree is
// running).
struct SimSystemViewThrough53 : padslots::PadAfter<cIGZUnknown, 50> {
    virtual uint8_t IsInputBlocked() = 0; // slot 53
};
struct SimSystemView : padslots::PadAfter<SimSystemViewThrough53, 9> {
    virtual void *GetOwnEntry() = 0; // slot 63
};

// cITSTreeTableEntry slot 16.
struct TreeTableEntryRunView : padslots::PadAfter<cIGZUnknown, 13> {
    virtual uint8_t GetRunImmediately() = 0; // slot 16
};

// cITSInteraction slots 69 and 70, on the queued interaction the new one is linked to.
struct LinkedInteractionView : padslots::PadAfter<cIGZUnknown, 66> {
    virtual int16_t GetLinkNext() = 0;            // slot 69
    virtual void SetLinkNext(uint32_t value) = 0; // slot 70
};

// cITSInteraction (cTSInteraction.h), the interaction Prim0D (0x5a0560) makes and queues.
struct InteractionViewThrough8 : padslots::PadAfter<cIGZUnknown, 5> {
    virtual void SetUp(ifaces::cITSPerson *caller, void *target, uint32_t index, uint32_t priority,
                       PrimRObject *self) = 0; // slot 8
};
struct InteractionViewThrough18 : padslots::PadAfter<InteractionViewThrough8, 9> {
    virtual int32_t GetInteractionIndex() = 0; // slot 18
};
struct InteractionViewThrough20 : padslots::PadAfter<InteractionViewThrough18, 1> {
    virtual int16_t GetTypeSubQueue() = 0; // slot 20
};
struct InteractionViewThrough24 : padslots::PadAfter<InteractionViewThrough20, 3> {
    virtual void *GetTableEntry() = 0; // slot 24
};
struct InteractionViewThrough27 : padslots::PadAfter<InteractionViewThrough24, 2> {
    virtual void SetArguments(uint16_t *args) = 0; // slot 27
};
struct InteractionViewThrough34 : padslots::PadAfter<InteractionViewThrough27, 5> {
    virtual uint8_t GetFlag1() = 0;            // slot 33
    virtual void SetFlag1(uint32_t v) = 0;    // slot 34
};
struct InteractionViewThrough36 : padslots::PadAfter<InteractionViewThrough34, 1> {
    virtual void SetFlag14(uint32_t v) = 0;    // slot 36
};
struct InteractionViewThrough39 : padslots::PadAfter<InteractionViewThrough36, 2> {
    virtual uint8_t HasPassedCheck() = 0;      // slot 39
};
struct InteractionViewThrough46 : padslots::PadAfter<InteractionViewThrough39, 6> {
    virtual void SetFlag6(uint32_t v) = 0;    // slot 46
};
struct InteractionViewThrough48 : padslots::PadAfter<InteractionViewThrough46, 1> {
    virtual void SetAutonomous(uint32_t v) = 0;    // slot 48
};
struct InteractionViewThrough50 : padslots::PadAfter<InteractionViewThrough48, 1> {
    virtual void SetChosenByAutonomy(uint32_t v) = 0;    // slot 50
};
struct InteractionViewThrough66 : padslots::PadAfter<InteractionViewThrough50, 14> {
    virtual void SetGroupObject(void *obj) = 0;   // slot 65
    virtual int16_t AssignLinkId() = 0;          // slot 66
};
struct InteractionViewThrough68 : padslots::PadAfter<InteractionViewThrough66, 1> {
    virtual int16_t GetLinkId() = 0;          // slot 68
};
struct InteractionView : padslots::PadAfter<InteractionViewThrough68, 1> {
    virtual void SetLinkNext(uint32_t v) = 0;   // slot 70
    virtual void *FindByLinkId(uint32_t n) = 0;  // slot 71
    virtual void SetParameters(uint32_t pair, uint32_t value) = 0; // slot 72
};

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x0d
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimRObject::Prim0D(void *frame, const PrimParamView *param)
{
    Prim0DParams p;
    std::memcpy(&p, param, sizeof(p));

    const uint8_t flags5 = p.mFlags5;
    ifaces::GscObjectTable *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    As<ifaces::cTSObject>(this)->SetAttribute(0x34u, 0u);
    // Records why the push failed (this's slot 14 with 0x34 and a reason code).
    auto fail = [&](uint32_t reason) { As<ifaces::cTSObject>(this)->SetAttribute(0x34u, reason); };

    Held callerInterface;
    void *caller = table->FindObject(static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId())));
    if (!caller) Raise(0x15);
    {
        void *raw = nullptr;
        As<ifaces::cTSObject>(caller)->QueryInterface(0x5a69d3d5u, &raw);
        callerInterface.mRef.mObject = raw;
    }
    if (As<ifaces::cTSObject>(caller)->ObjectKind() != 2 || !callerInterface.Get()) Raise(0x1c);

    auto *callerPerson = As<ifaces::cITSPerson>(callerInterface.Get());

    // The object the interaction goes to.
    int16_t targetId;
    if (p.mFlags7 & 2) {
        if (flags5 >= As<ifaces::cTSTreeStackElem>(frame)->GetLocalCount()) Raise(0x33);
        targetId = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetLocal(static_cast<uint32_t>(flags5)));
    } else if (p.mExtraFlags & 2) {
        targetId = static_cast<int16_t>(callerPerson->GetPersonData(0x35u, 1u));
    } else {
        if (flags5 >= As<ifaces::cTSTreeStackElem>(frame)->GetArgCount()) Raise(8);
        targetId = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetArg(static_cast<uint32_t>(flags5)));
    }
    void *target = table->FindObject(static_cast<int32_t>(targetId));
    if (!target) Raise(0x17);
    if (!As<ifaces::cTSObject>(target)->GetObjectInfo()) return 0;

    // Which interaction (an index into the target's list).
    int32_t index;
    if (p.mFlags7 & 0x10) {
        index = Read(p.mIndexScope, p.mIndexId, nullptr, nullptr);
    } else if (p.mExtraFlags & 2) {
        index = As<ObjectAttributeView>(caller)->GetAttribute(0x14u);
    } else {
        index = p.mInteractionIndex;
    }
    ifaces::InteractionTable *list = As<ifaces::cTSObject>(target)->GetInteractionTable(1u);
    if (!list) Raise(0x1f);
    if (!list->FindEntry(static_cast<uint32_t>(index))) Raise(0x16);

    // The priority.
    int32_t priority = 1;
    switch (p.mPriorityKind) {
    case 0:
        if (As<ifaces::cTSObject>(this)->ObjectKind() == 2) {
            Held own;
            void *raw = nullptr;
            As<ifaces::cTSObject>(this)->QueryInterface(0x5a69d3d5u, &raw);
            own.mRef.mObject = raw;
            if (own.Get()) {
                if (static_cast<int16_t>(As<ifaces::cITSPerson>(own.Get())->GetPersonData(0x21u, 1u)) == 0) {
                    fail(1);
                    return 0;
                }
                priority = static_cast<int16_t>(As<ifaces::cITSPerson>(own.Get())->GetPersonData(0x21u, 1u));
            }
        }
        break;
    case 1: priority = 100; break;
    case 2: priority = 0x14; break;
    case 3: priority = 0x32; break;
    default: Raise(0x2d);
    }

    // The object that takes the new interaction (the director hands it out).
    Held notifierHolder;
    {
        cIGZCOM *director = GZCOM();
        notifierHolder.mRef.Reset();
        void *raw = nullptr;
        As<ifaces::cIGZCOM>(director)->GetClassObject(0xfc5ecc3du, 0x5aca6692u, &raw);
        notifierHolder.mRef.mObject = raw;
    }
    auto *notifier = As<InteractionView>(notifierHolder.Get());
    notifier->SetUp(callerPerson, target, static_cast<uint32_t>(index), static_cast<uint32_t>(priority), this);
    notifier->SetFlag6(static_cast<uint32_t>((p.mFlags7 >> 3) & 1));

    if (p.mExtraFlags & 1) {
        // Up to four argument words from the frame; the others stay unset, as in the original.
        uint16_t words[4];
        uint32_t count = 4;
        if (As<ifaces::cTSTreeStackElem>(frame)->GetArgCount() < 4) count = As<ifaces::cTSTreeStackElem>(frame)->GetArgCount();
        for (uint32_t i = 0; i < count; ++i) words[i] = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetArg(i)));
        notifier->SetArguments(words);
    }

    if (notifier->GetTypeSubQueue() != 0) {
        if (!callerPerson->GetCurrentInteraction()) Raise(0x6f);
        auto *inner = As<CurrentInteractionView>(callerPerson->GetCurrentInteraction());
        if (inner->GetAllowSubQueue() == 0) Raise(0x6f);
    }

    TestSimScope sim;
    {
        auto *ownerView = As<SimSystemView>(mOwner);
        const uint32_t ownerValue = ownerView->IsInputBlocked();
        sim->Begin(callerInterface.Get(), target, static_cast<uint32_t>((p.mExtraFlags >> 1) & 1), ownerValue);
    }
    const uint32_t bit5 = (p.mFlags7 >> 5) & 1;
    uint32_t stale34 = bit5;
    {
        // Slot 63 takes no arguments: the three values the original pushes before the call (bit5, 0, 1) are the last
        // three arguments of the check runner's call that follows.
        auto *ownerView = As<SimSystemView>(mOwner);
        void *const recorder = ownerView->GetOwnEntry();
        sim->RunCheckTree(notifierHolder.Get(), 2, recorder, bit5, 0, 1);
    }
    if (!notifier->HasPassedCheck()) {
        fail(2);
        return 0;
    }

    uint8_t resumable = 0;
    if (notifier->GetInteractionIndex() > -1) {
        void *record = notifier->GetTableEntry();
        if (!record) {
            fail(5);
            return 0;
        }
        resumable = As<TreeTableEntryRunView>(record)->GetRunImmediately();
    }
    notifier->SetFlag1(static_cast<uint32_t>((p.mFlags7 >> 2) & 1));
    notifier->SetFlag14(static_cast<uint32_t>((p.mExtraFlags >> 4) & 1));
    if (notifier->GetFlag1() == 0 && resumable == 0) {
        if (notifier->GetTypeSubQueue() != 0) {
            if (callerPerson->GetActionQueueCount() >= 5) {
                fail(4);
                return 0;
            }
        } else if (callerPerson->GetPendingCount() >= 7) {
            if (!callerPerson->HasPendingBelowPriority(priority)) {
                fail(3);
                return 0;
            }
        }
    }

    if (p.mFlags7 & 1) {
        const uint32_t slot = p.mLocalSlot;
        stale34 = slot;
        if (slot >= As<ifaces::cTSTreeStackElem>(frame)->GetLocalCount()) Raise(0x33);
        const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetLocal(slot));
        void *object = table->FindObject(static_cast<int32_t>(id));
        notifier->SetGroupObject(object);
    }

    uint32_t pair = 0;
    if (p.mExtraFlags & 4) {
        const int32_t high = As<ifaces::cTSObject>(this)->GetArgument(5u);
        const uint32_t low = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(4u));
        pair = (static_cast<uint32_t>(high) << 16) | low;
    }
    uint32_t value = p.mDefaultValue;
    if (p.mExtraFlags & 8) value = static_cast<uint32_t>(static_cast<int32_t>(As<ifaces::cTSObject>(this)->GetArgument(6u)));

    if (p.mExtraFlags & 2) {
        Held own;
        void *raw = nullptr;
        As<ifaces::cTSObject>(this)->QueryInterface(0x5a69d3d5u, &raw);
        own.mRef.mObject = raw;
        if (own.Get()) {
            // The interface hands back three values through pointers (the new value, the pair and an object number).
            auto *linked = As<PersonActionView>(own.Get());
            linked->GetActionParameters(&value, &pair, &stale34);
            void *object = table->FindObject(stale34);
            notifier->SetGroupObject(object);
            notifier->SetArguments(linked->GetActionArguments());
            notifier->SetAutonomous(1u);
            notifier->SetChosenByAutonomy(1u);
        }
    }
    notifier->SetParameters(pair, value);

    if (p.mFlags7 & 0x40) {
        const uint16_t number = static_cast<uint16_t>(Read(p.mEntryScope, p.mEntryId, nullptr, nullptr));
        void *entry = notifier->FindByLinkId(static_cast<uint32_t>(number));
        if (entry) {
            auto *entryView = As<LinkedInteractionView>(entry);
            const uint16_t a = static_cast<uint16_t>(entryView->GetLinkNext());
            notifier->SetLinkNext(static_cast<uint32_t>(a));
            const uint16_t b = static_cast<uint16_t>(notifier->AssignLinkId());
            entryView->SetLinkNext(static_cast<uint32_t>(b));
        }
    }

    if (static_cast<int8_t>(p.mFlags7) < 0) {
        SimDataRef dest;
        dest.mLength = 0;
        dest.mIndex = 0;
        dest.mPtr = nullptr;
        dest.mMin = -32768;
        dest.mMax = 32767;
        Read(p.mResultScope, p.mResultId, &dest, nullptr);
        uint16_t result = static_cast<uint16_t>(notifier->GetLinkId());
        if (result == 0) {
            result = static_cast<uint16_t>(notifier->AssignLinkId());
            notifier->SetLinkNext(static_cast<uint32_t>(result));
        }
        if (dest.mPtr) {
            if (static_cast<int16_t>(result) < dest.mMin || static_cast<int16_t>(result) > dest.mMax) Raise(0x14);
            *dest.mPtr = static_cast<int16_t>(result);
        }
    }

    if (As<ifaces::cTSObject>(this)->ObjectKind() == 2 && !(p.mExtraFlags & 2)) {
        Held own;
        void *raw = nullptr;
        As<ifaces::cTSObject>(this)->QueryInterface(0x5a69d3d5u, &raw);
        own.mRef.mObject = raw;
        // Narrowing: guard null own.Get() before GetCurrentInteraction() (original does not check the last
        // own-interface QueryInterface result; valid ObjectKind() == 2 objects carry 0x5a69d3d5, and the test
        // exercises valid callers).
        if (own.Get() && As<ifaces::cITSPerson>(own.Get())->GetCurrentInteraction()) {
            auto *inner = As<CurrentInteractionView>(As<ifaces::cITSPerson>(own.Get())->GetCurrentInteraction());
            const uint8_t id = inner->IsAutonomous();
            notifier->SetAutonomous(static_cast<uint32_t>(id));
        }
    }

    if (callerPerson->PushInteraction(As<ifaces::cTSInteraction>(notifierHolder.Get()))) return 1;
    fail(6);
    return 0;
}
