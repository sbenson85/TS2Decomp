// nTSSG::cAnimatable::PreloadAnimation (lane 261127q), cIAnimatable 13: the animations the animation system has seen
// follow `key` are looked up, and each one not loaded yet is queued with the persist system. See sg/cIAnimatable.h for the
// slot, sg/cAnimatableFaces.h for the layout, docs/subsystems/animation.md for the phases.
#include "sg/cAnimatableFaces.h"

#include "ifaces/cITSPersistSystem.h"
#include "game/vtable.h"
#include "rz/ServiceGetters.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SgSystemService.h"
#include "sg/cSceneDBAnimSystem.h"

#include <cstdint>
#include "ifaces/cITSSGSystem.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

// The ANIM resource key's type and group (the instance pair is the history entry's).
constexpr uint32_t kAnimType = 0xfb00791e, kAnimGroup = 0x1c0532fa;
constexpr uint32_t kQueueWaitMs = 10000; // 0x2710

// Whether animations are preloaded: the scene graph system's slot 72 (al).
bool PreloadOn() { return As<ifaces::cITSSGSystem>(GetCachedStateService())->BackgroundPrediction(); } // receiver: cTSSGSystem (cell 0x10cc458)

// The persist system (cached getter 0xb390c0, cell 0x10faf6c).
ifaces::cITSPersistSystem *PersistSystem()
{
    return static_cast<ifaces::cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

struct ResourceKey {
    uint32_t type, group, instance, resource;
};

} // namespace

// 0x26ded0 (cIAnimatable 13, ret 4; thunks 0x26dec0, 0x27f4b9, 0x28afaf)
void __fastcall cAnimatableAdapters::PreloadAnimation(void *face, void *, const uint32_t *key)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    if (!PreloadOn()) return;
    playback::FaceRef found; // the last lookup's animation, released before the next and at the end
    const nGZSceneDBAnim::PredictiveHistory *const history =
        self->mAnimSystem->FindPredictive(reinterpret_cast<const nGZSceneDBAnim::AnimKey *>(key));
    // The history is never null (the animation system answers its empty history for an unknown key). The keys run
    // until the first empty one (an instance of 0).
    for (const nGZSceneDBAnim::AnimKey &entry : history->mEntries) {
        const nGZSceneDBAnim::AnimKey next = entry;
        if (!next.mInstance) break;
        if (self->mAnimSystem->FindResource(&next, nullptr,
                                            reinterpret_cast<nGZSceneDBAnim::cIAnimResource **>(found.Out())))
            continue;
        const ResourceKey load = {kAnimType, kAnimGroup, next.mInstance, next.mResource};
        PersistSystem()->QueueResourceLoad(reinterpret_cast<const ::Key16 *>(&load), 0u, kQueueWaitMs, 1u, 0u);
    }
}

} // namespace animatable_faces
} // namespace nTSSG
