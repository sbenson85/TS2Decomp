// cTSUIDialogManager (src/ui/cTSUIDialogManager.h). Built /O1 as the game's.
#include "ui/cTSUIDialogManager.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/NeighborhoodDialogParts.h" // TableText
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cITSTutorialManager.h"
#include "ui/cTSKissingPointsCodesDialog.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSScriptedProgressDialog.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinPictureDialog.h"
#include "ui/cTSWinProcBulldozeDialog.h"
#include "ui/cTSWinProcCollectionDialog.h"
#include "ui/cTSWinProcCollectionsSortDialog.h"
#include "ui/cTSWinProcGraphicsOptionsDialog.h"
#include "ui/cTSWinProcLotInfoDialog.h"
#include "ui/cTSWinProcMakeABabyProgressDialog.h"
#include "ui/cTSWinProcModalProgressDialog.h"
#include "ui/cTSWinProcNameLotDialog.h"
#include "ui/cTSWinProcNeighborhoodCreateNeighborhood.h"
#include "ui/cTSWinProcObjectDesignDialog.h"
#include "ui/cTSWinProcPlaceLotDialog.h"
#include "ui/cTSWinProcProductSortDialog.h"
#include "ui/cTSWinProcSelectCollectionDialog.h"
#include "ui/cTSWinProcSendSimsToCollege.h"
#include "ui/cTSWinProcSims2IntroDialog.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUIDialogManager_vftable=??_7cTSUIDialogManager@@6BcTSUIService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIDialogManager_manager_vftable=??_7cTSUIDialogManager@@6BcITSUIDialogManager@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIDialogManager_msgtarget_vftable=??_7cTSUIDialogManager@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kUIToolClass = 0xebaffbbd; // cTSWinProcUITool
constexpr uint32_t kUIToolScript = 0x8baff56f;
constexpr uint32_t kMakeABabyScript = 0xed90bf19;

constexpr uint32_t kNameLength = 0x12;
constexpr uint32_t kTextEdit = 0xad35fa62, kAcceptButton = 0x5301814a; // ids in the dialog that asks for a text
constexpr uint16_t kButtonTexts = 0x8e, kAcceptText = 1;               // the string table, and its entry
constexpr uint32_t kGameTexts = 0x7fa7dc7c;

// cGZWin::kFlagRaisable; 0x6ca849 holds it while the window is brought to the front
constexpr uint32_t kRaisableWindowFlag = 0x800;

// The class of the dialog that an object's tree asks for with `type` (the operand of its dialog primitive).
uint32_t ObjectDialogClass(uint32_t type)
{
    switch (type) {
    case 0x05: case 0x0f: return 0xcc16c63a;            // cTSWinProcPhoneBookServices
    case 0x06:            return 0x8c16ca13;            // cTSWinProcPhoneBookNeighbors
    case 0x07: case 0x46: return 0xec16ca68;            // cTSWinProcPhoneBookParty
    case 0x0b: case 0x0d: case 0x2b: case 0x2d: return 0x6cb2591d; // cTSWinProcSelectItemsDialog
    case 0x0c: case 0x2c: return 0xb2f1021b;            // cTSWinProcJewelryPurchaseDialog
    case 0x0e: case 0x1b: case 0x1f: case 0x2a: return 0x2cb5faea; // cTSWinProcFillDialog
    case 0x10: case 0x2e: return 0x8ccde0ff;            // cTSWinProcClothingPurchaseDialog
    case 0x11: case 0x31: return 0x0cc7335e;            // cTSWinProcClothingDialog
    case 0x14:            return 0x0cec2517;            // cTSWinProcClothingTryOnDialog
    case 0x15:            return 0xacecc7b8;            // cTSWinProcVanityDialog
    case 0x17:            return 0x2d910709;            // cTSWinProcNameObjectDialog
    case 0x18: case 0x22: return 0x8d9ba4ae;            // cTSWinProcSetAspirationDialog
    case 0x1a:            return 0x6e9f5bef;            // cTSWinProcSetMajorDialog
    case 0x1d: case 0x1e: case 0x25: case 0x26: case 0x27: case 0x43: case 0x44: case 0x47:
        return 0x0f663a67;                              // cTSWinProcPickNeighborhoodLocationDialog
    case 0x20:            return 0x6f8f6fb1;            // cTSWinProcManageGroups
    case 0x21:            return 0x0f99fa42;            // cTSWinProcPhoneGroupDialog
    case 0x23:            return 0x506b65ca;            // cTSWinProcProductCustomizationDialog
    case 0x24:            return 0x3069f4a2;            // cTSWinProcHireEmployeesDialog
    case 0x28:            return 0x70770dd2;            // cTSWinProcSetPriceDialog
    case 0x29:            return 0x107f4392;            // cTSWinProcDressEmployeeDialog
    case 0x2f:            return 0x30889cde;            // cTSWinProcManageBusinessDialog
    case 0x30:            return 0xd08d2433;            // cTSWinProcSetWageDialog
    case 0x32:            return 0x90983694;            // cTSWinProcOfferJobDialog
    case 0x33:            return 0x909bf79e;            // cTSWinProcMultiObjectSelectDialog
    case 0x34:            return 0xf0ae6837;            // the services again, with a class of its own
    case 0x35:            return 0x30eccd4b;            // cTSWinProcCustomPaintingDialog
    case 0x36:            return 0xd1673d1f;            // cTSWinProcPurchaseCollarDialog
    case 0x37:            return 0x916ee5e2;            // cTSWinProcGiveUpPetForAdoptionDialog
    case 0x38:            return 0x71701e9d;            // cTSWinProcAdoptPetDialog
    case 0x3a:            return 0xb1911ba9;            // cTSWinProcMakePetDialog
    case 0x3b:            return 0xd19d2e73;            // cTSWinProcPetVanityDialog
    case 0x3c:            return 0xd19ebcfc;            // cTSWinProcChooseBreedDialog
    case 0x3d:            return 0x11a66c04;            // cTSWinProcRegisterPetDialog
    case 0x3e:            return 0x31c88c07;            // cTSWinProcPurchaseContainedPetDialog
    case 0x3f:            return 0x9201af8b;            // the fridge's storage
    case 0x40:            return 0x9224fb29;            // cTSWinProcGiveGift
    case 0x41:            return 0x3231169d;            // cTSWinProcJuicerDialog
    case 0x42:            return 0x725dde08;            // the leftovers
    case 0x45:            return 0xf33c73d0;            // cTSWinProcGoOnVacationDialog
    case 0x48:            return 0xb33c4ffc;            // makes a photo album
    case 0x49:            return 0x1353ee9a;            // shows a photo album
    case 0x4a:            return 0xb356d173;            // cTSWinProcVacationBenefitsDialog
    case 0x4c:            return 0xf3910ead;            // cTSWinProcGoOnHoneymoonDialog
    case 0x4d:            return 0xf3ea4f52;            // cTSWinProcSewClothingDialog
    case 0x4e:            return 0xf3ea4f54;            // cTSWinProcCustomClothingDialog
    case 0x4f:            return 0xb3f29016;            // the food judging
    case 0x50:            return 0xaaeccd4b;            // a drawing of the player's
    case 0x51:            return 0x14039597;            // the bug collection
    case 0x52:            return 0x3409217b;            // cTSWinProcNameSongDialog
    case 0x53:            return 0x340e3301;            // cTSWinProcWriteNovelDialog
    case 0x54:            return 0xf419103f;            // cTSWinProcProductCustomizationLite
    case 0x55:            return 0x94fdd9fe;            // the witches' spellbook
    case 0x56:            return 0xf4fcbb38;            // looks for a roommate
    default:              return 0x3798e2db;            // cTSObjectDialog
    }
}

} // namespace

// ---- the service -----------------------------------------------------------------------------------------------------

cITSUIDialogManager *__cdecl cTSUIDialogManager::Create() { return new cTSUIDialogManager; }

cTSUIDialogManager::cTSUIDialogManager()
{
    mMessageIds.insert(kMsgMakeABaby);
    mMessageIds.insert(kMsgReleaseLotInfo);
    mMessageIds.insert(kMsgShowScriptedProgress);
    mMessageIds.insert(kMsgHideScriptedProgress);
    mMessageIds.insert(kMsgSetScriptedProgress);
}

cTSUIDialogManager::~cTSUIDialogManager() noexcept {}

bool cTSUIDialogManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cIGZMessageTarget2::kMessageTarget2Iid) *out = static_cast<cIGZMessageTarget2 *>(this);
    else if (riid == cITSUIDialogManager::kIid) *out = static_cast<cITSUIDialogManager *>(this);
    else return cTSUIService::QueryInterface(riid, out);
    AddRef();
    return true;
}

bool cTSUIDialogManager::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

// The dialogs that rename a lot, sort and show the rewards' codes stay until the manager goes.
bool cTSUIDialogManager::Shutdown()
{
    mUnidentified18 = nullptr;
    mGraphicsOptions = nullptr;
    mGraphicsOptionsControls = nullptr;
    mBulldoze = nullptr;
    mBulldozeControls = nullptr;
    mPlaceLot = nullptr;
    mPlaceLotControls = nullptr;
    mLotInfo = nullptr;
    mLotInfoControls = nullptr;
    mObjectDesign = nullptr;
    mObjectDesignControls = nullptr;
    mUIToolWindow = nullptr;
    mUIToolControls = nullptr;
    mScriptedProgress = nullptr;
    for (int i = 0; i < kCollectionKinds; ++i) {
        mCollection[i] = nullptr;
        mCollectionControls[i] = nullptr;
    }
    mSelectCollection = nullptr;
    mSelectCollectionControls = nullptr;
    mMessageIds.RemoveNotifications(this, nullptr);
    return true;
}

bool cTSUIDialogManager::DoMessage(void *received)
{
    if (!received) return false;
    cRZAutoRefCount<cIGZMessage2Standard> message;
    if (!static_cast<cIGZUnknown *>(received)->QueryInterface(cIGZMessage2Standard::kIid, message.AsPPVoid())) return false;
    switch (message->GetType()) {
    case kMsgReleaseLotInfo:
        ReleaseLotInfoDialog();
        break;
    case kMsgMakeABaby:
        RunMakeABabyDialog(message.Get());
        break;
    case kMsgShowScriptedProgress:
        if (cITSScriptedProgressDialog *const dialog = OpenScriptedProgressDialog(message->GetData1()))
            dialog->Show(message->GetData2() != 0);
        break;
    case kMsgHideScriptedProgress:
        if (mScriptedProgress) {
            mScriptedProgress->HideDialog();
            mScriptedProgress = nullptr;
        }
        break;
    case kMsgSetScriptedProgress:
        if (mScriptedProgress) mScriptedProgress->SetChildProperty(message->GetData1(), message->GetData2() != 0);
        break;
    }
    return true;
}

void cTSUIDialogManager::ReleaseLotInfoDialog()
{
    if (!mLotInfo) return;
    cRZAutoRefCount<cIGZWinGen> host;
    if (ifaces::cIGZWin *const window = mLotInfo->GetWindow()) {
        if (window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid())) host->SetWinProc(nullptr);
    }
    mLotInfo = nullptr;
    mLotInfoControls = nullptr;
}

void cTSUIDialogManager::RunMakeABabyDialog(cIGZMessage2Standard *message)
{
    using Dialog = cITSWinProcMakeABabyProgressDialog;
    cRZAutoRefCount<Dialog> dialog;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(Dialog::kClassId, Dialog::kIid, dialog.AsPPVoid()))) return;
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    dialog->LoadWindow(kMakeABabyScript, message->HasData1() ? message->GetData1() : 1);
    dialog->ShowModal();
    if (toolbar) toolbar->PopPause();
}

// ---- the dialogs shown at once ---------------------------------------------------------------------------------------

void cTSUIDialogManager::ShowGraphicsOptions()
{
    if (!mGraphicsOptions) {
        mGraphicsOptions = new cTSWinProcGraphicsOptionsDialog;
        mGraphicsOptions->LoadDialog(mGraphicsOptionsControls.AsOut());
    }
    mGraphicsOptions->ShowModal();
}

uint32_t cTSUIDialogManager::ShowBulldozeDialog(const cIGZString *lotName)
{
    if (!mBulldoze) {
        mBulldoze = new cTSWinProcBulldozeDialog;
        mBulldoze->LoadWindow(mBulldozeControls.AsOut());
    }
    return mBulldoze->Show(lotName);
}

void cTSUIDialogManager::LoadUITool()
{
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(kUIToolClass, cIGZWinProc::kIid, procedure.AsPPVoid())) &&
        LoadUIScript(kUIToolScript, nullptr, procedure.Get(), mUIToolControls.AsOut(), true)) {
        mUIToolWindow = As<ifaces::cIGZWin>(mUIToolControls->GetWindowAt(0));
    }
}

void cTSUIDialogManager::ShowUITool()
{
    if (!mUIToolWindow) LoadUITool();
    if (!mUIToolWindow) return;
    auto *const manager = As<ifaces::cIGZWinMgr>(GetCachedWinMgr());
    if (!mUIToolWindow->GetParent() && manager) {
        if (auto *const mainWindow = As<ifaces::cIGZWin>(manager->GetMainWindow())) mainWindow->InsertChild(mUIToolWindow.Get());
    }
    mUIToolWindow->SetVisible(1);
    mUIToolWindow->SetFlag(kRaisableWindowFlag, 1);
    mUIToolWindow->BringToFront();
    mUIToolWindow->SetFlag(kRaisableWindowFlag, 0);
    if (manager) manager->SetFocus(mUIToolWindow.Get());
}

uint32_t cTSUIDialogManager::ShowIntroDialog(bool force)
{
    uint32_t result = kIntroDone;
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (!services) return result;
    auto *const tutorials = static_cast<cITSTutorialManager *>(services->GetService10());
    if (!force && !TutorialWelcomeSetting().Get()) return result;
    if (!tutorials) return result;

    mIntroShown = true;
    do {
        const cRZAutoRefCount<cITSWinProcSims2IntroDialog> dialog(new cTSWinProcSims2IntroDialog);
        switch (dialog->ShowModal()) {
        case cITSWinProcSims2IntroDialog::kFirstTutorial:
            tutorials->ChooseTutorial(0, &result);
            break;
        case cITSWinProcSims2IntroDialog::kSecondTutorial:
            tutorials->ChooseTutorial(1, &result);
            break;
        case cITSWinProcSims2IntroDialog::kThirdTutorial:
            tutorials->ChooseTutorial(2, &result);
            break;
        }
    } while (result == kIntroGoBack);
    return result;
}

void cTSUIDialogManager::AskForName(const cIGZString *title, cIGZString *text)
{
    AskForText(title, text, kNameLength, &IsValidNonEmptyName);
}

void cTSUIDialogManager::AskForText(const cIGZString *title, cIGZString *text, uint32_t maxLength, TextValidator validator)
{
    cRZAutoRefCount<cITSWinPictureDialog> dialog;
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(cITSWinPictureDialog::kIID, cITSWinPictureDialog::kIID, dialog.AsPPVoid())))
        return;
    dialog->GetWindow()->SetID(0);
    dialog->AddTextEdit(text, kTextEdit);
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (dialog->GetWindow()->GetChildInterfaceRecursive(kTextEdit, cIGZWinTextEdit::kIID, edit.AsPPVoid())) {
        edit->SetMaxText(maxLength);
        edit->SetMaxGlyphs(maxLength);
    }
    dialog->SetTitle(title);
    dialog->AddButton(nhood_ui::TableText(kButtonTexts, kAcceptText, kGameTexts).AsInterface(), kAcceptButton);
    dialog->SetTextValidator(validator ? validator : &IsValidNonEmptyName, kAcceptButton);
    dialog->GetWindow()->GetWinMgr()->DoModal(dialog->GetWindow());
    dialog->GetEditText(kTextEdit, text);
    dialog->GetWindow()->Teardown();
}

// ---- the dialogs -----------------------------------------------------------------------------------------------------

bool cTSUIDialogManager::CreateObjectDialog(uint32_t type, uint32_t iid, void **out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(ObjectDialogClass(type), iid, out)) != 0;
}

cITSWinProcPlaceLotDialog *cTSUIDialogManager::GetPlaceLotDialog()
{
    if (!mPlaceLot) {
        mPlaceLot = new cTSWinProcPlaceLotDialog;
        mPlaceLot->LoadDialog(mPlaceLotControls.AsOut());
    }
    return mPlaceLot.Get();
}

cITSWinProcNameLotDialog *cTSUIDialogManager::GetNameLotDialog()
{
    if (!mNameLot) {
        mNameLot = new cTSWinProcNameLotDialog;
        mNameLot->Create(mNameLotControls.AsOut());
    }
    return mNameLot.Get();
}

cITSWinProcLotInfoDialog *cTSUIDialogManager::GetLotInfoDialog()
{
    if (!mLotInfo) {
        mLotInfo = new cTSWinProcLotInfoDialog;
        mLotInfo->Create(mLotInfoControls.AsOut());
    }
    return mLotInfo.Get();
}

cITSWinProcObjectDesignDialog *cTSUIDialogManager::GetObjectDesignDialog()
{
    if (!mObjectDesign) {
        mObjectDesign = new cTSWinProcObjectDesignDialog;
        mObjectDesign->Create(mObjectDesignControls.AsOut());
    }
    return mObjectDesign.Get();
}

cITSWinProcCollectionDialog *cTSUIDialogManager::GetCollectionDialog(bool forLots)
{
    if (!mCollection[forLots]) {
        mCollection[forLots] = new cTSWinProcCollectionDialog;
        mCollection[forLots]->LoadWindow(mCollectionControls[forLots].AsOut(), forLots);
    }
    return mCollection[forLots].Get();
}

cITSWinProcProductSortDialog *cTSUIDialogManager::GetProductSortDialog()
{
    if (!mProductSort) {
        const cRZAutoRefCount<cTSWinProcProductSortDialog> dialog(new cTSWinProcProductSortDialog);
        dialog->LoadWindow();
        mProductSort = dialog.Get();
    }
    return mProductSort.Get();
}

cITSWinProcCollectionsSortDialog *cTSUIDialogManager::GetCollectionsSortDialog()
{
    if (!mCollectionsSort) {
        const cRZAutoRefCount<cTSWinProcCollectionsSortDialog> dialog(new cTSWinProcCollectionsSortDialog);
        dialog->LoadWindow();
        mCollectionsSort = dialog.Get();
    }
    return mCollectionsSort.Get();
}

cITSWinProcSelectCollectionDialog *cTSUIDialogManager::GetSelectCollectionDialog()
{
    if (!mSelectCollection) {
        mSelectCollection = new cTSWinProcSelectCollectionDialog;
        mSelectCollection->LoadWindow(mSelectCollectionControls.AsOut());
    }
    return mSelectCollection.Get();
}

cITSWinProcModalProgressDialog *cTSUIDialogManager::CreateRequestProgressDialog(uint32_t flags)
{
    return cTSWinProcModalProgressDialog::CreateForRequest(this, nullptr, flags);
}

cITSWinProcModalProgressDialog *cTSUIDialogManager::CreateResetProgressDialog()
{
    return cTSWinProcModalProgressDialog::CreateForReset(this);
}

cITSWinProcNeighborhoodCreateNeighborhood *cTSUIDialogManager::GetCreateNeighborhoodDialog()
{
    return cTSWinProcNeighborhoodCreateNeighborhood::Create(this);
}

cITSWinProcSendSimsToCollege *cTSUIDialogManager::CreateSendSimsToCollege() { return new cTSWinProcSendSimsToCollege; }

cITSKissingPointsCodesDialog *cTSUIDialogManager::GetKissingPointsCodesDialog()
{
    if (!mKissingPointsCodes) {
        const cRZAutoRefCount<cTSKissingPointsCodesDialog> dialog(new cTSKissingPointsCodesDialog);
        dialog->LoadWindow();
        mKissingPointsCodes = dialog.Get();
    }
    return mKissingPointsCodes.Get();
}

cITSScriptedProgressDialog *cTSUIDialogManager::OpenScriptedProgressDialog(uint32_t scriptId)
{
    if (!mScriptedProgress) {
        const cRZAutoRefCount<cTSScriptedProgressDialog> dialog(new cTSScriptedProgressDialog);
        if (dialog->Load(scriptId)) mScriptedProgress = dialog.Get();
    } else if (mScriptedProgress->GetStatus() == cTSScriptedProgressDialog::kStatusShown &&
               mScriptedProgress->GetScriptResId() != scriptId) {
        return nullptr;
    }
    return mScriptedProgress.Get();
}

void cTSUIDialogManager::CheckLayout()
{
    static_assert(sizeof(cTSUIDialogManager) == kSize, "size");
    static_assert(offsetof(cTSUIDialogManager, mMessageIds) == 0x10, "layout");
    static_assert(offsetof(cTSUIDialogManager, mUIToolWindow) == 0x24, "layout");
    static_assert(offsetof(cTSUIDialogManager, mLotInfo) == 0x44, "layout");
    static_assert(offsetof(cTSUIDialogManager, mCollection) == 0x54, "layout");
    static_assert(offsetof(cTSUIDialogManager, mSelectCollection) == 0x6c, "layout");
    static_assert(offsetof(cTSUIDialogManager, mScriptedProgress) == 0x78, "layout");
    static_assert(offsetof(cTSUIDialogManager, mIntroShown) == 0x7c, "layout");
}
