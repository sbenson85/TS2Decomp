// Giving an object other colours with undo (src/ts/cTSUserToolUndoableObjectDesign.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableObjectDesign.h"

#include "ifaces/cTSObject.h"

#include <algorithm>

using ifaces::cTSObject;
using DesignRef = cRZAutoRefCount<cITSModelMaterialEntry>;

// 0x6b6fd2
cTSUserToolUndoableObjectDesign::cTSUserToolUndoableObjectDesign() = default;

// 0x6b701b
cTSUserToolUndoableObjectDesign::~cTSUserToolUndoableObjectDesign() noexcept = default;

// 0x6b7116
cIGZUnknown *__cdecl cTSUserToolUndoableObjectDesign::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableObjectDesign);
}

// 0x6b72f2
void cTSUserToolUndoableObjectDesign::Shutdown()
{
    mObject = nullptr;
    mDesignsBefore.clear();
    mDesignsAfter.clear();
    cTSUserToolUndoable::Shutdown();
}

// 0x6b7317
uint32_t cTSUserToolUndoableObjectDesign::UndoSelf() { return ApplyAll(mDesignsBefore); }

// 0x6b71c2
uint32_t cTSUserToolUndoableObjectDesign::RedoSelf() { return ApplyAll(mDesignsAfter); }

uint32_t cTSUserToolUndoableObjectDesign::ApplyAll(const Designs &designs)
{
    if (!mObject) return 0;
    bool applied = true;
    for (const DesignRef &design : designs) applied &= mObject->ApplyMaterialOverride(design.Get());
    if (!applied) return 1;
    mObject->SetPhaseState(1);
    return 0;
}

// 0x6b721b
bool cTSUserToolUndoableObjectDesign::SetObject(cTSObject *object)
{
    mObject = nullptr;
    mDesignsBefore.clear();
    mDesignsAfter.clear();
    if (!object) return false;
    mObject = object;
    for (uint32_t i = 0; i < mObject->GetMaterialOverrideCount(); ++i) {
        mDesignsBefore.push_back(DesignRef(static_cast<cITSModelMaterialEntry *>(mObject->GetMaterialOverrideAt(i))));
    }
    return true;
}

// 0x6b709b
bool cTSUserToolUndoableObjectDesign::ApplyDesign(cITSModelMaterialEntry *design)
{
    if (!mObject || !design || !mObject->ApplyMaterialOverride(design)) return false;
    mDesignsAfter.push_back(DesignRef(design));
    return true;
}

// 0x6b7153
bool cTSUserToolUndoableObjectDesign::HasNewDesign()
{
    return std::any_of(mDesignsAfter.begin(), mDesignsAfter.end(), [this](const DesignRef &after) {
        return after && std::none_of(mDesignsBefore.begin(), mDesignsBefore.end(), [&after](const DesignRef &before) {
                   return before && after->MatchesMaterial(before.Get());
               });
    });
}
