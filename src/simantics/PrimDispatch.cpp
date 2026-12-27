#include "simantics/PrimDispatch.h"

#include "simantics/PrimAA.h"
#include "simantics/PrimGenericSimCall.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSPerson.h"

#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/ObjectTrackerHost.h"
#include "simantics/OperandReader.h"
#include "simantics/PrimHandlers.h"
#include "simantics/PrimMid.h"
#include "simantics/PrimPerson.h"
#include "simantics/PrimR.h"
#include "simantics/PrimS.h"
#include "simantics/PrimSetToNext.h"
#include "simantics/PrimT.h"
#include "simantics/PrimW.h"
#include "simantics/PrimX.h"

#include <cstring>
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSTreeStackElem.h"

namespace {

// ---- the slots no generated interface names yet ----------------------------------------------------------------

// The primary vtable of the object the shared case forwards to; only slot 246 (RunNode, 0x53e560) is called.
class NodeRunner : public vtable_detail::Pad<246> {
public:
    virtual int32_t RunNode(void *frame, void *node) = 0; // 246
};

// The person's +0x2ec face (cITSPerson's), as far as its slot 12 goes: the table of the 0xe7 person data words (0x51aa50).
class PersonDataFace : public vtable_detail::Pad<12> {
public:
    virtual int16_t *GetPersonDataTable() = 0; // 12
};

// cITSTreeTableEntry, the motive advertisements of an interaction: for a motive and the person's life stage the
// addresses of the change it promises (owner 0x0c), the least it promises (0x1d) and the kind of the advertisement,
// 0..0x16 (0x1c).
class MotiveAdView : public vtable_detail::Pad<53> {
public:
    virtual int16_t *GetMotiveAdDelta(int32_t motive, uint32_t lifeStage) = 0;
    virtual int16_t *GetMotiveAdMin(int32_t motive, uint32_t lifeStage) = 0;
    virtual int16_t *GetMotiveAdType(int32_t motive, uint32_t lifeStage) = 0;
};

// cITSSimSystem slot 63 (0x418aa0): the interaction table entry whose check tree is running.
class SimSystemView : public vtable_detail::Pad<63> {
public:
    virtual MotiveAdView *GetOwnEntry() = 0; // 63
};

// The tree-sim subobject (object + 4) as the operand reader sees it.
struct PersonTreeSimView {
    uint8_t mSimFields[0x44];   // the other cTSTreeSim fields (TreeSim.h), not used here
    SimSystemView *mSimSystem;  // +0x44 cTSTreeSim::mServiceC
};

// The param of opcode 0x1e: the selector at +4 is all the dispatch reads.
class PersonSelectorParam : public vtable_detail::Pad<1> { // a polymorphic XPrimParam
public:
    int16_t mSelector; // +0x04
};

// ---- the handler table ----------------------------------------------------------------------------------------

template <typename T, uint32_t (T::*M)(void *, const PrimParamView *)> uint32_t Via(void *subject, void *frame, void *param)
{
    return (static_cast<T *>(subject)->*M)(frame, static_cast<const PrimParamView *>(param));
}

// The Expression handler returns a signed value; the dispatch stores eax as it is.
uint32_t ViaExpression(void *subject, void *frame, void *param)
{
    return static_cast<uint32_t>(static_cast<ExpressionPrimitive *>(subject)->Execute(frame, static_cast<ExpressionParam *>(param)));
}

uint32_t ViaSetToNext(void *subject, void *frame, void *param)
{
    return static_cast<SetToNextObject *>(subject)->SetToNext(frame, param);
}

// The handlers nobody has replaced yet: __thiscall (this, frame, param), ret 8.
using OriginalHandler = uint32_t(__thiscall *)(void *, void *, void *);


PrimHandlerTable MakeTable()
{
    PrimHandlerTable t;
    std::memset(&t, 0, sizeof(t));
    auto &h = t.mByOpcode;
    h[0x00] = Via<PrimMidObject, &PrimMidObject::Idle>;
    h[0x01] = Via<PrimGscObject, &PrimGscObject::GenericSimCall>;
    h[0x02] = ViaExpression;
    h[0x07] = Via<PrimObject, &PrimObject::Prim07>;
    h[0x08] = Via<PrimObject, &PrimObject::Random>;
    // 0x0a: no handler, the dispatch sets result 1 itself.
    h[0x0b] = Via<PrimMidObject, &PrimMidObject::DistanceTo>;
    h[0x0c] = Via<PrimMidObject, &PrimMidObject::DirectionTo>;
    h[0x0d] = Via<PrimRObject, &PrimRObject::Prim0D>;
    h[0x0e] = Via<PrimRObject, &PrimRObject::Prim0E>;
    h[0x0f] = Via<PrimObject, &PrimObject::Prim0F>;
    h[0x10] = Via<PrimRObject, &PrimRObject::Prim10>;
    h[0x12] = Via<PrimRObject, &PrimRObject::Prim12>;
    h[0x14] = Via<PrimMidObject, &PrimMidObject::Prim14>;
    h[0x17] = Via<PrimTObject, &PrimTObject::Prim17>;
    h[0x19] = Via<PrimMidObject, &PrimMidObject::Budget>;
    h[0x1a] = Via<PrimRObject, &PrimRObject::Prim1A>;
    h[0x1c] = Via<PrimRObject, &PrimRObject::Prim1C>;
    h[0x1f] = ViaSetToNext;
    h[0x20] = Via<PrimMidObject, &PrimMidObject::Prim20>;
    h[0x21] = Via<PrimMidObject, &PrimMidObject::Prim21>;
    h[0x22] = Via<PrimSObject, &PrimSObject::Prim22>;
    h[0x23] = Via<PrimMidObject, &PrimMidObject::Prim23>;
    h[0x24] = Via<PrimTObject, &PrimTObject::Prim24>;
    h[0x2a] = Via<PrimSObject, &PrimSObject::Prim2A>;
    h[0x2e] = Via<PrimXObject, &PrimXObject::Prim2E>;
    h[0x30] = Via<PrimMidObject, &PrimMidObject::Prim30>;
    h[0x31] = Via<PrimSObject, &PrimSObject::Prim31>;
    h[0x32] = Via<PrimSObject, &PrimSObject::Prim32>;
    h[0x33] = Via<PrimWObject, &PrimWObject::Prim33>;
    // 0x69, 0x6a, 0x6b, 0x6c, 0x6e, 0x6f: the shared case (forwarded through the interface 0x5a6216f6).
    h[0x6d] = Via<PrimAAObject, &PrimAAObject::Prim6D>;
    h[0x70] = Via<PrimAAObject, &PrimAAObject::Prim70>;
    h[0x71] = Via<PrimTObject, &PrimTObject::Prim71>;
    h[0x73] = Via<PrimXObject, &PrimXObject::Prim73>;
    h[0x76] = Via<PrimTObject, &PrimTObject::Prim76>;
    h[0x77] = Via<PrimSObject, &PrimSObject::Prim77>;
    h[0x7a] = Via<PrimMidObject, &PrimMidObject::OnTimer>;
    h[0x7b] = Via<PrimSObject, &PrimSObject::Prim7B>;
    h[0x7c] = Via<PrimSObject, &PrimSObject::Prim7C>;
    h[0x7e] = Via<PrimMidObject, &PrimMidObject::Prim7E>;
    return t;
}

// The reference the shared case keeps in its frame: released (slot 2) when the case throws or returns.
struct HeldInterface {
    ifaces::ObjectTrackerHost *mHost = nullptr;
    HeldInterface() = default;
    HeldInterface(const HeldInterface &) = delete;
    HeldInterface &operator=(const HeldInterface &) = delete;
    ~HeldInterface() noexcept
    {
        if (mHost) mHost->Release();
    }
};

constexpr uint32_t kIidForwarder = 0x5a6216f6;

} // namespace

const PrimHandlerTable &DefaultPrimHandlers()
{
    static const PrimHandlerTable table = MakeTable();
    return table;
}

// 0x534650. The EH frame covers only the interface reference (unwound by releasing it).
uint8_t DispatchPrimitive(void *subject, void *frame, void *node, int32_t *result, const PrimHandlerTable &table)
{
    *result = -1;
    void *const param = reinterpret_cast<void *>(As<ifaces::cTSBehaviorNode>(node)->GetParam());
    const int32_t opcode = static_cast<int16_t>(As<ifaces::cTSBehaviorNode>(node)->GetOpcode());

    if (static_cast<uint32_t>(opcode) >= static_cast<uint32_t>(kPrimOpcodeCount)) return 0;

    switch (opcode) {
    case 0x0a:
        *result = 1;
        return 1;
    case 0x69:
    case 0x6a:
    case 0x6b:
    case 0x6c:
    case 0x6e:
    case 0x6f: {
        // Slot 104 says whether the object forwards; then the interface's owner chain leads to the object that
        // runs the primitive (slot 246 of it), unless that is this object or it has no attribute table (slot 64).
        auto *const object = As<ifaces::cTSObject>(subject);
        if (object->ForwardsPrimitives()) {
            HeldInterface held;
            void *forwarder = nullptr;
            object->QueryInterface(kIidForwarder, &forwarder);
            held.mHost = static_cast<ifaces::ObjectTrackerHost *>(forwarder);
            ifaces::cTSObject *const target = held.mHost->GetLeadHost()->GetMainObject();
            if (target != object && target->GetAttributeTable() != nullptr) {
                *result = As<NodeRunner>(target)->RunNode(frame, node);
                ifaces::ObjectTrackerHost *const toRelease = held.mHost;
                held.mHost = nullptr;
                if (toRelease) toRelease->Release();
                return 1;
            }
        }
        // Declined: the opcode is asked for again and picks the error (0x92 for ChangeLight, else 0x47).
        const int16_t again = static_cast<int16_t>(As<ifaces::cTSBehaviorNode>(node)->GetOpcode());
        if (again == 0x6f) throw static_cast<short>(0x92);
        throw static_cast<short>(0x47);
    }
    default: {
        const PrimHandlerFn handler = table.mByOpcode[opcode];
        if (!handler) return 0;
        *result = static_cast<int32_t>(handler(subject, frame, param));
        return 1;
    }
    }
}

uint8_t PrimDispatchObject::Dispatch(void *frame, void *node, int32_t *result)
{
    return DispatchPrimitive(this, frame, node, result, DefaultPrimHandlers());
}

// ---------------------------------------------------------------------------------------------------------
// cTSPerson::vf332
// ---------------------------------------------------------------------------------------------------------

namespace {

uint8_t BaseDispatch(void *subject, void *frame, void *node, int32_t *result)
{
    return DispatchPrimitive(subject, frame, node, result, DefaultPrimHandlers());
}

} // namespace

const PersonPrimHandlers &DefaultPersonPrimHandlers()
{
    static const PersonPrimHandlers handlers = {Via<PrimPersonObject, &PrimPersonObject::Prim03>,
                                                Via<PrimPersonObject, &PrimPersonObject::IdleForInput>,
                                                Via<PrimPersonObject, &PrimPersonObject::Prim1E0>};
    return handlers;
}

// 0x51e4c0 (no EH frame).
uint8_t DispatchPersonPrimitive(void *subject, void *frame, void *node, int32_t *result, ObjectDispatchFn base,
                                const PersonPrimHandlers &handlers)
{
    *result = -1;
    void *const param = reinterpret_cast<void *>(As<ifaces::cTSBehaviorNode>(node)->GetParam());
    const int32_t opcode = static_cast<int16_t>(As<ifaces::cTSBehaviorNode>(node)->GetOpcode());

    switch (opcode) {
    case 0x03:
        *result = static_cast<int32_t>(handlers.mOp03(subject, frame, param));
        return 1;
    case 0x11: // IdleForInput
        *result = static_cast<int32_t>(handlers.mOp11(subject, frame, param));
        return 1;
    case 0x1d:
        *result = static_cast<int32_t>(As<ifaces::cTSPerson>(subject)->SetMotiveDelta(frame, static_cast<const PrimParamView *>(param)));
        return 1;
    case 0x1e: {
        // The frame's slot 12 word must be non-zero, the param present and its selector 0..3: selector 0 runs
        // 0x525520, the others leave the result at -1.
        if (static_cast<int16_t>(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId())) == 0) throw static_cast<short>(0x15);
        if (!param) throw static_cast<short>(0x0a);
        const int32_t selector = static_cast<const PersonSelectorParam *>(param)->mSelector;
        if (static_cast<uint32_t>(selector) > 3) throw static_cast<short>(0x0d);
        if (selector == 0) *result = static_cast<int32_t>(handlers.mOp1E0(subject, frame, param));
        return 1;
    }
    case 0x25:
        *result = static_cast<int32_t>(As<ifaces::cTSPerson>(subject)->TestInteractingWith(frame, static_cast<const PrimParamView *>(param)));
        return 1;
    default:
        return base(subject, frame, node, result);
    }
}

uint8_t PrimDispatchPerson::Dispatch(void *frame, void *node, int32_t *result)
{
    return DispatchPersonPrimitive(this, frame, node, result, BaseDispatch, DefaultPersonPrimHandlers());
}

// ---------------------------------------------------------------------------------------------------------
// cTSPerson::vf4_7
// ---------------------------------------------------------------------------------------------------------

namespace {

uint32_t BaseReader(void *s, int32_t owner, uint32_t id, SimDataRef *dest, uint32_t *floatDest, uint32_t *zeroed, uint32_t clearFlag,
                    uint32_t arg7)
{
    return static_cast<SimOperandSource *>(s)->Read(owner, id, dest, floatDest, zeroed, clearFlag, arg7);
}

// The object must report 2 from its slot 98 (the person kind) for any of the person's own owners.
void RequirePerson(ifaces::cTSObject *person)
{
    if (person->ObjectKind() != 2) throw static_cast<short>(0x1c);
}

} // namespace

// 0x51b870 (no EH frame). `s` is the cTSTreeSim subobject (object + 4).
uint32_t PersonReadOperand(void *s, int32_t ownerArg, uint32_t idArg, SimDataRef *destArg, uint32_t *floatDest, uint32_t *zeroed,
                           uint32_t clearFlag, [[maybe_unused]] uint32_t arg7, OperandReadFn base)
{
    uint8_t *const sub = static_cast<uint8_t *>(s);
    auto *const object = As<ifaces::cTSObject>(sub - 4);
    auto *const personData = As<PersonDataFace>(sub + 0x2ec);

    SimDataRef local;
    SimDataRef *const d = destArg ? destArg : &local;
    d->Reset();
    if (floatDest) *floatDest = 0;
    if (zeroed) *zeroed = 0;

    const uint16_t idu = static_cast<uint16_t>(idArg);
    const int16_t id16 = static_cast<int16_t>(idArg);
    const int16_t ownerKind = static_cast<int16_t>(ownerArg);
    int16_t *table = nullptr;

    switch (ownerKind) {
    case 0x0c:
    case 0x1d:
    case 0x1c:
        break;
    case 0x12: {
        RequirePerson(object);
        if (idu > 0xe6) throw static_cast<short>(0x21);
        table = personData->GetPersonDataTable();
        static_cast<OperandRef *>(d)->MakeFromBase(table, id16, 0xe7);
        break;
    }
    case 0x1e: {
        RequirePerson(object);
        if (idu > 7) throw static_cast<short>(2);
        const uint16_t index = static_cast<uint16_t>(object->GetArgument(idArg));
        if (index > 0xe6) throw static_cast<short>(0x21);
        table = personData->GetPersonDataTable();
        static_cast<OperandRef *>(d)->MakeFromBase(table, static_cast<int16_t>(index), 0xe7);
        break;
    }
    default:
        return base(s, ownerArg, idArg, d, floatDest, zeroed, clearFlag, 0);
    }

    int16_t *run = nullptr;
    if (ownerKind == 0x0c || ownerKind == 0x1d || ownerKind == 0x1c) {
        RequirePerson(object);
        if (idu > 0xf) throw static_cast<short>(0x1a);
        const uint32_t extra = As<ifaces::cITSPerson>(sub + 0x2ec)->GetLifeStage();
        MotiveAdView *const ads = reinterpret_cast<PersonTreeSimView *>(sub)->mSimSystem->GetOwnEntry();
        const int32_t id32 = static_cast<int32_t>(id16);
        run = ownerKind == 0x0c   ? ads->GetMotiveAdDelta(id32, extra)
              : ownerKind == 0x1d ? ads->GetMotiveAdMin(id32, extra)
                                  : ads->GetMotiveAdType(id32, extra);
        d->mLength = run != nullptr ? 1 : 0;
        d->mIndex = 0;
        d->mPtr = run;
        d->mMin = INT16_MIN;
        d->mMax = INT16_MAX;
        if (!run) throw static_cast<short>(0x1a);
        if (ownerKind == 0x1c) {
            d->mMin = 0;
            d->mMax = 0x16;
        }
    }

    const uint32_t value = static_cast<uint16_t>(d->Get());

    if (ownerKind == 0x1c) {
        // The stored value must be 0..0x16; otherwise it is clamped in place and the read fails.
        if (*run < 0) {
            *run = 0;
            throw static_cast<short>(0x14);
        }
        if (*run > 0x16) {
            *run = 0x16;
            throw static_cast<short>(0x14);
        }
    }

    if (static_cast<uint8_t>(clearFlag) != 0) {
        d->Reset();
        if (floatDest) *floatDest = 0;
    }
    return value;
}

uint32_t PersonOperandSource::Read(int32_t owner, uint32_t id, SimDataRef *dest, uint32_t *floatDest, uint32_t *zeroed,
                                   uint32_t clearFlag, uint32_t arg7)
{
    return PersonReadOperand(this, owner, id, dest, floatDest, zeroed, clearFlag, arg7, BaseReader);
}
