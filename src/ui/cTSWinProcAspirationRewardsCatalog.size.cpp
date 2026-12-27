// cTSWinProcAspirationRewardsCatalog (src/ui/cTSWinProcAspirationRewardsCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcAspirationRewardsCatalog.h"

#include "app/AppInit.h" // HasOptionBits
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWinBtn.h"
#include "ifaces/cITSGameStateController.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "ui/RelationshipParts.h" // SelectedPerson
#include "ui/RewardProducts.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy
#include "ui/cTSWinProcAspirationRewardThumbnail.h"
#include "ui/cTSWinProcLTARewards.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized

#pragma comment(linker, "/alternatename:_cTSWinProcAspirationRewardsCatalog_Constructor=??0cTSWinProcAspirationRewardsCatalog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcAspirationRewardsCatalog_Destructor=??1cTSWinProcAspirationRewardsCatalog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationRewardsCatalog_vftable=??_7cTSWinProcAspirationRewardsCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationRewardsCatalog_grid_vftable=??_7cTSWinProcAspirationRewardsCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationRewardsCatalog_msgtarget_vftable=??_7cTSWinProcAspirationRewardsCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationRewardsCatalog_catalog_vftable=??_7cTSWinProcAspirationRewardsCatalog@@6B@")

using Thumbnail = cITSWinProcAspirationRewardThumbnail;

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kLifetimeBenefitsOption = 0x2000; // FreeTime, which has the benefits, is installed

// Of a person's data.
constexpr uint32_t kFamilyData = 0x3d;
constexpr uint32_t kBenefitsEarnedData = 0xd9;
constexpr uint32_t kBenefitsUsedData = 0xda;

// The text on the button without the expansion.
constexpr uint16_t kTextTable = 0xbb41;
constexpr uint16_t kNoBenefitsText = 0x4d;
constexpr uint32_t kTextGroup = 0x7fa7dc7c;

int16_t PersonData(cITSPerson *person, uint32_t index) { return static_cast<int16_t>(person->GetPersonData(index, 1)); }

} // namespace

cTSWinProcAspirationRewardsCatalog::cTSWinProcAspirationRewardsCatalog() { mNotifications.mIds.insert(kMsgRewardPointsChanged); }

cTSWinProcAspirationRewardsCatalog::~cTSWinProcAspirationRewardsCatalog() noexcept {}

bool cTSWinProcAspirationRewardsCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcRewardsCatalog::kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcRewardsCatalog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcAspirationRewardsCatalog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(As<cIGZWin>(window)) || message->id != kMsgRewardPointsChanged)
        return cTSWinProcGrid::DoWinProcMessage(window, message);
    UpdateLayout();
    return true;
}

bool cTSWinProcAspirationRewardsCatalog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mNotifications.AddNotifications(nullptr, As<cIGZUnknown>(window));
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, false);
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcAspirationRewardsCatalog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mNotifications.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mProducts.clear();
    if (mDescription) {
        mDescription->GetPopup()->DestroyWindow();
        mDescription = nullptr;
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcAspirationRewardsCatalog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == cTSWinProcAspirationRewardThumbnail::kCommandRewardClicked) {
        ShowItem(message->param2, message->param3);
        return true;
    }
    if (message->param1 == rewards_catalog::kButtonClicked
        && (message->param2 == kBenefitsButton || message->param2 == kNoBenefitsButton)) {
        OpenBenefits();
        return true;
    }
    return cTSWinProcGrid::OnCommand(window, message);
}

// ---- the grid --------------------------------------------------------------------------------------------------------

bool cTSWinProcAspirationRewardsCatalog::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    return rewards_catalog::CreateThumbnail<cTSWinProcAspirationRewardThumbnail>(parent, kThumbnailScript, cell);
}

bool cTSWinProcAspirationRewardsCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mProducts.size()) return false;
    const auto thumbnail = rewards_catalog::ThumbnailOf<Thumbnail>(*cell);
    if (!thumbnail) return false;
    cITSProduct *const product = mProducts[index].Get();
    thumbnail->SetProduct(product, IsAvailable(product));
    thumbnail->SetProductIndex(index);
    thumbnail->SetSelected(mSelected == static_cast<int32_t>(index));
    return true;
}

void cTSWinProcAspirationRewardsCatalog::SetCellIndex(GridCell *cell, uint32_t index)
{
    rewards_catalog::SetCellIndex<Thumbnail>(*cell, index);
}

void cTSWinProcAspirationRewardsCatalog::UpdateLayout()
{
    if (!mWindow) return;
    mSelected = -1;
    ShowPoints();
    rewards_catalog::HideDescription(mDescription);
    if (mVisibleCellCount == 0) {
        LoadProducts();
        cTSWinProcGrid::UpdateLayout();
    } else {
        SetPage(mCurrentPage);
    }
    ShowBenefitsButton();
}

// ---- the rewards -----------------------------------------------------------------------------------------------------

void cTSWinProcAspirationRewardsCatalog::LoadProducts() { rewards_catalog::LoadProducts(mProducts, &IsAspirationReward); }

uint32_t cTSWinProcAspirationRewardsCatalog::GetPoints() const
{
    cITSWantSimulator *const wants = TSGlobals() ? TSGlobals()->GetWantFearService() : nullptr;
    cITSPerson *const person = wants ? relationship_ui::SelectedPerson() : nullptr;
    return person ? wants->PositiveAttributeA1(person) : 0;
}

bool cTSWinProcAspirationRewardsCatalog::IsAvailable(cITSProduct *product) const
{
    return product && product->GetPrice() <= GetPoints();
}

bool cTSWinProcAspirationRewardsCatalog::HasAvailableItem()
{
    LoadProducts();
    for (const auto &product : mProducts) {
        if (IsAvailable(product.Get())) return true;
    }
    return false;
}

void cTSWinProcAspirationRewardsCatalog::SetVisible(bool visible)
{
    if (mWindow) mWindow->SetFlag(cGZWin::kFlagVisible, visible);
    if (visible) UpdateLayout();
    else rewards_catalog::HideDescription(mDescription);
}

void cTSWinProcAspirationRewardsCatalog::SelectItem(int32_t index)
{
    mSelected = index;
    rewards_catalog::ShowSelection<Thumbnail>(*this, mSelected);
}

void cTSWinProcAspirationRewardsCatalog::ShowItem(uint32_t index, uint32_t cell)
{
    if (!mWindow || index >= mProducts.size()) return;
    SelectItem(static_cast<int32_t>(index));
    cITSProduct *const product = mProducts[index].Get();
    const bool available = IsAvailable(product);
    rewards_catalog::ShowDescription(*this, mDescription, product, available, cell);
    rewards_catalog::ReportSelection(*this, product, available);
}

// ---- the Sim's points and benefits -----------------------------------------------------------------------------------

void cTSWinProcAspirationRewardsCatalog::ShowPoints()
{
    cRZAutoRefCount<ifaces::cIGZWin> text;
    if (mWindow->GetChildInterface(kPointsText, kWindowIid, text.AsPPVoid()))
        text->SetCaption(FormatIntegerLocalized(GetPoints()));
}

void cTSWinProcAspirationRewardsCatalog::ShowBenefitsButton()
{
    const cRZAutoRefCount<cITSPerson> person(relationship_ui::SelectedPerson());
    if (!person) return;
    ifaces::cIGZWin *const window = mWindow.Get();
    bool isAtHome = false; // the Sim belongs to the family being played
    bool hasBenefits = false;
    if ((appinit::HasOptionBits(kLifetimeBenefitsOption) & 0xff) != 0) {
        auto *const family = As<cITSFamily>(TSGlobals()->GetGameStateController()->GetActiveFamily());
        isAtHome = PersonData(person.Get(), kFamilyData) == static_cast<int32_t>(family->GetFamilyId());
        const int16_t used = PersonData(person.Get(), kBenefitsUsedData);
        hasBenefits = PersonData(person.Get(), kBenefitsEarnedData) - used > 0;
    } else {
        cRZAutoRefCount<cIGZWinBtn> button;
        if (mWindow->GetChildInterface(kNoBenefitsButton, cIGZWinBtn::kIID, button.AsPPVoid()))
            button->SetTooltip(vacation_ui::TableText(kTextTable, kNoBenefitsText, kTextGroup).AsInterface());
    }
    SetChildFlagNotify(window, kBenefitsMark, hasBenefits && isAtHome, 0);
    SetChildFlagNotify(window, kBenefitsButton, hasBenefits, 0);
    SetChildFlagNotify(window, kNoBenefitsButton, !hasBenefits, 0);
    SetWindowEnabled(window, kBenefitsButton, isAtHome);
    SetWindowEnabled(window, kNoBenefitsButton, isAtHome);
}

void cTSWinProcAspirationRewardsCatalog::OpenBenefits()
{
    const cRZAutoRefCount<cITSPerson> person(relationship_ui::SelectedPerson());
    if (person) {
        if (!person->IsHuman()) return;
        const cRZAutoRefCount<cTSWinProcLTARewards> dialog(new cTSWinProcLTARewards);
        dialog->LoadDialog(static_cast<int16_t>(person->GetSimRow()));
        dialog->ShowModal();
    }
    FindChildAndSetEnabled(mWindow.Get(), kBenefitsButton, false);
    FindChildAndSetEnabled(mWindow.Get(), kNoBenefitsButton, false);
}
