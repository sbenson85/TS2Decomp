#include "simantics/PrimS.h"
#include "simantics/PrimSCommon.h"
#include "simantics/PrimSpatialHelpers.h"
#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"

#include <cstddef>
#include <cstdint>

using namespace primS;

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x77, Message (0x59de90)
// ---------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kInterfaceNamed = 0x5a69d3d5u;

#pragma pack(push, 1)
struct MessageParam {
    const void *mHeader;  // +0x00
    uint8_t mFilterKind;  // +0x04
    uint16_t mArg1Id;     // +0x05
    uint8_t mMode;        // +0x07
    uint8_t mFlags;       // +0x08
    uint8_t mTargetScope; // +0x09
    uint16_t mTargetId;   // +0x0a
    uint8_t mMessageCode; // +0x0c
    uint8_t mArg2Scope;   // +0x0d
    uint16_t mArg2Id;     // +0x0e
    uint8_t mArg3Scope;   // +0x10
    uint16_t mArg3Id;     // +0x11
    uint8_t mArg1Scope;   // +0x13
};
#pragma pack(pop)
static_assert(offsetof(MessageParam, mFilterKind) == 0x04, "MessageParam layout");
static_assert(offsetof(MessageParam, mArg1Id) == 0x05, "MessageParam layout");
static_assert(offsetof(MessageParam, mMode) == 0x07, "MessageParam layout");
static_assert(offsetof(MessageParam, mFlags) == 0x08, "MessageParam layout");
static_assert(offsetof(MessageParam, mTargetScope) == 0x09, "MessageParam layout");
static_assert(offsetof(MessageParam, mTargetId) == 0x0a, "MessageParam layout");
static_assert(offsetof(MessageParam, mMessageCode) == 0x0c, "MessageParam layout");
static_assert(offsetof(MessageParam, mArg2Scope) == 0x0d, "MessageParam layout");
static_assert(offsetof(MessageParam, mArg2Id) == 0x0e, "MessageParam layout");
static_assert(offsetof(MessageParam, mArg3Scope) == 0x10, "MessageParam layout");
static_assert(offsetof(MessageParam, mArg3Id) == 0x11, "MessageParam layout");
static_assert(offsetof(MessageParam, mArg1Scope) == 0x13, "MessageParam layout");

// View of cTSObject up to mObjectRegistry (+0x1c4).
struct MessageSelf {
    uint8_t mPrefix[0x1c4];
    ifaces::GscObjectTable *mObjectRegistry; // +0x1c4
};
static_assert(offsetof(MessageSelf, mObjectRegistry) == 0x1c4, "MessageSelf layout");

struct ObjectListNode {
    ObjectListNode *mNext;
    ObjectListNode *mPrev;
    ifaces::cTSObject *mValue;
};

struct ObjectListHead {
    ObjectListNode *mSentinel;
};

struct PersonVectorRange {
    ifaces::cITSPerson *const *mBegin;
    ifaces::cITSPerson *const *mEnd;
};

} // namespace

uint32_t PrimSObject::Prim77(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const MessageParam *>(param);
    auto *self = As<ifaces::cTSObject>(this);
    auto *stackFrame = As<ifaces::cTSTreeStackElem>(frame);
    const uint32_t mode = p->mMode;
    const uint32_t kind = p->mFilterKind;

    // The message: six 16-bit words, built in the frame in this order.
    uint16_t message[6];
    message[0] = static_cast<uint16_t>(Read(p->mArg1Scope, p->mArg1Id));
    message[1] = static_cast<uint16_t>(static_cast<int16_t>(stackFrame->GetStackObjectId()));
    message[2] = p->mMessageCode;
    message[3] = static_cast<uint16_t>(Read(p->mArg2Scope, p->mArg2Id));
    message[4] = static_cast<uint16_t>(Read(p->mArg3Scope, p->mArg3Id));
    message[5] = static_cast<uint16_t>(self->GetArgument(0));

    auto *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();

    // Param byte +8: bit 1 delivers to the one object operand 4 names.
    if ((p->mFlags >> 1) & 1) {
        const int16_t id = Read(p->mTargetScope, p->mTargetId);
        auto *target = static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(id)));
        if (!target) Raise(0x17);
        self->RunEntryTreeOf(target, message);
        return 1;
    }

    const int32_t first = self->GetCategory();
    int16_t second = static_cast<int16_t>(self->GetOwnerId());
    if (p->mFlags & 1) second = Read(p->mTargetScope, p->mTargetId);

    uint32_t delivered = 0;

    if (mode != 6 && mode != 7) {
        // A vector of person pointers: begin/end are read again on every pass.
        auto *list = As<ifaces::GscObjectTable>(self->GetObjectModule());
        const auto *container = static_cast<const PersonVectorRange *>(list->GetPersonsVector());
        ifaces::cITSPerson *const *entry = container->mBegin;
        while (entry != container->mEnd) {
            // The element is read from the vector again at every use, as the original does.
            bool take = false;
            if (mode == 5) {
                take = true;
            } else {
                const int32_t state = static_cast<int16_t>((*entry)->GetPersonData(0x20, 1));
                if (state == 0 && (mode == 0 || mode == 1)) take = true;
                else if (state == 2 && (mode == 2 || mode == 4)) take = true;
                else if (mode == 1 || mode == 3) take = true;
            }
            if (take) {
                // The slot takes no arguments: the three pushed values stay on the stack for the match call.
                ifaces::cTSObject *other = (*entry)->GetSimObject();
                if (primspatial::SpatialChecks::MatchesMessageFilter(other, kind, second, first)) {
                    ifaces::cTSObject *again = (*entry)->GetSimObject();
                    self->RunEntryTreeOf(again, message);
                    delivered = 1;
                }
            }
            ++entry;
        }
    }

    if (mode == 6 || mode == 7) {
        // A std::list of object pointers: the list object's first field is the sentinel node, whose next pointer
        // starts the walk. A node is {next, prev, value}; the end is the sentinel again, read on every pass.
        ifaces::GscObjectTable *holder = reinterpret_cast<const MessageSelf *>(this)->mObjectRegistry;
        const auto *head = static_cast<const ObjectListHead *>(holder->GetObjectList());
        ObjectListNode *node = head->mSentinel->mNext;
        while (node != head->mSentinel) {
            ifaces::cTSObject *element = node->mValue;
            Held held;
            element->QueryInterface(kInterfaceNamed, &held.mRef.mObject);
            if ((held.mRef.mObject == nullptr || mode == 7) &&
                primspatial::SpatialChecks::MatchesMessageFilter(node->mValue, kind, second, first)) {
                self->RunEntryTreeOf(node->mValue, message);
                delivered = 1;
            }
            node = node->mNext;
        }
    }
    return delivered;
}
