// cTSWinProcBuyPanel (src/ui/cTSWinProcBuyPanel.h): what it is told, and the tools. The tabs and their pages are in
// cTSWinProcBuyPanelSorts.size.cpp.
#include "ui/cTSWinProcBuyPanel.h"

#include "cas/cTSBinInfo.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWin.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZVariant.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSCustomContentSupportProducts.h" // cIObjectProduct
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h" // the sound ui_error
#include "ts/cTSUserToolUndoManager.h"
#include "ui/CatalogProducts.h"
#include "ui/ChildWindows.h"
#include "ui/NeighborhoodPreviewParts.h" // IsChildEnabled
#include "ui/RewardProducts.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSWinProcCollectionsCatalog.h"

#pragma comment(linker, "/alternatename:_cTSWinProcBuyPanel_Constructor=??0cTSWinProcBuyPanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBuyPanel_Destructor=??1cTSWinProcBuyPanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuyPanel_vftable=??_7cTSWinProcBuyPanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuyPanel_face_vftable=??_7cTSWinProcBuyPanel@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuyPanel_buypanel_vftable=??_7cTSWinProcBuyPanel@@6BcITSWinProcBuyPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuyPanel_target_vftable=??_7cTSWinProcBuyPanel@@6BcIGZMessageTarget2@@@")

namespace {

using Panel = cTSWinProcBuyPanel;

// The messages of the keyboard's shortcuts.
constexpr uint32_t kMsgPlace = 0x2cede590;
constexpr uint32_t kMsgEyedropper = 0x0cede592;
constexpr uint32_t kMsgDesign = 0xccede8da;
constexpr uint32_t kMsgPutForSale = 0x109a8d0e;
constexpr uint32_t kMsgDayNight = 0x2cee011e;
constexpr uint32_t kMsgBuildCamera = 0x2cee0269;
constexpr uint32_t kMsgCeilingCamera = 0x2cee0270;
constexpr uint32_t kMsgSledgehammer = 0x91a3ecc5;

constexpr uint32_t kMsgUndoChanged = 0x98;
constexpr uint32_t kMsgToolChosen = 0xac4dffc4; // the tool, the guid to place with it, and the object that was picked

// The commands of the children.
enum Command : uint32_t {
    kCommandButton = 0x287259f6,        // cGZWinBtn's
    kCommandButtonToggled = 0x287259f7, // with the button's new state
};

constexpr uint32_t kStandardMessageClass = 0x46df45e7;

// The values of the user control panel's state that remember the sorts and the tab for the next panel.
struct SortState {
    uint32_t mKey;
    int32_t Panel::*mSort;
};
constexpr SortState kSortStates[] = {
    {0xcdb065ba, &Panel::mFunctionSort},
    {0xcdb065bb, &Panel::mRoomSort},
    {0xcdb065bc, &Panel::mRoomFunction},
    {0xcdb065bd, &Panel::mCommunitySort},
    {0xcdb065be, &Panel::mCommunityFunction},
};
constexpr uint32_t kSubsortStates[Panel::kFunctionSortCount] = {
    0xcdb065bf, 0xcdb065b1, 0xcdb065b2, 0xcdb065b3, 0xcdb065b4, 0xcdb065b5, 0xcdb065b6, 0xcdb065b7, 0xcdb065b8,
};
constexpr uint32_t kTabState = 0xcdb065b9;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cITSUCPState *PanelState() { return Toolbar() ? Toolbar()->GetControlPanelState() : nullptr; }

bool PlacesObjects(uint32_t toolClass)
{
    return toolClass == Panel::kPlaceTool || toolClass == Panel::kFireplaceTool || toolClass == Panel::kElevatorTool;
}

void PlayErrorSound()
{
    constexpr uint32_t kPlayEvent = 1;
    if (auto *const sound = static_cast<cIGZSndSys *>(GetCachedSoundProbe()))
        sound->PostEvent(kPlayEvent, ts2_rva_10de540, 0, 0, 0);
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcBuyPanel::cTSWinProcBuyPanel()
{
    for (uint32_t id : {kMsgPlace, kMsgEyedropper, kMsgDesign, kMsgPutForSale, kMsgDayNight, kMsgBuildCamera,
                        kMsgCeilingCamera, kMsgSledgehammer, kMsgToolChosen, kMsgUndoChanged})
        mMessageIds.insert(id);
}

cTSWinProcBuyPanel::~cTSWinProcBuyPanel() noexcept {}

cITSWinProcBuyPanel *cTSWinProcBuyPanel::Create() { return new cTSWinProcBuyPanel; }

bool cTSWinProcBuyPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcBuyPanel::kIID) return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcBuyPanel *>(this);
    AddRef();
    return true;
}

bool cTSWinProcBuyPanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    mMessageIds.AddNotifications(this, nullptr);

    mCatalog = new cTSWinProcCatalog;
    AttachChildWinProc(As<cIGZWin>(PanelWindow()), kCatalogGrid, mCatalog.Get());
    mCollections = new cTSWinProcCollectionsCatalog;
    AttachChildWinProc(As<cIGZWin>(PanelWindow()), kCollectionsGrid, mCollections.Get());

    const struct {
        uint32_t mId;
        cRZAutoRefCount<ifaces::cIGZWin> &mWindow;
    } backgrounds[] = {
        {0x4cc48aa4, mHome.mCap},
        {0x4cc48aa6, mHome.mStrip},
        {0x4cc48aa1, mHome.mFunctionStart},
        {0x4cc48aa3, mHome.mCollectionStart},
        {0x4cc48aa2, mHome.mRoomStart},
        {0x4cc48aa5, mHome.mCommunityStart},
        {0x5cc48aa4, mBusiness.mCap},
        {0x5cc48aa6, mBusiness.mStrip},
        {0x5cc48aa1, mBusiness.mFunctionStart},
        {0x5cc48aa3, mBusiness.mCollectionStart},
        {0x5cc48aa2, mBusiness.mRoomStart},
        {0x5cc48aa5, mBusiness.mCommunityStart},
    };
    for (const auto &part : backgrounds)
        PanelWindow()->GetChildInterfaceRecursive(part.mId, cIGZWin::kIid, part.mWindow.AsPPVoid());

    if (Toolbar()) mUndoManager = Toolbar()->GetUndoManager();
    if (cITSUCPState *const state = PanelState()) {
        for (const SortState &sort : kSortStates) state->GetSint32(sort.mKey, &(this->*sort.mSort));
        for (uint32_t i = 0; i < kFunctionSortCount; ++i) state->GetSint32(kSubsortStates[i], &mFunctionSubsorts[i]);
        state->GetUint32(kTabState, &mTab);
    }
    return true;
}

bool cTSWinProcBuyPanel::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (cITSUCPState *const state = PanelState()) {
        for (const SortState &sort : kSortStates) state->SetSint32(sort.mKey, this->*sort.mSort);
        for (uint32_t i = 0; i < kFunctionSortCount; ++i) state->SetSint32(kSubsortStates[i], mFunctionSubsorts[i]);
        state->SetUint32(kTabState, mTab);
    }
    mCatalog = nullptr;
    mCollections = nullptr;
    mMessageIds.RemoveNotifications(this, nullptr);
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

// ---- the panel -------------------------------------------------------------------------------------------------------

void cTSWinProcBuyPanel::ShowChild(uint32_t child, bool shown) { SetChildFlagNotify(PanelWindow(), child, shown, 0); }

void cTSWinProcBuyPanel::EnableChild(uint32_t child, bool enabled) { SetWindowEnabled(PanelWindow(), child, enabled); }

// Presses a button or lets it up, as if the player had.
void cTSWinProcBuyPanel::PressChild(uint32_t child, bool pressed) { FindChildAndSetEnabled(PanelWindow(), child, pressed); }

void cTSWinProcBuyPanel::UnidentifiedPanel3()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const state = globals ? As<cITSGameStateController>(globals->GetGameStateController()) : nullptr;
    mIsCommunityLot = state && (state->IsCommunityLot() || state->IsHotelLot());
    if (mCatalog) mCatalog->SetIsForCommunityLot(mIsCommunityLot);
    if (mCollections)
        mCollections->SetTypeMask(mIsCommunityLot ? nTSCASCore::kBinCommunityLotCollection : nTSCASCore::kBinCollection);
    if (mIsCommunityLot) mTab = kFunctionTab;
    UpdateSortButtons();
}

void cTSWinProcBuyPanel::UnidentifiedPanel4()
{
    mIsToolIdle = false;
    SelectTab(mTab, true, false);
    UpdateUndoButtons();
    if (!PanelWindow() || !Toolbar()) return;
    PressChild(kBuildCameraButton, Toolbar()->IsBuildMode());
    PressChild(kCeilingCameraButton, Toolbar()->IsCeilingMode());
}

void cTSWinProcBuyPanel::UpdateUndoButtons()
{
    if (!mUndoManager || !PanelWindow()) return;
    EnableChild(kUndoButton, mUndoManager->CanUndo());
    EnableChild(kRedoButton, mUndoManager->CanRedo());
}

// ---- messages and commands -------------------------------------------------------------------------------------------

bool cTSWinProcBuyPanel::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid())) return false;

    switch (data->GetType()) {
    case kMsgPlace:
        if (IsShown()) SelectTool(kPlaceTool, 0, nullptr);
        return false;
    case kMsgEyedropper:
        if (IsShown() && nhood_preview::IsChildEnabled(PanelWindow(), kEyedropperButton))
            SelectTool(kEyedropperTool, 0, nullptr);
        return false;
    case kMsgSledgehammer:
        if (IsShown() && nhood_preview::IsChildEnabled(PanelWindow(), kSledgehammerButton))
            SelectTool(kSledgehammerTool, 0, nullptr);
        return false;
    case kMsgDesign:
        if (IsShown()) SelectTool(kDesignTool, 0, nullptr);
        return false;
    case kMsgPutForSale:
        if (IsShown() && Toolbar()->SeasonView() != 0) SelectTool(kForSaleTool, 0, nullptr);
        return false;
    case kMsgDayNight:
        if (Toolbar() && Toolbar()->PanelMode() == cITSMainToolbar::kBuyMode) Toolbar()->SwitchDayAndNight();
        return false;
    case kMsgBuildCamera:
        if (IsShown() && Toolbar()) {
            PressChild(kBuildCameraButton, !Toolbar()->IsBuildMode());
            PressChild(kCeilingCameraButton, false);
        }
        return false;
    case kMsgCeilingCamera:
        if (IsShown() && Toolbar()) {
            PressChild(kCeilingCameraButton, !Toolbar()->IsCeilingMode());
            PressChild(kBuildCameraButton, false);
        }
        return false;
    case kMsgUndoChanged:
        UpdateUndoButtons();
        return true;
    case kMsgToolChosen:
        OnToolChosen(data->GetData1(), data->GetData2(), data->HasIGZUnknown() ? data->GetIGZUnknown() : nullptr);
        return true;
    default:
        return false;
    }
}

// A tool was chosen elsewhere, such as with the eyedropper: shows the object it is to place in the catalogue.
void cTSWinProcBuyPanel::OnToolChosen(uint32_t toolClass, uint32_t guid, cIGZUnknown *subject)
{
    cRZAutoRefCount<cITSObject> object;
    if (subject) subject->QueryInterface(cTSObject::kIidITSObject, object.AsPPVoid());

    if (guid == 0) {
        if (PlacesObjects(toolClass)) SelectTool(toolClass, 0, nullptr);
        return;
    }
    if (toolClass != kPlaceTool) return;

    int32_t sort;
    int32_t function;
    if (FindFunctionSort(guid, &sort, &function)) {
        SelectTab(kFunctionTab, false, false);
        SwitchToBuyMode();
        ShowFunctionSort(sort, function, guid);
    } else if (mIsCommunityLot && FindCommunitySort(guid, &sort, &function)) {
        SelectTab(kCommunityTab, false, false);
        SwitchToBuyMode();
        ShowCommunitySort(sort, function, guid);
    }
    if (object) TellMaterials(object.Get());
}

// The description of a product shows the materials of the object that was picked, so that the next is made of the same.
void cTSWinProcBuyPanel::TellMaterials(cITSObject *object)
{
    if (object->GetMaterialOverrideCount() == 0) return;
    cITSModelMaterialEntry *const first = object->GetMaterialOverrideAt(0);
    cITSModelMaterialEntry *const second = object->GetMaterialOverrideAt(1);
    if (!first && !second) return;
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    if (!server) return;
    cRZAutoRefCount<cIGZMessage2Standard> message;
    if (!GZCOM()->GetClassObject(kStandardMessageClass, cIGZMessage2Standard::kIid, message.AsPPVoid())) return;
    message->SetType(cTSWinProcProductDescriptionPopup::kMsgMaterialsShown);
    if (first) message->SetVoid1(first);
    if (second) message->SetVoid2(second);
    server->MessagePost(message.Get(), false);
}

void cTSWinProcBuyPanel::SwitchToBuyMode()
{
    if (Toolbar()->PanelMode() != cITSMainToolbar::kBuyMode) Toolbar()->SetPanelMode(cITSMainToolbar::kBuyMode, true);
}

bool cTSWinProcBuyPanel::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case kCommandButton:
        return OnButton(window, message);
    case kCommandButtonToggled:
        return OnButtonToggled(window, message);
    case static_cast<uint32_t>(cTSWinProcCatalog::kCommandProductSelected):
        return OnProductSelected(window, message);
    case static_cast<uint32_t>(cTSWinProcCatalog::kCommandCollectionChanged):
        SelectTool(kPlaceTool, 0, nullptr);
        return true;
    case static_cast<uint32_t>(cTSWinProcCatalog::kCommandSizeChanged):
        Layout();
        return true;
    case cTSWinProcCollectionsCatalog::kSelectionChanged:
        ShowSelectedCollection();
        return true;
    default:
        return false;
    }
}

bool cTSWinProcBuyPanel::OnButton(ifaces::cIGZWin *, WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    switch (button) {
    case kFunctionTabButton: SelectTab(kFunctionTab, true, false); break;
    case kRoomTabButton: SelectTab(kRoomTab, true, false); break;
    case kCollectionTabButton: SelectTab(kCollectionTab, true, false); break;
    case kCommunityTabButton: SelectTab(kCommunityTab, true, false); break;
    case kPlaceButton: SelectTool(kPlaceTool, 0, nullptr); break;
    case kDesignButton: SelectTool(kDesignTool, 0, nullptr); break;
    case kEyedropperButton: SelectTool(kEyedropperTool, 0, nullptr); break;
    case kSledgehammerButton: SelectTool(kSledgehammerTool, 0, nullptr); break;
    case kUndoButton:
        if (mUndoManager && mUndoManager->CanUndo()) mUndoManager->Undo();
        break;
    case kRedoButton:
        if (mUndoManager && mUndoManager->CanRedo()) mUndoManager->Redo();
        break;
    case kDayNightButton:
        if (Toolbar()) Toolbar()->SwitchDayAndNight();
        break;
    default: ShowPageOfButton(button); break;
    }
    return true;
}

// The two cameras exclude each other, but both can be off.
bool cTSWinProcBuyPanel::OnButtonToggled(ifaces::cIGZWin *, WindowMessage *message)
{
    if (!Toolbar()) return true;
    const bool on = message->param3 != 0;
    switch (static_cast<uint32_t>(message->param2)) {
    case kBuildCameraButton:
        Toolbar()->SetBuildMode(on);
        if (on) PressChild(kCeilingCameraButton, false);
        break;
    case kCeilingCameraButton:
        Toolbar()->SetCeilingMode(on);
        if (on) PressChild(kBuildCameraButton, false);
        break;
    default: break;
    }
    return true;
}

bool cTSWinProcBuyPanel::OnProductSelected(ifaces::cIGZWin *, WindowMessage *message)
{
    auto *const product = reinterpret_cast<cITSProduct *>(message->param2);
    if (!product) return true;

    const bool isBusiness = Toolbar()->SeasonView() == 2;
    const bool isOffered = mIsCommunityLot ? IsForCommunityLots(product) || isBusiness : IsForHomes(product);
    if (!CanAfford(product, isBusiness) || !isOffered) {
        PlayErrorSound();
        SelectTool(kPlaceTool, 0, nullptr);
        return true;
    }

    if (const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product)) {
        SelectTool(kPlaceTool, object->GetSelector()->GetGUID(), nullptr);
        return true;
    }
    cRZAutoRefCount<cITSProductPattern> pattern;
    if (!product->QueryInterface(cITSProductPattern::kIid, pattern.AsPPVoid())) return true;
    const cRZAutoRefCount<cRZVariant> name(new cRZVariant);
    name->SetValVoidPtr(const_cast<char *>(pattern->GetPatternName()));
    if (pattern->GetPatternType() == PatternType::Wall) SelectTool(kWallPatternTool, 0, name.Get());
    else if (pattern->GetPatternType() == PatternType::Floor) SelectTool(kFloorPatternTool, 0, name.Get());
    return true;
}

// ---- the tools -------------------------------------------------------------------------------------------------------

void cTSWinProcBuyPanel::SelectTool(uint32_t toolClass, uint32_t guid, cRZVariant *argument)
{
    if (!Toolbar() || Toolbar()->PanelMode() != cITSMainToolbar::kBuyMode) return;

    if (toolClass == kFireplaceTool || toolClass == kElevatorTool) {
        Toolbar()->SelectBuyTool(toolClass, nullptr);
    } else if (argument) {
        Toolbar()->SelectBuyTool(toolClass, argument);
    } else {
        const cRZAutoRefCount<cRZVariant> object(new cRZVariant(guid));
        Toolbar()->SelectBuyTool(toolClass, object.Get());
    }

    const bool isIdle = PlacesObjects(toolClass) && !argument && guid == 0;
    if (PanelWindow()) {
        PressChild(kDesignButton, toolClass == kDesignTool);
        PressChild(kPlaceButton, isIdle);
        PressChild(kEyedropperButton, toolClass == kEyedropperTool);
        PressChild(kSledgehammerButton, toolClass == kSledgehammerTool);
    }
    mIsToolIdle = isIdle;
}

// ---- the game's slot RVAs --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcBuyPanelAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcBuyPanel *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcBuyPanel::~cTSWinProcBuyPanel();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::UnidentifiedPanel3(cITSWinProcUCPSubPanel *face)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel3();
}
void __fastcall Adapters::UnidentifiedPanel4(cITSWinProcUCPSubPanel *face)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel4();
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
