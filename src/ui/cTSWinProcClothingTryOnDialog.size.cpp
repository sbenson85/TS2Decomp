// cTSWinProcClothingTryOnDialog (src/ui/cTSWinProcClothingTryOnDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcClothingTryOnDialog.h"

#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZWin.h"           // SetChildFlagNotify
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/GZWinHelpers.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnDialog_vftable=??_7cTSWinProcClothingTryOnDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnDialog_face_vftable=??_7cTSWinProcClothingTryOnDialog@@6BcITSWinProcClothingTryOnDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnDialog_objectdialog_vftable=??_7cTSWinProcClothingTryOnDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingTryOnDialog_Constructor=??0cTSWinProcClothingTryOnDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingTryOnDialog_Destructor=??1cTSWinProcClothingTryOnDialog@@UAE@XZ")

using namespace clothing;
using namespace nTSCASCore;
using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kPropertiesWindow = 0xcc73d96;
constexpr uint32_t kPartButtonCount = 3;

// The skin flags QueryFragments lets through: any, or all but 1.
constexpr uint32_t kAnyFlags = 0xffffffff;
constexpr uint32_t kNoFlag1 = 0xfffffffe;

uint32_t ButtonOfPart(uint32_t part)
{
    switch (part) {
    case kPartBottom: return cTSWinProcClothingTryOnDialog::kButtonBottoms;
    case kPartBody: return cTSWinProcClothingTryOnDialog::kButtonBodies;
    default: return cTSWinProcClothingTryOnDialog::kButtonTops;
    }
}

} // namespace

cITSWinProcClothingTryOnDialog *__cdecl cTSWinProcClothingTryOnDialog::Create()
{
    return new cTSWinProcClothingTryOnDialog;
}

cTSWinProcClothingTryOnDialog::cTSWinProcClothingTryOnDialog() {}

cTSWinProcClothingTryOnDialog::~cTSWinProcClothingTryOnDialog() noexcept {}

bool cTSWinProcClothingTryOnDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcClothingTryOnDialog::kIid) {
        *ppv = static_cast<cITSWinProcClothingTryOnDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcClothingTryOnDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mProperties.LoadFromChild(reinterpret_cast<::cIGZWin *>(mWindow.Get()), kPropertiesWindow);
    for (const uint32_t id : {kButtonTops, kButtonBottoms, kButtonBodies}) {
        if (Window *button = FindChild(mWindow.Get(), id)) SetUserDataOfTree(button, mWindow.Get());
    }
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (mWindow->GetChildInterface(kGridWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) SetUpGrid(host.Get());
    return true;
}

void cTSWinProcClothingTryOnDialog::SetUpGrid(cIGZWinProcHost *host)
{
    mGrid = new cTSWinProcClothingTryOnGrid;
    mGrid->SetPart(mPart);
    mGrid->SetAllowDeselect(false);
    mGrid->SetShowAll(false);
    mGrid->SetMultiSelect(false);
    mGrid->SetSelectWorn(true);
    mGrid->SetOwner(this);

    const uint32_t allowedFlags = DebugTryOnClothing().value_or(false) ? kAnyFlags : kNoFlag1;
    CASItemVector items;
    CASSystem()->QueryFragments(nullptr, &items, 0xffffffff, -1, nullptr, nullptr, mOutfit->GetSpecies(), 0xffffffff,
                                mCategory, allowedFlags, 0);
    for (const CASItem &item : items) {
        auto *skin = static_cast<cITSSkinEntry *>(item.refs[CASItem::kRefBinSkin].Get());
        if (skin == nullptr) continue;
        const Key key = skin->GetSkinEntryBase()->GetKey();
        mGrid->AddKey(&key);
    }
    host->SetWinProc(mGrid->GetWinProc());
}

bool cTSWinProcClothingTryOnDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mOutfit = nullptr;
    mGrid = nullptr;
    mOwned.clear();
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcClothingTryOnDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcClothingTryOnDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kButtonAccept: return AcceptChanges();
    case kButtonCancel: return CancelChanges();
    case kButtonTops: mPart = kPartTop; break;
    case kButtonBottoms: mPart = kPartBottom; break;
    case kButtonBodies: mPart = kPartBody; break;
    default: return false;
    }
    UpdateControls();
    LayoutGrid();
    return true;
}

bool cTSWinProcClothingTryOnDialog::LoadWindows()
{
    return !mWindow && LoadDialogWindow(kScriptInstance, static_cast<cRZWinProc4 *>(this));
}

void cTSWinProcClothingTryOnDialog::LayoutGrid()
{
    if (!mGrid) return;
    const auto layOut = [this](const char *thumbnail, const char *rows, const char *columns) {
        mGrid->SetThumbnailScript(mProperties.GetNumber(thumbnail, true));
        mGrid->SetLayout(mProperties.GetNumber(rows, false), mProperties.GetNumber(columns, false));
    };
    if (mPart == kPartTop) {
        layOut("kClothingBinTopsThumbnail", "kClothingBinNumTopRows", "kClothingBinNumTopColumns");
    } else if (mPart == kPartBody) {
        layOut("kClothingBinBodyThumbnail", "kClothingBinNumBodyRows", "kClothingBinNumBodyColumns");
    } else if (mPart == kPartBottom) {
        layOut("kClothingBinBottomsThumbnail", "kClothingBinNumBottomRows", "kClothingBinNumBottomColumns");
    }
    mGrid->SetPart(mPart);
    mGrid->Refresh();
}

// ---- The controls ---------------------------------------------------------------------------------------------------

// Whether the grid has anything for the part that the sim can wear.
bool cTSWinProcClothingTryOnDialog::GridHasKeys(uint32_t part)
{
    KeyVector keys;
    mGrid->GetKeys(&keys, part, mOutfit->GetAges(), mOutfit->GetGenders());
    return !keys.empty();
}

void cTSWinProcClothingTryOnDialog::EnableAccept(bool enabled)
{
    if (mWindow) SetWindowEnabled(mWindow.Get(), kButtonAccept, enabled);
}

void cTSWinProcClothingTryOnDialog::UpdateControls()
{
    if (!mWindow) return;
    const bool isStocked = mGrid && mOutfit;
    const bool hasTops = !isStocked || GridHasKeys(kPartTop);
    const bool hasBottoms = !isStocked || GridHasKeys(kPartBottom);
    const bool hasBodies = !isStocked || GridHasKeys(kPartBody);
    if ((mPart == kPartTop && !hasTops) || (mPart == kPartBottom && !hasBottoms)) mPart = kPartBody;

    SetWindowEnabled(mWindow.Get(), kButtonTops, hasTops);
    SetWindowEnabled(mWindow.Get(), kButtonBottoms, hasBottoms);
    SetWindowEnabled(mWindow.Get(), kButtonBodies, hasBodies);
    GZWinEnableOnlyInRange(mWindow.Get(), kButtonTops, kPartButtonCount, ButtonOfPart(mPart));
    const bool showButtons = mHasSeparates && hasTops && hasBottoms; // else there is nothing to choose between
    for (const uint32_t button : {kButtonTops, kButtonBottoms, kButtonBodies}) {
        SetChildFlagNotify(mWindow.Get(), button, showButtons, 1);
    }
    EnableAccept(mOutfit->HasPartKeys(mPart, kCategoryTryOn, false));
}

// ---- Trying on ------------------------------------------------------------------------------------------------------

cTSWinProcClothingTryOnDialog::KeyList &cTSWinProcClothingTryOnDialog::SelectedOfPart(uint32_t part)
{
    switch (part) {
    case kPartBottom: return mSelectedBottoms;
    case kPartBody: return mSelectedBodies;
    default: return mSelectedTops;
    }
}

void cTSWinProcClothingTryOnDialog::SelectionChanged(bool forgetOtherParts)
{
    if (forgetOtherParts) {
        mSelectedTops.clear();
        mSelectedBottoms.clear();
        mSelectedBodies.clear();
    }
    if (!mGrid) return;
    KeyVector selected;
    mGrid->GetSelected(&selected);
    SelectedOfPart(mPart).assign(selected.begin(), selected.end());

    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) mOutfit->ClearPartKeys(part, kCategoryTryOn);
    if (mPart == kPartBody) {
        TryOnPart(kPartBody);
    } else {
        TryOnPart(kPartTop);
        TryOnPart(kPartBottom);
    }
    UpdateControls();
}

// What is selected of a part, else the grid's first, which becomes the selection when the grid shows that part.
void cTSWinProcClothingTryOnDialog::TryOnPart(uint32_t part)
{
    const KeyList &selected = SelectedOfPart(part);
    for (const Key &key : selected) mOutfit->AddPartKey(part, kCategoryTryOn, key);
    if (!selected.empty()) return;

    KeyVector keys;
    mGrid->GetKeys(&keys, part, mOutfit->GetAges(), mOutfit->GetGenders());
    Key first{};
    if (!keys.empty()) {
        first = keys.front();
        // ORIGINAL-BUG: 0x6d4819 puts the first whole-body outfit on as a top, so that until the player picks one the sim
        // has no whole-body outfit on and the dialog cannot be accepted.
        mOutfit->AddPartKey(part == kPartBody ? kPartTop : part, kCategoryTryOn, first);
    }
    if (part != mPart) return;
    const KeyVector picked(1, first);
    mGrid->SelectKeys(&picked);
}

// ---- The choice -----------------------------------------------------------------------------------------------------

bool cTSWinProcClothingTryOnDialog::AcceptChanges()
{
    if (!mWindow) return false;
    if (mOutfit) PersistSystem()->SaveResource(mOutfit.Get(), nullptr);
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcClothingTryOnDialog::CancelChanges()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcClothingTryOnDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcClothingTryOnDialog::Bind(cITSObjectHandle *object, const void *)
{
    mState = kIdle;
    cITSGlobals *globals = mTarget != nullptr && object != nullptr ? TSGlobals() : nullptr;
    if (globals == nullptr) return;

    if (ifaces::GscObjectTable *objects = globals->GetObjectTable()) {
        mBoundObject = static_cast<cIGZUnknown *>(objects->FindObject(static_cast<int16_t>(object->GetObjectId())));
    }
    // The category's index. Everyday clothes, and those of the indices 9 and 10, come as separates too.
    const uint32_t index = static_cast<uint32_t>(static_cast<int32_t>(mTarget->GetArgument(0)));
    mCategory = OutfitCategoryOfIndex(index == 6 ? 0 : index);
    mHasSeparates = index == 0 || index == 9 || index == 10;
    mPart = mHasSeparates ? kPartTop : kPartBody;

    cRZAutoRefCount<cITSPerson> person;
    if (globals->GetFamilyManager() != nullptr && mTarget->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) {
        BindSim(person.Get());
    }
}

void cTSWinProcClothingTryOnDialog::BindSim(cITSPerson *person)
{
    const Key outfitKey{kOutfitTypeId, person->GetSimObject()->GetObjectInfo()->GetSourceFileRef()->GetGroup(), 1, 0};
    const bool hasOutfit = static_cast<uint8_t>(PersistSystem()->GetResource(&outfitKey.type, kOutfitIid,
                                                                             mOutfit.AsPPVoid(), 0, 0)) != 0;
    if (hasOutfit) {
        for (const uint32_t part : kOutfitParts) {
            mOutfit->ClearPartKeys(part, kCategoryTryOn);
            if (const KeyVector *worn = mOutfit->FindPartKeys(part, mCategory)) {
                AddPartKeys(mOutfit.Get(), part, kCategoryTryOn, *worn);
            }
        }
    }
    if (cITSFamily *family = FamilyOf(person)) {
        const KeyVector clothes = OwnedClothes(family);
        mOwned.insert(clothes.begin(), clothes.end());
    }
}

bool cTSWinProcClothingTryOnDialog::Show()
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
        SelectionChanged(false);
        LayoutGrid();
        winMgr->DoModal(mWindow.Get());
        mWindow->Teardown();
        if (toolbar != nullptr) toolbar->PopPause();
        shown = true;
    }
    mBusy = false;
    return shown;
}

void cTSWinProcClothingTryOnDialog::Accept()
{
    CancelChanges();
    mState = kClosed;
}

cRZString &cTSWinProcClothingTryOnDialog::GetName()
{
    static cRZString sName;
    return sName;
}
