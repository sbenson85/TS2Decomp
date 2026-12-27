#include "gz/cIGZString.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/PrimSpatialHelpers.h"
#include "simantics/PrimTCommon.h"
#include "simantics/SnapReport.h"
#include "world/SnapState.h"
#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIModelInterface.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"

#include <cstddef>
#include <cstdint>

using namespace primT;

namespace {

constexpr uint32_t kInterfaceNamed = 0x5a69d3d5u;
constexpr uint32_t kModelClass = 0xfa1c39f7u;
constexpr uint32_t kModelIid = 0xfa1c39edu;
constexpr uint32_t kMsgSnappedObject = 0xaf6129b0u;

#pragma pack(push, 1)
struct SnapIntoParam {
    const void *mHeader; // +0x00
    uint8_t mScopeB;     // +0x04
    uint16_t mIdB;       // +0x05
    uint8_t mScopeA;     // +0x07
    uint16_t mIdA;       // +0x08
    uint8_t mSlot;       // +0x0a
    uint8_t mReserved0B[4]; // +0x0b..+0x0e
    uint8_t mFlags;      // +0x0f
};
#pragma pack(pop)
static_assert(offsetof(SnapIntoParam, mScopeB) == 0x04, "SnapIntoParam layout");
static_assert(offsetof(SnapIntoParam, mIdB) == 0x05, "SnapIntoParam layout");
static_assert(offsetof(SnapIntoParam, mScopeA) == 0x07, "SnapIntoParam layout");
static_assert(offsetof(SnapIntoParam, mIdA) == 0x08, "SnapIntoParam layout");
static_assert(offsetof(SnapIntoParam, mSlot) == 0x0a, "SnapIntoParam layout");
static_assert(offsetof(SnapIntoParam, mFlags) == 0x0f, "SnapIntoParam layout");

// The snap-test state the handler keeps in its frame: built by 0x7f02f0, torn down by 0x7f04e0 whenever the
// handler leaves (also when it throws).
struct SnapState {
    alignas(ObjectPlacement::SnapState) uint8_t mBytes[0x20];
};

// The error report 0x7f0ca0 makes from the state (0x18 bytes): the error code first, an owned reference at +0x10
// that 0x416c90 (RZRefField<0x10>::ReleaseRef) drops, and the kind that 0x7f0c00 switches on.
struct SnapReport {
    uint32_t mCode;      // +0x00 (0x2ecf00 reads it)
    uint8_t mData[0x0c]; // +0x04
    void *mObject;       // +0x10 the owned reference
    uint32_t mKind;      // +0x14
};
static_assert(sizeof(SnapReport) == 0x18, "SnapReport layout");

struct StateGuard {
    SnapState *mState;
    explicit StateGuard(SnapState *state) : mState(state) {}
    StateGuard(const StateGuard &) = delete;
    ~StateGuard()
    {
        ObjectPlacement::SnapStateAdapters::Destruct(reinterpret_cast<ObjectPlacement::SnapState *>(mState), nullptr);
    }
};

struct ReportGuard {
    SnapReport *mReport;
    explicit ReportGuard(SnapReport *report) : mReport(report) {}
    ReportGuard(const ReportGuard &) = delete;
    ~ReportGuard() { reinterpret_cast<RZRefField<0x10> *>(mReport)->ReleaseRef(); }
};

} // namespace

uint32_t PrimTObject::Prim71(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const SnapIntoParam *>(param);
    auto *self = As<ifaces::cTSObject>(this);
    auto *stackFrame = As<ifaces::cTSTreeStackElem>(frame);
    const uint8_t flags = p->mFlags;
    int32_t slotNumber;
    if ((flags & 1) != 0) slotNumber = static_cast<int16_t>(static_cast<uint32_t>(self->GetArgument(0u)));
    else slotNumber = p->mSlot;
    self->SetAttribute(0x34u, 0u);
    self->SetAttribute(0x36u, 0u);

    auto *globals = As<ifaces::cITSGlobals>(mContext);
    auto *table = globals->GetObjectTable();
    const int16_t idA = Read(p->mScopeA, p->mIdA);
    ifaces::cTSObject *objA = table->GetObjectById(static_cast<int32_t>(idA));
    if (!objA) Raise(0x17);
    const int16_t idB = Read(p->mScopeB, p->mIdB);
    ifaces::cTSObject *objB = table->GetObjectById(static_cast<int32_t>(idB));
    if (!objB) Raise(0x17);

    SnapState state;
    ObjectPlacement::SnapStateAdapters::Construct(&state, nullptr);
    StateGuard stateGuard(&state);

    const bool snapped = primspatial::SpatialChecks::CanSnapIntoSlot(
        objB, objA, static_cast<uint32_t>(slotNumber), reinterpret_cast<ObjectPlacement::SnapState *>(&state));
    if (snapped) {
        if ((flags & 2) == 0) {
            objB->PutInContainerSlot(objA, slotNumber, 0u);
            if ((flags & 4) != 0) {
                HeldVirtualBase query;
                query.mRef.ResetVirtualBase();
                objB->FindModelInterface(kModelClass, kModelIid, &query.mRef.mObject);
                if (query.mRef.mObject) As<ifaces::cIModelInterface>(query.mRef.mObject)->ResetRootTransform();
            }
        }
        if (static_cast<uint32_t>(objB->ObjectKind()) == 0x13) {
            cRZMessage2Standard *message = new cRZMessage2Standard; // RZMemory; null when the allocation failed
            if (message) message->AddRef();
            Held holder;
            holder.mRef.mObject = message;
            message->SetType(kMsgSnappedObject);
            message->SetVoid1(objB);
            auto *server = As<ifaces::cIGZMessageServer2>(GetCachedMessageServer());
            server->MessageSend(message);
        }
        return 1;
    }

    auto makeReport = [&](SnapReport *report) {
        reinterpret_cast<const ::SnapStateReports *>(&state)->BuildReport(reinterpret_cast<::SnapErrorReport *>(report));
    };

    // The diagnostic walk over one object that offers the named interface: the original asks for its owner's name and
    // id, formats them into a local string and throws the string away; the calls are made, the text is not.
    auto walkNamed = [](void *named) {
        ifaces::cTSObject *owner = As<ifaces::cITSPerson>(named)->GetSimObject();
        auto *namer = As<ifaces::TokenObjectInfo>(owner->GetObjectInfo());
        (void)namer->GetCatalogName();
        ifaces::cTSObject *owner2 = As<ifaces::cITSPerson>(named)->GetSimObject();
        (void)owner2->GetObjectId();
    };

    // The snap was refused. The context is always set here (it was used above); the original still tests it.
    if (mContext != nullptr && globals->TestingCheatsEnabled()) {
        SnapReport report;
        makeReport(&report);
        ReportGuard reportGuard(&report);
        const uint32_t code = report.mCode; // 0x2ecf00

        Held entry; // the error's string table entry (0x7f0c00 fills it)
        const bool haveEntry = reinterpret_cast<::SnapErrorReport *>(&report)->LookupMessage(&entry.mRef.mObject) != 0;
        if (haveEntry && entry.mRef.mObject != nullptr &&
            static_cast<const cIGZString *>(entry.mRef.mObject)->Strlen() != 0) {
            // "SnapInto failed because : %s": the text (slot 5) is formatted into a local string that is dropped.
            (void)static_cast<const cIGZString *>(entry.mRef.mObject)->ToChar();
        }

        Held namedA;
        objA->QueryInterface(kInterfaceNamed, &namedA.mRef.mObject);
        if (namedA.mRef.mObject) walkNamed(namedA.mRef.mObject);

        if (objB->HasLinkedObject() != 0) {
            Held namedB;
            Held holder;
            const int16_t who = objB->GetContainerId();
            holder.Assign(table->FindObject(static_cast<int32_t>(who)));
            // ORIGINAL-BUG: a missing object (the table's slot 29 answering null) is queried without a check.
            As<ifaces::cTSObject>(holder.mRef.mObject)->QueryInterface(kInterfaceNamed, &namedB.mRef.mObject);
            if (namedB.mRef.mObject) walkNamed(namedB.mRef.mObject);
        }

        auto *table2 = globals->GetObjectTable();
        const int16_t stackId = static_cast<int16_t>(stackFrame->GetStackObjectId());
        auto *stackObject = static_cast<ifaces::cTSObject *>(table2->FindObject(static_cast<int32_t>(stackId)));
        if (stackObject) {
            auto *namer = As<ifaces::TokenObjectInfo>(stackObject->GetObjectInfo());
            (void)namer->GetCatalogName();
            (void)stackObject->GetObjectId();
        }
        self->SetAttribute(0x34u, code + 2);
        return 0;
    }

    SnapReport report;
    makeReport(&report);
    ReportGuard reportGuard(&report);
    self->SetAttribute(0x34u, report.mCode + 2);
    return 0;
}
