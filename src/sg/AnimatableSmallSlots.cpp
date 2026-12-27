// nTSSG::cAnimatable's small slots (lane 261127n): its QueryInterface, persist type info and class test over cObject's,
// primary 27 and 28, and cIAnimatable 7, 8, 11 and 12. See sg/cIAnimatable.h for what each slot does, sg/cAnimatableFaces.h for
// the layout.
#include "sg/cAnimatableFaces.h"

#include "game/vtable.h"
#include "ifaces/cTSObject.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cObjectClass.h"
#include "sg/cObjectSkins.h"

#include <cstdint>

namespace nTSSG {
namespace animatable_faces {
namespace {

// What QueryInterface answers beyond cObject's: the cIAnimatable face, and the object itself (its stream kind).
constexpr uint32_t kIidAnimatable = cIAnimatable::kIid;
constexpr uint32_t kIidAnimatableObject = 0x7d4f2bb8;
constexpr uint32_t kPersistFace = 0xc; // `this` of QueryInterface and GetTypeInfo (cObject's persist face)

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cAnimatableMembers *FromPersist(void *persist) { return cAnimatableMembers::FromFace(persist, kPersistFace); }

} // namespace

// 0x2740d0 (ret 8; `this` = the persist face, every face's QueryInterface thunk lands here).
bool __fastcall cAnimatableAdapters::QueryInterface(void *persist, void *, uint32_t iid, void **out)
{
    if (!out) return false;
    void *answer;
    if (iid == kIidAnimatable) {
        // The null test of a cast: `persist` is never the face of a null object here.
        answer = persist != reinterpret_cast<void *>(kPersistFace) ? FromPersist(persist)->Animatable() : nullptr;
    } else if (iid == kIidAnimatableObject) {
        answer = FromPersist(persist);
    } else {
        return cObjectAdapters::QueryInterface(persist, nullptr, iid, out);
    }
    *out = answer;
    FromPersist(persist)->mObject.Aggregate()->AddRef();
    return true;
}

// 0x2751a0 (ret 4; `this` = the persist face): cObject's type info.
cPersistTypeInfo *__fastcall cAnimatableAdapters::GetTypeInfo(void *persist, void *, cPersistTypeInfo *out)
{
    cObjectAdapters::GetTypeInfo(persist, nullptr, out);
    return out; // the argument, not the callee's answer
}

// 0x274bc0 (ret 4; `this` = the cIObject face): cIAnimatable, or what cObject is.
bool __fastcall cAnimatableAdapters::IsKindOf(void *face, void *, uint32_t iid)
{
    if (iid == kIidAnimatable) return true;
    return cObjectSkinBodies::IsKindOf(Bytes(face) - cAnimatableMembers::kObjectFace + cObjectMembers::kObjectFace,
                                       nullptr, iid);
}

// 0x274200 (primary 27): the owner's name asked (and dropped), then the animated face's nodes refreshed.
void __fastcall cAnimatableAdapters::RefreshQueueNodes(void *object, void *)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    cIObject *const face = self->Object();
    face->GetOwner()->GetName(); // the answer is not used
    auto *const queue = static_cast<nGZSceneDBAnim::cIChoreoQueue *>(
        nGZSceneGraph::AnimatedFaceOf(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(face)));
    if (queue) queue->RefreshNodes();
}

// 0x276060 (primary 28): the object's cIObject OnEvent(0, event), then OnPostEvent(event).
void __fastcall cAnimatableAdapters::SendEvent(void *object, void *, const char *event)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    self->Object()->OnEvent(0, event);
    self->Object()->OnPostEvent(event);
}

// 0x274970 (cIAnimatable 7): the pair at +0x150 and the name at +0x158 (empty for null).
void __fastcall cAnimatableAdapters::SetLastAnimation(void *face, void *, const uint32_t *pair, const char *name)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    const uint32_t first = pair[0], second = pair[1]; // both read before either store (the pair may be +0x150 itself)
    self->mEventPair[1] = second;
    self->mEventPair[0] = first;
    self->LastAnimationName().mString.assign(name ? name : ts2_rva_d9b9d0);
}

// 0x274860 (cIAnimatable 8): the listener at +0x1a0, counted (the new one first; nothing for the same one).
void __fastcall cAnimatableAdapters::SetEventListener(void *face, void *, cIGZUnknown *listener)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    cIGZUnknown *&slot = *reinterpret_cast<cIGZUnknown **>(Bytes(self) + cAnimatableMembers::kEventListener);
    cIGZUnknown *const old = slot;
    if (listener == old) return;
    if (listener) listener->AddRef();
    slot = listener;
    if (old) old->Release();
}

namespace {

// The scene graph system's (cTSSGSystem, cell 0x10cc458) slot 71: whether animation steps are recorded (al).
class cITSSGSystemPrediction : public vtable_detail::Pad<71> {
public:
    virtual bool PredictionOn() = 0; // 71
};

bool PredictionOn() { return static_cast<cITSSGSystemPrediction *>(GetCachedStateService())->PredictionOn(); }

// The step from the last animation (+0x150, named by the cRZString at +0x158) to `key` (named `nextName`), given to the
// animation system.
void RecordStep(cAnimatableMembers *animatable, const uint32_t *key, const char *nextName)
{
    const char *const lastName = animatable->LastAnimationName().ToChar();
    animatable->mAnimSystem->RecordPredictive(reinterpret_cast<const nGZSceneDBAnim::AnimKey *>(animatable->mEventPair),
                                        reinterpret_cast<const nGZSceneDBAnim::AnimKey *>(key),
                                        uint32_t(uintptr_t(lastName)), uint32_t(uintptr_t(nextName)));
}

} // namespace

// 0x2752d0 (cIAnimatable 11)
void __fastcall cAnimatableAdapters::PredictAnimation(void *face, void *, const uint32_t *key, const char *nextName)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    if (PredictionOn() && self->mEventPair[0] && key[0]) RecordStep(self, key, nextName);
}

// 0x2751f0 (cIAnimatable 12)
uint32_t *__fastcall cAnimatableAdapters::AnimationKeyFor(void *face, void *, uint32_t *key, cIAnimRequest *request)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    request->GetAnimationKey(key);
    if (PredictionOn() && self->mEventPair[0] && key[0] && request->GetAnimation() &&
        !request->GetAnimation()->FlagBit1()) {
        const char *const nextName = request->GetAnimName(); // asked before the last name
        RecordStep(self, key, nextName);
    }
    return key;
}

} // namespace animatable_faces
} // namespace nTSSG
