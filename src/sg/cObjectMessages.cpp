#include "sg/cObjectMessages.h"

#include "app/AppInit.h"         // IsOptionSet (option 7, the seasons)
#include "game/vtable.h"         // As
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"  // GetCachedMessageServer
#include "rz/Singleton_20ddfb.h" // TSGlobals (the simulator's globals, ifaces::cITSGlobals)
#include "rz/cRZMessage2Standard.h"
#include "sg/SgSystemService.h"  // GetCachedStateService
#include "sg/cIChoreoQueue.h"
#include "sg/cILocomotable.h"
#include "sg/cIPerson.h"
#include "sg/cSeasonManager.h"
#include "sg/cITSSGSystem.h"
#include "ts/cTSString.h"

#include <cstring>
#include <vector>

namespace nTSSG {

namespace {

using ifaces::cTSObject;
using ifaces::cTSTreeStackElem;
using ifaces::ObjectTracker;
using ifaces::ObjectTrackerHost;
using nGZSceneDBAnim::cIChoreoQueue;

constexpr uint32_t kAggregateFace = 0x13c; // `this` of the aggregate bodies

// The SimAntics opcodes AfterPrimitive acts on (docs/subsystems.md, the primitive table).
constexpr int16_t kOpExpression = 2, kOpSnap = 0x2e, kOpSnapInto = 0x71;
constexpr short kErrorNoObject = 0x17;
constexpr short kErrorNoSceneObject = 0x48;

// SnapInto's operand: byte +0xf, bit 2 (the held object hears the try event too).
constexpr int kSnapIntoFlags = 0xf;
constexpr uint8_t kSnapIntoTryEvent = 4;
constexpr uint32_t kTryEventKind = 0;
constexpr const char *kTryElementEvent = "OnTryElement";
constexpr const char *kPostTryElementEvent = "OnPostTryElement";

// Expression's operand: the data owner byte (+0xa) and its field word (+4).
constexpr int kExpressionField = 4, kExpressionOwner = 0xa;
constexpr uint8_t kOwnerAttribute = 3, kStackObjectAttribute = 4, kOwnerPersonData = 0x12,
                  kStackObjectPersonData = 0x13;
constexpr uint16_t kModelEntryField = 0, kAnimationOffField = 0x38, kPersonData51 = 0x51;
constexpr uint32_t kModelEntryAttribute = 0, kAnimationOffAttribute = 0x38, kNotifyAttribute = 0x3b;
constexpr int16_t kNotifyValue = 0x9c;
constexpr uint32_t kPersonIid = 0x5a69d3d5; // ifaces::cITSPerson
constexpr uint32_t kPersonDataFlag = 1;
constexpr int32_t kPersonDataBits = 7;
constexpr int32_t kPersonKind = 2; // ObjectKind

constexpr uint32_t kModelClass = 0xfa1c39f7;
constexpr uint32_t kTrackerIid = 0x5a6216f6;   // cIEdithMTObject (ifaces::ObjectTracker), the multi-tile tracker

// The model's string table (its entries are attribute 0 + 1).
constexpr uint16_t kModelNameTable = 0x85;

constexpr uint32_t kTakeOutArg0 = 1, kTakeOutArg1 = 0, kPlaceArg2 = 0;
constexpr uint32_t kOptionSeasons = 7;
constexpr uint8_t kLoadModelReload = 1;

constexpr int32_t kAdvanceEndInPose = 1;
constexpr uint32_t kAdvanceStepArg = 0;
constexpr const char *kDisableSimText = "Expression primitive: disable Sim";

constexpr uint32_t kModelChangedMessage = 0x318853dc;

cObjectMembers *FromAggregate(void *aggregate)
{
    return reinterpret_cast<cObjectMembers *>(static_cast<uint8_t *>(aggregate) - kAggregateFace);
}

uint16_t OperandWord(const uint8_t *operand, int offset)
{
    uint16_t word;
    std::memcpy(&word, operand + offset, sizeof word);
    return word;
}

// A counted reference (slot 2 on its own table) released when the scope ends.
template <class T> struct ReleasedRef {
    T *mObject = nullptr;
    ReleasedRef() = default;
    ReleasedRef(const ReleasedRef &) = delete;
    ReleasedRef &operator=(const ReleasedRef &) = delete;
    ~ReleasedRef() { Reset(); }
    void Reset()
    {
        T *const old = mObject;
        mObject = nullptr;
        if (old) old->Release();
    }
    struct Out {
        ReleasedRef &mRef;
        void *mRaw = nullptr;
        explicit Out(ReleasedRef &ref) : mRef(ref) { mRef.Reset(); }
        ~Out() { mRef.mObject = static_cast<T *>(mRaw); }
        operator void **() { return &mRaw; }
    };
    Out OutParam() { return Out(*this); }
};

// A face released through its virtual base `Base` when the scope ends, as RZAutoRef::ReleaseVirtualBase does.
template <class Face, class Base> struct ReleasedThroughBase {
    Face *mFace = nullptr;
    ReleasedThroughBase() = default;
    ReleasedThroughBase(const ReleasedThroughBase &) = delete;
    ReleasedThroughBase &operator=(const ReleasedThroughBase &) = delete;
    ~ReleasedThroughBase() { Reset(); }
    void Reset()
    {
        Face *const old = mFace;
        mFace = nullptr;
        if (old) static_cast<Base *>(old)->Release();
    }
    struct Out {
        ReleasedThroughBase &mRef;
        void *mRaw = nullptr;
        explicit Out(ReleasedThroughBase &ref) : mRef(ref) { mRef.Reset(); }
        ~Out() { mRef.mFace = static_cast<Face *>(mRaw); }
        operator void **() { return &mRaw; }
    };
    Out OutParam() { return Out(*this); }
};

// An object counted while the scope holds it.
template <class T> struct Counted {
    T *mObject;
    explicit Counted(T *object) : mObject(object)
    {
        if (mObject) mObject->AddRef();
    }
    Counted(const Counted &) = delete;
    Counted &operator=(const Counted &) = delete;
    ~Counted()
    {
        if (mObject) mObject->Release();
    }
};

// A child taken out of its container while the model loads (12 bytes, the game's std::vector element: its
// _Emplace_reallocate is 0x255b30, its _Destroy_range 0x255a80). Copies count both objects; there is no move.
struct SlottedChild {
    int16_t index = 0;
    cTSObject *child = nullptr;
    cTSObject *container = nullptr;
    SlottedChild() = default;
    SlottedChild(const SlottedChild &other) : index(other.index), child(other.child), container(other.container)
    {
        if (child) child->AddRef();
        if (container) container->AddRef();
    }
    SlottedChild &operator=(const SlottedChild &) = delete;
    ~SlottedChild()
    {
        if (container) container->Release();
        if (child) child->Release();
    }
};
static_assert(sizeof(SlottedChild) == 12, "the game's element");

// The children of `objects()` (asked again for each use, as the original does) taken out and kept with their index and
// container (also `objects()`, counted when there is one).
template <class Objects> void TakeOutChildren(std::vector<SlottedChild> &children, Objects objects)
{
    const int32_t count = static_cast<int32_t>(objects()->GetSlotCount());
    for (int32_t i = 0; i < count; ++i) {
        Counted<cTSObject> child(objects()->GetSlotObject(i));
        if (!child.mObject) continue;
        SlottedChild slotted;
        if (cTSObject *const container = objects()) {
            container->AddRef();
            slotted.container = container;
        }
        slotted.index = static_cast<int16_t>(i);
        child.mObject->AddRef();
        slotted.child = child.mObject;
        children.push_back(slotted);
        child.mObject->RemoveFromContainerSlot(kTakeOutArg0, kTakeOutArg1);
    }
}

// A string-table text, destroyed at the end of its scope (as a cRZString).
struct TableText {
    union {
        cTSString value;
    };
    TableText(uint16_t entry, uint32_t group)
    {
        value.Construct(kModelNameTable, entry, group, 1, cTSString::kStringTableType);
    }
    ~TableText() { value.Destruct(); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
};

struct HeldMessage {
    cIGZMessage2Standard *mMessage;
    explicit HeldMessage(cIGZMessage2Standard *message) : mMessage(message) {}
    HeldMessage(const HeldMessage &) = delete;
    HeldMessage &operator=(const HeldMessage &) = delete;
    ~HeldMessage()
    {
        if (mMessage) mMessage->Release();
    }
};

class AfterPrimitiveOp {
public:
    explicit AfterPrimitiveOp(cObjectMembers *members) : mSelf(members) {}

    void Run(void *elemObject, void *nodeObject)
    {
        auto *const node = As<ifaces::cTSBehaviorNode>(nodeObject);
        switch (static_cast<int16_t>(node->GetOpcode())) {
        case kOpExpression:
            AfterExpression(As<cTSTreeStackElem>(elemObject), node->GetParam());
            return;
        case kOpSnap:
            mSelf->Face()->OnPostEvent(kPostTryElementEvent);
            return;
        case kOpSnapInto:
            if (mSelf->mHeld90) ReleaseSnapTarget(node->GetParam());
            return;
        default:
            return;
        }
    }

private:
    cObjectMembers *mSelf;

    // The object an Expression's data owner names: the owner, or with `stackObject` the stack object. The owner is
    // asked for first either way, as the original does; a missing object is the error 0x17.
    cTSObject *ExpressionObject(cTSTreeStackElem *elem, bool stackObject)
    {
        cTSObject *target = mSelf->Face()->GetOwner();
        if (stackObject) {
            ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
            target = As<cTSObject>(objects->FindObject(static_cast<int16_t>(elem->GetStackObjectId())));
        }
        if (!target) throw kErrorNoObject;
        return target;
    }

    // The model `name` loaded into the object's scene object, its slotted children taken out around it.
    static void LoadModelNamed(cTSObject *target, cTSString &name)
    {
        ReleasedThroughBase<cIObject, cIEdithObjectAggregate> scene;
        if (!target->FindModelInterface(kModelClass, cIObject::kIid, scene.OutParam())) throw kErrorNoSceneObject;
        cIObject *const sceneObject = scene.mFace;
        std::vector<SlottedChild> children;
        ReleasedRef<ObjectTracker> tracker;
        if (target->QueryInterface(kTrackerIid, tracker.OutParam())) {
            ObjectTrackerHost *host = tracker.mObject->GetHost();
            if (host) host->AddRef();
            while (host) {
                ObjectTrackerHost *const current = host;
                TakeOutChildren(children, [current] { return current->GetMainObject(); });
                ObjectTrackerHost *const next = host->GetNextHost();
                // ORIGINAL-BUG (0x2601d0): a host that answers itself as the next one is walked again for ever.
                if (next != host) {
                    if (next) next->AddRef();
                    host = next;
                    current->Release();
                }
            }
        } else {
            TakeOutChildren(children, [target] { return target; });
        }

        bool loaded = false;
        if (static_cast<uint8_t>(appinit::IsOptionSet(kOptionSeasons))) {
            auto *const state = static_cast<cITSSGSystem *>(GetCachedStateService());
            if (auto *const seasons = static_cast<cISeasonManager *>(state->GetSeasonManager()))
                loaded = seasons->ApplySeason(sceneObject, const_cast<cIGZString *>(name.AsInterface()), nullptr);
        } else {
            loaded = sceneObject->LoadModel(name.mString.ToChar(), kLoadModelReload) != 0;
        }
        for (size_t i = 0; i < children.size(); ++i) {
            const SlottedChild &slotted = children[i];
            if (slotted.child)
                slotted.child->PutInContainerSlot(slotted.container, static_cast<int32_t>(slotted.index), kPlaceArg2);
        }
        if (loaded && !sceneObject->GetOwner()->GetLinkedObject()) sceneObject->GetOwner()->MarkPlacementDirty();
    }

    static void SendModelChanged(cTSObject *target)
    {
        auto *const message = reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
        if (message) message->AddRef();
        HeldMessage held(message);
        if (!message) return;
        message->SetType(kModelChangedMessage);
        const int32_t id = static_cast<int16_t>(target->GetObjectId());
        message->SetData1(static_cast<uint32_t>(id));
        // ORIGINAL-BUG (0x2601d0): the message server is not null-checked.
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
    }

    // Expression, field 0: the model reloaded when attribute 0 changed.
    void ReloadChangedModel(cTSTreeStackElem *elem, bool stackObject)
    {
        cTSObject *const target = ExpressionObject(elem, stackObject);
        const int16_t entry = static_cast<int16_t>(target->GetAttribute(kModelEntryAttribute));
        if (static_cast<int32_t>(entry) == mSelf->mAttribute0) return;
        const uint32_t group = As<ifaces::cTSBehavior>(target->GetTreeOwner())->GetPrivateGroup();
        TableText name(static_cast<uint16_t>(entry + 1), group);
        if (name.value.mString.Strlen() != 0) LoadModelNamed(target, name.value);
        if (static_cast<int16_t>(target->GetAttribute(kNotifyAttribute)) == kNotifyValue) SendModelChanged(target);
    }

    // Expression, field 0x38: a person's animation queue enabled or not by attribute 0x38.
    void SetSimAnimation(cTSTreeStackElem *elem, bool stackObject)
    {
        cTSObject *const target = ExpressionObject(elem, stackObject);
        if (target->ObjectKind() != kPersonKind) return;
        ReleasedThroughBase<cIPerson, cIEdithObjectAggregate> component;
        void *componentRaw = nullptr;
        const bool hasComponent = target->FindModelInterface(kModelClass, cIPerson::kIid, &componentRaw) != 0;
        component.mFace = static_cast<cIPerson *>(componentRaw);
        if (!hasComponent) return;
        const int16_t off = static_cast<int16_t>(target->GetAttribute(kAnimationOffAttribute));
        auto *const loco = static_cast<cILocomotable *>(component.mFace);
        if (off != 0 && loco->IsWalking()) loco->Advance(kAdvanceEndInPose, kDisableSimText, kAdvanceStepArg);
        ReleasedThroughBase<cIChoreoQueue, nGZSceneGraph::cIExtension> queue;
        void *queueRaw = nullptr;
        static_cast<cIObject *>(component.mFace)->FindExtension(cIChoreoQueue::kIid, &queueRaw, nullptr);
        queue.mFace = static_cast<cIChoreoQueue *>(queueRaw);
        // ORIGINAL-BUG (0x2601d0): a component without an animation queue is not checked for: the null queue is called.
        queue.mFace->SetEnabled(off == 0);
    }

    // Expression, field 0x51 (fitness) of the person data: the body's morphs applied again when the low three bits changed.
    void RefreshChangedPerson(cTSTreeStackElem *elem, bool stackObject)
    {
        cTSObject *const target = ExpressionObject(elem, stackObject);
        ReleasedRef<ifaces::cITSPerson> person;
        void *personRaw = nullptr;
        const bool hasPerson = target->QueryInterface(kPersonIid, &personRaw);
        person.mObject = static_cast<ifaces::cITSPerson *>(personRaw);
        if (!hasPerson) return;
        const int32_t data = static_cast<int16_t>(person.mObject->GetPersonData(kPersonData51, kPersonDataFlag));
        if (((mSelf->mPersonData51 ^ data) & kPersonDataBits) == 0) return;
        ReleasedThroughBase<cIPerson, cIEdithObjectAggregate> component;
        if (!target->FindModelInterface(kModelClass, cIPerson::kIid, component.OutParam())) return;
        ReleasedThroughBase<cIChoreoQueue, nGZSceneGraph::cIExtension> queue; // asked for and let go unused
        mSelf->Face()->FindExtension(cIChoreoQueue::kIid, queue.OutParam(), nullptr);
        component.mFace->ApplyMorphs();
    }

    void AfterExpression(cTSTreeStackElem *elem, const uint8_t *operand)
    {
        const uint8_t owner = operand[kExpressionOwner];
        const uint16_t field = OperandWord(operand, kExpressionField);
        if (owner == kOwnerAttribute || owner == kStackObjectAttribute) {
            if (field == kModelEntryField) ReloadChangedModel(elem, owner == kStackObjectAttribute);
            else if (field == kAnimationOffField) SetSimAnimation(elem, owner == kStackObjectAttribute);
        } else if ((owner == kOwnerPersonData || owner == kStackObjectPersonData) && field == kPersonData51) {
            RefreshChangedPerson(elem, owner == kStackObjectPersonData);
        }
    }

    // SnapInto: the held scene object hears the event(s) and is let go.
    void ReleaseSnapTarget(const uint8_t *operand)
    {
        if (operand[kSnapIntoFlags] & kSnapIntoTryEvent) mSelf->mHeld90->OnEvent(kTryEventKind, kTryElementEvent);
        mSelf->mHeld90->OnPostEvent(kPostTryElementEvent);
        cIObject *const held = mSelf->mHeld90;
        mSelf->mHeld90 = nullptr;
        if (held) static_cast<cIEdithObjectAggregate *>(held)->Release();
    }
};

} // namespace

void __fastcall cObjectMessagesBodies::AfterPrimitive(void *aggregate, void *, void *elemObject, void *nodeObject)
{
    AfterPrimitiveOp(FromAggregate(aggregate)).Run(elemObject, nodeObject);
}

} // namespace nTSSG
