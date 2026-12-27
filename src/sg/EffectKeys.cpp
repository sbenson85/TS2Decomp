#include "sg/EffectKeys.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h" // cIExtension, cICompositionTreeNode
#include "sg/SGUtilities.h"      // GetNodeTag, SwapSidePrefix
#include "sg/cEventKey.h"        // cIEventKey
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "ts/cITSEffectsExtension.h"

#include <cstdint>
#include <cstring>

namespace nTSSG {

using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIEventKey;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cITSEffectsExtension;

namespace {
constexpr uint32_t kEffectsExtensionClass = 0xabb263da; // cTSEffectsExtension's COM class (its factory 0xcc5db0)

// What the key's op asks of the effects extension (its Dispatch operation).
enum EffectOp : uint32_t { kSoftStart = 0, kSoftStop = 1, kHardStart = 2, kHardStop = 3 };
} // namespace

// 0xb3c1d0.
cITSEffectsExtension *__cdecl EffectManagerOf(cICompositionTreeNode *node)
{
    cITSEffectsExtension *effects = nullptr; // counted
    node->FindExtension(cITSEffectsExtension::kIid, reinterpret_cast<void **>(&effects), nullptr);
    if (!effects) {
        GZCOM()
            ->GetClassObject(kEffectsExtensionClass, cITSEffectsExtension::kIid, reinterpret_cast<void **>(&effects));
        node->AddExtension(effects);
        effects->CaptureOwnerName();
        nGZSceneGraph::GetNodeTag(node);
    }
    // The node keeps its own reference: the caller's is uncounted.
    if (effects) static_cast<cIExtension *>(effects)->Release();
    return effects;
}

// 0xb3c350.
void __cdecl HandleEffectKey(cIEventKey *key, cIChoreoRequest *request, int32_t)
{
    SGLocalString effectName, boneName, op;
    key->GetProperty("effectName", reinterpret_cast<cIGZString *>(&effectName.value));
    key->GetProperty("boneName", reinterpret_cast<cIGZString *>(&boneName.value));
    key->GetProperty("op", reinterpret_cast<cIGZString *>(&op.value));
    if (request->IsMirrored()) {
        nGZSceneGraph::SwapSidePrefix(&effectName.value);
        nGZSceneGraph::SwapSidePrefix(&boneName.value);
    }
    if (effectName.value.Strlen() == 0) return;

    // The request's node is its choreography queue; its owner is asked through the queue's cIExtension (neither is
    // null-checked).
    cIExtension *const node = static_cast<cIChoreoQueue *>(request->Node());
    cICompositionTreeNode *owner = nullptr; // counted
    if (node->GetOwner()->QueryInterface(cICompositionTreeNode::kIid, reinterpret_cast<void **>(&owner))) {
        cITSEffectsExtension *const effects = EffectManagerOf(owner);
        const char *const command = op.Text();
        EffectOp operation = kSoftStart;
        bool known = true;
        if (_stricmp(command, "softStart") == 0) operation = kSoftStart;
        else if (_stricmp(command, "hardStart") == 0) operation = kHardStart;
        else if (_stricmp(command, "softStop") == 0) operation = kSoftStop;
        else if (_stricmp(command, "hardStop") == 0) operation = kHardStop;
        else known = false;
        if (known) effects->Dispatch(operation, effectName.Text(), boneName.Text(), 0, 0, 0);
    }
    if (owner) owner->Release();
}

} // namespace nTSSG
