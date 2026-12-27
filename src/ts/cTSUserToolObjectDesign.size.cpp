// The design tool (src/ts/cTSUserToolObjectDesign.h). Built for size, as the original is.
#include "ts/cTSUserToolObjectDesign.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // ScopedRef
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "ts/BuildToolParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSObject.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ts/cTSUserToolUndoableObjectDesign.h"
#include "ui/cITSUIDialogManager.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcObjectDesignDialog.h"
#include "ui/cTSWinSceneGraph.h"

using Object = ifaces::cTSObject;
using DesignRecord = cTSUserToolUndoableObjectDesign;

namespace {

constexpr uint32_t kCursorArrow = 1;
constexpr uint32_t kDesignCursor = 0x39;

// Asks the mode for a tool: data 1 is the tool's class id, data 2 what it is to use.
constexpr uint32_t kMessageChooseTool = 0xac4dffc4;
constexpr uint32_t kObjectTool = 0x492def1c;

constexpr uint32_t kDrawModeAttribute = 0x47;
constexpr int32_t kHighlightDrawMode = 6;
constexpr int32_t kTreeKind = 0x13; // cTSObject::ObjectKind; its leaves hide the highlight

struct TableText : cTSString {
    TableText(uint16_t table, uint16_t entry, uint32_t group) { Construct(table, entry, group, kStringTableType); }
};

int32_t TooltipStyle() { return ts2_rva_10dd2f0; }

nTSSG::cIFloorManager *FloorManager()
{
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    return static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager());
}

// The UI's services, held.
class UIServicesRef {
public:
    UIServicesRef() { mHolder.AcquireUIServiceManagerRef(); }
    ~UIServicesRef() noexcept(false) { mHolder.ReleaseObject(); }
    UIServicesRef(const UIServicesRef &) = delete;
    UIServicesRef &operator=(const UIServicesRef &) = delete;

    cITSWinProcObjectDesignDialog *DesignDialog() const // null without the services
    {
        auto *const services = static_cast<cITSUIServiceManager *>(mHolder.mObject);
        auto *const dialogs = services ? static_cast<cITSUIDialogManager *>(services->GetService2()) : nullptr;
        return dialogs ? dialogs->GetObjectDesignDialog() : nullptr;
    }

private:
    ScopedRef mHolder{};
};

} // namespace

void cTSUserToolObjectDesign::ModelHold::Assign(nTSSG::cIObject *model)
{
    if (model == mModel) return;
    if (model) static_cast<cIEdithObjectAggregate *>(model)->AddRef();
    nTSSG::cIObject *const old = mModel;
    mModel = model;
    if (old) static_cast<cIEdithObjectAggregate *>(old)->Release();
}

// 0x6b0f2f
cTSUserToolObjectDesign::cTSUserToolObjectDesign() : mPrice(0) { cTSUserToolObjectDesign::SetButtonMask(1); }

// 0x6b0f75
cTSUserToolObjectDesign::~cTSUserToolObjectDesign() noexcept = default;

// 0x6b1129
cIGZUnknown *__cdecl cTSUserToolObjectDesign::Create() { return new cTSUserToolObjectDesign; }

// 0x6b1161
bool cTSUserToolObjectDesign::Init(uint32_t a1)
{
    if (!cTSUserToolBuyBuild::Init(a1)) return false;
    mPrice = 0;
    if (IsUndoCostSuppressed()) return true;
    cITSGlobals *const globals = TSGlobals();
    cITSCatalog *const catalog = globals ? globals->GetCatalog() : nullptr;
    if (catalog) buildtools::TakePrice(catalog, UnidentifiedSlot15(), &mPrice);
    return true;
}

// 0x6b115b
uint32_t cTSUserToolObjectDesign::UnidentifiedSlot15() { return kClassId; }

// 0x6b1097
void cTSUserToolObjectDesign::OnActivateTool()
{
    if (nTSSG::cIFloorManager *const floors = FloorManager()) floors->ShowGrid(false, false, 0.0f);
    SetCursor(kDesignCursor);
    mHighlighted.Assign(nullptr);
    mPressed.Assign(nullptr);
}

// 0x6b10db
void cTSUserToolObjectDesign::OnDeactivateTool()
{
    SetCursor(kCursorArrow);
    Unhighlight();
    mHighlighted.Assign(nullptr);
    mPressed.Assign(nullptr);
}

// 0x6b0fb5
void cTSUserToolObjectDesign::UnidentifiedSlot50()
{
    cTSUserToolObjectDesign::OnDeactivateTool();
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageChooseTool);
    message->SetData1(kObjectTool);
    message->SetData2(0);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// ---- the mouse ----

// 0x6b1356
void cTSUserToolObjectDesign::OnEventDown(const int32_t *pos)
{
    mPressed.Assign(nullptr);
    nTSSG::cIObject *const model = PickObjectNear(pos[0], pos[1], nullptr, nullptr);
    if (!model) return;
    Object *const object = model->GetOwner();
    if (!HasDesign(object)) ShowHint(kNoDesign);
    else if (!UserToolBuyBuildHelpers::CanAfford(mPrice)) ShowHint(kTooDear);
    else if (MayDesign(object)) mPressed.Assign(model);
    else RemoveAllTooltips();
}

// 0x6b1487
void cTSUserToolObjectDesign::OnEventUp(const int32_t *pos)
{
    if (mPressed) {
        if (PickObjectNear(pos[0], pos[1], nullptr, nullptr) == mPressed.Get()) RunDialog(pos);
        mPressed.Assign(nullptr);
    }
    cTSUserToolBuyBuild::OnEventUp(pos);
}

// 0x6b167c
void cTSUserToolObjectDesign::OnEventMove(const int32_t *pos)
{
    SetCursor(kDesignCursor);
    nTSSG::cIObject *const model = PickObjectNear(pos[0], pos[1], nullptr, nullptr);
    if (!model) {
        Unhighlight();
        mHighlighted.Assign(nullptr);
    } else if (model != mHighlighted.Get() && MayDesign(model->GetOwner())) {
        Unhighlight();
        mHighlighted.Assign(model);
        if (HasDesign(model->GetOwner())) SetHighlightDrawMode(kHighlightDrawMode);
    }
}

// Has the player pick a design for the object the button went down on. The dialog's top left corner goes to the mouse.
void cTSUserToolObjectDesign::RunDialog(const int32_t *pos)
{
    const UIServicesRef services;
    cITSWinProcObjectDesignDialog *const dialog = services.DesignDialog();
    if (!dialog) return;

    Unhighlight(); // for the design to be seen
    cRZAutoRefCount<DesignRecord> record;
    undorecords::Renew(record, mUndoManager);
    if (!record) return;
    record->SetCost(mPrice);
    if (!record->SetObject(mPressed->GetOwner())) return;

    if (dialog->Show(As<cITSObject>(mPressed->GetOwner()), mPrice, pos[0], pos[1])) {
        record->ApplyDesign(dialog->GetFirstMaterial());
        record->ApplyDesign(dialog->GetSecondMaterial());
        if (record->HasNewDesign()) {
            const int32_t cost = record->GetTotalCost();
            if (mSceneGraphWin && cost != 0) mSceneGraphWin->FloatCostAtScreenPos(-cost, pos[0], pos[1]);
            mUndoManager->PushAndDo(record.Get());
            return;
        }
    }
    record->Shutdown();
}

void cTSUserToolObjectDesign::ShowHint(Hint hint)
{
    constexpr uint16_t kTable = 0x8d;
    constexpr uint32_t kGroup = 0x7fa7dc7c;
    RemoveAllTooltips();
    ShowTooltipAtLastMouse(TableText(kTable, hint, kGroup).AsInterface(), TooltipStyle());
}

// ---- the objects ----

// 0x6b11d9
bool cTSUserToolObjectDesign::HasDesign(Object *object)
{
    if (!object || object->GetMaterialOverrideCount() == 0) return false;
    cRZString primary;
    cRZString primaryMesh;
    cRZString secondary;
    cRZString secondaryMesh;
    DesignMode::GetPortalDesignModeNames(As<cIGZUnknown>(object), &primary, &primaryMesh, &secondary, &secondaryMesh);
    return primary.Strlen() != 0 || secondary.Strlen() != 0;
}

// 0x6b12f1
bool cTSUserToolObjectDesign::MayDesign(Object *object)
{
    if (!mAptSubLotToolsDisabled) return true;
    float position[4];
    return placementrules::IsInListedRoom(object, static_cast<const float *>(object->GetDefinitionKey(position)),
                                          &mDisabledObjectIds, nullptr) ||
           object->GetObjectId() == mAptDoorObjectId;
}

// 0x6b1756
void cTSUserToolObjectDesign::SetHighlightDrawMode(int32_t mode)
{
    mHighlighted->SetDrawMode(mode);
    const bool on = mode == kHighlightDrawMode;
    if (mHighlighted->GetOwner()->ObjectKind() == kTreeKind) mHighlighted->SetTreeHidden(!on, on);
}

void cTSUserToolObjectDesign::Unhighlight()
{
    if (!mHighlighted) return;
    mHighlighted->LoadAttribute47();
    SetHighlightDrawMode(static_cast<int16_t>(mHighlighted->GetOwner()->GetAttribute(kDrawModeAttribute)));
}
