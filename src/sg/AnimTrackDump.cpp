#include "sg/AnimTrackDump.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZStringSub.h"
#include "sg/AnimTrackRecords.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cEventChannel.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimatable.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cIChoreoRequestLoco.h"
#include "sg/cObject.h"
#include "sg/cSGResource.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemRefs.h"
#include "world/WorldTileMath.h"

#include <cstdint>

namespace nTSSG {
namespace {

constexpr uint32_t kSgSystemServiceId = 0x9a353ce8u;
constexpr uint32_t kSgSystemIid = 0xfa353cdbu;

// Strips a trailing "_anim" suffix (case-sensitive) if present.
cRZString StripAnimSuffix(const char *name)
{
    cRZString result(name);
    if (reinterpret_cast<cRZStringHelpers *>(&result)->EndsWith("_anim", 5, 1)) {
        cRZString trimmed;
        Sub(result).Left(&trimmed, result.Strlen() - 5);
        result.mString.assign(trimmed.mString);
    }
    return result;
}

// Empty debug trace in the shipped game (0x140fe0).
inline void DebugTrace(int32_t, int32_t, const char *, int32_t) {}

} // namespace

void __cdecl SetTraceNames(const char *list, uint8_t ready)
{
    std::vector<cRZString> &traceNames = ts2_rva_10d8ca0;
    traceNames.clear();
    ts2_rva_ff8ba8 = ready;
    if (!list) return;

    cRZString rest(list);
    for (int32_t at = rest.Find(",", 0, true); at != -1; at = rest.Find(",", 0, true)) {
        cRZString piece;
        Sub(rest).Left(&piece, static_cast<uint32_t>(at));
        reinterpret_cast<cRZIniStringHelpers *>(&piece)->TrimBoth();
        traceNames.push_back(piece);
        cRZString after;
        Sub(rest).Right(&after, rest.Strlen() - static_cast<uint32_t>(at) - 1);
        rest.mString.assign(after.mString);
    }
    reinterpret_cast<cRZIniStringHelpers *>(&rest)->TrimBoth();
    traceNames.push_back(rest);
}

void __cdecl DumpSystemTracks(const char *names)
{
    SetDumpNames(names);
    auto *const sg = static_cast<cITSSGSystem *>(
        CachedServiceGetter<ts2_rva_10cc458, kSgSystemServiceId, kSgSystemIid>());
    auto *const animMgr = static_cast<nGZSceneDBAnim::cIAnimManager *>(sg->GetAnimManager());
    if (!animMgr) return;

    const int32_t queueCount = animMgr->QueueCount();
    for (int32_t q = 0; q < queueCount; ++q) {
        nGZSceneDBAnim::cIChoreoQueue *const queue = animMgr->GetQueue(q);
        // Releases through cIAnimatable's virtual base (cIEdithObjectAggregate, vbtable[1]).
        ScopedVirtualFace<cIAnimatable, cIEdithObjectAggregate> animatable;
        if (!queue || !queue->GetOwner()) continue;
        if (!queue->GetOwner()->QueryInterface(cIAnimatable::kIid, &animatable.raw)) continue;

        cIObject *const node = animatable.raw ? static_cast<cIObject *>(animatable.Get()) : nullptr;
        const char *const tag = nGZSceneGraph::GetNodeTag(node);
        if (!tag || tag[0] == '\0' || !DumpNameMatches(tag)) continue;

        int32_t dumpedCount = 0;
        const int32_t reqCount = queue->RequestCount();
        for (int32_t r = 0; r < reqCount; ++r) {
            bool recorded = false;
            nGZSceneDBAnim::cIChoreoRequest *const req = queue->RequestAt(r);
            ScopedVirtualFace<nGZSceneDBAnim::cIChoreoRequestAnim> reqAnim;
            static_cast<cIGZUnknown *>(req)->QueryInterface(nGZSceneDBAnim::cIChoreoRequestAnim::kIid, &reqAnim.raw);

            int32_t frameNode = 0;
            int32_t frameTree = 0;
            int32_t frameObjectId = 0;
            uint8_t validTargets = 0;
            uint8_t targetsKind8 = 0;
            uint8_t targetsKind7 = 0;
            uint8_t targetsKind9 = 0;
            uint8_t headerBit0 = 0;
            uint8_t chain0 = 0;
            uint8_t chain1 = 0;
            uint8_t chain2 = 0;
            uint32_t eventKeyCount = 0;
            const uint8_t stateWasSet = req->StateWasSet() ? 1u : 0u;

            if (reqAnim.raw && static_cast<nGZSceneDBAnim::cIChoreoRequest *>(reqAnim.Get())->Animation()) {
                auto animRes = [&]() -> nGZSceneDBAnim::cIAnimResource * {
                    return static_cast<nGZSceneDBAnim::cIAnimResource *>(
                        static_cast<nGZSceneDBAnim::cIChoreoRequest *>(reqAnim.Get())->Animation());
                };
                validTargets = static_cast<uint8_t>(animRes()->CountValidTargets());
                targetsKind8 = static_cast<uint8_t>(animRes()->CountTargetsOfKind(8));
                targetsKind7 = static_cast<uint8_t>(animRes()->CountTargetsOfKind(7));
                targetsKind9 = static_cast<uint8_t>(animRes()->CountTargetsOfKind(9));
                chain0 = animRes()->AnyTargetChainMatches(0) ? 1u : 0u;
                chain1 = animRes()->AnyTargetChainMatches(1) ? 1u : 0u;
                chain2 = animRes()->AnyTargetChainMatches(2) ? 1u : 0u;
                headerBit0 = animRes()->HeaderFlagBit0();
                if (animRes()->EventChannel()) {
                    auto *const ch = static_cast<nGZSceneDBAnim::cIEventChannel *>(animRes()->EventChannel());
                    eventKeyCount = ch->Count();
                }
            }

            if (req->IsTopLevel()) {
                ScopedVirtualFace<nGZSceneDBAnim::cIChoreoRequestLoco> reqLoco;
                if (static_cast<cIGZUnknown *>(req)->QueryInterface(nGZSceneDBAnim::cIChoreoRequestLoco::kIid,
                                                                    &reqLoco.raw)) {
                    const uint8_t hasPath = reqLoco.Get()->Path() != nullptr ? 1u : 0u;
                    const uint32_t startTick = static_cast<uint32_t>(req->StartTick());
                    RecordAnimationTrack("follow path", tag, 0, nullptr, startTick, 0, hasPath, 1, 0, "loc", 2, 1, 1, 1,
                                         1, validTargets, targetsKind8, targetsKind7, targetsKind9, headerBit0, chain0,
                                         chain1, chain2, 0, 0, stateWasSet, AnimTrackRecords::kRing,
                                         static_cast<uint32_t>(frameNode), static_cast<uint32_t>(frameTree),
                                         static_cast<uint32_t>(frameObjectId));
                    recorded = true;
                } else {
                    cIAnimRequest *const animReq = animatable.Get()->AnimRequestFor(req);
                    if (animReq) {
                        animReq->GetTreeFrame(&frameNode, &frameTree, &frameObjectId);
                        const uint8_t interruptible = animReq->GetInterruptible() ? 1u : 0u;
                        const uint8_t blendOut = animReq->GetBlendOut() ? 1u : 0u;
                        const uint8_t blendIn = animReq->GetBlendIn() ? 1u : 0u;
                        const uint32_t animType = static_cast<uint32_t>(animReq->GetAnimType());
                        const char *const reqTag = animReq->GetTag();
                        const uint8_t mirrored = req->IsMirrored() ? 1u : 0u;
                        const uint8_t forward = (req->Rate() >= 0.0f) ? 1u : 0u;
                        const uint32_t startTick = static_cast<uint32_t>(req->StartTick());
                        const char *const animName = animReq->GetAnimName();
                        RecordAnimationTrack(animName, tag, 0, nullptr, startTick, 0, 1, forward, mirrored, reqTag,
                                             animType, blendIn, blendOut, interruptible, 1, validTargets, targetsKind8, targetsKind7,
                                             targetsKind9, headerBit0, chain0, chain1, chain2, eventKeyCount, 0,
                                             stateWasSet, AnimTrackRecords::kRing, static_cast<uint32_t>(frameNode),
                                             static_cast<uint32_t>(frameTree), static_cast<uint32_t>(frameObjectId));
                        recorded = true;
                    } else if (req->Animation()) {
                        auto *const res = static_cast<nGZSceneDBAnim::cIAnimResource *>(req->Animation());
                        const cRZString animName =
                            StripAnimSuffix(static_cast<nGZSceneGraph::cISGResource *>(res)->GetName());
                        const uint8_t mirrored = req->IsMirrored() ? 1u : 0u;
                        const uint8_t forward = (req->Rate() >= 0.0f) ? 1u : 0u;
                        const uint32_t startTick = static_cast<uint32_t>(req->StartTick());
                        RecordAnimationTrack(animName.ToChar(), tag, 0, nullptr, startTick, 0, 1, forward, mirrored,
                                             "old", 2, 0, 0, 0, 1, validTargets, targetsKind8, targetsKind7,
                                             targetsKind9, headerBit0, chain0, chain1, chain2, eventKeyCount, 0,
                                             stateWasSet, AnimTrackRecords::kRing, static_cast<uint32_t>(frameNode),
                                             static_cast<uint32_t>(frameTree), static_cast<uint32_t>(frameObjectId));
                        recorded = true;
                    }
                }
            } else if (req->Animation()) {
                auto *const res = static_cast<nGZSceneDBAnim::cIAnimResource *>(req->Animation());
                const cRZString animName = StripAnimSuffix(static_cast<nGZSceneGraph::cISGResource *>(res)->GetName());
                const uint8_t mirrored = req->IsMirrored() ? 1u : 0u;
                const uint8_t forward = (req->Rate() >= 0.0f) ? 1u : 0u;
                const uint32_t startTick = static_cast<uint32_t>(req->StartTick());
                RecordAnimationTrack(animName.ToChar(), tag, 0, nullptr, startTick, 0, 1, forward, mirrored, "int", 2,
                                     0, 0, 0, 0, validTargets, targetsKind8, targetsKind7, targetsKind9, headerBit0,
                                     chain0, chain1, chain2, eventKeyCount, 0, stateWasSet, AnimTrackRecords::kRing,
                                     static_cast<uint32_t>(frameNode), static_cast<uint32_t>(frameTree),
                                     static_cast<uint32_t>(frameObjectId));
                recorded = true;
            }

            if (recorded) {
                if (dumpedCount == 0 && node->GetOwner()) {
                    int32_t cellXY[2] = {0, 0};
                    int32_t level = 0;
                    uint32_t out3 = 0;
                    uint32_t out4 = 0;
                    uint8_t out5 = 0;
                    node->GetOwner()->GetCellPosition(cellXY, &level, &out3, &out4, &out5);
                    // Dead in the shipped game (only fed the compiled-out debug trace); kept to match the original.
                    float worldPos[3] = {};
                    worldmath::FixedToPosition(worldPos, cellXY, level);
                }
                DebugTrace(AnimTrackRecords::kRing, dumpedCount, "TSSGAnim", 0);
                ++dumpedCount;
            }
        }
    }
}

} // namespace nTSSG
