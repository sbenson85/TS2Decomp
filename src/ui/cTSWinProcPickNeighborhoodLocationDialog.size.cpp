// cTSWinProcPickNeighborhoodLocationDialog (src/ui/cTSWinProcPickNeighborhoodLocationDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcPickNeighborhoodLocationDialog.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersA.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/PersonOnLot.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ElideText.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPickNeighborhoodLocationDialog_vftable=??_7cTSWinProcPickNeighborhoodLocationDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPickNeighborhoodLocationDialog_face_vftable=??_7cTSWinProcPickNeighborhoodLocationDialog@@6BcITSWinProcPickNeighborhoodLocationDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPickNeighborhoodLocationDialog_object_vftable=??_7cTSWinProcPickNeighborhoodLocationDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcPickNeighborhoodLocationDialog_Constructor=??0cTSWinProcPickNeighborhoodLocationDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPickNeighborhoodLocationDialog_Destructor=??1cTSWinProcPickNeighborhoodLocationDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;
using vacation_ui::TableText;

namespace {

// Windows of the two scripts.
constexpr uint32_t kPictureWindow = 0x5000;
constexpr uint32_t kNoPictureWindow = 0x500a; // stands in for a missing picture
constexpr uint32_t kDescriptionText = 0x6000;
constexpr uint32_t kGoPart = 0x7000;
constexpr uint32_t kOwnLotPart = 0x7001;
constexpr uint32_t kOwnLot2Part = 0x7002;
constexpr uint32_t kBuyPart = 0x7003;
constexpr uint32_t kMoveGravePart = 0x8000;
constexpr uint32_t kTitleWindow = 0x9000;
constexpr uint32_t kNameText = 0xa000;
constexpr uint32_t kNoLotsWindow = 0xb000;
constexpr uint32_t kPromptWindow = 0xc000;
constexpr uint32_t kPriceWindow = 0xc001;
constexpr uint32_t kPropertyHost = 0xcccc;
constexpr uint32_t kLotSizeWindow = 0xd000;
constexpr uint32_t kWinFlagVisible = 1;

constexpr uint32_t kOwnVacationLotImage = 0xacdc0024;
constexpr uint32_t kOccupiedLotImage = 0xacdc0026;
constexpr uint32_t kSecretLotImage = 0xacdc0028; // of the hobby lots as well
constexpr uint32_t kIconStates = 4;              // side by side in an icon's image
constexpr uint32_t kAlignCentered = 2;

constexpr uint32_t kTextGroup = 0x7f3a262a;
constexpr uint16_t kLotSizeTable = 0x81;
constexpr uint16_t kLotSizeText = 0x18;
constexpr uint16_t kNeighborhoodNames = 0xdf;
constexpr uint16_t kWitchNeighborhoodName = 0xe;
constexpr uint16_t kUnlistedName = 0xf; // a neighbourhood of this name has no row
constexpr uint32_t kVacationTextGroup = 0x7fa7dc7c;
constexpr uint16_t kVacationTexts = 600;
constexpr uint16_t kStayInVacationPlaceText = 0x13;
constexpr uint16_t kLeaveForVacationText = 0xf;
constexpr uint16_t kDialogTextTable = 0x12d; // the dialog primitive's private strings

constexpr uint32_t kUniversity = 2; // a neighbourhood's kind
constexpr int32_t kTemplateCategory = 6;
constexpr uint32_t kNeighborhoodSecret = 4; // flags of a neighbourhood
constexpr uint32_t kNeighborhoodHidden = 8;

constexpr uint32_t kResidentialLot = 0;
constexpr uint32_t kCommunityLot = 1;
constexpr uint32_t kHotelLot = 5;
constexpr uint32_t kSecretVacationLot = 6;
constexpr uint32_t kHobbyLot = 7;
constexpr uint32_t kWitchLot = 10;
constexpr uint32_t kApartmentFlag = 0x40; // of a base lot that is one apartment of a building

constexpr uint32_t kOptionUniversities = 2; // of the command line (HasOptionBits)
constexpr uint32_t kOptionHobbyLots = 0x2000;

constexpr uint32_t kHobbyMembershipToken = 0x53f9df4e;
constexpr uint16_t kFirstHobby = 0xcc; // as the membership's properties number them
constexpr uint16_t kLastHobby = 0xd5;

constexpr int32_t kCurrentLotGlobal = 10; // of the simulator
constexpr uint32_t kPersonIid = 0x5a69d3d5;

// The parameters of the dialog primitive (SimAntics opcode 0x24), as far as Bind reads them.
#pragma pack(push, 1)
struct DialogParameters {
    static constexpr uint8_t kTextsFromObjectFile = 0x01;
    static constexpr uint8_t kTextsFromGlobals = 0x40;

    uint8_t mNotRead0[7];
    uint8_t mThirdText;   // +0x07
    uint8_t mFourthText;  // +0x08
    uint8_t mPurpose;     // +0x09
    uint8_t mFirstText;   // +0x0a
    uint8_t mNotReadB;
    uint8_t mFlags;       // +0x0c
    uint8_t mNotReadD[4];
    uint16_t mSecondText; // +0x11
};
#pragma pack(pop)
static_assert(sizeof(DialogParameters) == 0x13);

Window *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<Window *>(bitmap->GetWindow()); }
Window *WindowOf(cIGZWinText *text) { return As<Window>(text->GetWindow()); }
cITSBaseLotInfo *BaseOf(cITSLotInfo &lot) { return static_cast<cITSBaseLotInfo *>(lot.GetBaseLotInfo()); }
const cIGZString *NameOf(cITSLotInfo &lot) { return static_cast<const cIGZString *>(lot.GetBaseName()); }
int32_t OwnerOf(cITSLotInfo &lot) { return lot.GetUnidentified4C(); } // a neighbour id, 0 for none

cITSGameStateController *Controller() { return static_cast<cITSGameStateController *>(GetGameStateController()); }
cITSFamily *ActiveFamily() { return As<cITSFamily>(Controller()->GetActiveFamily()); }
cITSFamilyManager *FamilyManager() { return As<cITSFamilyManager>(TSGlobals()->GetFamilyManager()); }
bool HasOption(uint32_t option) { return static_cast<uint8_t>(appinit::HasOptionBits(option)) != 0; }
cITSNeighborhoodGroupData *GroupData() { return static_cast<cITSNeighborhoodGroupData *>(TSGlobals()->GetUnidentified34()); }

cITSUIThumbnailService *ThumbnailsOf(const nhood_ui::UIServicesRef &services)
{
    return static_cast<cITSUIThumbnailService *>(services.Get()->GetService3());
}

// The first cell of a row has the interface pointer of what the row shows for its data.
template <class T> uint32_t CellData(T *shown) { return reinterpret_cast<uint32_t>(shown); }
template <class T> bool GetCellObject(cITSWinListBox &list, int32_t row, T *&object)
{
    uint32_t data = 0;
    if (!list.GetCellData(static_cast<uint32_t>(row), 0, &data)) return false;
    object = reinterpret_cast<T *>(data);
    return true;
}
uint32_t LastRowOf(cITSWinListBox &list) { return list.GetRowCount() - 1; }

// Loads an icon and widens `width` to one of its states.
void LoadIcon(uint32_t imageId, cRZAutoRefCount<cIGZBuffer> &icon, uint32_t &width)
{
    if (!ui_image::LoadUIImageResource(imageId, cIGZBuffer::kIid, icon.AsPPVoid(), cTSUIWinListBox::kImageGroupId)) return;
    width = std::max(width, static_cast<uint32_t>(icon->GetWidth()) / kIconStates);
}

} // namespace

// Both are what the members do by themselves.
// DEVIATION(init): 0x6e2e52 leaves mRowHeight and mNeighborId as the block had them. The row height is written before it is
// read; the neighbour is read without having been written for the purposes that Bind does not ask one for.
cTSWinProcPickNeighborhoodLocationDialog::cTSWinProcPickNeighborhoodLocationDialog() {}

cTSWinProcPickNeighborhoodLocationDialog::~cTSWinProcPickNeighborhoodLocationDialog() noexcept {}

cITSWinProcPickNeighborhoodLocationDialog *__cdecl cTSWinProcPickNeighborhoodLocationDialog::Create()
{
    return new cTSWinProcPickNeighborhoodLocationDialog;
}

bool cTSWinProcPickNeighborhoodLocationDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcPickNeighborhoodLocationDialog::kIid) {
        *ppv = static_cast<cITSWinProcPickNeighborhoodLocationDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

bool cTSWinProcPickNeighborhoodLocationDialog::IsAbout(std::initializer_list<Purpose> purposes) const
{
    return std::any_of(purposes.begin(), purposes.end(), [this](Purpose purpose) { return mPurpose == purpose; });
}

bool cTSWinProcPickNeighborhoodLocationDialog::ShowsPrices() const
{
    return IsAbout({kBuyBusiness, kTransferOwnLot, kPickOwnLot, kBuyVacationHome, kGoOnVacationTo});
}

bool cTSWinProcPickNeighborhoodLocationDialog::ListsLotIcons() const
{
    return IsAbout({kMoveGraveTo, kGoToLot, kPickAnyLot, kGoOnVacationTo});
}

Window *cTSWinProcPickNeighborhoodLocationDialog::FindChild(uint32_t id) const
{
    return static_cast<Window *>(mWindow->GetChildWindowFromIDRecursive(id));
}

// ---- Filling the window ---------------------------------------------------------------------------------------------

bool cTSWinProcPickNeighborhoodLocationDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    ShowPurposeParts();
    Window *const prompt = FindChild(kPromptWindow);
    if (prompt != nullptr && !mTexts[1].IsEmpty()) {
        prompt->SetVisible(1);
        prompt->SetCaption(&mTexts[1]);
    }
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (mWindow->GetChildInterfaceRecursive(kPictureWindow, cIGZWinBitmap::kIID, picture.AsPPVoid()))
        picture->GetImage(cIGZBuffer::kIid, mPictureMask.AsPPVoid());

    cTSUIPropertyTable properties;
    uint32_t iconWidth = 0;
    if (properties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), kPropertyHost)) iconWidth = LoadLook(properties);

    if (mWindow->GetChildInterfaceRecursive(kTitleWindow, ::cIGZWin::kIid, mTitle.AsPPVoid()))
        mTitleFormat.Copy(*static_cast<const cIGZString *>(mTitle->GetCaption()));
    if (mWindow->GetChildInterfaceRecursive(kPriceWindow, ::cIGZWin::kIid, mPrice.AsPPVoid()))
        mPriceFormat.Copy(*static_cast<const cIGZString *>(mPrice->GetCaption()));
    SetUpListBox(kLotListBox, cITSWinListBox::kIid, mLotList.AsPPVoid());
    SetUpListBox(kNeighborhoodListBox, cITSWinListBox::kIid, mNeighborhoodList.AsPPVoid());
    if (mLotList) SetUpLotColumns(iconWidth);

    FillNeighborhoods();
    ShowNeighborhood(mNeighborhood.Get());
    FillLots();
    return true;
}

// Each purpose has a part of the window of its own.
void cTSWinProcPickNeighborhoodLocationDialog::ShowPurposeParts()
{
    SetChildFlagNotify(mWindow.Get(), kGoPart, IsAbout({kGoToLot, kPickAnyLot}), 0);
    SetChildFlagNotify(mWindow.Get(), kBuyPart, IsAbout({kBuyBusiness, kBuyVacationHome}), 0);
    SetChildFlagNotify(mWindow.Get(), kOwnLotPart, IsAbout({kTransferOwnLot}), 0);
    SetChildFlagNotify(mWindow.Get(), kOwnLot2Part, IsAbout({kPickOwnLot, kGoOnVacationTo}), 0);
    SetChildFlagNotify(mWindow.Get(), kMoveGravePart, IsAbout({kMoveGraveTo}), 0);
}

// What the script says of the lists' look, and the icons of the lots. Returns the width the icons need.
uint32_t cTSWinProcPickNeighborhoodLocationDialog::LoadLook(cTSUIPropertyTable &properties)
{
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarThumb", mScrollbarThumb);
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarArrows", mScrollbarArrows);
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarContainer", mScrollbarContainer);
    mColors.Load(properties);
    cTSUIWinListBoxAdapters::ParseColorProperty(&properties, nullptr, "kListBoxDisabledRowColor", &mDisabledRowColor);
    vacation_ui::LoadListFont(properties, mFont);
    mRowHeight = properties.GetNumber("kListBoxRowHeight", false);

    uint32_t iconWidth = 0;
    if (const uint32_t ownLotImage = properties.GetNumber("kListBoxIconOCL", true); ownLotImage != 0)
        LoadIcon(ownLotImage, mOwnLotIcon, iconWidth);
    LoadIcon(kOwnVacationLotImage, mOwnVacationLotIcon, iconWidth);
    LoadIcon(kOccupiedLotImage, mOccupiedLotIcon, iconWidth);
    LoadIcon(kSecretLotImage, mSecretLotIcon, iconWidth);
    LoadIcon(kSecretLotImage, mHobbyLotIcon, iconWidth);
    return iconWidth;
}

bool cTSWinProcPickNeighborhoodLocationDialog::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    if (!mWindow) return false;
    cRZAutoRefCount<cITSWinListBox> list;
    if (!mWindow->GetChildInterfaceRecursive(id, cITSWinListBox::kIid, list.AsPPVoid())) return false;
    list->SetMaxSelections(1);
    list->SetFont(As<cIGZFont>(mFont.Get()));
    list->SetRowHeight(mRowHeight);
    list->SetVisibleRowCount(static_cast<uint32_t>(list->AsIGZWin()->GetHeight()) / list->GetRowHeight());
    list->SetTransparentBackground(true);
    list->SetScrollbar(true, false, mScrollbarArrows.Get(), mScrollbarContainer.Get(), mScrollbarThumb.Get(), 3);
    list->SetSelectedBgColor(mColors.mSelectedRow, true);
    list->SetDisabledBgColor(mDisabledRowColor, true);
    list->AddColumn(static_cast<uint32_t>(list->AsIGZWin()->GetWidth()));
    return list->QueryInterface(iid, out);
}

// The lots' names, by which they are sorted, are the only column or come after the icons.
void cTSWinProcPickNeighborhoodLocationDialog::SetUpLotColumns(uint32_t iconWidth)
{
    uint32_t nameColumn = 0;
    if (ListsLotIcons()) {
        mLotList->ClearColumns();
        mLotList->AddColumn(iconWidth);
        mLotList->SetColumnAlignment(0, kAlignCentered);
        mLotList->AddColumn(static_cast<uint32_t>(mLotList->AsIGZWin()->GetWidth()) - iconWidth);
        nameColumn = 1;
    }
    mLotList->AddSortCriterion(nameColumn, true, &CompareRows);
}

int8_t __cdecl cTSWinProcPickNeighborhoodLocationDialog::CompareRows(uint32_t cellA, uint32_t cellB, uint32_t, uint32_t, bool)
{
    auto *const a = reinterpret_cast<cITSLotInfo *>(cellA);
    auto *const b = reinterpret_cast<cITSLotInfo *>(cellB);
    if (a == nullptr || b == nullptr) return 0;
    return static_cast<int8_t>(NameOf(*a)->CompareTo(*NameOf(*b), false));
}

bool cTSWinProcPickNeighborhoodLocationDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mTitle = nullptr;
    mLotList = nullptr;
    mNeighborhoodList = nullptr;
    mWindow = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    mPictureMask = nullptr;
    mOwnLotIcon = nullptr;
    mOwnVacationLotIcon = nullptr;
    mOccupiedLotIcon = nullptr;
    mSecretLotIcon = nullptr;
    mHobbyLotIcon = nullptr;
    return true;
}

// ---- The player's choices -------------------------------------------------------------------------------------------

bool cTSWinProcPickNeighborhoodLocationDialog::OnCommand(Window *window, WindowMessage *message)
{
    const auto row = static_cast<int32_t>(message->param3);
    switch (message->param1) {
    case kCommandButtonClick:
        return OnButtonClick(window, message);
    case cTSWinListBox::kNotifySelectionChanged:
        if (mLotList && message->param2 == kLotListBox && row != -1) OnLotSelected(row);
        return true;
    case cTSWinListBox::kNotifyLeftClick:
        if (mNeighborhoodList && message->param2 == kNeighborhoodListBox) OnNeighborhoodClicked(row);
        return true;
    default:
        return cRZWinProc4::OnCommand(window, message);
    }
}

bool cTSWinProcPickNeighborhoodLocationDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    if (message->param2 == kButtonAccept) return AcceptLocation();
    if (message->param2 == kButtonCancel) return CancelChoice();
    return false;
}

void cTSWinProcPickNeighborhoodLocationDialog::EnableAccept(bool enabled)
{
    SetWindowEnabled(mWindow.Get(), kButtonAccept, enabled);
}

bool cTSWinProcPickNeighborhoodLocationDialog::NeedsLot() const
{
    return mNeighborhood->IsCategory13WithFlag4() || mNeighborhood->IsCategory16WithFlag4();
}

// The first row of the lot list may stand for no lot in particular.
void cTSWinProcPickNeighborhoodLocationDialog::OnLotSelected(int32_t row)
{
    cITSLotInfo *lot = nullptr;
    if (!GetCellObject(*mLotList.Get(), row, lot)) return;
    mLot = lot;
    if (lot != nullptr) {
        ShowLot(lot);
    } else {
        ShowNeighborhood(mNeighborhood.Get());
    }
    if (NeedsLot()) EnableAccept(lot != nullptr);
}

// A click on the chosen neighbourhood lets go of the lot; one below the rows is taken for the topmost row.
void cTSWinProcPickNeighborhoodLocationDialog::OnNeighborhoodClicked(int32_t row)
{
    if (row == -1) {
        row = static_cast<int32_t>(mNeighborhoodList->GetTopRow());
        mNeighborhoodList->SelectRow(row, true, false, false);
    }
    uint32_t number = 0;
    mNeighborhoodList->GetRowKey(static_cast<uint32_t>(row), &number);
    if (mNeighborhood && static_cast<uint32_t>(mNeighborhood->GetNumber()) == number) {
        if (!mLotList) return;
        mLot = nullptr;
        mLotList->ClearSelection();
        ShowNeighborhood(mNeighborhood.Get());
        if (NeedsLot()) EnableAccept(false);
        return;
    }
    cITSNeighborhoodInfo *info = nullptr;
    if (!GetCellObject(*mNeighborhoodList.Get(), row, info)) return;
    mNeighborhood = info;
    FillLots();
    ShowNeighborhood(mNeighborhood.Get());
    EnableAccept(!NeedsLot());
}

bool cTSWinProcPickNeighborhoodLocationDialog::AcceptLocation()
{
    if (!mWindow || mTarget == nullptr) return false;
    if (Refusal refusal{}; FindRefusal(refusal)) {
        auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        const TableText text(refusal.table, refusal.entry, kTextGroup);
        toolbar->ShowDialog(text.AsInterface(), toolbar->GetGameTitle(), 0, 0, nullptr);
        return true;
    }
    if (mNeighborhood) {
        mTarget->SetArgument(0, static_cast<uint32_t>(mNeighborhood->GetNumber()));
        mTarget->SetArgument(1, mLot ? static_cast<uint32_t>(mLot->GetLotNumber()) : 0);
    }
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

// Whether the choice will not do, and the text that says why.
bool cTSWinProcPickNeighborhoodLocationDialog::FindRefusal(Refusal &refusal)
{
    if (IsAbout({kGoToLot, kGoOnVacationTo})) {
        if (!mLot) {
            if (!mNeighborhood || !mLotList || !ListsOnlyApartments()) return false;
            refusal = mNeighborhood->IsKind567() ? Refusal{0xdd, 0x1f} : Refusal{0xce, 10};
            return true;
        }
        refusal = {0xd2, 0x15};
        return BaseOf(*mLot.Get())->HasFlags(kApartmentFlag) &&
               FamilyManager()->FindFamilyByBusinessLot(mLot->GetLotNumber()) != ActiveFamily();
    }
    if (!mLot) {
        refusal = {0xce, 7};
        return true;
    }
    refusal = {0xd2, 0x16};
    return IsAbout({kBuyBusiness, kBuyVacationHome}) && OwnerOf(*mLot.Get()) != 0;
}

// True for a list without rows as well; a row without a lot does not count.
bool cTSWinProcPickNeighborhoodLocationDialog::ListsOnlyApartments()
{
    const auto rows = static_cast<int32_t>(mLotList->GetRowCount());
    for (int32_t row = 0; row < rows; ++row) {
        cITSLotInfo *lot = nullptr;
        if (GetCellObject(*mLotList.Get(), row, lot) && lot != nullptr && !BaseOf(*lot)->HasFlags(kApartmentFlag)) return false;
    }
    return true;
}

bool cTSWinProcPickNeighborhoodLocationDialog::CancelChoice()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- What is chosen -------------------------------------------------------------------------------------------------

void cTSWinProcPickNeighborhoodLocationDialog::ShowPicture(cIGZBuffer *image, const cIGZString &name,
                                                           const cIGZString &description)
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    cRZAutoRefCount<cIGZWinBitmap> noPicture;
    if (mWindow->GetChildInterfaceRecursive(kPictureWindow, cIGZWinBitmap::kIID, picture.AsPPVoid()) &&
        mWindow->GetChildInterfaceRecursive(kNoPictureWindow, cIGZWinBitmap::kIID, noPicture.AsPPVoid())) {
        Window *const frame = WindowOf(picture.Get());
        if (mPictureMask && image != nullptr) {
            cRZAutoRefCount<cIGZBuffer> fitted;
            ui_image::FitBuffer(image, mPictureMask->GetWidth(), mPictureMask->GetHeight(), cIGZBuffer::kIid,
                                fitted.AsPPVoid());
            ui_image::ApplyAlphaMask(mPictureMask.Get(), fitted.Get());
            picture->SetImage(As<cIGZLegacyImage>(fitted.Get()));
            frame->SetVisible(1);
            frame->Invalidate();
        } else {
            frame->Hide();
        }
        WindowOf(noPicture.Get())->SetFlag(kWinFlagVisible, !frame->IsVisible());
    }

    cRZAutoRefCount<cIGZWinTextEdit> text;
    if (mWindow->GetChildInterfaceRecursive(kDescriptionText, cIGZWinTextEdit::kIID, text.AsPPVoid())) {
        text->SetText(&description, false);
        text->ScrollToTop();
    }
    cRZAutoRefCount<cIGZWinText> label;
    if (mWindow->GetChildInterfaceRecursive(kNameText, cIGZWinText::kIID, label.AsPPVoid())) {
        uint32_t font = 0;
        label->GetFontID(&font);
        Window *const labelWindow = WindowOf(label.Get());
        cRZString caption(name);
        ui_text::ElideText(&caption, font, labelWindow->GetWidth(), labelWindow->GetHeight(), true);
        labelWindow->SetCaption(&caption);
    }
}

void cTSWinProcPickNeighborhoodLocationDialog::ShowLot(cITSLotInfo *lot)
{
    cITSBaseLotInfo *const base = BaseOf(*lot);
    cRZAutoRefCount<cIGZBuffer> image;
    const nhood_ui::UIServicesRef services;
    auto *const persist = CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    const uint32_t group = persist->GetGroupIdForPathChars(lot->GetName()->ToChar());
    ThumbnailsOf(services)->GetLotThumbnail(group, base, cIGZBuffer::kIid, image.AsPPVoid());
    if (ShowsPrices()) ShowLotFacts(*lot);
    ShowPicture(image.Get(), *NameOf(*lot), *base->GetDescription());
}

// The lot's size and, unless it is only gone to, its price.
void cTSWinProcPickNeighborhoodLocationDialog::ShowLotFacts(cITSLotInfo &lot)
{
    if (Window *const size = FindChild(kLotSizeWindow)) {
        int32_t width = 0;
        int32_t depth = 0;
        BaseOf(lot)->GetInnerSize(&width, &depth);
        cRZString caption;
        caption.Sprintf(TableText(kLotSizeTable, kLotSizeText, kTextGroup).ToChar(), width, depth);
        size->SetCaption(&caption);
    }
    Window *const priceWindow = mPrice ? FindChild(kPriceWindow) : nullptr;
    if (priceWindow == nullptr) return;
    priceWindow->SetFlag(kWinFlagVisible, mPurpose != kGoOnVacationTo);
    if (mPurpose == kGoOnVacationTo) return;
    cRZString caption;
    caption.Sprintf(mPriceFormat.ToChar(), UIMakeMoneyString(GetLotPrice(lot.GetLotNumber()))->ToChar());
    mPrice->SetCaption(&caption);
}

// The running lot is worth what the simulator says, any other what its neighbourhood has on record.
int32_t cTSWinProcPickNeighborhoodLocationDialog::GetLotPrice(int32_t lotNumber)
{
    auto *const simulator = static_cast<ifaces::cTSSimulator *>(TSGlobals()->GetSimulator());
    if (simulator->GetGlobal(kCurrentLotGlobal) == lotNumber) return simulator->GetLotValue(true);
    int32_t value = 0;
    uint8_t flags[2] = {};
    auto *const neighborhood = static_cast<cITSNeighborhood *>(GroupData()->GetByKey(lotNumber));
    neighborhood->GetLotValue(lotNumber, &value, &flags[0], &flags[1], 1);
    return value;
}

void cTSWinProcPickNeighborhoodLocationDialog::ShowNeighborhood(cITSNeighborhoodInfo *info)
{
    if (info != nullptr) {
        cRZAutoRefCount<cIGZBuffer> image;
        const nhood_ui::UIServicesRef services;
        ThumbnailsOf(services)->GetNeighborhoodThumbnail(info, cIGZBuffer::kIid, image.AsPPVoid());
        ShowPicture(image.Get(), *info->GetName(), *info->GetDescription());
    } else {
        ShowPicture(nullptr, cRZString(), cRZString());
    }

    if (mTitle) {
        cRZString caption;
        caption.Sprintf(mTitleFormat.ToChar(), info != nullptr ? info->GetName()->ToChar() : "");
        cRZAutoRefCount<cIGZWinText> text;
        if (mTitle->QueryInterface(cIGZWinText::kIID, text.AsPPVoid())) {
            uint32_t font = 0;
            text->GetFontID(&font);
            ui_text::ElideText(&caption, font, mTitle->GetWidth(), mTitle->GetHeight(), false);
        }
        mTitle->SetCaption(&caption);
    }
    if (ShowsPrices()) {
        cRZString none;
        if (Window *const size = FindChild(kLotSizeWindow)) size->SetCaption(&none);
        if (mPrice) mPrice->SetCaption(&none);
    }
}

// ---- The neighbourhoods ---------------------------------------------------------------------------------------------

void cTSWinProcPickNeighborhoodLocationDialog::FillNeighborhoods()
{
    auto &manager = *As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
    cITSNeighborhoodInfo &current = *Controller()->GetNeighborhoodInfo();
    const char *const prefix = current.GetFilePrefix()->ToChar();
    const bool hideUniversities = HidesUniversities(manager, current);

    // The main neighbourhood, then those that belong to it.
    const cRZAutoRefCount<cITSNeighborhoodInfo> main(static_cast<cITSNeighborhoodInfo *>(manager.GetByName(prefix)));
    nhood_ui::NeighborhoodList neighborhoods;
    manager.GetNamedList(prefix, nhood_ui::AsServiceList(neighborhoods));
    neighborhoods.insert(neighborhoods.begin(), main);

    EnableAccept(false);
    if (!mNeighborhoodList) return;
    mNeighborhoodList->ClearRows(true);
    for (const auto &info : neighborhoods) {
        if (info->IsCategory13WithFlag4()) mHobbyNeighborhood = info;
        if (!ListsNeighborhood(*info.Get(), current, hideUniversities)) continue;
        AddNeighborhoodRow(*info.Get());
        if (!mNeighborhood) {
            EnableAccept(true);
            mNeighborhood = info;
            mNeighborhoodList->SelectRow(static_cast<int32_t>(LastRowOf(*mNeighborhoodList.Get())), true, false, false);
        }
        if (NeedsLot()) EnableAccept(false);
    }
}

// Those who go somewhere see the universities only from one.
bool cTSWinProcPickNeighborhoodLocationDialog::HidesUniversities(cITSNeighborhoodManager &manager,
                                                                 cITSNeighborhoodInfo &current)
{
    if (!HasOption(kOptionUniversities) || IsAbout({kBuyBusiness, kTransferOwnLot, kPickOwnLot})) return true;
    if (mPurpose != kGoToLot) return false;
    cITSNeighborhoodInfo *from = &current;
    if (Controller()->IsLotFlagsLocked()) {
        LotTransitionInfo transition{};
        Controller()->GetLotTransitionInfo(&transition);
        from = static_cast<cITSNeighborhoodInfo *>(manager.GetById(transition.mUnidentified04));
    }
    return from != nullptr && from->GetKind() != kUniversity;
}

bool cTSWinProcPickNeighborhoodLocationDialog::ListsNeighborhood(cITSNeighborhoodInfo &info, cITSNeighborhoodInfo &current,
                                                                 bool hideUniversities)
{
    const bool onVacation = current.IsKind567();
    const bool isCurrent = info.GetNumber() == current.GetNumber();
    if (mPurpose == kPickAnyLot) return true;
    if (mPurpose == kBuyVacationHome) return info.IsKind567();
    if (mPurpose == kGoOnVacationTo) return onVacation ? isCurrent : info.IsKind567();

    bool lists = (mKindFilter == 0 || info.GetKind() == mKindFilter) &&
                 !(info.GetKind() == kUniversity && hideUniversities) && !info.HasFlags(kNeighborhoodHidden) &&
                 !(info.GetCategory() == kTemplateCategory && info.HasFlags(kNeighborhoodSecret));
    const bool isHobbyPlace = info.IsCategory13WithFlag4();
    if (isHobbyPlace) lists = false;
    if (info.IsCategory16WithFlag4()) lists = mNeighborId != 0 && IsWitchNeighbor(mNeighborId);

    if (mPurpose == kGoToLot) {
        if (onVacation) return lists && isCurrent;
        if (isHobbyPlace && mTarget != nullptr && mNeighborId != 0) lists = RunTargetTree("CT - Has Secret Hobby Membership?");
        return lists && !info.IsKind567();
    }
    if (mPurpose == kBuyBusiness) return lists && !info.IsKind567();
    return lists;
}

void cTSWinProcPickNeighborhoodLocationDialog::AddNeighborhoodRow(cITSNeighborhoodInfo &info)
{
    cRZString name;
    if (info.IsCategory16WithFlag4()) {
        name.Sprintf(TableText(kNeighborhoodNames, kWitchNeighborhoodName, kTextGroup).ToChar());
    } else {
        name.Copy(*info.GetName());
        cRZString unlisted;
        unlisted.Sprintf(TableText(kNeighborhoodNames, kUnlistedName, kTextGroup).ToChar());
        if (std::strcmp(name.ToChar(), unlisted.ToChar()) == 0) return;
    }
    mNeighborhoodList->AddTextRowWithColors(&name, mColors.mText, nullptr, CellData(&info),
                                            static_cast<uint32_t>(info.GetNumber()));
}

// ---- The lots -------------------------------------------------------------------------------------------------------

void cTSWinProcPickNeighborhoodLocationDialog::FillLots()
{
    mLot = nullptr;
    const bool withHobbyLots =
        HasOption(kOptionHobbyLots) && mNeighborhoodList &&
        static_cast<uint32_t>(mNeighborhoodList->GetFirstSelectedRow()) == LastRowOf(*mNeighborhoodList.Get());
    if (!mNeighborhood) return;
    const auto number = static_cast<uint32_t>(mNeighborhood->GetNumber());
    auto found = mLots.find(number);
    if (found == mLots.end()) found = mLots.emplace(number, CollectLots(withHobbyLots)).first;

    if (!mLotList) return;
    mLotList->ClearRows(true);
    if (mPurpose == kGoOnVacationTo) AddGoHomeRow();
    for (const auto &lot : found->second) AddLotRow(*lot.Get());
    SetChildFlagNotify(mWindow.Get(), kNoLotsWindow, mLotList->GetRowCount() == 0, 0);
}

// The lots of the chosen neighbourhood that will do and, on request, those of the hobby neighbourhood.
// ORIGINAL-BUG: 0x6e3b7c goes on in the hobby neighbourhood from where the last walk through its lots ended, not from the
// first lot, so it finds none after a complete one.
cTSWinProcPickNeighborhoodLocationDialog::LotList cTSWinProcPickNeighborhoodLocationDialog::CollectLots(bool withHobbyLots)
{
    const auto open = [groups = GroupData()](cITSNeighborhoodInfo &info) {
        return cRZAutoRefCount<cITSNeighborhood>(
            static_cast<cITSNeighborhood *>(groups->GetById(info.AsPersistResource()->GetGroup())));
    };
    LotList lots;
    cRZAutoRefCount<cITSNeighborhood> neighborhood = open(*mNeighborhood.Get());
    if (!neighborhood) return lots;
    auto *lot = static_cast<cITSLotInfo *>(neighborhood->RewindLots());
    while (lot != nullptr) {
        if (ListsLot(*lot, *neighborhood.Get())) lots.emplace_back(lot);
        lot = static_cast<cITSLotInfo *>(neighborhood->NextLot());
        if (lot == nullptr && withHobbyLots && mHobbyNeighborhood) {
            withHobbyLots = false;
            neighborhood = open(*mHobbyNeighborhood.Get());
            lot = static_cast<cITSLotInfo *>(neighborhood->NextLot());
        }
    }
    return lots;
}

bool cTSWinProcPickNeighborhoodLocationDialog::ListsLot(cITSLotInfo &lot, cITSNeighborhood &neighborhood)
{
    const bool isCurrent = &lot == Controller()->CurrentLot();
    const uint32_t type = lot.GetLotType();
    switch (mPurpose) {
    case kTransferOwnLot:
    case kPickOwnLot:
        if (type != kResidentialLot && type != kCommunityLot) return false;
        if (OwnerOf(lot) != static_cast<int16_t>(mPerson->GetSimRow()) || isCurrent) return false;
        // The home of the family that is on its way is not to be had.
        return type != kResidentialLot || !Controller()->IsLotFlagsLocked() ||
               lot.GetLotNumber() != Controller()->GetTransitionFamilyLotId();
    case kBuyBusiness:
    case kBuyVacationHome:
        return OwnerOf(lot) != static_cast<int16_t>(mPerson->GetSimRow()) &&
               type == (mPurpose == kBuyBusiness ? kCommunityLot : kResidentialLot);
    case kPickAnyLot:
        return !isCurrent;
    case kGoOnVacationTo:
        return (type == kHotelLot || IsFamilysLot(&lot)) && !isCurrent;
    default:
        return IsOpenTo(lot, neighborhood) && !isCurrent;
    }
}

// Whether the Sim may go to the lot: the secret ones ask for a map, a membership or magic.
bool cTSWinProcPickNeighborhoodLocationDialog::IsOpenTo(cITSLotInfo &lot, cITSNeighborhood &neighborhood)
{
    const uint32_t type = lot.GetLotType();
    const bool inVacationPlace = mNeighborhood->IsKind567();
    const bool sentBySim = mTarget != nullptr && mNeighborId != 0;
    if (inVacationPlace && type == kSecretVacationLot)
        return sentBySim && RunTargetTree("Vacation - Is Secret Lot Map in Sim's Inventory?");
    if (mNeighborhood->IsCategory13WithFlag4() && type == kHobbyLot)
        return sentBySim && HasHobbyMembership(mNeighborId, &lot, &neighborhood);
    if (mNeighborhood->IsCategory16WithFlag4() && type == kWitchLot) return sentBySim && IsWitchNeighbor(mNeighborId);
    if (type == kHotelLot) return true;
    if (inVacationPlace && ActiveFamily()->GetVacationLot() == 0) return IsFamilysLot(&lot);
    return type == kCommunityLot;
}

// Asks a behavior of the target about the Sim who goes.
// DEVIATION(init): 0x6e3b7c leaves the second argument of the behavior it asks as the stack had it.
bool cTSWinProcPickNeighborhoodLocationDialog::RunTargetTree(const char *name)
{
    uint16_t arguments[2] = {static_cast<uint16_t>(mNeighborId), 0};
    return mTarget->RunTreeByName(mTarget->GetTreeOwner(), 0, const_cast<char *>(name), arguments, 0, 0, 0) != 0;
}

bool cTSWinProcPickNeighborhoodLocationDialog::HasHobbyMembership(int32_t neighborId, cITSLotInfo *lot,
                                                                  cITSNeighborhood *neighborhood)
{
    const cRZAutoRefCount<cITSInventory> inventory(
        As<cITSInventory>(neighborhood->GetSimInventory(static_cast<uint32_t>(neighborId))));
    if (!inventory) return false;
    uint32_t hobbies = 0;
    const auto end = inventory->TokensEnd();
    for (auto token = inventory->TokensBegin(); token != end; ++token) {
        if (!*token || (*token)->GetGuid() != kHobbyMembershipToken) continue;
        const auto lastHobby = (*token)->PropertiesEnd();
        for (auto hobby = (*token)->PropertiesBegin(); hobby != lastHobby; ++hobby)
            hobbies |= HobbyLotFlag(static_cast<uint16_t>(*hobby));
    }
    return (hobbies & BaseOf(*lot)->GetExtraFlags()) != 0;
}

bool cTSWinProcPickNeighborhoodLocationDialog::IsWitchNeighbor(int32_t neighborId)
{
    return IsWitch(FindPersonOnLot(neighborId));
}

uint32_t cTSWinProcPickNeighborhoodLocationDialog::HobbyLotFlag(uint16_t membership)
{
    return membership >= kFirstHobby && membership <= kLastHobby ? 1u << (membership - kFirstHobby) : 0;
}

bool cTSWinProcPickNeighborhoodLocationDialog::IsFamilysLot(cITSLotInfo *lot)
{
    const int32_t owner = OwnerOf(*lot);
    if (owner <= 0) return false;
    cITSFamily *const family = Controller()->IsLotFlagsLocked()
                                   ? FamilyManager()->FindFamilyByLot(Controller()->GetTransitionFamilyLotId())
                                   : ActiveFamily();
    if (family == nullptr) return false;
    ifaces::cITSNeighbor *const neighbor = TSGlobals()->GetNeighborManager()->GetNeighbor(owner, 1);
    return neighbor != nullptr && family->HasMemberId(neighbor->GetPersonDataId());
}

// The first row when a family goes on vacation, or on with it, stands for no lot in particular.
void cTSWinProcPickNeighborhoodLocationDialog::AddGoHomeRow()
{
    cITSNeighborhoodInfo *const current = Controller()->GetNeighborhoodInfo();
    const bool onVacation = current != nullptr && current->IsKind567();
    const TableText text(kVacationTexts, onVacation ? kStayInVacationPlaceText : kLeaveForVacationText, kVacationTextGroup);
    mLotList->AddTextRow(text.AsInterface(), nullptr, 0, 0);
    mLotList->AddTextCellWithColors(LastRowOf(*mLotList.Get()), text.AsInterface(), mColors.mText, nullptr, 0);
}

// A lot that is not to be had is listed, but its row is disabled.
void cTSWinProcPickNeighborhoodLocationDialog::AddLotRow(cITSLotInfo &lot)
{
    const int32_t number = lot.GetLotNumber();
    bool enabled = true;
    if (ListsLotIcons()) {
        cITSFamily *const tenants = FamilyManager()->FindFamilyByBusinessLot(number);
        if (cIGZBuffer *const icon = GetLotIcon(lot, tenants != nullptr)) {
            mLotList->AddImageRow(icon, CellData(&lot), static_cast<uint32_t>(number), true);
        } else {
            const cRZString none;
            mLotList->AddTextRow(&none, nullptr, CellData(&lot), static_cast<uint32_t>(number));
        }
        mLotList->AddTextCellWithColors(LastRowOf(*mLotList.Get()), NameOf(lot), mColors.mText, nullptr, CellData(&lot));
        if (BaseOf(lot)->HasFlags(kApartmentFlag)) enabled = tenants == ActiveFamily();
    } else {
        mLotList->AddTextRowWithColors(NameOf(lot), mColors.mText, nullptr, CellData(&lot), static_cast<uint32_t>(number));
        if (IsAbout({kBuyBusiness, kBuyVacationHome})) enabled = OwnerOf(lot) == 0;
    }
    mLotList->SetRowEnabled(LastRowOf(*mLotList.Get()), enabled);
}

// The original also asks for the witches' lots of a vacation place, but only with mWitchLotIcon, which is never loaded.
cIGZBuffer *cTSWinProcPickNeighborhoodLocationDialog::GetLotIcon(cITSLotInfo &lot, bool occupied)
{
    if (!mNeighborhood->IsKind567()) return mOwnLotIcon && IsFamilysLot(&lot) ? mOwnLotIcon.Get() : nullptr;
    if (mOccupiedLotIcon && occupied) return mOccupiedLotIcon.Get();
    if (mOwnVacationLotIcon && IsFamilysLot(&lot)) return mOwnVacationLotIcon.Get();
    switch (BaseOf(lot)->GetLotType()) {
    case kSecretVacationLot: return mSecretLotIcon.Get();
    case kHobbyLot: return mHobbyLotIcon.Get();
    default: return nullptr;
    }
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcPickNeighborhoodLocationDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcPickNeighborhoodLocationDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcPickNeighborhoodLocationDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    if (mTarget == nullptr || object == nullptr) return;
    cITSGlobals *const globals = TSGlobals();
    if (ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr) {
        mStackObject = As<ifaces::cTSObject>(objects->FindObject(object->GetObjectId()));
        mTarget->QueryInterface(kPersonIid, mPerson.AsPPVoid());
    }
    const auto &dialog = *static_cast<const DialogParameters *>(parameters);
    mPurpose = dialog.mPurpose;
    if (IsAbout({kGoToLot, kPickAnyLot, kGoOnVacationTo})) {
        mKindFilter = static_cast<uint32_t>(mTarget->GetArgument(0));
        mNeighborId = mTarget->GetArgument(1);
    }

    ifaces::GscObjectDefTable *const definitions = globals ? globals->GetObjectDefTable() : nullptr;
    if (definitions == nullptr) return;
    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    const uint32_t ownerId = As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner();
    auto *const record = As<cITSObjectSelector>(definitions->FindRecord(ownerId));
    if (record == nullptr) return;
    cITSObjectFileRef *source = record->GetSourceFileRef();
    if ((dialog.mFlags & DialogParameters::kTextsFromObjectFile) != 0) {
        source = record->GetFileRef();
    } else if ((dialog.mFlags & DialogParameters::kTextsFromGlobals) != 0) {
        source = As<cITSObjectFileRef>(definitions->GetConstantsSegment());
    }
    if (source == nullptr) return;

    const uint32_t group = source->GetGroup();
    const uint16_t entries[] = {dialog.mFirstText, dialog.mSecondText, dialog.mThirdText, dialog.mFourthText};
    for (size_t i = 0; i < std::size(entries); ++i) mTexts[i].Copy(TableText(kDialogTextTable, entries[i], group).mString);
    for (cRZString &text : mTexts) mTarget->ExpandStringTokens(&text, frame->GetStackObjectId(), object, nullptr, nullptr);
}

// The window comes back through OnGenMessage5.
// 0x6e4d3b answers what the host says to its new procedure; Show does not look at it.
bool cTSWinProcPickNeighborhoodLocationDialog::LoadWindow()
{
    if (mWindow) return false;
    if (!ShowsPrices() && !IsAbout({kMoveGraveTo, kGoToLot, kPickAnyLot})) return false;
    vacation_ui::LoadScriptWindow(ShowsPrices() ? kPropertyScript : kTravelScript, static_cast<cRZWinProc4 *>(this));
    return static_cast<bool>(mWindow);
}

bool cTSWinProcPickNeighborhoodLocationDialog::Show()
{
    LoadWindow();
    ServiceQueryHolder windows{};
    if (mWindow && !mBusy) windows.QueryWithIdsA();
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(windows.mObject);
    if (manager == nullptr) {
        mBusy = false;
        return false;
    }
    mBusy = true;
    mState = kOpen;
    vacation_ui::CenterInMainWindow(manager, mWindow.Get());
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    manager->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar != nullptr) toolbar->PopPause();
    mBusy = false;
    windows.ReleaseObject();
    return true;
}

void cTSWinProcPickNeighborhoodLocationDialog::Accept()
{
    CancelChoice();
    mState = kClosed;
}

cRZString &cTSWinProcPickNeighborhoodLocationDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPickNeighborhoodLocationDialogAdapters;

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
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadWindow(Self *self) { return self->Self::LoadWindow(); }
bool __fastcall Adapters::AcceptLocation(Self *self) { return self->Self::AcceptLocation(); }
bool __fastcall Adapters::CancelChoice(Self *self) { return self->Self::CancelChoice(); }
void __fastcall Adapters::SetTarget(Face *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(Face *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(Face *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(Face *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(Face *face) { return &static_cast<Self *>(face)->Self::GetName(); }

void __fastcall Adapters::ShowPicture(Self *self, void *, cIGZBuffer *image, const cIGZString *name,
                                      const cIGZString *description)
{
    self->ShowPicture(image, *name, *description);
}
void __fastcall Adapters::ShowLot(Self *self, void *, cITSLotInfo *lot) { self->ShowLot(lot); }
void __fastcall Adapters::ShowNeighborhood(Self *self, void *, cITSNeighborhoodInfo *info) { self->ShowNeighborhood(info); }
void __fastcall Adapters::FillLots(Self *self) { self->FillLots(); }
void __fastcall Adapters::FillNeighborhoods(Self *self) { self->FillNeighborhoods(); }
bool __fastcall Adapters::SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out)
{
    return self->SetUpListBox(id, iid, out);
}
bool __fastcall Adapters::HasHobbyMembership(Self *self, void *, int32_t neighborId, cITSLotInfo *lot,
                                             cITSNeighborhood *neighborhood)
{
    return self->HasHobbyMembership(neighborId, lot, neighborhood);
}
bool __fastcall Adapters::IsWitchNeighbor(Self *self, void *, int32_t neighborId) { return self->IsWitchNeighbor(neighborId); }
uint32_t __fastcall Adapters::HobbyLotFlag(Self *self, void *, uint16_t membership) { return self->HobbyLotFlag(membership); }
bool __fastcall Adapters::IsFamilysLot(Self *self, void *, cITSLotInfo *lot) { return self->IsFamilysLot(lot); }
