// nGZSceneDBAnim::cAnimResourceConst::BuildFromSource (0xa12640), phase P9 (0xa158f8-0xa15bd9; lane 261120g, rows
// AN-5g to AN-5i): one target's IK chains (cIKChainConstProxy records of 0x46 bytes) and each chain's IK targets
// (cIKTargetConstProxy records of 0x2b bytes). The source's chains (a cIIKChain: cIKChain's slots) and IK targets (a
// cIIKTarget) are called by slot; their names are kept as NameCrc. Every field is packed (unaligned).
#include "sg/cAnimResourceConstBuild.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "sg/AnimPathsCommon.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cAnimTargetConstProxy.h"
#include "sg/cIAnimTarget.h"
#include "sg/cIKChain.h"
#include "sg/cIKChainConstProxy.h"
#include "sg/cIKTarget.h"
#include "sg/cIKTargetConstProxy.h"

#include <new>

namespace nGZSceneDBAnim {

using build::ArraySize;
using nGZSceneGraph::NameCrc;

void cAnimResourceConst::BuildChains(void *target, int32_t index, int32_t chains, uint8_t *record)
{
    auto *const animTarget = static_cast<cIAnimTarget *>(target);
    auto *const rec = reinterpret_cast<cAnimTargetConstProxy *>(record);
    rec->mChains = new uint8_t[ArraySize(uint32_t(chains), sizeof(cIKChainConstProxy), 0)];
    rec->mChainCount = static_cast<uint8_t>(chains);
    for (int32_t c = 0; c < chains; ++c) {
        cIIKChain *const chain = animTarget->ChainsAtConst(c);
        auto *const out = ::new (reinterpret_cast<cIKChainConstProxy *>(rec->mChains) + c) cIKChainConstProxy;
        out->mOwner = this;
        out->mTargetIndex = static_cast<uint16_t>(index);
        out->mTargetCount = static_cast<uint16_t>(chain->GetTargetCount()); // asked again below
        out->mName.mCrc = NameCrc(chain->GetName());
        out->mSwappedName.mCrc = NameCrc(chain->GetSwappedName());
        // A counted object (or null), AddRef'd through its virtual base (its vbptr at +4, word 1).
        void *const held = chain->GetRef();
        if (held) As<cIGZUnknown>(paths::ThroughVbTable(static_cast<uint8_t *>(held) + 4, 1))->AddRef();
        out->mRef = held;
        out->mName3.mCrc = NameCrc(chain->GetName3());
        out->mSwappedName3.mCrc = NameCrc(chain->GetSwappedName3());
        out->mName5.mCrc = NameCrc(chain->GetName5());
        out->mSwappedName5.mCrc = NameCrc(chain->GetSwappedName5());
        out->mName7.mCrc = NameCrc(chain->GetName7());
        out->mName8.mCrc = NameCrc(chain->GetName8());
        out->mSwappedName8.mCrc = chain->GetSwappedName8Crc();
        out->mName9.mCrc = NameCrc(chain->GetName9());

        const int32_t targets = static_cast<int32_t>(chain->GetTargetCount());
        out->mTargets = reinterpret_cast<cIKTargetConstProxy *>(
            new uint8_t[ArraySize(uint32_t(targets), sizeof(cIKTargetConstProxy), 0)]);
        out->mTargetCount = static_cast<uint16_t>(targets);
        for (int32_t q = 0; q < targets; ++q) {
            cIIKTarget *const ikTarget = chain->GetTargetAtConst(q);
            auto *const to = ::new (out->mTargets + q) cIKTargetConstProxy;
            to->mOwner = this;
            to->mTargetIndex = static_cast<uint16_t>(index);
            to->mChainIndex = static_cast<uint16_t>(c);
            to->mFlag = static_cast<uint8_t>(ikTarget->GetFlag());
            to->mName.mCrc = NameCrc(ikTarget->GetName());
            to->mSwappedName.mCrc = ikTarget->GetCrc2();
            to->mName3.mCrc = NameCrc(ikTarget->GetName3());
            to->mName4.mCrc = NameCrc(ikTarget->GetName4());
            to->mName5.mCrc = NameCrc(ikTarget->GetName5());
            to->mName6.mCrc = NameCrc(ikTarget->GetName6());
        }
    }
}

} // namespace nGZSceneDBAnim
