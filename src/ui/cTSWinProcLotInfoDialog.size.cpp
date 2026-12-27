// The neighbourhood view's dialog about a lot (src/ui/cTSWinProcLotInfoDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcLotInfoDialog.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/MiscHelpersB.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZFileName.h"
#include "sg/SgSystemService.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cSceneManager.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSArchiveDesc.h"
#include "ts/cTSArchiver.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#undef PostMessage // of <windows.h>, which the terrain takes in: nhood_ui has a function of that name
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimulator.h" // MakeBusinessInfoKey
#include "ui/BoolSettings.h"
#include "ui/ElideText.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cITSWinProcNeighborhoodUCP.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIWinHandler.h" // cTSUIWaitCursor
#include "ui/cTSWinProcFamilyDetails.h"
#include "ui/cTSWinProcLotDescription.h" // the kinds of lots
#include "ui/cTSWinProcNameLotDialog.h"
#include "ui/cTSWinProcPackageChoiceDialog.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized
#include "ui/cTSWinProcTutorialProgressDialog.h" // ui_text::SetChildCaption
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString
#include "ui/cTSWinZoomConePyramid.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcLotInfoDialog_Constructor=??0cTSWinProcLotInfoDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLotInfoDialog_Destructor=??1cTSWinProcLotInfoDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotInfoDialog_vftable=??_7cTSWinProcLotInfoDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotInfoDialog_face_vftable=??_7cTSWinProcLotInfoDialog@@6BcITSWinProcLotInfoDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotInfoDialog_target_vftable=??_7cTSWinProcLotInfoDialog@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotInfoDialog_filter_vftable=??_7cTSWinProcLotInfoDialog@@6BcIGZWinMessageFilter@@@")

using namespace nhood_ui; // the kinds of neighbourhoods and lots, the table texts

namespace {

// The pages. A page's controls have its number and a small one, but for the community page's, which the owned and the hotel
// pages have too.
constexpr uint32_t kEmptyLotPage = 0xd000, kStoryPage = 0xa000, kFamilyPage = 0xb000, kOptionsPage = 0xc000,
                   kCommunityPage = 0xe000, kOwnedPage = 0xf000, kVacationHomePage = 0xa0000, kHotelPage = 0xb0000,
                   kEmptyBuildingPage = 0xc0000, kApartmentsPage = 0xd0000;
constexpr uint32_t kPages[] = {kEmptyLotPage,     kStoryPage,  kFamilyPage,        kOptionsPage,   kCommunityPage, kOwnedPage,
                               kVacationHomePage, kHotelPage, kEmptyBuildingPage, kApartmentsPage};

// What the family pages have, from the page's number.
constexpr uint32_t kOutline = 1, kEnter = 2, kRelations = 3, kFamilyName = 6, kLotName = 7, kMoney = 8, kClose = 0xa;
constexpr uint32_t kEnterWithoutFamily = 5, kCloseWithoutFamily = 7; // of the empty lot, community and empty building pages
constexpr uint32_t kStoryEdit = 0xa009, kDormitoryStoryEdit = 0xa00b, kStoryPicture = 0xa005, kStoryOptions = 0xa004;
constexpr uint32_t kFamilyPicture = 0xb005, kFamilyOptions = 0xb004;
constexpr uint32_t kOptionsEdit = 0xc009, kOptionsPackage = 0xc00b, kOptionsLess = 0xc004, kOptionsBack = 0xc005,
                   kOptionsRename = 0xcfff, kOptionsDetails = 0xc100;

constexpr uint32_t kEmptyLotEdit = 0xd008, kEmptyLotValue = 0xd004, kEmptyLotPackage = 0xd006;
constexpr uint32_t kEmptyPageState = 2, kEmptyPageName = 3; // from the page's number
constexpr uint32_t kBuildingEdit = 0xc0008, kBuildingRents = 0xc0009, kBuildingApartments = 0xc0004,
                   kBuildingPackage = 0xc0006;

constexpr uint32_t kCommunityOutline = 0xe001, kCommunityName = 0xe003, kCommunityEdit = 0xe004, kCommunityPackage = 0xe006,
                   kCommunityValue = 0xe008;
constexpr uint32_t kOwner = 0xf009, kBusinessRank = 0xf00a, kBusinessPairs = 0xf00b, kBusinessRecords = 0xf00c;
constexpr uint32_t kHotelName = 0xb0003;
constexpr uint32_t kVacationHomeName = 0xa0003, kVacationHomeEdit = 0xa0004, kVacationHomePackage = 0xa0006,
                   kVacationHomeValue = 0xa0008, kVacationHomeOwner = 0xa0009;

constexpr uint32_t kApartmentsName = 0xd0007, kApartmentsRents = 0xd0008, kApartmentsOptions = 0xd0004;
constexpr uint32_t kApartmentsEnter = 0xd0002, kApartmentsPick = 0xd0009, kApartmentsMoveIn = 0xd000b;
// Of an apartment, counted from 0.
constexpr uint32_t kApartmentStep = 0x100;
constexpr uint32_t ApartmentDetails(int row) { return 0xd0100 + kApartmentStep * row; }
constexpr uint32_t ApartmentMoney(int row) { return ApartmentDetails(row) + 0x20; }
constexpr uint32_t ApartmentName(int row) { return ApartmentDetails(row) + 0x21; }
constexpr uint32_t ApartmentButton(int row) { return ApartmentDetails(row) + 0x22; }

// String tables of the UI's group.
constexpr uint16_t kLotTexts = 0x81, kEmptyLotText = 0x19;
constexpr uint16_t kPackageTexts = 0x86, kPackageTitle = 0x39, kPackagedFormat = 0x3a, kPackageFailed = 0x3b;
constexpr uint16_t kStateTexts = 0xc9, kEmptyRoomsText = 0x18, kUniversityLotText = 0x1a; // the first for many homes
constexpr uint16_t kEnterTexts = 0xd2, kCannotVisit = 0x6, kOwnedLotFormat = 0x7, kFamilyIsAwayFormat = 0x8,
                   kOwnedVacationHomeFormat = 0x1d;
constexpr uint16_t kApartmentTexts = 0xdf, kRentsFormat = 1, kApartmentsFormat = 2, kNoTenant = 3;
constexpr uint16_t kBusinessTexts = 0xd9, kFirstRank = 6;
constexpr uint32_t kBusinessGroup = 0x7f96c284;

constexpr uint32_t kClosedColor = 0xffff0638, kTenantColor = 0xff050671, kAwayColor = 0xffa0a0a0; // of a name or its button
constexpr uint32_t kAwayNameColor = 0x8963fb9; // the control manager's

constexpr const char *kAdvancedModeSetting = "lotInfoAdvancedMode";
// Of cITSBaseLotInfo::HasFlags: one apartment of a building. It cannot be entered on a trip nor packaged, and can be
// entered though a Sim owns it.
constexpr uint32_t kApartmentFlag = 0x40;

constexpr uint32_t kEditLostFocus = 0x9b1552d8, kEditGotFocus = 0x9b1552da; // window messages; `object` the edit
// cGZWinMgrW32's message that asks a window to draw itself (compared in 0x7b557a)
constexpr uint32_t kConeUpdate = 0x16;
constexpr uint32_t kDoubleClick = 250; // milliseconds
constexpr uint32_t kEditStyle[] = {0x20000, 0x800}; // cGZWinTextEdit::kStyleNotifyFocusGained, kStyleNotifyChange
constexpr uint32_t kWinProcIid = 0x22e85d8e;
constexpr uint32_t kArchiveDescClass = 0x71a37d3c;

constexpr uint32_t kOwnFamily = 0xffffffff;     // EnterLot's: whoever lives there
// kMsgLoadLot's data1 (sent by 0x7b585f): saves the neighbourhood and its animation; the string is then "*" and the
// lot's number
constexpr uint32_t kSaveNeighborhoodFlags = 0x3000;
constexpr uint32_t kYesNoButtons = 3;

constexpr float kLotUnit = 10.0f; // world units in one of a lot's
constexpr float kBelowGround = 2.0f;
constexpr int32_t kGap = 60; // between the lot on the screen and the window
constexpr float kConeCornerRadius = 30.0f;
constexpr uint32_t kConeColor = 0x70ffffff;

cIGZWin *AsWindow(ifaces::cIGZWin *window) { return As<cIGZWin>(window); }
ifaces::cIGZWin *AsFace(cIGZWin *window) { return As<ifaces::cIGZWin>(window); }
cIGZWinMgr *ManagerOf(cIGZWin *window) { return As<cIGZWinMgr>(window->GetWinMgr()); }

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
cITSWinProcNeighborhoodUCP *PanelOf(cITSMainToolbar *toolbar)
{
    return toolbar ? static_cast<cITSWinProcNeighborhoodUCP *>(toolbar->GetNeighborhoodPanel()) : nullptr;
}
cITSBaseLotInfo *BaseOf(cITSLotInfo *lot) { return static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()); }
cITSFamilyManager *FamilyManager() { return As<cITSFamilyManager>(TSGlobals()->GetFamilyManager()); }
cITSNeighbor *Neighbor(uint32_t id)
{
    return static_cast<cITSNeighbor *>(As<cITSNeighborManager>(TSGlobals()->GetNeighborManager())->GetNeighbor(id, true));
}
const cIGZString *NameOf(cITSLotInfo *lot) { return static_cast<const cIGZString *>(lot->GetEffectiveBaseName()); }

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

// Whether the lot's own file has something in it, so that there is a lot to package.
bool HasLotFile(cITSPersistSystem *persist, cITSLotInfo *lot)
{
    cIGZPersistResourceKeyList keys;
    return persist->ListKeysOfType(&keys, persist->GetGroupIdForPath(lot->GetName())) != 0;
}

void ShowControl(ifaces::cIGZWin *window, uint32_t control, bool shown) { SetChildFlagNotify(window, control, shown, 0); }
void ShowControl(cIGZWin *page, uint32_t control, bool shown) { ShowControl(AsFace(page), control, shown); }

// The caption of a label or any other window.
void ShowCaption(cIGZWin *page, uint32_t control, const cIGZString *text)
{
    cRZAutoRefCount<cIGZWin> window;
    if (page->GetChildInterface(control, cIGZWin::kIid, window.AsPPVoid())) window->SetCaption(text);
}
void SetCaption(cIGZWin *window, const TableText &text) { window->SetCaption(&text.mString); }
void ShowName(cIGZWin *page, uint32_t control, const cIGZString *name)
{
    cRZAutoRefCount<cIGZWinText> text;
    if (page->GetChildInterface(control, cIGZWinText::kIID, text.AsPPVoid())) text->SetCaption(name);
}
// The text cut to the size of the label.
void SetElided(cIGZWinText *label, const cIGZString *text)
{
    cRZString elided(*text);
    uint32_t font = 0;
    label->GetFontID(&font);
    cIGZWin *const window = label->GetWindow();
    ui_text::ElideText(&elided, font, window->GetWidth(), window->GetHeight(), true);
    label->SetCaption(&elided);
}
void ShowElided(cIGZWin *page, uint32_t control, const cIGZString *name)
{
    cRZAutoRefCount<cIGZWinText> text;
    if (page->GetChildInterface(control, cIGZWinText::kIID, text.AsPPVoid())) SetElided(text.Get(), name);
}

void SwitchButton(cIGZWin *page, uint32_t control, bool on)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!page->GetChildInterface(control, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    if (on) button->SetOn();
    else button->SetOff();
}

// The colours of a button's caption: as it is, UNKNOWN (2) and UNKNOWN (4).
void SetButtonColor(cIGZWinBtn *button, uint32_t color)
{
    for (const uint32_t state : {0, 2, 4}) button->SetColorRGB(state, color);
}

void FormatRents(cITSLotInfo *building, cRZString *text)
{
    const cRZString low(*UIMakeMoneyString(building->GetBaseRentLow())); // the function has one string for all its answers
    const cRZString *const high = UIMakeMoneyString(building->GetBaseRentHigh());
    text->Sprintf(TableText(kApartmentTexts, kRentsFormat).mString.ToChar(), low.ToChar(), high->ToChar());
}

int32_t ApartmentCount(cITSLotInfo *building) { return static_cast<int8_t>(building->GetCappedBaseByte()); }

void WriteBoolSetting(const char *name, bool value)
{
    ScopedRef service;
    AcquireSettingsService(&service);
    if (auto *const settings = static_cast<cIGZPropertySetString *>(service.mObject)) {
        gz::AnyBoolean setting(value);
        const GZServiceString key(name);
        settings->SetProperty(&key, &setting);
    }
    service.ReleaseObject();
}

bool IsHome(cITSFamily *family) { return family->GetHomeLot() == family->GetBusinessLot(); }

} // namespace

// ---- the zoom cone ---------------------------------------------------------------------------------------------------

void zoom_cone::SetApex(cTSWinZoomConePyramid *cone, float x, float y)
{
    cone->mApexX = x;
    cone->mApexY = y;
}

void zoom_cone::SetRect(cTSWinZoomConePyramid *cone, float left, float top, float right, float bottom)
{
    cone->mRectLeft = left;
    cone->mRectTop = top;
    cone->mRectRight = right;
    cone->mRectBottom = bottom;
}

void zoom_cone::SetCornerRadius(cTSWinZoomConePyramid *cone, float radius) { cone->mCornerRadius = radius; }

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcLotInfoDialog::cTSWinProcLotInfoDialog() { mSinceClick.Construct(4); } // in milliseconds

cTSWinProcLotInfoDialog::~cTSWinProcLotInfoDialog() noexcept { mSinceClick.Stop(); }

cITSWinProcLotInfoDialog *__fastcall cTSWinProcLotInfoDialog::GetFrom(DialogManagerPart *manager)
{
    if (!manager->mLotInfo) {
        manager->mLotInfo = new cTSWinProcLotInfoDialog;
        manager->mLotInfo->Create(manager->mControls.AsOut());
    }
    return manager->mLotInfo.Get();
}

bool cTSWinProcLotInfoDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcLotInfoDialog::kIID) *ppv = static_cast<cITSWinProcLotInfoDialog *>(this);
    else if (riid == cIGZWinMessageFilter::kIid) *ppv = static_cast<cIGZWinMessageFilter *>(this);
    else return cRZWinProc4::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

uint32_t cTSWinProcLotInfoDialog::GetScriptInstance() { return kScriptInstance; }

ifaces::cIGZWin *cTSWinProcLotInfoDialog::GetWindow() { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }

bool cTSWinProcLotInfoDialog::Create(cIGZScriptableControlSet **controls)
{
    auto *const manager = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
    if (!manager || !manager->GetMainWindow()) return false;
    return LoadUIScript(kScriptInstance, manager->GetMainWindow(), this, controls, true) && Close();
}

// The script's text of an edit: the prompt it shows when there is nothing to describe.
void cTSWinProcLotInfoDialog::ReadPrompt(uint32_t control, cRZString *prompt)
{
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (!AsWindow(GetWindow())->GetChildInterfaceRecursive(control, cIGZWinTextEdit::kIID, edit.AsPPVoid())) return;
    if (prompt) edit->GetText(*prompt);
    if (control == kDormitoryStoryEdit) return; // its style stays the script's
    for (const uint32_t bits : kEditStyle) edit->SetFlagBits(bits);
}

// Has the child show one of the families, if the script has it.
void cTSWinProcLotInfoDialog::AttachDetails(ifaces::cIGZWin *window, uint32_t control, int family)
{
    cRZAutoRefCount<cIGZWinGen> child;
    if (!AsWindow(window)->GetChildInterfaceRecursive(control, cIGZWinGen::kIID, child.AsPPVoid())) return;
    mDetails[family] = new cTSWinProcFamilyDetails;
    cRZAutoRefCount<cIGZWinProc> procedure;
    mDetails[family]->QueryInterface(kWinProcIid, procedure.AsPPVoid());
    child->SetWinProc(procedure.Get());
}

bool cTSWinProcLotInfoDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseDialog::OnGenMessage5(window, message)) return false;
    ReadPrompt(kStoryEdit, &mStoryPrompt);
    ReadPrompt(kDormitoryStoryEdit, &mDormitoryStoryPrompt);
    ReadPrompt(kOptionsEdit, nullptr);
    ReadPrompt(kCommunityEdit, &mDescriptionPrompt);
    ReadPrompt(kEmptyLotEdit, &mEmptyLotPrompt);
    // ORIGINAL-BUG (0x7b87e1): the vacation home's prompt takes the place of the empty lot's, and its own page shows the
    // community lot's.
    ReadPrompt(kVacationHomeEdit, &mEmptyLotPrompt);

    AttachDetails(window, kOptionsDetails, kLotFamily);
    for (int row = 0; row < kApartments; ++row) AttachDetails(window, ApartmentDetails(row), kFirstApartment + row);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->AddNotification(this, kMsgNeighborhoodChanged);
    return true;
}

bool cTSWinProcLotInfoDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mLot = nullptr;
    for (int i = 0; i < kFamilies; ++i) {
        mFamilies[i] = nullptr;
        if (!mDetails[i]) continue;
        AsWindow(window)->DestroyWindow(mDetails[i]->GetWindow());
        mDetails[i] = nullptr;
    }
    if (mCone) DestroyCone();
    if (mPackageDialog) {
        AsWindow(window)->DestroyWindow(mPackageDialog->GetWindow());
        mPackageDialog = nullptr;
    }
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->RemoveNotification(this, kMsgNeighborhoodChanged);
    return cTSWinProcBaseDialog::OnGenMessage6(window, message);
}

// ---- opening and closing ---------------------------------------------------------------------------------------------

void cTSWinProcLotInfoDialog::HideControlPanel()
{
    if (cITSWinProcNeighborhoodUCP *const panel = PanelOf(Toolbar())) {
        mPanelMode = panel->GetMode();
        panel->SetMode(kNoPanelMode);
    }
}

uint32_t cTSWinProcLotInfoDialog::Show(uint32_t lotNumber, uint32_t familyId, uint32_t mode)
{
    if (mode != kKeepMode) mMode = mode;
    if (auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())) {
        const auto shown = NewMessage(kMsgDialogShown);
        shown->SetData1(0);
        server->MessageSend(shown.Get());
    }
    ShowRelations(false);
    HideControlPanel();
    mSelected = kLotFamily;
    mFamilyId = familyId;
    mLotNumber = lotNumber;
    const bool isShown = OpenLot(lotNumber);

    if (mode == kPickToMoveIn || mode == kPickHousehold) {
        if (const nhood_preview::WindowManagerRef manager; manager)
            return As<cIGZWinMgr>(manager.Get())->DoModal(AsWindow(GetWindow()));
    }
    return isShown;
}

bool cTSWinProcLotInfoDialog::OpenLot(uint32_t lotNumber)
{
    if (!GetWindow() || !TSGlobals()) return false;
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (!neighborhood || !FamilyManager()) return false;
    mLot = static_cast<cITSLotInfo *>(neighborhood->GetLot(lotNumber));
    cITSLotInfo *const lot = mLot.Get(); // mLot can become an apartment of it
    if (!lot) return false;
    if (lot->GetLotType() != kApartmentBuilding && lot->GetLotType() != kApartment) mFromBuilding = false;

    cIGZWin *outline = AsWindow(GetWindow());
    if (lot->GetLotType() == kApartmentBuilding) {
        ShowApartmentBuilding(lot, &outline);
    } else {
        mFamilies[mSelected] = FamilyManager()->FindFamilyByLot(lotNumber);
        if (mFamilies[mSelected]) ShowFamily(&outline);
        else ShowLotWithoutFamily(lot, &outline);
    }

    int32_t bounds[4]; // left, top, right, bottom
    lot->GetBounds(bounds);
    mLotCenter[0] = (bounds[2] - bounds[0]) * kLotUnit * 0.5f + bounds[0] * kLotUnit;
    mLotCenter[1] = (bounds[3] - bounds[1]) * kLotUnit * 0.5f + bounds[1] * kLotUnit;
    mLotCenter[2] = TSGlobals()->GetNeighborhoodTerrain()->GetHeightAt(bounds[0], bounds[1]) - kBelowGround;
    PlaceBeside(static_cast<int32_t>(LotOnScreen()[0]));

    if (mCone) {
        DestroyCone();
        mCone = nullptr;
    }
    cIGZWin *const window = AsWindow(GetWindow());
    if (!ManagerOf(window)->IsModal()) {
        window->SetFlag(cGZWin::kFlagRaisable, 1);
        window->BringToFront();
        window->SetFlag(cGZWin::kFlagRaisable, 0);
    }
    if (outline) ShowCone(outline);
    window->SetVisible(true);
    return true;
}

void cTSWinProcLotInfoDialog::ShowApartmentBuilding(cITSLotInfo *building, cIGZWin **outline)
{
    if (building->GetConnectionCount() > 0) {
        ShowApartmentsPage(outline);
        if (building->GetConnectionCount() != 0) return; // the page can find that the last apartment is gone
    }
    ShowEmptyPage(outline);
}

void cTSWinProcLotInfoDialog::ShowFamily(cIGZWin **outline)
{
    bool showsOptions = false;
    ReadBoolSetting(kAdvancedModeSetting, &showsOptions);
    if (showsOptions || mFromBuilding) ShowFamilyOptionsPage(outline);
    else if (SelectedFamily()->GetDescription()->Strlen() != 0) ShowFamilyStoryPage(outline);
    else ShowFamilyPage(outline);
}

void cTSWinProcLotInfoDialog::ShowLotWithoutFamily(cITSLotInfo *lot, cIGZWin **outline)
{
    switch (BaseOf(lot)->GetLotType()) {
    case kCommunityLot:
    case kHobbyLot:
    case kWitchesLot: ShowCommunityPage(outline); break;
    case kHotel: ShowHotelPage(outline); break;
    case kHomeLot:
        if (GameStateController()->GetNeighborhoodInfo()->IsKind567()) {
            ShowVacationHomePage(outline);
            break;
        }
        [[fallthrough]];
    default: ShowEmptyPage(outline); break;
    }
}

std::array<float, 3> cTSWinProcLotInfoDialog::LotOnScreen()
{
    std::array<float, 3> point;
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    auto *const scenes = static_cast<nTSSG::cISceneManager *>(system->GetSceneManager());
    scenes->GetViewer()->WorldToScreen(point.data(), mLotCenter, 0);
    return point;
}

// On the side of the lot with more room, in the middle of the height.
void cTSWinProcLotInfoDialog::PlaceBeside(int32_t x)
{
    cIGZWin *const window = AsWindow(GetWindow());
    cIGZWin *const parent = AsWindow(window->GetParent());
    if (!parent) return;
    const int32_t y = (parent->GetHeight() - window->GetHeight()) / 2;
    const int32_t lotX = std::min(std::max(x, 0), parent->GetWidth());
    const int32_t width = window->GetWidth(), middle = parent->GetWidth() / 2;
    int32_t left;
    if (lotX < middle) {
        left = lotX + kGap;
        if (left + width > 2 * middle) left = width > middle ? 2 * middle - width : middle;
    } else {
        left = std::max(lotX - width - kGap, 0);
    }
    window->MoveTo(left, y);
}

void cTSWinProcLotInfoDialog::ShowCone(cIGZWin *outline)
{
    cIGZWin *const window = AsWindow(GetWindow());
    int32_t rect[4];
    std::copy_n(outline->GetScreenAreaPtr(), 4, rect);
    const cRZAutoRefCount<cTSWinZoomConePyramid> cone(new cTSWinZoomConePyramid);
    AsWindow(window->GetParent())->InsertChild(AsFace(cone.Get()));
    cone->MoveNextTo(AsFace(window), false);
    cone->SetFlag(cGZWin::kFlagTinted, 1);
    cone->SetFlag(cGZWin::kFlagBlended, 1);
    cone->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    cone->SetFlag(cGZWin::kFlagCanFocus, 0);
    cone->SetTag(kConeColor);
    zoom_cone::SetRect(cone.Get(), static_cast<float>(rect[0]), static_cast<float>(rect[1]), static_cast<float>(rect[2]),
                       static_cast<float>(rect[3]));
    zoom_cone::SetCornerRadius(cone.Get(), kConeCornerRadius);
    cone->AddMessageHook(As<ifaces::cIGZWinMessageFilter>(static_cast<cIGZWinMessageFilter *>(this)));
    mCone = cone.Get();
}

// Its window only: the cone itself goes when the next one takes its place.
void cTSWinProcLotInfoDialog::DestroyCone() { ManagerOf(mCone.Get())->DestroyWindow(mCone.Get()); }

bool cTSWinProcLotInfoDialog::Close()
{
    cIGZWin *const window = AsWindow(GetWindow());
    if (!window) return false;
    if (!window->IsVisible()) return true;
    ShowRelations(false);
    mLot = nullptr;
    for (auto &family : mFamilies) family = nullptr;
    for (const auto &details : mDetails) {
        if (!details) continue;
        details->SetSelectedMember(0);
        details->SetFamily(nullptr);
    }
    if (mCone) DestroyCone();
    if (mPackageDialog) mPackageDialog->Cancel();
    window->Hide();
    if (mMode != kBrowse || !Toolbar()) return true;
    if (cITSWinProcNeighborhoodUCP *const panel = PanelOf(Toolbar())) panel->SetMode(mPanelMode);
    mPanelMode = kNoPanelMode;
    mSelected = kLotFamily;
    return true;
}

bool cTSWinProcLotInfoDialog::Refresh()
{
    if (GetWindow() && mLot && AsWindow(GetWindow())->IsVisible()) {
        Close();
        Show(mLotNumber, mFamilyId, kKeepMode);
    }
    return true;
}

// ---- the pages -------------------------------------------------------------------------------------------------------

void cTSWinProcLotInfoDialog::HidePages()
{
    for (const uint32_t page : kPages) ShowControl(GetWindow(), page, false);
}

cIGZWin *cTSWinProcLotInfoDialog::OpenPage(uint32_t pageId)
{
    if (!GetWindow() || !mLot) return nullptr;
    HidePages();
    ShowControl(GetWindow(), pageId, true);
    return AsWindow(AsWindow(GetWindow())->GetChildWindowFromIDRecursive(pageId));
}

void cTSWinProcLotInfoDialog::FitWindowTo(cIGZWin *page, uint32_t outlineId, cIGZWin **outline)
{
    if (outline) *outline = AsWindow(page->GetChildWindowFromIDRecursive(outlineId));
    AsWindow(GetWindow())->SetSize(page->GetWidth(), page->GetHeight());
}

int32_t cTSWinProcLotInfoDialog::LotValue()
{
    int32_t value = 0;
    uint8_t unused[2] = {};
    TSGlobals()->GetNeighborhood()->GetLotValue(mLotNumber, &value, &unused[0], &unused[1], true);
    return value;
}

int32_t cTSWinProcLotInfoDialog::CountRelatedNeighbors()
{
    auto *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    if (!neighbors) return 0;
    NeighborIdVector related;
    return neighbors->CollectRelatedIds(SelectedFamily(), &related, true);
}

void cTSWinProcLotInfoDialog::ShowRelations(bool show)
{
    if (GetWindow() && mLot) {
        for (const uint32_t page : {kStoryPage, kFamilyPage, kOptionsPage, kApartmentsPage})
            FindChildAndSetEnabled(GetWindow(), page + kRelations, show);
        if (cITSNeighborhood *const neighborhood = TSGlobals() ? TSGlobals()->GetNeighborhood() : nullptr) {
            if (show && SelectedFamily()) neighborhood->DebugDrawFamilyArches(SelectedFamily());
            else if (mShowsRelations) neighborhood->UnregisterRenderIds();
        }
    }
    mShowsRelations = show;
}

void cTSWinProcLotInfoDialog::ShowFamilyFacts(cIGZWin *page, uint32_t pageId)
{
    ShowElided(page, pageId + kLotName, NameOf(mLot.Get()));
    ShowElided(page, pageId + kFamilyName, SelectedFamily()->GetName());
    // Who lives in a dormitory has no money of its own there.
    const cRZString none;
    ShowCaption(page, pageId + kMoney,
                mLot->GetLotType() == kDormitory ? &none : UIMakeMoneyString(SelectedFamily()->GetRegistryEntry()));
    SetWindowEnabled(AsFace(page), pageId + kRelations, CountRelatedNeighbors() > 0);
}

void cTSWinProcLotInfoDialog::ShowFamilyPicture(cIGZWin *page, uint32_t control)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!page->GetChildInterface(control, cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    cITSUIServiceManager *const services = GetUIServiceManager();
    auto *const thumbnails = services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr;
    if (!thumbnails) return;
    auto *const window = static_cast<cIGZWin *>(bitmap->GetWindow());
    cRZAutoRefCount<cIGZBuffer> picture;
    if (thumbnails->GetFittedFamilyThumbnail(SelectedFamily()->GetFamilyId(), window->GetWidth(), window->GetHeight(),
                                             cIGZBuffer::kIid, picture.AsPPVoid())) {
        bitmap->SetImage(As<cIGZLegacyImage>(picture.Get()));
    }
}

void cTSWinProcLotInfoDialog::ShowDescription(cIGZWinTextEdit *edit, const cIGZString *description, const cRZString &prompt)
{
    mShowsPrompt = description->Strlen() == 0;
    edit->SetText(mShowsPrompt ? &prompt : description, false);
    edit->ScrollToTop();
}

void cTSWinProcLotInfoDialog::ShowStory(cIGZWinTextEdit *edit)
{
    ShowDescription(edit, SelectedFamily()->GetDescription(),
                    mLot->GetLotType() == kDormitory ? mDormitoryStoryPrompt : mStoryPrompt);
}

void cTSWinProcLotInfoDialog::ShowLotDescription(cIGZWin *page, uint32_t control, const cRZString &prompt)
{
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (page->GetChildInterface(control, cIGZWinTextEdit::kIID, edit.AsPPVoid()))
        ShowDescription(edit.Get(), BaseOf(mLot.Get())->GetDescription(), prompt);
}

void cTSWinProcLotInfoDialog::ShowFamilyPage(cIGZWin **outline)
{
    cIGZWin *const page = OpenPage(kFamilyPage);
    if (!page) return;
    FitWindowTo(page, kFamilyPage + kOutline, outline);
    ShowFamilyFacts(page, kFamilyPage);
    ShowFamilyPicture(page, kFamilyPicture);
    SwitchButton(page, kFamilyOptions, false);
}

void cTSWinProcLotInfoDialog::ShowFamilyStoryPage(cIGZWin **outline)
{
    cIGZWin *const page = OpenPage(kStoryPage);
    if (!page) return;
    FitWindowTo(page, kStoryPage + kOutline, outline);
    ShowFamilyFacts(page, kStoryPage);
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (page->GetChildInterface(kStoryEdit, cIGZWinTextEdit::kIID, edit.AsPPVoid()) ||
        page->GetChildInterface(kDormitoryStoryEdit, cIGZWinTextEdit::kIID, edit.AsPPVoid())) {
        ShowStory(edit.Get());
    }
    SwitchButton(page, kStoryOptions, false);
    ShowFamilyPicture(page, kStoryPicture);
}

void cTSWinProcLotInfoDialog::ShowFamilyOptionsPage(cIGZWin **outline)
{
    if (!GetWindow() || !mLot) return;
    cIGZWin *const page = OpenPage(kOptionsPage);
    if (cITSPersistSystem *const persist = PersistSystem())
        ShowControl(GetWindow(), kOptionsPackage, HasLotFile(persist, mLot.Get()));
    if (!page) return;
    FitWindowTo(page, kOptionsPage + kOutline, outline);
    ShowFamilyFacts(page, kOptionsPage);
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (page->GetChildInterface(kOptionsEdit, cIGZWinTextEdit::kIID, edit.AsPPVoid())) ShowStory(edit.Get());
    SwitchButton(page, mFromBuilding ? kOptionsBack : kOptionsLess, true);
    ShowControl(page, kOptionsLess, !mFromBuilding);
    ShowControl(page, kOptionsBack, mFromBuilding);
    ShowControl(page, kOptionsPackage, !mFromBuilding);
    ShowControl(page, kOptionsRename, !mFromBuilding);
    if (mDetails[kLotFamily]) mDetails[kLotFamily]->SetFamily(SelectedFamily());
}

void cTSWinProcLotInfoDialog::ShowEmptyPage(cIGZWin **outline)
{
    if (!GetWindow() || !mLot) return;
    const uint32_t type = mLot->GetLotType();
    const bool isBuilding = type == kApartmentBuilding;
    const uint32_t pageId = isBuilding ? kEmptyBuildingPage : kEmptyLotPage;
    cIGZWin *const page = OpenPage(pageId);
    if (cITSPersistSystem *const persist = PersistSystem())
        ShowControl(GetWindow(), kEmptyLotPackage, HasLotFile(persist, mLot.Get()));
    if (!page) return;
    FitWindowTo(page, pageId + kOutline, outline);
    ShowName(page, pageId + kEmptyPageName, NameOf(mLot.Get()));
    if (cIGZWin *const state = AsWindow(page->GetChildWindowFromIDRecursive(pageId + kEmptyPageState))) {
        if (type == kDormitory || isBuilding)
            SetCaption(state, TableText(kStateTexts, kEmptyRoomsText));
        else if (GameStateController()->GetNeighborhoodInfo()->GetKind() == kUniversity)
            SetCaption(state, TableText(kStateTexts, kUniversityLotText));
        else
            SetCaption(state, TableText(kLotTexts, kEmptyLotText));
    }
    ShowLotDescription(page, isBuilding ? kBuildingEdit : kEmptyLotEdit, mEmptyLotPrompt);
    if (!TSGlobals() || !TSGlobals()->GetNeighborhood()) return;
    if (isBuilding) {
        cRZString rents, apartments;
        FormatRents(mLot.Get(), &rents);
        ShowCaption(page, kBuildingRents, &rents);
        apartments.Sprintf(TableText(kApartmentTexts, kApartmentsFormat).mString.ToChar(), ApartmentCount(mLot.Get()));
        ShowCaption(page, kBuildingApartments, &apartments);
    } else {
        cRZAutoRefCount<cIGZWin> value;
        if (!page->GetChildInterface(kEmptyLotValue, cIGZWin::kIid, value.AsPPVoid())) return;
        const cRZString none;
        value->SetCaption(type == kDormitory ? &none : UIMakeMoneyString(LotValue()));
    }
}

// Shown unless the lot is some family's business lot.
void cTSWinProcLotInfoDialog::ShowPackageButtonWithoutFamily(cIGZWin *page, uint32_t control)
{
    if (!Toolbar()) return;
    ShowControl(page, control, false);
    if (FamilyManager() && !FamilyManager()->FindFamilyByBusinessLot(mLot->GetLotNumber())) ShowControl(page, control, true);
}

void cTSWinProcLotInfoDialog::ShowHotelPage(cIGZWin **outline)
{
    cIGZWin *const page = OpenPage(kHotelPage);
    if (!page) return;
    ShowPackageButtonWithoutFamily(page, kCommunityPackage);
    FitWindowTo(page, kCommunityOutline, outline);
    ShowName(page, kHotelName, NameOf(mLot.Get()));
    ShowLotDescription(page, kCommunityEdit, mDescriptionPrompt);
}

void cTSWinProcLotInfoDialog::ShowVacationHomePage(cIGZWin **outline)
{
    cIGZWin *const page = OpenPage(kVacationHomePage);
    if (!page) return;
    ShowPackageButtonWithoutFamily(page, kVacationHomePackage);
    FitWindowTo(page, kCommunityOutline, outline);
    ShowName(page, kVacationHomeName, NameOf(mLot.Get()));
    ShowLotDescription(page, kVacationHomeEdit, mDescriptionPrompt);
    ui_text::SetChildCaption(AsFace(page), kVacationHomeValue, UIMakeMoneyString(LotValue()));

    ReadFormats(page, {kVacationHomeOwner});
    const cRZString &format = mFormats[kVacationHomeOwner];
    const uint32_t owner = mLot->GetUnidentified4C();
    cITSNeighbor *const neighbor = owner != 0 ? Neighbor(owner) : nullptr;
    cRZString text, name;
    if (neighbor) neighbor->BuildDisplayName(&name);
    if (neighbor || owner == 0) text.Sprintf(format.ToChar(), name.ToChar());
    ui_text::SetChildCaption(AsFace(page), kVacationHomeOwner, &text);
}

// The captions the script gave a page's controls, with places for what the page puts there: read when the first is not known.
void cTSWinProcLotInfoDialog::ReadFormats(cIGZWin *page, std::initializer_list<uint32_t> controls)
{
    if (!mFormats[*controls.begin()].mString.empty()) return;
    for (const uint32_t control : controls) nhood_preview::GetChildCaption(AsFace(page), control, &mFormats[control]);
}

void cTSWinProcLotInfoDialog::ShowCommunityPage(cIGZWin **outline)
{
    if (!GetWindow() || !mLot) return;
    HidePages();
    const uint32_t owner = mLot->GetUnidentified4C();
    ShowControl(GetWindow(), kCommunityPage, owner == 0);
    ShowControl(GetWindow(), kOwnedPage, owner != 0);
    cIGZWin *const page =
        AsWindow(AsWindow(GetWindow())->GetChildWindowFromIDRecursive(owner != 0 ? kOwnedPage : kCommunityPage));
    if (!page) return;
    if (cITSMainToolbar *const toolbar = Toolbar()) {
        SetWindowEnabled(AsFace(page), kCommunityPackage, true);
        if (toolbar->PanelMode() == cITSMainToolbar::kTripMode)
            ShowControl(page, kCommunityPackage, false);
        else if (BaseOf(mLot.Get())->HasFlags(kApartmentFlag))
            SetWindowEnabled(AsFace(page), kCommunityPackage, false);
        else if (cITSPersistSystem *const persist = PersistSystem())
            ShowControl(page, kCommunityPackage, HasLotFile(persist, mLot.Get()));
    }
    FitWindowTo(page, kCommunityOutline, outline);
    ShowName(page, kCommunityName, NameOf(mLot.Get()));
    ShowLotDescription(page, kCommunityEdit, mDescriptionPrompt);
    if (owner != 0) ShowOwner(page);
}

// The Sim that owns the lot, and the business there.
void cTSWinProcLotInfoDialog::ShowOwner(cIGZWin *page)
{
    ReadFormats(page, {kOwner, kBusinessRank, kBusinessPairs, kBusinessRecords});
    cRZString owner, rank, pairs, records;
    if (cITSNeighbor *const neighbor = Neighbor(mLot->GetUnidentified4C())) {
        cRZString name;
        neighbor->BuildDisplayName(&name);
        owner.Sprintf(mFormats[kOwner].ToChar(), name.ToChar());
    }

    const auto key = MakeBusinessInfoKey(As<ifaces::cITSLotInfo>(mLot.Get()));
    cRZAutoRefCount<cITSBusinessInfo> business;
    if (static_cast<uint8_t>(
            PersistSystem()->GetResource(key.mWords, cITSBusinessInfo::kInterfaceId, business.AsPPVoid(), 0, 0))) {
        const TableText rankName(kBusinessTexts, static_cast<uint16_t>(business->GetSummaryMutable()->mRank + kFirstRank),
                                 kBusinessGroup);
        rank.Sprintf(mFormats[kBusinessRank].ToChar(), rankName.mString.ToChar());
        BusinessPersonIdVector pairIds, recordIds;
        business->GetPairIds(&pairIds);
        business->GetRecordIds(&recordIds);
        pairs.Sprintf(mFormats[kBusinessPairs].ToChar(), FormatIntegerLocalized(static_cast<int32_t>(pairIds.size()))->ToChar());
        records.Sprintf(mFormats[kBusinessRecords].ToChar(),
                        FormatIntegerLocalized(static_cast<int32_t>(recordIds.size()))->ToChar());
    }

    ui_text::SetChildCaption(AsFace(page), kCommunityValue, UIMakeMoneyString(LotValue()));
    ui_text::SetChildCaption(AsFace(page), kOwner, &owner);
    ui_text::SetChildCaption(AsFace(page), kBusinessRank, &rank);
    ui_text::SetChildCaption(AsFace(page), kBusinessPairs, &pairs);
    ui_text::SetChildCaption(AsFace(page), kBusinessRecords, &records);
}

// ---- apartments ------------------------------------------------------------------------------------------------------

bool __cdecl cTSWinProcLotInfoDialog::RemoveLostApartment(cITSLotInfo *building, uint32_t lotNumber)
{
    if (TSGlobals()->GetNeighborhood()->GetLot(lotNumber)) return false;
    building->RemoveConnectionByFirst(lotNumber);
    return true;
}

// Whether the family that is to move in cannot take this apartment.
bool cTSWinProcLotInfoDialog::IsClosedToFamily(uint32_t apartment)
{
    return mMode == kPickToMoveIn && FamilyManager()->CanMoveFamilyIntoLot(mFamilyId, apartment) != 0;
}

void cTSWinProcLotInfoDialog::ShowApartmentsPage(cIGZWin **outline)
{
    cIGZWin *const page = OpenPage(kApartmentsPage);
    if (!page) return;
    FitWindowTo(page, kApartmentsPage + kOutline, outline);
    ShowElided(page, kApartmentsName, NameOf(mLot.Get()));
    cRZString rents;
    FormatRents(mLot.Get(), &rents);
    ShowCaption(page, kApartmentsRents, &rents);

    const int32_t occupied = mLot->GetConnectionCount();
    bool hasSelected = false;
    for (int row = 0; row < kApartments; ++row) {
        ShowControl(page, ApartmentButton(row), true);
        ShowControl(page, ApartmentDetails(row), true);
        cRZAutoRefCount<cITSFamily> &family = mFamilies[kFirstApartment + row];
        if (row >= occupied) {
            if (row >= ApartmentCount(mLot.Get())) {
                ShowControl(page, ApartmentButton(row), false);
                ShowControl(page, ApartmentDetails(row), false);
            } else if (!family) {
                ShowNoTenant(page, row);
            }
            continue;
        }
        // mLot is the building only until an apartment is selected; then it is that apartment, and 0x7b354c still reads
        // it anew for each row, as here.
        const uint32_t apartment = mLot->GetConnectionUnidentified0(row);
        family = FamilyManager()->FindFamilyByLot(apartment);
        if (RemoveLostApartment(mLot.Get(), apartment)) {
            HidePages();
            return;
        }
        if (!family) continue;
        ShowTenant(page, row, apartment);
        const bool canSelect = !IsClosedToFamily(apartment);
        SetWindowEnabled(AsFace(page), ApartmentButton(row), canSelect);
        if (canSelect && !hasSelected) {
            SelectApartment(kFirstApartment + row);
            hasSelected = true;
        }
    }

    SwitchButton(page, kApartmentsOptions, false);
    ShowControl(page, kApartmentsPick, IsPicking());
    ShowControl(page, kApartmentsEnter, !IsPicking());
    ShowControl(page, kApartmentsMoveIn, mMode == kPickToMoveIn);
}

void cTSWinProcLotInfoDialog::ShowTenant(cIGZWin *page, int row, uint32_t apartment)
{
    cITSFamily *const family = mFamilies[kFirstApartment + row].Get();
    const bool isClosed = IsClosedToFamily(apartment);
    cRZAutoRefCount<cIGZWinText> name;
    if (page->GetChildInterfaceRecursive(ApartmentName(row), cIGZWinText::kIID, name.AsPPVoid())) {
        if (isClosed) name->SetColorRGB(0, kClosedColor);
        else if (IsHome(family)) name->SetColorRGB(0, kTenantColor);
        else name->SetTextColor(static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetColor(kAwayNameColor));
        SetElided(name.Get(), family->GetName());
    }
    cRZAutoRefCount<cIGZWinBtn> money;
    if (page->GetChildInterfaceRecursive(ApartmentMoney(row), cIGZWinBtn::kIID, money.AsPPVoid())) {
        SetButtonColor(money.Get(), isClosed ? kClosedColor : IsHome(family) ? kTenantColor : kAwayColor);
        money->SetCaption(UIMakeMoneyString(family->GetRegistryEntry()));
        money->GetWindow()->SetFlag(cGZWin::kFlagVisible, 1);
    }
    if (const auto &details = mDetails[kFirstApartment + row]) details->SetFamily(family);
}

void cTSWinProcLotInfoDialog::ShowNoTenant(cIGZWin *page, int row)
{
    cRZAutoRefCount<cIGZWinText> name;
    if (page->GetChildInterfaceRecursive(ApartmentName(row), cIGZWinText::kIID, name.AsPPVoid())) {
        const TableText noTenant(kApartmentTexts, kNoTenant);
        SetElided(name.Get(), &noTenant.mString);
        name->SetColorRGB(0, kTenantColor);
    }
    cRZAutoRefCount<cIGZWinBtn> money;
    if (page->GetChildInterfaceRecursive(ApartmentMoney(row), cIGZWinBtn::kIID, money.AsPPVoid())) {
        money->GetWindow()->SetFlag(cGZWin::kFlagVisible, 0);
        SetButtonColor(money.Get(), kTenantColor);
    }
    SetWindowEnabled(AsFace(page), ApartmentButton(row), false);
}

void cTSWinProcLotInfoDialog::SelectApartment(int family)
{
    cIGZWin *const page = AsWindow(AsWindow(GetWindow())->GetChildWindowFromIDRecursive(kApartmentsPage));
    if (page) {
        for (int row = 0; row < kApartments; ++row) SwitchButton(page, ApartmentButton(row), family == kFirstApartment + row);
    }
    mSelected = family;
    if (family < 0 || !SelectedFamily()) return;
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (neighborhood && FamilyManager()) {
        mLotNumber = SelectedFamily()->GetHomeLot();
        mLot = static_cast<cITSLotInfo *>(neighborhood->GetLot(mLotNumber));
    }
    SetWindowEnabled(AsFace(page), kApartmentsPage + kRelations, CountRelatedNeighbors() > 0);
    ShowRelations(false);
}

void cTSWinProcLotInfoDialog::OnApartmentClick(int family)
{
    SelectApartment(family);
    if (mSinceClick.IsRunning() && mSinceClick.Elapsed() <= kDoubleClick) TakeSelected();
    mSinceClick.Restart();
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

// Enters the lot, or ends the modal dialog with the lot of the family picked.
void cTSWinProcLotInfoDialog::TakeSelected()
{
    if (mMode == kBrowse) {
        EnterLot(kOwnFamily);
    } else if (IsPicking()) {
        ServiceCallWithHeld(GetWindow(), SelectedFamily() ? SelectedFamily()->GetBusinessLot() : 0);
        Close();
    }
}

void cTSWinProcLotInfoDialog::OnRename()
{
    auto *const dialogs = static_cast<cITSUIDialogManager *>(GetUIServiceManager()->GetService2());
    cITSWinProcNameLotDialog *const dialog = dialogs->GetNameLotDialog();
    if (!dialog) return;
    dialog->SetLotName(NameOf(mLot.Get()));
    if (!dialog->ShowModal()) return;
    cRZString name;
    dialog->GetLotName(&name);
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (neighborhood && neighborhood->RenameLot(As<ifaces::cITSLotInfo>(mLot.Get()), &name))
        Show(mLot->GetLotNumber(), mFamilyId, kBrowse);
}

bool cTSWinProcLotInfoDialog::OnCommandId(uint32_t id)
{
    switch (id) {
    case kStoryPage + kClose:
    case kFamilyPage + kClose:
    case kOptionsPage + kClose:
    case kApartmentsPage + kClose:
    case kEmptyLotPage + kCloseWithoutFamily:
    case kCommunityPage + kCloseWithoutFamily:
    case kEmptyBuildingPage + kCloseWithoutFamily:
        ServiceCallWithHeld(GetWindow(), 0);
        Close();
        if (IsPicking()) {
            const auto cancelled = NewMessage(kMsgPickCancelled);
            cancelled->SetData1(1);
            PostMessage(cancelled);
        }
        return true;

    case kStoryPage + kEnter:
    case kFamilyPage + kEnter:
    case kOptionsPage + kEnter:
    case kApartmentsEnter:
    case kApartmentsPick:
    case kApartmentsMoveIn: TakeSelected(); return true;
    case kEmptyLotPage + kEnterWithoutFamily:
    case kEmptyBuildingPage + kEnterWithoutFamily: EnterLot(mFamilyId != 0 ? mFamilyId : kOwnFamily); return true;
    case kCommunityPage + kEnterWithoutFamily: EnterLot(kOwnFamily); return true;

    case kStoryPage + kRelations:
    case kFamilyPage + kRelations:
    case kOptionsPage + kRelations:
    case kApartmentsPage + kRelations: ShowRelations(!mShowsRelations); return true;

    case kStoryOptions:
    case kFamilyOptions:
        WriteBoolSetting(kAdvancedModeSetting, true);
        mFromBuilding = false;
        Refresh();
        return true;
    case kOptionsLess:
        WriteBoolSetting(kAdvancedModeSetting, false);
        Refresh();
        return true;
    case kApartmentsOptions:
        mFromBuilding = true;
        Refresh();
        return true;
    case kOptionsBack:
        mFromBuilding = true;
        mLotNumber = mLot->GetLotId(); // an apartment's: its building
        Refresh();
        return true;

    case kOptionsPackage:
    case kEmptyLotPackage:
    case kCommunityPackage:
    case kVacationHomePackage:
    case kBuildingPackage: AskAndPackageLot(); return true;
    case kOptionsRename: OnRename(); return true;

    case ApartmentButton(0):
    case ApartmentButton(1):
    case ApartmentButton(2):
    case ApartmentButton(3): {
        const int family = kFirstApartment + static_cast<int>((id - ApartmentButton(0)) / kApartmentStep);
        if (mFamilies[family]) OnApartmentClick(family);
        return true;
    }
    default: return cTSWinProcBaseDialog::OnCommandId(id);
    }
}

void cTSWinProcLotInfoDialog::AskAndPackageLot()
{
    if (!GetWindow() || !AsWindow(GetWindow())->IsVisible()) return;
    if (!mPackageDialog) mPackageDialog = new cTSWinProcPackageChoiceDialog(true);
    if (mPackageDialog->ShowModal() == cITSWinProcPackageChoiceDialog::kSaveToFile) PackageLot();
}

void cTSWinProcLotInfoDialog::PackageLot()
{
    const cTSUIWaitCursor waiting;
    cRZAutoRefCount<cITSArchiver> archiver;
    GZCOM()->GetClassObject(cITSArchiver::kClassId, cITSArchiver::kIID, archiver.AsPPVoid());
    cRZAutoRefCount<cITSArchiveDesc> description;
    GZCOM()->GetClassObject(kArchiveDescClass, cTSArchiveDesc::kIid, description.AsPPVoid());
    const uint32_t error = archiver->Archive(mLot.Get(), description.Get());

    const TableText title(kPackageTexts, kPackageTitle);
    cRZString text;
    if (error == 0) {
        cRZString path, drivePath, fileName;
        description->GetString(cTSArchiver::kArchivePathKey, &path);
        cRZFileName file(path);
        file.GetDrivePath(&drivePath);
        file.GetFileName(&fileName);
        text.Sprintf(TableText(kPackageTexts, kPackagedFormat).mString.ToChar(), fileName.ToChar(), drivePath.ToChar());
    } else {
        text.Copy(TableText(kPackageTexts, kPackageFailed).mString);
    }
    Toolbar()->ShowDialog(&text, &title.mString, 0, 0, nullptr);
}

// Tells the player why the lot cannot be entered; whether it did.
bool cTSWinProcLotInfoDialog::RefuseToEnter()
{
    cITSMainToolbar *const toolbar = Toolbar();
    const bool hasFlag = BaseOf(mLot.Get())->HasFlags(kApartmentFlag);
    if (toolbar->PanelMode() == cITSMainToolbar::kTripMode) {
        if (!hasFlag) return false;
        const TableText cannotVisit(kEnterTexts, kCannotVisit);
        toolbar->ShowDialog(&cannotVisit.mString, toolbar->GetGameTitle(), 0, 0, nullptr);
        return true;
    }
    const uint32_t type = mLot->GetLotType(), owner = mLot->GetUnidentified4C();
    const bool isOnVacation = GameStateController()->GetNeighborhoodInfo()->IsKind567();
    const bool canBeOwned = type == kCommunityLot || (type == kHomeLot && isOnVacation);
    if (!canBeOwned || owner == 0 || hasFlag) return false;
    cRZString name, text;
    if (cITSFamily *const family = FamilyOfNeighbor(owner)) name.Copy(*family->GetName());
    text.Sprintf(TableText(kEnterTexts, isOnVacation ? kOwnedVacationHomeFormat : kOwnedLotFormat).mString.ToChar(),
                 name.ToChar());
    toolbar->ShowDialog(&text, toolbar->GetGameTitle(), 0, 0, nullptr);
    return true;
}

bool cTSWinProcLotInfoDialog::EnterLot(uint32_t familyId)
{
    if (!mLot) return false;
    if (RefuseToEnter()) return true;

    const auto message = NewMessage(kMsgLoadLot);
    cITSFamily *const family = FamilyManager()->FindFamilyByLot(mLot->GetLotNumber());
    if (family && !IsHome(family)) {
        // The family is away, at a lot that may be another neighbourhood's.
        auto *const groups = static_cast<cITSNeighborhoodGroupData *>(TSGlobals()->GetUnidentified34());
        const uint32_t where = family->GetBusinessLot();
        if (auto *const lot = static_cast<cITSLotInfo *>(groups->QueryByKey(where))) {
            cITSMainToolbar *const toolbar = Toolbar();
            cRZString question;
            question.Sprintf(TableText(kEnterTexts, kFamilyIsAwayFormat).mString.ToChar(), family->GetName()->ToChar(),
                             NameOf(lot)->ToChar());
            if (toolbar->ShowDialog(&question, toolbar->GetGameTitle(), kYesNoButtons, 0, nullptr) !=
                cGZWinMsgBox::kButtonYes) {
                return true;
            }
            const cRZAutoRefCount<cRZString> name(new cRZString);
            name->Sprintf("*%d", where);
            auto *const neighborhood = static_cast<cITSNeighborhood *>(groups->GetByKey(where));
            message->SetIGZUnknown(static_cast<cITSNeighborhoodInfo *>(neighborhood->GetOwner()));
            message->SetData1(kSaveNeighborhoodFlags);
            message->SetData2(kOwnFamily);
            message->SetString(name.Get());
            PostMessage(message);
            Close();
            return true;
        }
        family->SetBusinessLot(family->GetHomeLot());
    }
    const cRZAutoRefCount<cRZString> name(new cRZString(*static_cast<const cIGZString *>(mLot->GetBaseName())));
    message->SetData1(0);
    message->SetData2(familyId);
    message->SetString(name.Get());
    PostMessage(message);
    Close();
    return true;
}

// ---- messages --------------------------------------------------------------------------------------------------------

// The descriptions, which the player edits in place. A prompt goes when its edit gets the focus; what the edit has when it
// loses the focus is kept.
bool cTSWinProcLotInfoDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kEditLostFocus && message->id != kEditGotFocus) return cRZWinProc4::DoWinProcMessage(window, message);
    auto *const edit = static_cast<cIGZWinTextEdit *>(message->object);
    if (!edit) return true;
    const uint32_t id = static_cast<cIGZWin *>(edit->GetWindow())->GetID();
    const bool isStory = id == kStoryEdit || id == kDormitoryStoryEdit || id == kOptionsEdit;
    const bool isLots = id == kEmptyLotEdit || id == kCommunityEdit || id == kVacationHomeEdit;
    if (!isStory && !isLots) return true;
    if (message->id == kEditLostFocus) {
        const cRZString text(edit->GetInitialValue());
        if (isLots && mLot) BaseOf(mLot.Get())->SetDescription(text);
        else if (isStory && SelectedFamily()) SelectedFamily()->SetDescription(&text);
    } else if (mShowsPrompt) {
        const cRZString none;
        edit->SetText(&none, false);
        mShowsPrompt = false;
    }
    return true;
}

bool cTSWinProcLotInfoDialog::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!unknown || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    if (standard->GetType() != kMsgNeighborhoodChanged) return false;
    if (standard->HasData1() && standard->GetData1() == 0) {
        mPanelMode = kNoPanelMode;
        mSelected = kLotFamily;
        if (cITSWinProcNeighborhoodUCP *const panel = PanelOf(Toolbar())) panel->SetMode(kNoPanelMode);
    }
    return true;
}

// Keeps the cone over the whole screen and its point at the lot as the camera moves.
bool cTSWinProcLotInfoDialog::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (AsWindow(window) != mCone.Get() || message->id != kConeUpdate) return false;
    const int32_t *const screen = AsWindow(mCone->GetMainWindow())->GetAreaPtr();
    if (!std::equal(screen, screen + 4, mCone->GetAreaPtr())) mCone->SetAreaRect(screen);
    cRZAutoRefCount<cTSWinZoomConePyramid> cone;
    if (!mCone->QueryInterface(cTSWinZoomConePyramid::kIid, cone.AsPPVoid())) return false;
    const std::array<float, 3> point = LotOnScreen();
    int32_t x = static_cast<int32_t>(point[0]), y = static_cast<int32_t>(point[1]);
    if (const nhood_preview::WindowManagerRef manager; manager) As<cIGZWinMgr>(manager.Get())->ScaleDown(&x, &y);
    zoom_cone::SetApex(cone.Get(), static_cast<float>(x), static_cast<float>(y));
    return false;
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcLotInfoDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
bool __fastcall Adapters::OnCommandId(Self *self, void *, uint32_t id) { return self->Self::OnCommandId(id); }
bool __fastcall Adapters::Create(Face *face, void *, cIGZScriptableControlSet **controls)
{
    return static_cast<Self *>(face)->Self::Create(controls);
}
uint32_t __fastcall Adapters::Show(Face *face, void *, uint32_t lotNumber, uint32_t familyId, uint32_t mode)
{
    return static_cast<Self *>(face)->Self::Show(lotNumber, familyId, mode);
}
bool __fastcall Adapters::Close(Face *face) { return static_cast<Self *>(face)->Self::Close(); }
bool __fastcall Adapters::Refresh(Face *face) { return static_cast<Self *>(face)->Self::Refresh(); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
bool __fastcall Adapters::FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::FilterMessage(window, message);
}
void __fastcall Adapters::SetConeApex(cTSWinZoomConePyramid *cone, void *, float x, float y) { zoom_cone::SetApex(cone, x, y); }
void __fastcall Adapters::SetConeRect(cTSWinZoomConePyramid *cone, void *, float left, float top, float right, float bottom)
{
    zoom_cone::SetRect(cone, left, top, right, bottom);
}
void __fastcall Adapters::SetConeCornerRadius(cTSWinZoomConePyramid *cone, void *, float radius)
{
    zoom_cone::SetCornerRadius(cone, radius);
}
