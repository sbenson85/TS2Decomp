#include "sg/cActiveAnimSkeletalStep.h"

#include "game/vtable.h"
#include "ifaces/cIAnimResourceConst.h"
#include "ifaces/cIChannelData.h"
#include "sg/AnimChannels.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cBoneDataExtension.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cSharedChannel.h"

#include <cstring>

// cActiveAnimSkeletal::Step (0x9f8610, lane 261121h), one node: the uber's rest rotation, axis and rotation, then the
// add to the outlet, the uber's fields, and the node ended or the held node taken back.
namespace nGZSceneDBAnim::skeletal_step {

namespace {
// Whether the axis applies: an angle (not zero; a NaN counts), or the rig's LocoRequest; and the channel's slot 27.
bool AxisApplies(const Frame &f)
{
    return (f.sum != 0.0f || static_cast<cIChoreoRequestAnim *>(f.a->rig)->LocoRequest() != 0) && f.b27;
}
} // namespace

void SetRotation(Frame &f, Node &n)
{
    const Args &a = *f.a;
    cChannelUber *const u = n.uber;
    float rest[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (f.outPtr && f.b27) {
        const float *const p = static_cast<nGZSceneGraph::cIBoneDataExtension *>(f.outPtr)->GetQuaternion();
        std::memcpy(rest, p, sizeof(rest));
        std::memcpy(u->quatB0_, p, sizeof(u->quatB0_));
    }
    n.idx = 0;
    n.kind = 1;
    n.weight = 1.0f;
    u->axis24_ = 3;
    if (a.word1) f.outPtr = a.word2;
    if (auto *const out = static_cast<nGZSceneGraph::cIBoneDataExtension *>(f.outPtr)) {
        n.idx = static_cast<uint32_t>(out->GetAxisM());
        n.kind = static_cast<uint32_t>(out->GetAxisS());
        const float w = out->GetScale();
        const int32_t axis = out->GetAxisH();
        if (AxisApplies(f)) u->axis24_ = axis;
        n.weight = w;
    } else if (a.ik) {
        if (AxisApplies(f)) u->axis24_ = 2;
    }

    // The rig's angle about the uber's axis, applied to the channel's value at time 0 (mode 4 only, a channel that
    // asks (its slot 28), not a stripped "_fk" one).
    auto *const channel = static_cast<cISharedChannel *>(a.channel);
    if (f.mode != 4 || !channel->GetFlag() || f.stripped) return;
    float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (f.sum != 0.0f) {
        const uint32_t axis = static_cast<uint32_t>(u->axis24_);
        if (axis < 3) {
            float unit[3] = {0.0f, 0.0f, 0.0f};
            unit[axis] = 1.0f;
            nGZSceneGraph::QuatFromAxisAngle(q, unit, 1, f.sum);
        }
    }
    // The channel's value at time 0 into the data, through its type's strategy (slot 18 forwards to the strategy's
    // ApplyKeys); `ids` is the strategy's key-index hint, starting from none found.
    int32_t ids[3] = {0, 0, 0};
    cActiveAnimSkeletal *const self = f.self;
    if (n.uberQ.p) {
        channel->Apply(0.0f, ids, self->mDataQ.Get());
        auto *const d = As<ifaces::cIChannelData>(self->mDataQ.Get()); // read again after the call
        float data[4];
        for (int i = 0; i < 4; ++i) data[i] = d->GetValue(i);
        float t[4], out[4];
        nGZSceneGraph::QuatMultiply(t, rest, data);
        nGZSceneGraph::QuatMultiply(out, q, t);
        std::memcpy(static_cast<cChannelUberQ *>(n.uberQ.p)->quatC8_, out, 16);
    } else {
        channel->Apply(0.0f, ids, self->mDataXYZ.Get());
        auto *const d = As<ifaces::cIChannelData>(self->mDataXYZ.Get());
        float vec[3];
        for (int i = 0; i < 3; ++i) vec[i] = d->GetValue(i);
        float out[3];
        nGZSceneGraph::QuatRotate(out, vec, q);
        std::memcpy(static_cast<cChannelUberXYZ *>(n.uberXYZ.p)->position_, out, 12);
    }
    f.mode = 5;
}

void Finish(Frame &f, Node &n, PlainRef &cur, PlainRef &held)
{
    const Args &a = *f.a;
    cChannelUber *const u = n.uber;
    u->mode_ = static_cast<int32_t>(f.mode);
    SetUberInstance(u, f.sharedInst);
    // ActiveAnimSkeletal_Step mutates n.face's vtable inside rigFace->Rank(), so the original binary's pre-Rank
    // vtable load of AddChannel (slot 11) / AddAdditiveChannel (slot 13) must be preserved across Rank().
    cIChannelUberOutlet *const face = n.face;
    void *const *outletVtable = nullptr;
    std::memcpy(&outletVtable, face, sizeof(outletVtable));
    auto *const rigFace = static_cast<cIChoreoRequest *>(BaseRef::Face(a.rig));
    if (f.b27) {
        using AddChannelFn = void(__thiscall *)(cIChannelUberOutlet *, cChannelUber *, uint32_t, int32_t);
        const auto addChannel = reinterpret_cast<AddChannelFn>(outletVtable[11]);
        const uint32_t r = rigFace->Rank();
        addChannel(face, u, r, static_cast<int32_t>(f.mode));
    } else {
        using AddAdditiveChannelFn = void(__thiscall *)(cIChannelUberOutlet *, cChannelUber *, uint32_t);
        const auto addAdditive = reinterpret_cast<AddAdditiveChannelFn>(outletVtable[13]);
        const uint32_t r = rigFace->Rank();
        addAdditive(face, u, r);
    }

    if (!held.p) {
        bool flags = true; // the AC flags' block
        if (a.word1) {
            SetRefField(u->ref68_, static_cast<cIGZUnknown *>(a.word1), false);
            if (a.event) {
                SetRefField(u->ref64_, static_cast<cIGZUnknown *>(a.word1), false);
            } else {
                SetRefField(u->ref64_, static_cast<cIGZUnknown *>(a.node), true);
            }
            if (a.root || a.event) {
                const void *const blk = static_cast<cIChoreoRequestAnim *>(a.rig)->TargetTransform(0);
                std::memcpy(&u->placement_, blk, sizeof(u->placement_));
            }
            flags = a.root != 0;
        }
        if (flags && (a.ik || f.blocked || f.orient) && f.b27) {
            u->flagAC_ = 1;
            u->flagAD_ = a.ik;
            const uint32_t locoRequest = static_cast<cIChoreoRequestAnim *>(a.rig)->LocoRequest();
            std::memcpy(&u->rawA8_, &locoRequest, sizeof(locoRequest));
        }
        if (a.alt) {
            u->flag8c_ = 1;
            u->index90_ = static_cast<int32_t>(n.idx);
        }
        if (n.uberXYZ.p && !a.ik && n.kind != 3 && f.b27) {
            uint32_t kind = n.kind;
            u->raw88_ = a.queue;
            if (kind == 4) {
                u->i98_ = 4;
                kind = 3;
            }
            u->i94_ = static_cast<int32_t>(kind);
            u->f9c_ = n.weight;
            u->fa0_ = f.restValue;
            u->fa4_ = As<ifaces::cIAnimResourceConst>(a.resource)->RecordFloat38();
            if (f.local7c) SetRefField(u->ref4c_, static_cast<cIGZUnknown *>(f.local7c), false);
        }
        if (void *const c = cur.p) {
            cur.p = nullptr;
            PlainRef::Release(c);
        }
        return;
    }
    // The held node next, as a plain step (mode 4), the base bone done.
    f.mode = 4;
    f.blocked = true;
    if (held.p != cur.p) {
        void *const old = cur.p;
        static_cast<nGZSceneGraph::cICompositionTreeNode *>(held.p)->AddRef();
        cur.p = held.p;
        if (old) PlainRef::Release(old);
    }
    if (void *const h = held.p) {
        held.p = nullptr;
        PlainRef::Release(h);
    }
}

} // namespace nGZSceneDBAnim::skeletal_step
