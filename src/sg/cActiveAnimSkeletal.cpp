#include "sg/cActiveAnimSkeletal.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cActiveAnimAttributeBase.h" // UpdateOwnerRequest
#include "sg/cChannelData.h"
#include "sg/cChannelType.h"
#include "sg/cIAnimTarget.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cIKChain.h"
#include "sg/cIKTarget.h"
#include "sg/cSharedChannel.h"

#include "ifaces/cIAnimResourceConst.h"
#include "ifaces/cIChannelType.h"

#include <new>

// The constructor's code for the hook on 0x9f7ab0 (cActiveAnimSkeletal.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnimSkeletal_Constructor=??0cActiveAnimSkeletal@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kIidCompositionTreeNode = 0xe51c10f5; // nGZSceneGraph::cICompositionTreeNode
// The kinds a target's FindChannel finds its channels by.
constexpr uint32_t kKindItem = 0xe9c7f1ad, kKindIKTarget = 0xe9c7f1a6, kKindRotation = 0xfb5b3383,
                   kKindPair = 0x9b5b3506;
constexpr uint32_t kChannelEvent = 0x7af75043;          // the name id of a channel that takes the rig's value
constexpr uint32_t kRootId = 0x6e80a11a;                // FindIKTargetNode's root name id

// One data member: a new cChannelData from the class's pool (a throwing constructor gives the block back), counted into
// the member, then typed with the singleton channel type Type.
template <class Type> void MakeData(fx::CountedRef<cIChannelData> &member)
{
    member.Assign(new cChannelData);
    member->SetType(Type::Instance());
}

// Whether two channel types give the same answer to `ask`; `typeFirst` asks the channel's type before F1's (the image
// asks F1's first in the update's first loop and the channel's type first in the second).
template <class Ask> bool SameAnswer(ifaces::cIChannelType *f1, ifaces::cIChannelType *type, bool typeFirst, Ask ask)
{
    if (typeFirst) {
        const auto t = ask(type);
        return t == ask(f1);
    }
    const auto f = ask(f1);
    return ask(type) == f;
}

// Whether a channel is of type F1: the F1 singleton's cIChannelType face (asked first, not null-checked) is the channel's
// type, or the type answers the same component count and handler.
bool IsTypeF1(cISharedChannel *channel, bool typeFirst)
{
    ifaces::cIChannelType *const f1 = cChannelTypeF1::Type();
    ifaces::cIChannelType *const type = channel->GetTarget();
    if (type == f1) return true;
    return SameAnswer(f1, type, typeFirst, [](ifaces::cIChannelType *t) { return t->ComponentCount(); }) &&
           SameAnswer(f1, type, typeFirst, [](ifaces::cIChannelType *t) { return t->GetHandler(); });
}

} // namespace

// 0x9f7e20.
void *__cdecl cActiveAnimSkeletal::Create()
{
    cActiveAnimSkeletal *const object = new cActiveAnimSkeletal;
    return static_cast<cIGZUnknown *>(static_cast<cIActiveAnimSkeletal *>(object));
}

// 0x9f7ab0. A throw releases the members already made (the last first), then the base, as the compiler unwinds them.
cActiveAnimSkeletal::cActiveAnimSkeletal()
{
    MakeData<cChannelTypeQ>(mDataQ);
    MakeData<cChannelTypeXYZ>(mDataXYZ);
}

// 0x9f7cb0. The members' own destructors follow (the last first): null unless a release stored one again.
cActiveAnimSkeletal::~cActiveAnimSkeletal() noexcept
{
    mDataQ.Reset();
    mDataXYZ.Reset();
}

// 0x9f7df0: cIActiveAnim slot 0, Update(now): the request's own Update(now) (cChoreoRequestAnim 0x9d7980), whose answer
// it returns (the original tail-jumps to it with the caller's argument still on the stack).
uint32_t cActiveAnimSkeletal::Advance(int32_t now) { return UpdateOwnerRequest(Owner(), now); }

// 0x9f7eb0. Step's arguments: the node, the queue, the rig, the resource, the target, the channel, a second channel, the
// item's or chain's channel, the IK target's channel, the rig's flag (a byte), whether IK drives it, two words (the rig's
// value, or the IK node and bone, or the queue's answer and its out word), whether the IK id is the root (a byte),
// whether it is an event channel. The request is Owner(), asked again at every use.
void cActiveAnimSkeletal::Update()
{
    const auto request = [this] { return static_cast<cIChoreoRequest *>(Owner()); };
    void *const resource = request()->Animation();
    if (!resource || !As<ifaces::cIAnimResourceConst>(resource)->TargetCount()) return;
    // Released when Update leaves (normally or by a throw), the last first: the node, the queue, the rig.
    fx::CountedRef<cIChoreoRequestAnim> rig;
    {
        void *raw = nullptr;
        request()->QueryInterface(cIChoreoRequestAnim::kIid, &raw);
        rig.Adopt(static_cast<cIChoreoRequestAnim *>(raw));
    }
    const fx::CountedRef<cIChoreoQueue> queue{static_cast<cIChoreoQueue *>(request()->Node())};
    fx::CountedRef<nGZSceneGraph::cICompositionTreeNode> node;
    {
        // The queue's owner (not null-checked), asked for its composition tree node.
        void *raw = nullptr;
        queue->GetOwner()->QueryInterface(kIidCompositionTreeNode, &raw);
        node.Adopt(static_cast<nGZSceneGraph::cICompositionTreeNode *>(raw));
    }
    // The rig's flag (not null-checked): chooses the chains' second name id.
    const bool alt = rig->IsMirrored();
    const auto step = [&](void *target, void *channel, void *second, void *channelOf, void *ikChannel, uint32_t ik,
                          void *word1, void *word2, uint32_t root, uint32_t event) {
        Step(node.Get(), queue.Get(), rig.Get(), resource, target, channel, second, channelOf, ikChannel, alt, ik, word1,
             word2, root, event);
    };
    // ORIGINAL-BUG: FindIKTargetNode writes the id only on some paths (a target whose name id is 0, or no node, leaves
    // it), and a found target reads it: the original then sees the last call's id, or, before any write, an
    // uninitialised stack word. Ours starts at 0 and keeps the last id the same way.
    uint32_t ikId = 0;
    const int32_t targets = int32_t(As<ifaces::cIAnimResourceConst>(resource)->TargetCount());
    for (int32_t i = 0; i < targets; ++i) {
        cIAnimTarget *const target = As<cIAnimTarget>(As<ifaces::cIAnimResourceConst>(resource)->GetTarget(i));
        if (!target->IsValidKind()) continue; // enabled
        const int32_t channels = int32_t(target->ChannelsCount());
        for (int32_t j = 0; j < channels; ++j) {
            cISharedChannel *const channel = target->ChannelsAt(j);
            if (IsTypeF1(channel, false)) continue;
            if (!target->ChannelFreeOfChains(j)) continue;
            void *channelOf = nullptr;
            if (cIIKChain *const item = channel->FindTextItem()) {
                if (!item->GetName9Crc()) continue;
                channelOf = target->FindChannel(item->GetName9Crc(), kKindItem);
                if (!channelOf) continue;
            }
            if (channel->GetNameCrc() == kChannelEvent) {
                // The rig's first target, when it has any.
                void *const value = rig->TargetCount() ? rig->Target(0) : nullptr;
                step(target, channel, nullptr, channelOf, nullptr, 0, value, nullptr, 0, 1);
            } else {
                step(target, channel, nullptr, channelOf, nullptr, 0, nullptr, nullptr, 0, 0);
            }
        }
        const uint32_t chains = target->ChainsCount();
        for (uint32_t k = 0; k < chains; ++k) {
            cIIKChain *const chain = target->ChainsAt(k);
            chain->GetName(); // 0x9f7eb0 makes this call (answer unused); the difftest fakes count it
            void *chainChannel = nullptr;
            if (chain->GetName9Crc()) chainChannel = target->FindChannel(chain->GetName9Crc(), kKindItem);
            nGZSceneGraph::cIBoneDataExtension *queueOut = nullptr;
            void *queueAnswer = nullptr;
            // the chain's name id (the rig's flag picks the swapped name)
            if (const uint32_t id = alt ? chain->GetSwappedName8Crc() : chain->GetName8Crc()) {
                queueAnswer = queue->IKTargetPair(int32_t(id), &queueOut);
                if (!queueAnswer) continue;
            }
            bool found = false;
            const uint32_t ikTargets = chain->GetTargetCount();
            for (uint32_t t = 0; t < ikTargets; ++t) {
                cIIKTarget *const ikTarget = chain->GetTargetAt(t);
                void *ikChannel = nullptr;
                if (ikTarget->GetCrc6()) ikChannel = target->FindChannel(ikTarget->GetCrc6(), kKindIKTarget);
                nGZSceneGraph::cICompositionTreeNode *ikNode;
                void *ikBone;
                if (nGZSceneGraph::FindIKTargetNode(node.Get(), rig.Get(), ikTarget, &ikId, &ikNode, &ikBone)) {
                    found = true;
                    const uint32_t root = ikId == kRootId;
                    if (ikTarget->GetCrc5()) {
                        void *const rotation = target->FindChannel(ikTarget->GetCrc5(), kKindRotation);
                        if (rotation) step(target, rotation, nullptr, chainChannel, ikChannel, 1, ikNode, ikBone, root, 0);
                    }
                    if (ikTarget->GetCrc3()) {
                        void *const first = target->FindChannel(ikTarget->GetCrc3(), kKindPair);
                        void *const second =
                            ikTarget->GetCrc4() ? target->FindChannel(ikTarget->GetCrc4(), kKindPair) : nullptr;
                        if (first) step(target, first, second, chainChannel, ikChannel, 1, ikNode, ikBone, root, 0);
                    }
                } else {
                    // Not found: the target's channels whose item is this chain (F1 channels skipped).
                    for (int32_t j = 0; j < channels; ++j) {
                        cISharedChannel *const channel = target->ChannelsAt(j);
                        if (IsTypeF1(channel, true)) continue;
                        if (channel->FindTextItem() == chain)
                            step(target, channel, nullptr, chainChannel, ikChannel, 1, nullptr, nullptr, 0, 0);
                    }
                }
            }
            // A chain with a found target: its own rotation channel (the name-7 id; the channel not null-checked).
            if (found && chain->GetName7Crc()) {
                void *const rotation = target->FindChannel(chain->GetName7Crc(), kKindRotation);
                step(target, rotation, nullptr, chainChannel, nullptr, 1, queueAnswer, queueOut, 0, 0);
            }
        }
    }
}

// 0x9f8580.
bool cActiveAnimSkeletal::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cActiveAnim::QueryInterface(riid, ppv);
    *ppv = static_cast<cIActiveAnimSkeletal *>(this);
    AddRef(); // the object's unknown
    return true;
}

// ---- the adapters ----

namespace {
cActiveAnimSkeletal *FromFace(void *face)
{
    return reinterpret_cast<cActiveAnimSkeletal *>(static_cast<uint8_t *>(face) - cActiveAnimSkeletal::kFace);
}
cActiveAnimSkeletal *FromUnknown(void *unknown)
{
    return reinterpret_cast<cActiveAnimSkeletal *>(static_cast<uint8_t *>(unknown) - cActiveAnimSkeletal::kUnknown);
}
} // namespace

void __fastcall cActiveAnimSkeletalAdapters::Destruct(cActiveAnimSkeletal *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimSkeletal::~cActiveAnimSkeletal();
}
// 0x9f7d90. Destruct, then the flag 1 frees the object (sized delete, 0x54).
cActiveAnimSkeletal *__fastcall cActiveAnimSkeletalAdapters::DeletingDestructor(cActiveAnimSkeletal *self, void *,
                                                                                uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnimSkeletal::~cActiveAnimSkeletal();
    if (flags & 1) ::operator delete(self, cActiveAnimSkeletal::kSize);
    return self;
}
void __fastcall cActiveAnimSkeletalAdapters::Step(cActiveAnimSkeletal *self, void *, void *node, void *queue, void *rig,
                                                  void *resource, void *target, void *channel, void *second,
                                                  void *channelOf, void *ikChannel, uint32_t alt, uint32_t ik,
                                                  void *word1, void *word2, uint32_t root, uint32_t event)
{
    [[msvc::forceinline_calls]] self->cActiveAnimSkeletal::Step(node, queue, rig, resource, target, channel, second,
                                                                channelOf, ikChannel, alt, ik, word1, word2, root, event);
}
uint32_t __fastcall cActiveAnimSkeletalAdapters::Advance(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnimSkeletal::Advance(now);
}
void __fastcall cActiveAnimSkeletalAdapters::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimSkeletal::Update();
}
bool __fastcall cActiveAnimSkeletalAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cActiveAnimSkeletal::QueryInterface(riid, ppv);
}

} // namespace nGZSceneDBAnim
