// cTSWinProcClothingPurchaseDialog (src/ui/cTSWinProcClothingPurchaseDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcClothingPurchaseDialog.h"

#include "cas/cTSSkinBase.h"
#include "game/vtable.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZWin.h"           // SetChildFlagNotify
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/TokenExpander.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSSimulator.h"
#include "ui/GZWinHelpers.h"
#include "ui/ProgressMeterView.h"
#include "ui/VacationDialogParts.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinSceneDBShape.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString
#include "ui/cTSWinSimView.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingPurchaseDialog_vftable=??_7cTSWinProcClothingPurchaseDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingPurchaseDialog_face_vftable=??_7cTSWinProcClothingPurchaseDialog@@6BcITSWinProcClothingPurchaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingPurchaseDialog_objectdialog_vftable=??_7cTSWinProcClothingPurchaseDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingPurchaseDialog_Constructor=??0cTSWinProcClothingPurchaseDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingPurchaseDialog_Destructor=??1cTSWinProcClothingPurchaseDialog@@UAE@XZ")

using namespace clothing;
using namespace nTSCASCore;
using Window = ifaces::cIGZWin;

namespace {

constexpr char kPlanDialog = '.';

constexpr uint32_t kCommandButtonClick = 0x287259f6;

// Windows of the script.
constexpr uint32_t kPropertiesWindow = 0xcc73d96;
constexpr uint32_t kSimViewWindow = 0x2cc7315a;
constexpr uint32_t kTotalWindow = 0xaccdf819;
constexpr uint32_t kCountWindow = 0xcccdf42d;
constexpr uint32_t kStockCountWindow = 0x507f4b5e;
constexpr uint32_t kStockMeterWindow = 0x507f4b5f;

constexpr uint32_t kPartButtonCount = 3;
constexpr uint32_t kGenderButtonCount = 2;
constexpr uint32_t kTabCount = 2;

// The buttons told which window is the dialog's.
constexpr uint32_t kButtons[] = {
    cTSWinProcClothingPurchaseDialog::kButtonAdd,
    cTSWinProcClothingPurchaseDialog::kButtonRemove,
    cTSWinProcClothingPurchaseDialog::kButtonTops,
    cTSWinProcClothingPurchaseDialog::kButtonBottoms,
    cTSWinProcClothingPurchaseDialog::kButtonBodies,
    0x200, // the ages
    0x201,
    0x202,
    0x203,
    0x204,
    0x205,
    0x400, // the genders
    0x401,
};

// The ages the buttons from kFirstAgeButton on stand for.
constexpr uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x40};
constexpr uint32_t kAgeButtonCount = 6;
constexpr uint32_t kAdultAgeButton = 0x203;
constexpr uint32_t kOldestAge = 0x40;
constexpr uint32_t kToddler = 1;
constexpr uint32_t kChild = 2;
constexpr uint32_t kGenders[] = {1, 2};

constexpr uint32_t kClothesParts = kPartTop | kPartBody | kPartBottom;
constexpr uint32_t kDefaultClothesFlag = 4; // of a skin: may be worn by a sim nothing is chosen for

constexpr int32_t kTryOnIndex = 6; // a category that is no outfit to buy for; everyday stands in

constexpr uint16_t kIncompleteOutfitTable = 0xca;
constexpr uint16_t kIncompleteOutfitText = 7;
constexpr uint32_t kYesNoDialog = 3;

// The person's model component (class 0xfa1c39f7, iid 0x1a34f3f4), as src/ts/cTSLoadLotController.cpp has it: cIGZUnknown
// is a virtual base, the class's own slots start at 0.
constexpr uint32_t kPersonModelClass = 0xfa1c39f7;
constexpr uint32_t kPersonModelIid = 0x1a34f3f4;
class cIPersonModelView : public virtual cIGZUnknown {
public:
    // Slots 0..15 are not called here.
    virtual void UnidentifiedModel0() = 0;
    virtual void UnidentifiedModel1() = 0;
    virtual void UnidentifiedModel2() = 0;
    virtual void UnidentifiedModel3() = 0;
    virtual void UnidentifiedModel4() = 0;
    virtual void UnidentifiedModel5() = 0;
    virtual void UnidentifiedModel6() = 0;
    virtual void UnidentifiedModel7() = 0;
    virtual void UnidentifiedModel8() = 0;
    virtual void UnidentifiedModel9() = 0;
    virtual void UnidentifiedModel10() = 0;
    virtual void UnidentifiedModel11() = 0;
    virtual void UnidentifiedModel12() = 0;
    virtual void UnidentifiedModel13() = 0;
    virtual void UnidentifiedModel14() = 0;
    virtual void UnidentifiedModel15() = 0;
    virtual Outfit *GetOutfit() = 0; // slot 16
};

uint32_t ButtonOfPart(uint32_t part)
{
    switch (part) {
    case kPartBottom: return cTSWinProcClothingPurchaseDialog::kButtonBottoms;
    case kPartBody: return cTSWinProcClothingPurchaseDialog::kButtonBodies;
    default: return cTSWinProcClothingPurchaseDialog::kButtonTops;
    }
}

uint32_t ButtonOfAge(uint32_t age)
{
    const auto *const found = std::find(std::begin(kAges), std::end(kAges), age);
    if (found == std::end(kAges)) return kAdultAgeButton;
    return cTSWinProcClothingPurchaseDialog::kFirstAgeButton + static_cast<uint32_t>(found - std::begin(kAges));
}

const char *ZoomPropertyOfAge(uint32_t age)
{
    switch (age) {
    case kToddler: return "kToddlerCameraTranslationFactor";
    case kChild: return "kChildCameraTranslationFactor";
    default: return "kAdultCameraTranslationFactor";
    }
}

// A number the way the game's language writes it; false, with `text` as it was, when there is no such language.
bool FormatNumber(int32_t number, cRZString &text)
{
    auto *languages = static_cast<cIGZLanguageManager *>(tokens::GetSecondLanguageService());
    cIGZLanguageUtility *utility = languages != nullptr ? languages->GetLanguageUtility(0) : nullptr;
    if (utility == nullptr) return false;
    utility->FormatInteger(number, &text);
    return true;
}

void SetWindowText(Window *window, cRZString text) { window->SetCaption(static_cast<cIGZString *>(&text)); }

void CreateOutfit(cRZAutoRefCount<Outfit> &outfit)
{
    GZCOM()->GetClassObject(kOutfitTypeId, kOutfitIid, outfit.AsPPVoid());
}

} // namespace

cITSWinProcClothingPurchaseDialog *__cdecl CreateClothingPurchaseDialog()
{
    return new cTSWinProcClothingPurchaseDialog;
}

cTSWinProcClothingPurchaseDialog::cTSWinProcClothingPurchaseDialog() {}

cTSWinProcClothingPurchaseDialog::~cTSWinProcClothingPurchaseDialog() noexcept {}

bool cTSWinProcClothingPurchaseDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcClothingPurchaseDialog::kIid) {
        *ppv = static_cast<cITSWinProcClothingPurchaseDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcClothingPurchaseDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mProperties.LoadFromChild(reinterpret_cast<::cIGZWin *>(mWindow.Get()), kPropertiesWindow);
    if (mWindow->GetChildInterface(kSimViewWindow, cITSWinSimView::kIID, mSimView.AsPPVoid()) && mOutfit) SetUpSimView();

    for (const uint32_t id : kButtons) {
        if (Window *button = FindChild(mWindow.Get(), id)) SetUserDataOfTree(button, mWindow.Get());
    }
    for (const uint32_t age : kAges) {
        const bool offered = CASSystem()->HasFragments(age, -1, kClothesParts, GetCategory(), nullptr, nullptr, mSpecies);
        SetWindowEnabled(mWindow.Get(), ButtonOfAge(age), offered);
    }

    cRZAutoRefCount<cIGZWinProcHost> host;
    if (mWindow->GetChildInterface(kRackWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) SetUpRack(host.Get());
    if (mWindow->GetChildInterface(kCartWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) SetUpCart(host.Get());
    if (mWindow->GetChildInterfaceRecursive(kStockMeterWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) {
        SetUpMeter(host.Get());
        UpdateStock();
    }
    return true;
}

void cTSWinProcClothingPurchaseDialog::SetUpSimView()
{
    mSimView->AsShape()->LoadLighting("ClothingPurchaseDialog");
    mSimView->AsShape()->InitAnimation(nullptr);
    mSimView->AsShape()->SetRotationControl(true, false, mProperties.GetFloat("kUpAxisRotationSpeed"), 1.0f);
    const float fieldOfView = mProperties.GetFloat("kFOV");
    if (fieldOfView != 0.0f) mSimView->SetCameraAngle(fieldOfView);
}

void cTSWinProcClothingPurchaseDialog::SetUpRack(cIGZWinProcHost *host)
{
    mRack = new cTSWinProcClothingGrid;
    mRack->SetPart(mPart);
    mRack->SetAllowDeselect(false);
    mRack->SetShowAll(false);
    mRack->SetMultiSelect(false);
    mRack->SetSelectWorn(true);
    mRack->SetOwner(this);
    CASItemVector items;
    CASSystem()->QueryFragments(nullptr, &items, 0xffffffff, -1, nullptr, nullptr, mSpecies, 0xffffffff, GetCategory(),
                                0xfffffffe, 0);
    for (const CASItem &item : items) {
        auto *skin = static_cast<cITSSkinEntry *>(item.refs[CASItem::kRefBinSkin].Get());
        if (skin == nullptr) continue;
        const Key key = skin->GetSkinEntryBase()->GetKey();
        mRack->AddKey(&key);
    }
    host->SetWinProc(mRack->GetWinProc());
}

void cTSWinProcClothingPurchaseDialog::SetUpCart(cIGZWinProcHost *host)
{
    mCartGrid = new cTSWinProcClothingGrid;
    mCartGrid->SetPart(mPart);
    mCartGrid->SetAllowDeselect(true);
    mCartGrid->SetShowAll(true);
    mCartGrid->SetMultiSelect(true);
    mCartGrid->SetSelectWorn(false);
    mCartGrid->SetOwner(this);
    host->SetWinProc(mCartGrid->GetWinProc());
}

void cTSWinProcClothingPurchaseDialog::SetUpMeter(cIGZWinProcHost *host)
{
    // Whether there is one is the answer's low byte.
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(cIProgressMeterView::kClassId, cIProgressMeterView::kIid,
                                                     mMeter.AsPPVoid())) == 0) {
        return;
    }
    mMeter->SetOrientation(0);
    mMeter->SetMin(0);
    mMeter->SetMax(mStockMax);
    mMeter->SetValue(0);
    mMeter->SetPageSize(mStockLeft);
    mMeter->SetPageStep(0);
    mMeter->SetHostWindow(mWindow.Get());
    host->SetWinProc(mMeter->GetWinProc());
    mMeter->SetProgress(mStockLeft, 0, 0);
    mMeter->SetLineStep(0);
}

bool cTSWinProcClothingPurchaseDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mMeter = nullptr;
    mOutfit = nullptr;
    mSimView = nullptr;
    mRack = nullptr;
    mCartGrid = nullptr;
    mOwned.clear();
    mCart->Clear();
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcClothingPurchaseDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcClothingPurchaseDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t id = message->param2;
    if (id - kFirstAgeButton < kAgeButtonCount) {
        mAges = kAges[id - kFirstAgeButton];
        return AgeOrGenderChanged();
    }
    if (id - kFirstGenderButton < kGenderButtonCount) {
        mGenders = kGenders[id - kFirstGenderButton];
        return AgeOrGenderChanged();
    }
    switch (id) {
    case kButtonAccept: return AcceptChanges();
    case kButtonCancel: return CancelChanges();
    case kButtonAdd: return AddToCart();
    case kButtonRemove: return RemoveFromCart();
    case kButtonTops: mPart = kPartTop; break;
    case kButtonBottoms: mPart = kPartBottom; break;
    case kButtonBodies: mPart = kPartBody; break;
    case kTabRack:
    case kTabCart: mTab = id; break;
    default: return false;
    }
    LayoutCurrentGrid();
    UpdateControls();
    if (id == kTabRack) return ShowTab(kRackWindow);
    if (id == kTabCart) return ShowTab(kCartWindow);
    return true;
}

bool cTSWinProcClothingPurchaseDialog::LoadWindows()
{
    return !mWindow && LoadDialogWindow(kScriptInstance, static_cast<cRZWinProc4 *>(this));
}

bool cTSWinProcClothingPurchaseDialog::ShowTab(uint32_t host)
{
    if (!mWindow) return false;
    const bool isRack = host == kRackWindow;
    cITSWinProcClothingGrid *grid = isRack ? mRack.Get() : mCartGrid.Get();
    if (grid != nullptr) grid->Refresh();
    SetChildFlagNotify(mWindow.Get(), host, 1, 1);
    SetChildFlagNotify(mWindow.Get(), isRack ? kCartWindow : kRackWindow, 0, 1);
    return true;
}

void cTSWinProcClothingPurchaseDialog::LayoutCurrentGrid()
{
    cITSWinProcClothingGrid *grid = nullptr;
    if (mTab == kTabRack) grid = mRack.Get();
    if (mTab == kTabCart) grid = mCartGrid.Get();
    if (grid == nullptr) return;
    const auto layOut = [this, grid](const char *thumbnail, const char *rows, const char *columns) {
        grid->SetThumbnailScript(mProperties.GetNumber(thumbnail, true));
        grid->SetLayout(mProperties.GetNumber(rows, false), mProperties.GetNumber(columns, false));
    };
    if (mTab == kTabCart) {
        layOut("kShoppingCartThumbnail", "kShoppingCartNumRows", "kShoppingCartNumColumns");
    } else if (mPart == kPartTop) {
        layOut("kClothingBinTopsThumbnail", "kClothingBinNumTopRows", "kClothingBinNumTopColumns");
    } else if (mPart == kPartBody) {
        layOut("kClothingBinBodyThumbnail", "kClothingBinNumBodyRows", "kClothingBinNumBodyColumns");
    } else if (mPart == kPartBottom) {
        layOut("kClothingBinBottomsThumbnail", "kClothingBinNumBottomRows", "kClothingBinNumBottomColumns");
    }
    grid->SetPart(mPart);
    grid->Refresh();
}

// ---- The controls ---------------------------------------------------------------------------------------------------

// Whether the rack has any of the parts for the age and gender shown.
bool cTSWinProcClothingPurchaseDialog::RackHasKeys(uint32_t parts)
{
    KeyVector keys;
    mRack->GetKeys(&keys, parts, mOutfit->GetAges(), mOutfit->GetGenders());
    return !keys.empty();
}

void cTSWinProcClothingPurchaseDialog::EnableAccept(bool enabled)
{
    if (mWindow) SetWindowEnabled(mWindow.Get(), kButtonAccept, enabled);
}

void cTSWinProcClothingPurchaseDialog::UpdateControls()
{
    if (!mWindow) return;
    UpdatePartButtons();
    UpdateShopperButtons();
    EnableAccept(GetTotal() < mFunds && mCart->CanCheckOut());
    UpdateTotals();
    GZWinEnableOnlyInRange(mWindow.Get(), kTabRack, kTabCount, mTab);
    if (mRack) {
        KeyVector selected;
        mRack->GetSelected(&selected);
        const auto canAdd = [this](const Key &key) { return mCart->CanAdd(&key); };
        SetWindowEnabled(mWindow.Get(), kButtonAdd,
                         !selected.empty() && std::all_of(selected.begin(), selected.end(), canAdd));
    }
    if (mCartGrid) {
        KeyVector selected;
        mCartGrid->GetSelected(&selected);
        SetWindowEnabled(mWindow.Get(), kButtonRemove, !selected.empty());
    }
}

void cTSWinProcClothingPurchaseDialog::UpdatePartButtons()
{
    const bool isStocked = mRack && mOutfit;
    const bool hasTops = !isStocked || RackHasKeys(kPartTop);
    const bool hasBottoms = !isStocked || RackHasKeys(kPartBottom);
    const bool hasBodies = !isStocked || RackHasKeys(kPartBody);
    SetWindowEnabled(mWindow.Get(), kButtonTops, hasTops);
    SetWindowEnabled(mWindow.Get(), kButtonBottoms, hasBottoms);
    SetWindowEnabled(mWindow.Get(), kButtonBodies, hasBodies);
    GZWinEnableOnlyInRange(mWindow.Get(), kButtonTops, kPartButtonCount, ButtonOfPart(mPart));
    const bool showButtons = mHasSeparates && hasTops && hasBottoms; // else there is nothing to choose between
    for (const uint32_t button : {kButtonTops, kButtonBottoms, kButtonBodies}) {
        SetChildFlagNotify(mWindow.Get(), button, showButtons, 1);
    }
}

void cTSWinProcClothingPurchaseDialog::UpdateShopperButtons()
{
    GZWinEnableOnlyInRange(mWindow.Get(), kFirstAgeButton, kAgeButtonCount, ButtonOfAge(mAges));
    GZWinEnableOnlyInRange(mWindow.Get(), kFirstGenderButton, kGenderButtonCount,
                           kFirstGenderButton + (mGenders == kGenders[1]));
    const float zoom = mProperties.GetFloat(ZoomPropertyOfAge(mAges));
    if (zoom != 0.0f) mSimView->SetZoomFactor(zoom);
}

void cTSWinProcClothingPurchaseDialog::UpdateTotals()
{
    SetCaption(kTotalWindow, mTotalFormat, *UIMakeMoneyString(GetTotal()));
    cRZString count;
    FormatNumber(mCart->GetCount(), count); // no language: the caption without a number
    SetCaption(kCountWindow, mCountFormat, count);
}

// `text` in the caption the window came with, which is kept in `format` the first time.
void cTSWinProcClothingPurchaseDialog::SetCaption(uint32_t windowId, cRZString &format, const cRZString &text)
{
    Window *window = FindChild(mWindow.Get(), windowId);
    if (window == nullptr) return;
    if (format.IsEqual("", 0xffffffff, true)) format = static_cast<cIGZString *>(window->GetCaption())->ToChar();
    cRZString caption;
    caption.Sprintf(format.ToChar(), text.ToChar());
    SetWindowText(window, caption);
}

void cTSWinProcClothingPurchaseDialog::UpdateStock()
{
    if (mTarget == nullptr || !mMeter) return;
    if (mStockMax <= 0 || !mIsPlan) {
        mMeter->GetWindow()->Hide();
        return;
    }
    const int32_t left = mStockLeft - mCart->GetChangedCount();
    Window *count = FindChild(mWindow.Get(), kStockCountWindow);
    cRZString text;
    if (count != nullptr && FormatNumber(left, text)) SetWindowText(count, text); // no language: the caption stays
    mMeter->SetProgress(left, 1, 0);
    mMeter->GetWindow()->SetVisible(1);
}

// ---- Trying on ------------------------------------------------------------------------------------------------------

cTSWinProcClothingPurchaseDialog::KeyList &cTSWinProcClothingPurchaseDialog::SelectedOfPart(uint32_t part)
{
    switch (part) {
    case kPartBottom: return mSelectedBottoms;
    case kPartBody: return mSelectedBodies;
    default: return mSelectedTops;
    }
}

void cTSWinProcClothingPurchaseDialog::SelectionChanged(bool forgetOtherParts)
{
    if (forgetOtherParts) {
        mSelectedTops.clear();
        mSelectedBottoms.clear();
        mSelectedBodies.clear();
    }
    if (!mRack) return;
    KeyVector selected;
    mRack->GetSelected(&selected);
    SelectedOfPart(mPart).assign(selected.begin(), selected.end());
    Dress(mPart);
    UpdateControls();
}

Key cTSWinProcClothingPurchaseDialog::PickDefaultKey(uint32_t part)
{
    Key picked{};
    if (!mRack) return picked;
    KeyVector keys;
    mRack->GetKeys(&keys, part, mOutfit->GetAges(), mOutfit->GetGenders());
    if (keys.empty()) return picked;
    const auto isDefault = [](const Key &key) {
        SkinEntryRef skin;
        return FindSkin(key, skin) && (skin->GetSkinEntryBase()->GetFlags() & kDefaultClothesFlag) != 0;
    };
    const auto found = std::find_if(keys.begin(), keys.end(), isDefault);
    picked = found != keys.end() ? *found : keys.front();
    mOutfit->AddPartKey(part, kCategoryTryOn, picked);
    return picked;
}

// What is selected of a part, else the default for it, which `select` then selects on the rack.
void cTSWinProcClothingPurchaseDialog::TryOnPart(uint32_t part, bool select)
{
    const KeyList &selected = SelectedOfPart(part);
    for (const Key &key : selected) mOutfit->AddPartKey(part, kCategoryTryOn, key);
    if (!selected.empty() || !mRack) return;
    const KeyVector picked(1, PickDefaultKey(part));
    if (select) mRack->SelectKeys(&picked);
}

// The shopper's hair as it is for the age and gender shown.
void cTSWinProcClothingPurchaseDialog::TryOnHair()
{
    SkinEntryRef hair;
    if (!CASSystem()->LoadResource(AsSkinKey(&mHair), cITSSkinEntry::kInterfaceId, hair.AsPPVoid())) return;
    auto *fitting = static_cast<cITSSkinEntry *>(
        CASSystem()->FindSkinPart(kPartBody, hair.Get(), mOutfit->GetAges(), mOutfit->GetGenders(),
                                  AsSkinKey(mOutfit->GetSkinTone()), AsSkinKey(mOutfit->GetHairTone()), 0));
    if (fitting != nullptr) mOutfit->SetPartKey(kPartHair, kCategoryTryOn, fitting->GetSkinEntryBase()->GetKey());
}

void cTSWinProcClothingPurchaseDialog::Dress(uint32_t part)
{
    if (!mOutfit || !mSimView) return;
    mOutfit->SetSpecies(mSpecies);
    mOutfit->SetAges(mAges);
    mOutfit->SetGenders(mGenders);
    mOutfit->SetFitness(0);
    SetSkinTone(mOutfit.Get(), DefaultSkinTone());
    mOutfit->SetHairTone(*mSimOutfit->GetHairTone());
    mOutfit->SelectDefaultSkeleton();
    mOutfit->ClearAllPartKeys();
    mOutfit->SelectSkinToneParts();
    mOutfit->SetValidParts(0xffffffff);
    TryOnHair();

    if (part == kPartTop || part == kPartBottom) {
        TryOnPart(kPartTop, part == kPartTop);
        TryOnPart(kPartBottom, part == kPartBottom);
    } else if (part == kPartBody) {
        TryOnPart(kPartBody, true);
    }

    if (!mRebuildSim) {
        ShowTryOnParts(mSimView.Get(), mOutfit.Get(), part);
    } else {
        if (mOutfit->HasPartKeys(part, kCategoryTryOn, false)) {
            mSimView->SetOutfit(mOutfit.Get(), kCategoryTryOn, 0, true);
        } else {
            mSimView->AsShape()->SetShapeNodeSimple(nullptr, 0);
        }
        mRebuildSim = false;
    }
    TurnView(mSimView.Get(), mProperties);
}

bool cTSWinProcClothingPurchaseDialog::AgeOrGenderChanged()
{
    if (mOutfit) {
        mOutfit->SetSpecies(mSpecies);
        mOutfit->SetAges(mAges);
        mOutfit->SetGenders(mGenders);
    }
    mRebuildSim = true;
    if (mRack && mOutfit && (mPart == kPartTop || mPart == kPartBottom) && !RackHasKeys(mPart)) mPart = kPartBody;
    LayoutCurrentGrid();
    SelectionChanged(true);
    return true;
}

// ---- The cart -------------------------------------------------------------------------------------------------------

int32_t cTSWinProcClothingPurchaseDialog::GetTotal() { return mCart ? mCart->GetTotal() : 0; }

bool cTSWinProcClothingPurchaseDialog::AddToCart()
{
    if (!mRack || !mCartGrid) return true;
    KeyVector selected;
    mRack->GetSelected(&selected);
    for (const Key &key : selected) {
        if (mCart->Contains(&key) || mOwned.count(key) != 0) continue;
        if (mStockMax >= 1 && mCart->GetChangedCount() >= mStockLeft) continue;
        SkinEntryRef skin;
        if (!FindSkin(key, skin) || skin->GetSkinEntryBase()->GetParts() != mPart) continue;
        mCartGrid->AddKey(&key);
        mCart->AddKey(&key);
    }
    mRack->LayoutCells();
    UpdateStock();
    UpdateControls();
    return true;
}

bool cTSWinProcClothingPurchaseDialog::RemoveFromCart()
{
    if (!mCartGrid) return true;
    KeyVector selected;
    mCartGrid->GetSelected(&selected);
    for (const Key &key : selected) mCartGrid->RemoveKey(&key);
    mCart->Clear();
    KeyVector left;
    mCartGrid->GetKeys(&left, 0xffffffff, 0xffffffff, 0xffffffff);
    for (const Key &key : left) mCart->AddKey(&key);
    LayoutCurrentGrid();
    UpdateStock();
    UpdateControls();
    return true;
}

void cTSWinProcClothingPurchaseDialog::LoadPlan()
{
    if (!mIsPlan || !mCart) return;
    cRZAutoRefCount<cITSOCLShoppingCart> plan;
    if (!mCart->QueryInterface(cITSOCLShoppingCart::kIid, plan.AsPPVoid())) {
        mCart->Clear();
        return;
    }
    plan->LoadPlan();
    if (mCartGrid) {
        KeyVector keys;
        mCart->GetKeys(&keys);
        for (const Key &key : keys) mCartGrid->AddKey(&key);
    }
    UpdateStock();
}

void cTSWinProcClothingPurchaseDialog::StorePlan()
{
    if (mTarget == nullptr || !mIsPlan || !mCart) return;
    const int32_t added = mCart->GetChangedCount();
    mCart->CheckOut();
    mTarget->SetArgument(0, added);
}

// Whether the tops and bottoms in the cart make new outfits with what the family has, for each age and gender they are for.
bool cTSWinProcClothingPurchaseDialog::CompletesOutfits(cITSFamily *family)
{
    ServiceRefVector clothes{};
    family->CollectObjectsOfGroup1(&clothes);
    uint32_t agesOfGender[std::size(kGenders)] = {};
    KeyVector keys;
    mCart->GetKeys(&keys);
    for (const Key &key : keys) {
        cRZAutoRefCount<cIGZUnknown> resource;
        if (static_cast<uint8_t>(PersistSystem()->GetResource(&key.type, 1, resource.AsPPVoid(), 0, 0)) == 0) continue;
        SkinEntryRef skin;
        if (!resource->QueryInterface(cITSSkinEntry::kInterfaceId, skin.AsPPVoid())) continue;
        cITSSkinEntryBase *entry = skin->GetSkinEntryBase();
        if ((entry->GetParts() & kPartBody) != 0) continue;
        for (size_t i = 0; i < std::size(kGenders); ++i) {
            if ((entry->GetGender() & kGenders[i]) != 0) agesOfGender[i] |= entry->GetAge();
        }
        clothes.PushBack(resource.Get());
    }

    bool complete = true;
    for (uint32_t age = 1; complete && age <= kOldestAge; age *= 2) {
        for (size_t i = 0; i < std::size(kGenders); ++i) {
            if ((agesOfGender[i] & age) == 0) continue;
            const uint32_t before = family->CountOutfitCombinations(age, kGenders[i], GetCategory(), nullptr);
            const uint32_t after = family->CountOutfitCombinations(age, kGenders[i], GetCategory(), &clothes);
            complete = complete && static_cast<int32_t>(before) < static_cast<int32_t>(after);
        }
    }
    clothes.ReleaseAndFree();
    return complete;
}

void cTSWinProcClothingPurchaseDialog::Buy()
{
    cITSGlobals *globals = mWindow ? TSGlobals() : nullptr;
    if (globals == nullptr || globals->GetFamilyManager() == nullptr || globals->GetSimulator() == nullptr ||
        mTarget == nullptr) {
        return;
    }
    cRZAutoRefCount<cITSPerson> person;
    if (!mTarget->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) return;
    cITSFamily *family = FamilyOf(person.Get());
    if (family == nullptr) return;
    if (!CompletesOutfits(family)) {
        const cRZString title;
        const vacation_ui::TableText question(kIncompleteOutfitTable, kIncompleteOutfitText, kTextGroup);
        const cRZString body(question.ToChar());
        auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar->ShowDialog(&body, &title, kYesNoDialog, 0, nullptr) != cGZWinMsgBox::kButtonYes) return;
    }
    mCart->CheckOut();
}

bool cTSWinProcClothingPurchaseDialog::AcceptChanges()
{
    if (!mWindow) return false;
    if (mIsPlan) {
        StorePlan();
    } else {
        Buy();
    }
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcClothingPurchaseDialog::CancelChanges()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcClothingPurchaseDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcClothingPurchaseDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    const auto &operand = *static_cast<const DialogOperand *>(parameters);
    mState = kIdle;
    mIsPlan = operand.mDialog == kPlanDialog;
    GZCOM()->GetClassObject(mIsPlan ? cITSShoppingCart::kBusinessCartClassId : cITSShoppingCart::kSimCartClassId,
                            cITSShoppingCart::kIid, mCart.AsPPVoid());
    mCart->SetFlags(cITSShoppingCart::kFlagIgnoreFunds, true);
    cITSGlobals *globals = mTarget != nullptr && object != nullptr ? TSGlobals() : nullptr;
    if (globals == nullptr) return;

    if (ifaces::GscObjectTable *objects = globals->GetObjectTable()) {
        mBoundObject = static_cast<cIGZUnknown *>(objects->FindObject(static_cast<int16_t>(object->GetObjectId())));
    }
    Offer offer;
    if (mIsPlan) {
        offer = ReadPlanParameters(As<ifaces::cTSTreeStackElem>(object), operand.mFirstLocal);
        cRZAutoRefCount<cITSOCLShoppingCart> plan;
        if (mCart->QueryInterface(cITSOCLShoppingCart::kIid, plan.AsPPVoid())) {
            plan->SetSecondPrice(offer.mSecondPrice);
            plan->SetCapacity(mStockLeft);
        }
        mTarget->SetArgument(0, 0);
    } else {
        offer.mCategoryIndex = mTarget->GetArgument(0);
        offer.mPrice = mTarget->GetArgument(1);
        mStockLeft = 0;
        mStockMax = 0;
    }
    mCart->SetCategoryIndex(offer.mCategoryIndex);
    mCart->SetPrice(offer.mPrice);
    const int32_t index = offer.mCategoryIndex == kTryOnIndex ? 0 : offer.mCategoryIndex;
    mCategory = OutfitCategoryOfIndex(index);
    mCart->SetCategory(GetCategory());
    mHasSeparates = index == 0 || index == 9 || index == 10; // the everyday categories
    mPart = mHasSeparates ? kPartTop : kPartBody;

    CreateOutfit(mOutfit);
    mOutfit->SetPartValues(kPartFace, 0x80);
    cRZAutoRefCount<cITSPerson> person;
    if (globals->GetFamilyManager() != nullptr && mTarget->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) {
        BindShopper(person.Get());
    }
}

// The seven locals of a plan: the category, the low parts of the two prices, the room left and in all, the high parts.
cTSWinProcClothingPurchaseDialog::Offer
cTSWinProcClothingPurchaseDialog::ReadPlanParameters(ifaces::cTSTreeStackElem *frame, uint32_t firstLocal)
{
    const auto hasLocal = [frame, firstLocal](uint32_t i) { return firstLocal + i < frame->GetLocalCount(); };
    const auto local = [frame, firstLocal](uint32_t i) { return static_cast<int16_t>(frame->GetLocal(firstLocal + i)); };
    Offer offer;
    if (hasLocal(0)) offer.mCategoryIndex = local(0);
    if (hasLocal(1)) offer.mPrice = local(1) % kLocalPriceUnit;
    if (hasLocal(2)) offer.mSecondPrice = local(2) % kLocalPriceUnit;
    if (hasLocal(3)) mStockLeft = local(3);
    if (hasLocal(4)) mStockMax = local(4);
    if (hasLocal(5)) offer.mPrice += local(5) * kLocalPriceUnit;
    if (hasLocal(6)) offer.mSecondPrice += local(6) * kLocalPriceUnit;
    return offer;
}

void cTSWinProcClothingPurchaseDialog::BindShopper(cITSPerson *person)
{
    mCart->SetPerson(person);
    mSpecies = person->BodyKind();
    mAges = person->GetAgeFlag();
    mGenders = person->GetGenderFlag();
    cRZAutoRefCount<cIPersonModelView> model;
    person->GetSimObject()->QueryComponent(kPersonModelClass, kPersonModelIid, model.AsPPVoid());
    if (model) {
        CreateOutfit(mSimOutfit);
        mSimOutfit->CopyFrom(model->GetOutfit(), 0xffffffff);
        const KeyVector *hair = mSimOutfit->FindPartKeys(kPartHair, kCategorySwimwear);
        if (hair != nullptr && !hair->empty()) mHair = hair->back();
    }
    if (cITSFamily *family = FamilyOf(person)) {
        const KeyVector owned = OwnedClothes(family);
        mOwned.insert(owned.begin(), owned.end());
    }
}

bool cTSWinProcClothingPurchaseDialog::Show()
{
    LoadWindows();
    bool shown = false;
    auto *winMgr = mWindow && !mBusy ? static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr()) : nullptr;
    if (winMgr != nullptr) {
        mBusy = true;
        mState = kOpen;
        vacation_ui::CenterInMainWindow(winMgr, mWindow.Get());
        auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar != nullptr) toolbar->PushPause();
        cITSGlobals *globals = TSGlobals();
        auto *simulator = globals != nullptr ? static_cast<cITSSimulator *>(globals->GetSimulator()) : nullptr;
        mFunds = simulator != nullptr ? simulator->GetFamilyFunds() : 0;
        if (mIsPlan) LoadPlan();
        Dress(mPart);
        SelectionChanged(false);
        LayoutCurrentGrid();
        winMgr->DoModal(mWindow.Get());
        mWindow->Teardown();
        if (toolbar != nullptr) toolbar->PopPause();
        shown = true;
    }
    mBusy = false;
    return shown;
}

void cTSWinProcClothingPurchaseDialog::Accept()
{
    CancelChanges();
    mState = kClosed;
}

cRZString &cTSWinProcClothingPurchaseDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcClothingPurchaseDialogAdapters;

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
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadWindows(Self *self) { return self->Self::LoadWindows(); }
bool __fastcall Adapters::AcceptChanges(Self *self) { return self->Self::AcceptChanges(); }
bool __fastcall Adapters::CancelChanges(Self *self) { return self->Self::CancelChanges(); }
bool __fastcall Adapters::AddToCart(Self *self) { return self->Self::AddToCart(); }
bool __fastcall Adapters::RemoveFromCart(Self *self) { return self->Self::RemoveFromCart(); }
bool __fastcall Adapters::AgeOrGenderChanged(Self *self) { return self->Self::AgeOrGenderChanged(); }
bool __fastcall Adapters::ShowTab(Self *self, void *, uint32_t host) { return self->Self::ShowTab(host); }
Key *__fastcall Adapters::PickDefaultKey(Self *self, void *, Key *out, uint32_t part)
{
    *out = self->Self::PickDefaultKey(part);
    return out;
}
void __fastcall Adapters::Dress(Self *self, void *, uint32_t part) { self->Self::Dress(part); }
void __fastcall Adapters::UpdateControls(Self *self) { self->Self::UpdateControls(); }
void __fastcall Adapters::LayoutCurrentGrid(Self *self) { self->Self::LayoutCurrentGrid(); }
int32_t __fastcall Adapters::GetPrice(Face *face) { return static_cast<Self *>(face)->Self::GetPrice(); }
bool __fastcall Adapters::IsInCart(Face *face, void *, const Key *key)
{
    return static_cast<Self *>(face)->Self::IsInCart(key);
}
bool __fastcall Adapters::IsOwned(Face *face, void *, const Key *key)
{
    return static_cast<Self *>(face)->Self::IsOwned(key);
}
void __fastcall Adapters::SelectionChanged(Face *face, void *, bool forgetOtherParts)
{
    static_cast<Self *>(face)->Self::SelectionChanged(forgetOtherParts);
}
void __fastcall Adapters::SetTarget(ObjectFace *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(ObjectFace *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(ObjectFace *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(ObjectFace *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(ObjectFace *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(ObjectFace *face) { return &static_cast<Self *>(face)->Self::GetName(); }
int32_t __fastcall Adapters::GetTotal(Self *self) { return self->GetTotal(); }
void __fastcall Adapters::LoadPlan(Self *self) { self->LoadPlan(); }
void __fastcall Adapters::StorePlan(Self *self) { self->StorePlan(); }
void __fastcall Adapters::Buy(Self *self) { self->Buy(); }
void __fastcall Adapters::UpdateStock(Self *self) { self->UpdateStock(); }
