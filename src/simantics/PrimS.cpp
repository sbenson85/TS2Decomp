#include "simantics/PrimS.h"

#include "game/game.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/PrimSCommon.h"
#include "ifaces/cITSBehaviorTree.h"
#include "ifaces/cITSTreeStackElem.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSWantSimulator.h"
#include "ifaces/cTSBehavior.h"

#include <cstddef>

using namespace primS;

namespace {

#pragma pack(push, 1)
struct Prim7CParams {
    const void *mVptr;     // +0x00
    uint8_t mPersonScope;  // +0x04
    uint16_t mPersonId;    // +0x05
    uint32_t mWantKey;     // +0x07
    uint8_t mSecondScope;  // +0x0b
    uint16_t mSecondId;    // +0x0c
    uint8_t mThirdScope;   // +0x0e
    uint16_t mThirdId;     // +0x0f
    uint8_t mFlags;        // +0x11
};
#pragma pack(pop)
static_assert(offsetof(Prim7CParams, mWantKey) == 7);
static_assert(offsetof(Prim7CParams, mSecondScope) == 0xb);
static_assert(offsetof(Prim7CParams, mThirdScope) == 0xe);
static_assert(offsetof(Prim7CParams, mFlags) == 0x11);

// cITSWantDefinition slot 16: the kind of thing the want is about (0..6), which decides what WantSatisfy (0x5a8b30)
// sends.
struct WantDefinitionTypeView : padslots::PadAfter<cIGZUnknown, 13> {
    virtual uint32_t GetObjectType() = 0; // slot 16
};

// cITSWantSimulator slot 34 (0x491960): offers the event to every want of the Sim with that definition.
struct WantSimulatorView : padslots::PadAfter<cIGZUnknown, 31> {
    virtual uint8_t ForEachWantOf(uint32_t entity, uint32_t key, const void *request, uint32_t extraId) = 0; // slot 34
};

} // namespace

// ---------------------------------------------------------------------------------------------------------
// 0x5a9f00
// ---------------------------------------------------------------------------------------------------------

int16_t __cdecl ResolveEntityId(int16_t id, uint8_t flag)
{
    cITSGlobals *service = TSGlobals();
    int16_t result = 0;
    if (flag != 0) {
        void *checker = reinterpret_cast<void *>(service->GetNeighborManager());
        if (As<ifaces::cITSNeighborManager>(checker)->GetNeighbor(static_cast<int32_t>(id), 1) != nullptr) result = id;
        return result;
    }
    void *table = reinterpret_cast<void *>(service->GetObjectTable());
    void *object = As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(id));
    if (!object) Raise(0x17);
    Held held;
    constexpr uint32_t kInterface = 0x5a69d3d5;
    As<ifaces::cTSObject>(object)->QueryInterface(kInterface, &held.mRef.mObject);
    if (held.mRef.mObject) result = static_cast<int16_t>(As<ifaces::cITSPerson>(held.mRef.mObject)->GetSimRow());
    return result;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x7c
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimSObject::Prim7C(void * /*frame*/, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const Prim7CParams *>(param);
    const uint8_t flags = p->mFlags;
    const bool flagA = (flags & 1) != 0;
    const bool flagB = (flags & 2) != 0;

    const int16_t person = Read(p->mPersonScope, p->mPersonId);
    const int16_t entity = ResolveEntityId(person, flagA);
    if (entity == 0) Raise(0x1c);

    const uint32_t key = p->mWantKey;
    void *registry = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetWantFearService());
    void *handler = As<ifaces::cITSWantSimulator>(registry)->GetWantDefinition(key);
    if (!handler) Raise(7);

    const int16_t second = Read(p->mSecondScope, p->mSecondId);
    const int16_t third = Read(p->mThirdScope, p->mThirdId);

    // The request: {kind, value, extra word}. 0x54e500 zeroes both dwords and the word.
    struct Request {
        uint32_t mKind;
        uint32_t mValue;
        uint16_t mExtra;
    } request = {0, 0, 0};
    uint16_t extraId = 0; // the last argument of the call below
    request.mKind = As<WantDefinitionTypeView>(handler)->GetObjectType();

    switch (request.mKind) {
    case 0:
        request.mExtra = static_cast<uint16_t>(second);
        break;
    case 1: {
        const int16_t other = ResolveEntityId(second, flagB);
        if (other == 0) Raise(0x1c);
        request.mValue = static_cast<uint16_t>(other); // only the low word is stored
        request.mExtra = static_cast<uint16_t>(third);
        break;
    }
    case 3:
        request.mKind = 2;
        [[fallthrough]];
    case 2:
        if (second != 0) {
            void *table = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectTable());
            void *object = As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(second));
            if (object) {
                void *entry = reinterpret_cast<void *>(As<ifaces::cTSObject>(object)->GetObjectInfo());
                if (entry) {
                    if (As<ifaces::cITSObjectSelector>(entry)->GetMaster() != nullptr) {
                        entry = As<ifaces::cITSObjectSelector>(entry)->GetMaster();
                    }
                    request.mValue = As<ifaces::cITSObjectSelector>(entry)->GetGUID();
                }
            }
            if (request.mValue == 0) Raise(0x17);
        } else {
            request.mValue = 0;
        }
        request.mExtra = static_cast<uint16_t>(third);
        extraId = static_cast<uint16_t>(second);
        break;
    case 4:
        request.mValue = static_cast<uint16_t>(second); // only the low word is stored
        request.mExtra = static_cast<uint16_t>(third);
        break;
    case 5:
    case 6: {
        void *table = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectTable());
        void *object = As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(second));
        if (!object) Raise(0x17);
        void *entry = reinterpret_cast<void *>(As<ifaces::cTSObject>(object)->GetObjectInfo());
        // ORIGINAL-BUG: the entry is used without a null check (kinds 5 and 6); an object without one crashes.
        request.mValue = As<ifaces::cITSObjectSelector>(entry)->GetGUID();
        request.mExtra = static_cast<uint16_t>(third);
        break;
    }
    default:
        break;
    }

    const uint8_t answer = As<WantSimulatorView>(registry)->ForEachWantOf(
        static_cast<uint32_t>(static_cast<uint16_t>(entity)), key, &request, static_cast<uint32_t>(extraId));
    return answer != 0 ? 1u : 0u;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x31
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimSObject::Prim31(void *frame, const PrimParamView * /*param*/)
{
    void *table = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectTable());
    const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    void *person = As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(id));
    if (!person) Raise(0x15);

    // Declared in the original's order, so the references are released in its order (last taken first).
    Held a, b, c, d, e;
    constexpr uint32_t kInterface = 0x99c7f5a;
    As<ifaces::cTSObject>(person)->QueryInterface(kInterface, &a.mRef.mObject);

    // The interface is used without a check: a failed query is a crash (a null object plus 4).
    // ORIGINAL-BUG: the result of the interface query is not checked; without the interface the next call goes through a
    // bogus subobject at address 4.
    void *sub = static_cast<uint8_t *>(a.mRef.mObject) + 4;
    b.AddRefAndHold(reinterpret_cast<void *>(As<ifaces::cTSTreeSim>(sub)->FindLastRealFrame()));
    if (b.mRef.mObject) {
        c.AddRefAndHold(reinterpret_cast<void *>(As<ifaces::cTSTreeStackElem>(b.mRef.mObject)->GetOwner()));
        if (!c.mRef.mObject) Raise(0x44e);
        const uint16_t first = static_cast<uint16_t>(As<ifaces::cTSTreeStackElem>(b.mRef.mObject)->GetTreeId());
        d.AddRefAndHold(As<ifaces::cTSBehavior>(c.mRef.mObject)->GetTree(static_cast<uint32_t>(first)));
        if (!d.mRef.mObject) Raise(0x44f);
        const uint16_t second = As<ifaces::cTSTreeStackElem>(b.mRef.mObject)->GetNodeIndex();
        e.AddRefAndHold(As<ifaces::cITSBehaviorTree>(d.mRef.mObject)->GetNode(static_cast<uint32_t>(second)));
        if (e.mRef.mObject) {
            if (static_cast<int16_t>(As<ifaces::cTSBehaviorNode>(e.mRef.mObject)->GetOpcode()) == 0) {
                As<ifaces::cITSTreeStackElem>(b.mRef.mObject)->SetArg(0, 0);
                const int16_t value = static_cast<int16_t>(As<ifaces::cTSObject>(person)->GetObjectId());
                As<ifaces::GscObjectTable>(table)->NotifyObjectReset(static_cast<int32_t>(value), 0);
            } else if (static_cast<int16_t>(As<ifaces::cTSBehaviorNode>(e.mRef.mObject)->GetOpcode()) == 0x11) {
                // Clear arg 0 on opcode 0x11 (IdleForInput) as well.
                As<ifaces::cITSTreeStackElem>(b.mRef.mObject)->SetArg(0, 0);
            }
        }
    }
    return 1;
}

