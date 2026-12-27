#include "sg/cActiveAnimSkeletalStep.h"

#include "game/vtable.h"
#include "ifaces/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/AnimChannels.h"
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cChannelUberOutletQ.h"
#include "sg/cIAnimTarget.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cSharedChannel.h"

#include <cstring>
#include <string>

// cActiveAnimSkeletal::Step (0x9f8610, lane 261121h), one node: the channel's outlet on the node, then the uber.
namespace nGZSceneDBAnim::skeletal_step {

namespace {
constexpr uint32_t kIidOutletQ = 0xebb6bf80, kClsidOutletQ = 0x2bb6bfb3;
constexpr uint32_t kIidOutletXYZ = 0x4bb92fef, kClsidOutletXYZ = 0x4bb92ff3;
constexpr uint32_t kClsidUberQ = 0x0bb543a3, kIidUberQ = 0xac704952;
constexpr uint32_t kClsidUberXYZ = 0x6bb93007, kIidUberXYZ = 0xcc70496e;
constexpr uint32_t kKindOrient = 0xb73235d7; // the target's kind for the "_orient" channel (slot 16)
// The Q ids whose new outlet is switched on (its slot 0 with 1).
constexpr uint32_t kSwitchedIds[] = {0x42cd1793, 0xe446cac7, 0xe087d770, 0xedc4f1a9, 0x1a9f50fd};

// The outlet's reference let go before it is asked again: the holder zeroed first, then released.
void Drop(BaseRef &ref)
{
    if (void *const old = ref.p) {
        ref.p = nullptr;
        BaseRef::Release(old);
    }
}
void Drop(PlainRef &ref)
{
    if (void *const old = ref.p) {
        ref.p = nullptr;
        PlainRef::Release(old);
    }
}
} // namespace

// A counted pointer field set: unchanged when it already holds `value`; otherwise `value` counted (its slot 1, checked
// for null when `checked`), stored, and the old one released (its slot 2) after the store.
void SetRefField(void *&slot, cIGZUnknown *value, bool checked)
{
    void *const old = slot;
    if (value == old) return;
    if (!checked || value) value->AddRef();
    slot = value;
    if (old) PlainRef::Release(old);
}

void FindOutlet(Frame &f, Node &n, void *cur)
{
    const Args &a = *f.a;
    BaseRef &outlet = f.isQ ? n.outletQ : n.outletXYZ;
    const uint32_t iid = f.isQ ? kIidOutletQ : kIidOutletXYZ;
    auto *const nodeObj = static_cast<nGZSceneGraph::cICompositionTreeNode *>(cur);
    // The node's outlets: the first of the channel's kind fed by the queue.
    bool found = false;
    for (nGZSceneGraph::cIExtension *e = nodeObj->GetFirstExtension(); e; e = e->GetNext()) {
        Drop(outlet);
        if (e->QueryInterface(iid, &outlet.p) &&
            static_cast<cIChannelUberOutlet *>(BaseRef::Face(outlet.p))->GetTag() == a.queue) {
            found = true;
            break;
        }
    }
    if (found && outlet.p) {
        n.face = static_cast<cIChannelUberOutlet *>(BaseRef::Face(outlet.p));
        if (n.face) return;
    }
    // None: a new outlet from the framework, attached to the node and handed to the queue.
    if (f.isQ) {
        cIGZCOM *const fw = GZCOM();
        Drop(outlet);
        fw->GetClassObject(kClsidOutletQ, kIidOutletQ, &outlet.p); // receiver: the framework object
        for (const uint32_t id : kSwitchedIds) {
            if (f.id == id) {
                static_cast<cIChannelUberOutletQ *>(outlet.p)->SetApplyAdditiveWithoutSample(1);
                break;
            }
        }
    } else {
        cIGZCOM *const fw = GZCOM();
        Drop(outlet);
        fw->GetClassObject(kClsidOutletXYZ, kIidOutletXYZ, &outlet.p); // receiver: the framework object
    }
    auto *const outletFace = outlet.p ? static_cast<cIChannelUberOutlet *>(BaseRef::Face(outlet.p)) : nullptr;
    n.face = outletFace;
    void *binding = nullptr;
    std::memcpy(&binding, &f.outWord, sizeof(binding));
    outletFace->SetBinding(binding);
    outletFace->SetNodeDepth(nodeObj, static_cast<const nGZSceneGraph::cICompositionTreeNode *>(a.node));
    nodeObj->AddExtension(outletFace->GetExtension());
    if (f.orient) outletFace->SetFlag(1);
    static_cast<cIChoreoQueue *>(a.queue)->AddQueued(outletFace);
}

void MakeUber(Frame &f, Node &n)
{
    const Args &a = *f.a;
    PlainRef &uber = f.isQ ? n.uberQ : n.uberXYZ;
    cIGZCOM *const fw = GZCOM();
    Drop(uber);
    if (f.isQ) {
        fw->GetClassObject(kClsidUberQ, kIidUberQ, &uber.p); // receiver: the framework object
    } else {
        fw->GetClassObject(kClsidUberXYZ, kIidUberXYZ, &uber.p);
    }
    auto *const uberObj = static_cast<cChannelUber *>(uber.p);
    n.uber = uberObj;
    // receiver: the animation's cIActiveAnim face (the vbptr at +4, word 2)
    static_cast<cIActiveAnim *>(BaseRef::Face(f.self))->AddChannel(static_cast<cIGZUnknown *>(uberObj));
    SetRefField(uberObj->ref20_, static_cast<cIGZUnknown *>(a.channel), false);
    SetRefField(uberObj->ref2c_, static_cast<cIGZUnknown *>(a.channelOf), true);
    uberObj->flag30_ = a.ik;
    if (f.mode == 6) {
        SetRefField(uberObj->ref48_, static_cast<cIGZUnknown *>(a.second), true);
        SetRefField(uberObj->ref4c_, static_cast<cIGZUnknown *>(a.ikChannel), true);
    }
    if (f.stripped) {
        // The "_orient" channel of the stripped name on the target.
        nTSSG::SGLocalString orient;
        {
            const std::string joined = f.name->mString + "_orient";
            orient.value.mString = joined;
        }
        const uint32_t crc = nGZSceneGraph::NameCrc(orient.Text());
        cISharedChannel *const r = static_cast<cIAnimTarget *>(a.target)->FindChannel(crc, kKindOrient);
        SetRefField(uberObj->refC0_, r, true);
    }
}

} // namespace nGZSceneDBAnim::skeletal_step
