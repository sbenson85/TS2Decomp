#include "audio/cTSAudioEvent.h"
#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SgStateMiddle.h"
#include "ifaces/SgStateService.h"
#include "ifaces/SgStateTarget.h"
#include "ifaces/SimServiceB.h"
#include "ifaces/SoundProbe.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIModelInterface.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSTreeStackElem.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "simantics/PrimMid.h"

#include <cstdlib>
#include <cstring>

namespace {

#pragma pack(push, 1)
struct Prim21Params {
    const void *mHeader;
    uint32_t mPadAfterHeader;
    uint16_t mMode;
    uint16_t mCheck;
};
struct OnTimerParams {
    const void *mHeader;
    uint16_t mCount;
    uint8_t mPadAfterCount;
    uint16_t mTimerId;
    uint8_t mFlags;
    uint8_t mOp0Scope;
    uint16_t mOp0Id;
    uint8_t mOp1Scope;
    uint16_t mOp1Id;
    uint8_t mOp2Scope;
    uint16_t mOp2Id;
    uint8_t mKind;
};
struct Prim23Params {
    const void *mHeader;
    uint16_t mIndex;
    uint8_t mPadAfterIndex;
    uint8_t mMode;
    uint8_t mFlags;
};
#pragma pack(pop)
static_assert(offsetof(Prim21Params, mCheck) == 0x0a, "Prim21Params layout");
static_assert(offsetof(OnTimerParams, mKind) == 0x13, "OnTimerParams layout");
static_assert(offsetof(Prim23Params, mFlags) == 0x08, "Prim23Params layout");

[[noreturn]] void Raise(int16_t code)
{
    throw code;
}

// The reference the original keeps in its frame: released (slot 2) when the handler returns or throws.
struct Held {
    RZAutoRef mRef{nullptr};
    ~Held() noexcept { mRef.ReleaseUnguarded(); }
};

// The same for a reference to an object that is released through its virtual base (RZAutoRef::ReleaseVirtualBase).
struct HeldVirtual {
    RZAutoRef mRef{nullptr};
    ~HeldVirtual() noexcept { mRef.ReleaseVirtualBase(); }
};

int __cdecl CompareIds(const void *a, const void *b)
{
    return RankCompare(static_cast<const int32_t *>(a), static_cast<const int32_t *>(b));
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x21
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::Prim21(void * /*frame*/, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const Prim21Params *>(param);
    const uint32_t check = p->mCheck;
    const uint32_t mode = p->mMode;

    int32_t ids[8] = {5, 6, 7, 8, 9, 0xd, 0xe, 0xf};
    Held held; // the original sets the reference up (null) before reading the table
    auto *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();

    constexpr uint32_t kInterface = 0x5a69d3d5;
    if (mode == 1) {
        void *sub = &mSecondary;
        auto *named = As<ifaces::cTSTreeSim>(sub)->GetTopFrame();
        const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(named)->GetStackObjectId());
        void *target = table->FindObject(static_cast<int32_t>(id));
        if (target) {
            held.mRef.Reset();
            As<ifaces::cTSObject>(target)->QueryInterface(kInterface, &held.mRef.mObject);
        }
    } else if (mode != 2) {
        held.mRef.Reset();
        As<ifaces::cTSObject>(this)->QueryInterface(kInterface, &held.mRef.mObject);
    }

    // Nothing was found: the same error as an interface that is not in the state the handler needs.
    if (!held.mRef.mObject) Raise(0xa);
    auto *person = As<ifaces::cITSPerson>(held.mRef.mObject);
    auto *state = person->GetSimObject();
    if (state->ObjectKind() != 2) Raise(0xa);
    if (check > 2) Raise(0x1e);

    // The float table the comparator ranks by (a game global: the comparator is a plain function).
    RankCompareTable() = static_cast<const float *>(person->GetAutonomyScoreTable(0));
    std::qsort(ids, 8, sizeof(int32_t), &CompareIds);
    for (int i = 0; i < 5; ++i) As<ifaces::cTSObject>(this)->SetArgument(static_cast<uint32_t>(i), static_cast<uint32_t>(static_cast<uint16_t>(ids[i])));
    return 1;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x30
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::Prim30(void *frame, const PrimParamView *param)
{
    int16_t id;
    if (static_cast<int16_t>(param->mOperands[0]) != 0) id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    else id = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());

    auto *table = As<ifaces::GscObjectTable>(As<ifaces::cTSObject>(this)->GetObjectModule());
    void *object = table->FindObject(static_cast<int32_t>(id));
    if (object) {
        Held held;
        if (static_cast<uint8_t>(As<ifaces::cIGZCOM>(GZCOM())->GetClassObject(0xcbc79579u, cITSAudioEvent::kIid, &held.mRef.mObject)) != 0) {
            auto *event = static_cast<cITSAudioEvent *>(held.mRef.mObject);
            event->SetEventId(0x2dcae8efu);
            event->SetUint32(0xac5b5b4fu, static_cast<int32_t>(id));
            void *notified = GetCachedSoundProbe();
            if (notified) As<ifaces::SoundProbe>(notified)->OnSoundEvent(held.mRef.mObject);
        }
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x7a, OnTimer
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::OnTimer(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const OnTimerParams *>(param);
    void *context = mContext;
    (void)As<ifaces::cITSGlobals>(context)->GetObjectDefTable(); // asked, the result is not used
    auto *table = As<ifaces::cITSGlobals>(context)->GetObjectTable();
    const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    void *timers = table->FindObject(static_cast<int32_t>(id));
    if (!timers) Raise(0x17);

    const uint32_t kind = p->mKind;
    const uint32_t timerId = p->mTimerId;
    const bool bit3 = ((p->mFlags >> 3) & 1) != 0;
    int32_t count;
    if (bit3) count = As<ifaces::cTSObject>(this)->GetArgument(1);
    else count = p->mCount;

    if (kind == 0) {
        int16_t values[3] = {0, 0, 0};
        uint32_t n = 3;
        void *pointer = values;
        if (p->mFlags & 1) {
            n = As<ifaces::cTSTreeStackElem>(frame)->GetArgCount();
            pointer = As<ifaces::cITSTreeStackElem>(frame)->GetArgAddress(0);
        } else {
            values[0] = ReadOperand(p->mOp0Scope, p->mOp0Id);
            values[1] = ReadOperand(p->mOp1Scope, p->mOp1Id);
            values[2] = ReadOperand(p->mOp2Scope, p->mOp2Id);
        }
        uint32_t flags = 0;
        if ((p->mFlags >> 1) & 1) flags |= 1;
        const int32_t who = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
        const uint32_t result = As<ifaces::cTSObject>(timers)->AddAlarm(
            count, timerId, flags, static_cast<uint32_t>(who), static_cast<int32_t>(n), static_cast<int16_t *>(pointer));
        As<ifaces::cTSObject>(this)->SetArgument(0u, result);
        return 1;
    }
    if (kind == 1) {
        uint32_t flags = 0;
        if ((p->mFlags >> 1) & 1) flags |= 1;
        if ((p->mFlags >> 2) & 1) flags |= 2;
        const int32_t who = As<ifaces::cTSObject>(this)->GetArgument(0);
        As<ifaces::cTSObject>(timers)->UpdateAlarm(count, timerId, flags, static_cast<uint32_t>(who));
        return 1;
    }
    const int32_t who = As<ifaces::cTSObject>(this)->GetArgument(0);
    As<ifaces::cTSObject>(timers)->RemoveAlarm(static_cast<uint32_t>(who));
    return 1;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x23
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::Prim23(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const Prim23Params *>(param);
    auto *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    auto *state = As<ifaces::cTSSimulator>(As<ifaces::cITSGlobals>(mContext)->GetSimulator());

    if (As<ifaces::cTSTreeStackElem>(frame)->GetResumeState() == 0) {
        // The frame has not started: begin it.
        if (static_cast<uint16_t>(state->GetGlobal(0x34)) != 0) return 1;
        uint32_t index = p->mIndex;
        if (p->mFlags & 0x20) index = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(0));
        state->SetGlobal(0x34, static_cast<int32_t>(index));
        state->SetGlobal(0xb, 1);
        As<ifaces::cTSTreeStackElem>(frame)->SetResumeState(1);
        return 2;
    }
    if (As<ifaces::cTSTreeStackElem>(frame)->GetResumeState() != 1) return 1;

    As<ifaces::cTSTreeStackElem>(frame)->SetResumeState(2);
    const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    void *found = table->FindObject(static_cast<int32_t>(id));
    if (!found) Raise(0x17);

    const uint8_t flags = p->mFlags;
    if (((flags >> 6) & 1) == 0) {
        if (state->GetGameSpeed() != 2) state->SetGameSpeed(2, 0);
    }

    if (void *service = GetCachedSingletonB()) {
        auto *serviceB = As<ifaces::SimServiceB>(service);
        if (!As<ifaces::cTSObject>(found)->IsAvailable()) {
            serviceB->ShowLivePicture(0); // hides the picture-in-picture view
            return 1;
        }
        if (flags & 8) {
            const int16_t again = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
            serviceB->GoToObject(static_cast<int32_t>(again));
        } else if (flags & 1) {
            const int16_t again = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
            serviceB->ShowLivePicture(static_cast<int32_t>(again));
            return 2;
        } else {
            serviceB->ShowLivePicture(0);
        }
    }

    // The object is looked up once more (no null check: the original uses the result at once).
    const int16_t third = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    void *object = table->FindObject(static_cast<int32_t>(third));
    HeldVirtual first;
    first.mRef.ResetVirtualBase();
    if (As<ifaces::cTSObject>(object)->QueryModelInterface(0xfa1c39f7u, 0xfa1c39edu, &first.mRef.mObject)) {
        As<ifaces::cIModelInterface>(first.mRef.mObject)->FollowWithCamera();
    }

    void *lister = nTSSG::GetCachedStateService(); // 0x211da3, ours
    void *middle = As<ifaces::SgStateService>(lister)->GetMiddle();
    void *source = As<ifaces::SgStateMiddle>(middle)->GetSource();

    HeldVirtual second;
    // The source's virtual base subobject: the vbptr at +4 points to a table whose second entry is its offset
    // from that vbptr.
    uint8_t *sourceBytes = static_cast<uint8_t *>(source);
    const uint8_t *vbTable = *reinterpret_cast<uint8_t *const *>(sourceBytes + 4);
    const int32_t vbOffset = *reinterpret_cast<const int32_t *>(vbTable + 4);
    void *base = sourceBytes + 4 + vbOffset;
    second.mRef.ResetVirtualBase();
    if (As<ifaces::SgStateTarget>(base)->QueryInterface(0xeaf75329u, &second.mRef.mObject)) {
        auto *target = As<ifaces::SgStateTarget>(second.mRef.mObject);
        const int32_t count = target->GetCount();
        if (count > 0) {
            const uint8_t mode = p->mMode;
            target = As<ifaces::SgStateTarget>(second.mRef.mObject);
            if (mode == 1) target->SetIndex(0);
            else if (mode == 2) target->SetIndex(count / 2);
            else target->SetIndex(count - 1);
        }
    }
    return 2;
}
