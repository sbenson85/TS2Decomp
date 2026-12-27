// cTSWinProcVacationBenefitsDialog and its popup (src/ui/cTSWinProcVacationBenefitsDialog.h).
#include "ui/cTSWinProcVacationBenefitsDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSPerson.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

#include <algorithm>
#include <iterator>
#include <new>
#include <numeric>

#pragma comment(linker, "/alternatename:_VacationBenefitRow_Constructor=??0VacationBenefitRow@@QAE@XZ")
#pragma comment(linker, "/alternatename:_VacationBenefitRow_Destructor=??1VacationBenefitRow@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcVacationBenefitsPopup_Constructor=??0cTSWinProcVacationBenefitsPopup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcVacationBenefitsPopup_Destructor=??1cTSWinProcVacationBenefitsPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVacationBenefitsPopup_vftable=??_7cTSWinProcVacationBenefitsPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVacationBenefitsPopup_face_vftable=??_7cTSWinProcVacationBenefitsPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcVacationBenefitsDialog_Constructor=??0cTSWinProcVacationBenefitsDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcVacationBenefitsDialog_Destructor=??1cTSWinProcVacationBenefitsDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVacationBenefitsDialog_vftable=??_7cTSWinProcVacationBenefitsDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVacationBenefitsDialog_object_dialog_vftable=??_7cTSWinProcVacationBenefitsDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVacationBenefitsDialog_filter_vftable=??_7cTSWinProcVacationBenefitsDialog@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVacationBenefitsDialog_face_vftable=??_7cTSWinProcVacationBenefitsDialog@@6BcITSWinProcVacationBenefitsDialog@@@")

namespace {

using vacation_ui::TableText;

// The benefit object: its definition, its string tables, and the constants with the points for each vacation level.
constexpr uint32_t kBenefitObjectId = 0x534cb40b;
constexpr uint16_t kBenefitTextTable = 0x93; // "title|description"
constexpr uint16_t kDialogTextTable = 0x94;
constexpr char kTextDelimiter[] = "|";
constexpr uint32_t kPointConstants = 0x1011;

// kDialogTextTable's entries.
enum DialogText : uint16_t {
    kAppliedToAllTooltip = 0,
    kAcceptTooltip = 1,
    kPointsLeftTooltip = 2,
    kUnusableBenefitText = 3,
    kUnusableBenefitTitle = 4,
};

// The vacation token in the inventory of the Sim who won: a kind, a level, a count, and the travelers' neighbour ids.
constexpr uint32_t kVacationTokenId = 0x334f2151;
constexpr int16_t kBenefitsToken = 9;
enum TokenProperty { kTokenKind = 0, kTokenLevel = 1, kTokenTravelerCount = 2, kTokenFirstTraveler = 3 };

constexpr uint32_t kPersonDataNeighborId = 0x1f;
constexpr uint32_t kControllerAttribute = 0x2a;

// The benefits only some Sims can use, by their place in a row's mBenefits.
constexpr int32_t kNotForBigfootOrChildren = 3;
constexpr int32_t kNotForChildren = 4;
constexpr char kIsBigfootScript[] = "CT - Am I Bigfoot?";
constexpr char kIsChildScript[] = "CT - Am I Child?";
constexpr char kGiveScript[] = "CT - Give";

constexpr uint32_t kMarginColumnWidth = 3;
constexpr uint32_t kNameColumnMargin = 0x21;
constexpr int32_t kPanelsPerRow = 3;
constexpr int32_t kPanelLeft = -11;
constexpr int32_t kPanelOverlap = 12;

constexpr uint32_t kRightOfAvoidRect = 0x10; // cTSWinProcPopup::mAlignFlags

// The thumbnail service, for the slot that has an object's own pictures.
class cIObjectPictureService : public padslots::PadAfter<cIGZUnknown, 59> {
public:
    // Slot 62: one of the pictures of the object.
    virtual bool GetObjectPicture(cITSObjectSelector *object, uint32_t iid, void **out, uint32_t index) = 0;
};

TableText LoadDialogText(cITSObjectSelector &benefitObject, uint16_t entry)
{
    return TableText(kDialogTextTable, entry, benefitObject.GetGroup());
}

enum class Resize { kStretch, kCrop };

// Replaces `image` with a copy of `width` x `height`: stretched, or cropped to keep its proportions.
void ResizeImage(cRZAutoRefCount<cIGZBuffer> &image, uint32_t width, uint32_t height, Resize how)
{
    cRZAutoRefCount<cIGZBuffer> resized;
    if (how == Resize::kStretch) {
        ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), cIGZBuffer::kIid,
                              resized.AsPPVoid(), 0);
    } else {
        ui_image::FitBuffer(image.Get(), width, height, cIGZBuffer::kIid, resized.AsPPVoid());
    }
    image = resized;
}

} // namespace

// ---- the scripts' object and the rows --------------------------------------------------------------------------------

ifaces::cTSObject *__cdecl FindControllerObject()
{
    const auto &objects =
        *static_cast<const std::vector<ifaces::cTSObject *> *>(TSGlobals()->GetObjectTable()->GetAllObjectsVector());
    const auto found = std::find_if(objects.begin(), objects.end(), [](ifaces::cTSObject *object) {
        ifaces::AttributeTable *const attributes = object ? object->GetAttributeTable() : nullptr;
        return attributes && attributes->GetFlags(kControllerAttribute) == 1;
    });
    return found != objects.end() ? *found : nullptr;
}

VacationBenefitRow::VacationBenefitRow() {}

VacationBenefitRow::~VacationBenefitRow() {}

// ---- cTSWinProcVacationBenefitsPopup ---------------------------------------------------------------------------------

cTSWinProcVacationBenefitsPopup::cTSWinProcVacationBenefitsPopup() {}

cTSWinProcVacationBenefitsPopup::~cTSWinProcVacationBenefitsPopup() noexcept {}

bool cTSWinProcVacationBenefitsPopup::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mImage = nullptr;
    mMask = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

void cTSWinProcVacationBenefitsPopup::SetContent(cIGZBuffer *image, const cIGZString *title,
                                                 const cIGZString *description)
{
    mImage = image;
    mTitle = *title;
    mDescription = *description;
    auto *const window = As<ifaces::cIGZWin>(mWindow.mObject);
    if (!window) return;

    if (!mMask) {
        cRZAutoRefCount<cIGZWinBitmap> picture;
        if (window->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid()))
            picture->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    }
    if (image) {
        cRZAutoRefCount<cIGZWinBitmap> picture;
        if (window->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) {
            const uint32_t width = mMask->GetWidth();
            const uint32_t height = mMask->GetHeight();
            if (mImage->GetWidth() > width || mImage->GetHeight() > height) {
                ResizeImage(mImage, width, height, Resize::kStretch);
            } else if (mImage->GetWidth() < width || mImage->GetHeight() < height) {
                ResizeImage(mImage, width, height, Resize::kCrop);
            }
            ui_image::ApplyAlphaMask(mMask.Get(), mImage.Get());
            picture->SetImage(As<cIGZLegacyImage>(mImage.Get()));
        }
    }
    if (auto *const titleWindow = As<cIGZWin>(window->GetChildWindowFromIDRecursive(kTitle)))
        titleWindow->SetCaption(&mTitle);

    // The popup grows with the description and keeps the margin below it.
    int32_t bottom = window->GetHeight();
    int32_t margin = 0;
    cRZAutoRefCount<cIGZWinText> text;
    if (window->GetChildInterfaceRecursive(kDescription, cIGZWinText::kIID, text.AsPPVoid())) {
        margin = window->GetHeight() - text->GetWindow()->GetBottom();
        text->SetCaption(&mDescription);
        text->SizeToText(false, false);
        bottom = text->GetWindow()->GetBottom();
    }
    window->SetHeight(bottom + margin);
}

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcVacationBenefitsDialog::cTSWinProcVacationBenefitsDialog() {}

cTSWinProcVacationBenefitsDialog::~cTSWinProcVacationBenefitsDialog() noexcept {}

cITSWinProcVacationBenefitsDialog *__cdecl cTSWinProcVacationBenefitsDialog::Create()
{
    return new cTSWinProcVacationBenefitsDialog;
}

bool cTSWinProcVacationBenefitsDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcVacationBenefitsDialog::kIID) {
        *ppv = static_cast<cITSWinProcVacationBenefitsDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcVacationBenefitsDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcVacationBenefitsDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPointsText, cIGZWinText::kIID, mPointsText.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kApplyToAllButton, cIGZWinBtn::kIID, mApplyToAllBtn.AsPPVoid());
    if (!mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertyHost)) return true;

    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
    mColors.Load(mProperties);
    vacation_ui::LoadListFont(mProperties, mFont);
    mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);

    CreatePanels();
    InitList();
    ListTravelers();
    mList->SelectRow(0, true, true, false);
    EnableAccept(false, kPointsLeftTooltip);
    return true;
}

bool cTSWinProcVacationBenefitsDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    if (mList) {
        const uint32_t rows = mList->GetRowCount();
        for (uint32_t i = 0; i < rows; ++i) delete GetRow(i);
    }
    mWindow = nullptr;
    mAcceptBtn = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    return true;
}

bool cTSWinProcVacationBenefitsDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandButtonClick)) return OnButtonClick(window, message);
    if (message->param1 == static_cast<int32_t>(kCommandListSelection) && mList && message->param2 == kTravelerList &&
        mList->GetFirstSelectedRow() != -1) {
        UpdateSelection();
        UpdatePanels();
        return true;
    }
    return false;
}

bool cTSWinProcVacationBenefitsDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    const uint32_t id = static_cast<uint32_t>(message->param2);
    if (id == kApplyToAllButton) return ApplyToAll();
    if (id == kAcceptButton) return AcceptBenefits();
    if (id & kBenefitButton) return SetBenefit(id & ~kBenefitButton, FindChildIsOn(mWindow.Get(), id) != 0);
    return false;
}

// Mouse enter and exit of the benefits' buttons.
bool cTSWinProcVacationBenefitsDialog::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kMouseEnter && message->id != WindowMessage::kMouseExit) return false;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window || !window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) return false;
    if (!mPopup) {
        mPopup = new cTSWinProcVacationBenefitsPopup;
        mPopup->LoadWindow();
    }
    if (message->id == WindowMessage::kMouseExit) {
        mPopup->Hide();
        return false;
    }

    const uint32_t benefit = window->GetID() & 0xffff;
    cRZAutoRefCount<cIGZBuffer> image;
    GetBenefitImage(benefit, cIGZBuffer::kIid, image.AsPPVoid());
    cRZString title;
    cRZString description;
    GetBenefitTexts(benefit + 1, &title, &description);
    int32_t avoid[4];
    std::copy_n(window->GetScreenAreaPtr(), std::size(avoid), avoid);
    mPopup->SetContent(image.Get(), &title, &description);
    mPopup->SetAvoidRect(avoid);
    mPopup->SetAvoidPlacement(true, kRightOfAvoidRect);
    mPopup->Show();
    return false;
}

// ---- accepting -------------------------------------------------------------------------------------------------------

VacationBenefitRow *cTSWinProcVacationBenefitsDialog::GetRow(uint32_t index) const
{
    uint32_t data = 0;
    mList->GetCellData(index, 0, &data);
    return reinterpret_cast<VacationBenefitRow *>(data);
}

bool cTSWinProcVacationBenefitsDialog::RunBenefitScript(ifaces::cTSObject &controller, const char *name,
                                                        int16_t neighborId, int16_t benefit) const
{
    uint16_t args[4] = {static_cast<uint16_t>(neighborId), static_cast<uint16_t>(benefit), 0, 0};
    auto *const scripts = As<ifaces::TreeOwner>(mBenefitObject->GetBehavior());
    return controller.RunTreeByName(scripts, 0, const_cast<char *>(name), args, 0, 0, 0) != 0;
}

bool cTSWinProcVacationBenefitsDialog::HasUnusableBenefit(ifaces::cTSObject &controller) const
{
    const uint32_t rows = mList->GetRowCount();
    for (uint32_t i = 0; i < rows; ++i) {
        const VacationBenefitRow &row = *GetRow(i);
        if (row.mBenefits[kNotForBigfootOrChildren] != 0 &&
            (RunBenefitScript(controller, kIsBigfootScript, row.mNeighborId, 0) ||
             RunBenefitScript(controller, kIsChildScript, row.mNeighborId, 0)))
            return true;
        if (row.mBenefits[kNotForChildren] != 0 && RunBenefitScript(controller, kIsChildScript, row.mNeighborId, 0))
            return true;
    }
    return false;
}

bool cTSWinProcVacationBenefitsDialog::ConfirmUnusableBenefit() const
{
    const TableText text = LoadDialogText(*mBenefitObject.Get(), kUnusableBenefitText);
    const TableText title = LoadDialogText(*mBenefitObject.Get(), kUnusableBenefitTitle);
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    return toolbar->ShowDialog(text.AsInterface(), title.AsInterface(), 1, 0, nullptr) != cGZWinMsgBox::kButtonCancel;
}

// ORIGINAL-BUG: 0x70d733 looks for the controller object but gives the benefits without checking that it found one.
bool cTSWinProcVacationBenefitsDialog::AcceptBenefits()
{
    if (!mWindow) return false;
    ifaces::cTSObject *const controller = FindControllerObject();
    if (mList && controller) {
        if (HasUnusableBenefit(*controller) && !ConfirmUnusableBenefit()) return false;
        const uint32_t rows = mList->GetRowCount();
        for (uint32_t i = 0; i < rows; ++i) {
            const VacationBenefitRow &row = *GetRow(i);
            for (int16_t benefit = 0; benefit < kBenefitCount; ++benefit) {
                if (row.mBenefits[benefit] != 0) RunBenefitScript(*controller, kGiveScript, row.mNeighborId, benefit);
            }
        }
    }
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

void cTSWinProcVacationBenefitsDialog::EnableAccept(bool enabled, uint16_t tooltip)
{
    if (!mAcceptBtn) return;
    mAcceptBtn->GetWindow()->SetFlag(2, enabled);
    mAcceptBtn->ClearTooltip();
    if (mBenefitObject) mAcceptBtn->SetTooltip(LoadDialogText(*mBenefitObject.Get(), tooltip).AsInterface());
}

bool cTSWinProcVacationBenefitsDialog::ApplyToAll()
{
    if (!mList) return false;
    const uint32_t rows = mList->GetRowCount();
    for (uint32_t i = 0; i < rows; ++i) std::copy_n(mSelectedBenefits, kBenefitCount, GetRow(i)->mBenefits);
    if (AllPointsSpent()) EnableAccept(true, kAppliedToAllTooltip);
    return true;
}

// ---- the list of travelers -------------------------------------------------------------------------------------------

bool cTSWinProcVacationBenefitsDialog::LoadDialog()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(kScriptInstance, this);
    return static_cast<bool>(mWindow);
}

void cTSWinProcVacationBenefitsDialog::InitList()
{
    if (!mWindow || !InitListBox(kTravelerList, cITSWinListBox::kIid, mList.AsPPVoid())) return;
    mList->AddColumn(kMarginColumnWidth);
    mList->AddColumn(static_cast<uint32_t>(mList->AsIGZWin()->GetWidth()) - kNameColumnMargin);
}

bool cTSWinProcVacationBenefitsDialog::InitListBox(uint32_t id, uint32_t iid, void **out)
{
    const vacation_ui::ListStyle style{mFont.Get(),
                                       mRowHeight,
                                       mScrollbarArrows.Get(),
                                       mScrollbarContainer.Get(),
                                       mScrollbarThumb.Get(),
                                       mColors.mSelectedRow};
    return vacation_ui::SetUpListBox(mWindow.Get(), id, style, iid, out);
}

void cTSWinProcVacationBenefitsDialog::ListTravelers()
{
    if (!mStackObject || !mList) return;
    cRZAutoRefCount<cITSPerson> person;
    if (!mStackObject->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) {
        UpdateSelection();
        return;
    }
    const uint32_t winner = person->GetPersonData(kPersonDataNeighborId, 1) & 0xffff;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    auto *const neighborhood = As<ifaces::cITSNeighborhood>(globals->GetNeighborhood());
    if (!neighborhood) return;
    auto *const inventory = As<cITSInventory>(neighborhood->GetSimInventory(winner));
    if (!inventory) return;
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    if (!neighbors) return;

    for (auto token = inventory->FindToken(kVacationTokenId, 0, 0, 0xffff, false, 0); token != inventory->TokensEnd();
         ++token) {
        if (static_cast<int16_t>((*token)->GetPropertyCount()) <= kTokenFirstTraveler) continue;
        const std::vector<int16_t> properties((*token)->PropertiesBegin(), (*token)->PropertiesEnd());
        if (properties[kTokenKind] != kBenefitsToken) continue;

        mBenefitObject = As<cITSObjectSelector>(globals->GetObjectDefTable()->FindRecord(kBenefitObjectId));
        if (mBenefitObject) {
            cRZAutoRefCount<cITSBehaviorConstants> points;
            mBenefitObject->GetBehavior()->GetConstants(kPointConstants, cITSBehaviorConstants::kIid,
                                                        points.AsPPVoid());
            mPoints = points->GetConstant(properties[kTokenLevel] + 1);
        }
        const int32_t travelers = properties[kTokenTravelerCount];
        if (travelers <= 1 && mApplyToAllBtn) mApplyToAllBtn->GetWindow()->SetFlag(2, 0);
        for (int32_t i = 0; i < travelers; ++i) {
            const int16_t neighborId = properties[kTokenFirstTraveler + i];
            ifaces::cITSNeighbor *const neighbor = neighbors->GetNeighbor(neighborId, 1);
            auto *const row = new VacationBenefitRow;
            if (neighbor) {
                neighbor->GetDisplayName(&row->mName);
                row->mNeighborId = neighborId;
                row->mPersonDataId = neighbor->GetPersonDataId();
            }
            const cRZString empty;
            mList->AddTextRow(&empty, nullptr, reinterpret_cast<uintptr_t>(row), 0);
            mList->AddTextCellWithColors(mList->GetRowCount() - 1, &row->mName, mColors.mText, nullptr, 0);
        }
        break;
    }
    UpdateSelection();
}

// ORIGINAL-BUG: 0x70e40a reads row 0 for the portrait even when the list is not there or has no rows.
void cTSWinProcVacationBenefitsDialog::UpdateSelection()
{
    if (!mWindow || !mList || mList->GetRowCount() == 0) return;
    const int32_t selected = mList->GetFirstSelectedRow();
    if (selected != -1) mSelectedBenefits = GetRow(static_cast<uint32_t>(selected))->mBenefits;
    const uint32_t shown = selected != -1 ? static_cast<uint32_t>(selected) : 0;
    vacation_ui::ShowPortrait(mWindow.Get(), GetRow(shown)->mPersonDataId);
}

// ---- the benefits' panels --------------------------------------------------------------------------------------------

void cTSWinProcVacationBenefitsDialog::CreatePanels()
{
    if (!mWindow) return;
    auto *const host = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kPanelHost));
    if (!host) return;
    host->DestroyChildren();
    int32_t x = kPanelLeft;
    int32_t y = 0;
    for (int32_t benefit = 1; benefit <= kBenefitCount; ++benefit) {
        cRZAutoRefCount<cIGZScriptableControlSet> controls;
        LoadUIScript(kPanelScriptInstance, nullptr, nullptr, controls.AsOut(), false);
        if (!controls) continue;
        controls->SetOwnsWindows(false);
        auto *const panel = As<ifaces::cIGZWin>(controls->GetWindowAt(0));
        host->InsertChild(panel);
        panel->MoveTo(x, y);
        x += panel->GetWidth() - kPanelOverlap;
        if (benefit == kPanelsPerRow) {
            x = kPanelLeft;
            y += panel->GetHeight();
        }
        UpdatePanel(static_cast<uint32_t>(benefit), panel);
    }
}

void cTSWinProcVacationBenefitsDialog::UpdatePanel(uint32_t benefit, ifaces::cIGZWin *panel)
{
    const bool enabled = CanChoose(benefit);
    const bool chosen = IsChosen(benefit);
    const uint32_t panelId = benefit & 0xffff;
    const uint32_t buttonId = panelId | kBenefitButton;
    panel->SetID(panelId);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (panel->GetChildInterfaceRecursive(kPanelButton, cIGZWinBtn::kIID, button.AsPPVoid()) ||
        panel->GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid())) {
        button->GetWindow()->SetID(buttonId);
        button->SetOnState(chosen);
        button->GetWindow()->SetFlag(2, enabled);
        button->GetWindow()->AddMessageHook(
            As<ifaces::cIGZWinMessageFilter>(static_cast<cIGZWinMessageFilter *>(this)));
        button->GetWindow()->SetFlag(1, 1);
    }

    cRZAutoRefCount<cIGZWinBitmap> icon;
    cRZAutoRefCount<cIGZWinBitmap> maskPicture;
    if (panel->GetChildInterfaceRecursive(kPanelIcon, cIGZWinBitmap::kIID, icon.AsPPVoid()) &&
        panel->GetChildInterfaceRecursive(kPanelMask, cIGZWinBitmap::kIID, maskPicture.AsPPVoid())) {
        auto *const iconWindow = As<cIGZWin>(icon->GetWindow());
        const uint32_t width = static_cast<uint32_t>(iconWindow->GetWidth());
        const uint32_t height = static_cast<uint32_t>(iconWindow->GetHeight());
        cRZAutoRefCount<cIGZBuffer> mask;
        maskPicture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
        cRZAutoRefCount<cIGZBuffer> image;
        if (!GetBenefitImage(benefit, cIGZBuffer::kIid, image.AsPPVoid())) {
            ui_image::CopyBuffer(mask.Get(), cIGZBuffer::kIid, image.AsPPVoid());
        }
        if (image->GetWidth() > width || image->GetHeight() > height) {
            ResizeImage(image, width, height, Resize::kStretch);
        } else if (image->GetWidth() < width || mask->GetHeight() > height) {
            // The height asked for is the mask's, not the picture's, as in the original.
            ResizeImage(image, width, height, Resize::kCrop);
        }
        ui_image::ApplyAlphaMask(mask.Get(), image.Get());
        icon->SetImage(As<cIGZLegacyImage>(image.Get()));
        iconWindow->SetVisible(1);
    }
    SetChildFlagNotify(panel, kPanelChosenMark, chosen, 0);
    SetChildFlagNotify(panel, kPanelDisabledMark, !enabled, 0);
}

bool cTSWinProcVacationBenefitsDialog::SetBenefit(uint32_t benefit, bool chosen)
{
    if (!mSelectedBenefits) return false;
    mSelectedBenefits[benefit - 1] = chosen;
    UpdatePanels();
    const bool done = AllPointsSpent();
    EnableAccept(done, done ? kAcceptTooltip : kPointsLeftTooltip);
    return true;
}

bool cTSWinProcVacationBenefitsDialog::GetBenefitImage(uint32_t benefit, uint32_t iid, void **out)
{
    return As<cIObjectPictureService>(GetUIServiceManager()->GetService3())
        ->GetObjectPicture(mBenefitObject.Get(), iid, out, benefit);
}

bool cTSWinProcVacationBenefitsDialog::GetBenefitTexts(uint32_t entry, cIGZString *title, cIGZString *description)
{
    TableText text(kBenefitTextTable, static_cast<uint16_t>(entry), mBenefitObject->GetGroup());
    cRZString part;
    rzini::SplitOff(text.mString, kTextDelimiter, part);
    *title = part;
    rzini::SplitOff(text.mString, kTextDelimiter, part);
    *description = part;
    return true;
}

void cTSWinProcVacationBenefitsDialog::UpdatePanels()
{
    if (auto *const host = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kPanelHost))) {
        for (uint32_t benefit = 1; benefit <= kBenefitCount; ++benefit)
            UpdatePanel(benefit, As<ifaces::cIGZWin>(host->GetChildWindowFromID(benefit)));
    }
    if (auto *const points = As<cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kPointsText))) {
        cRZString text;
        text.Sprintf("%d", mPoints - CountSelectedBenefits());
        points->SetCaption(&text);
    }
}

int32_t cTSWinProcVacationBenefitsDialog::CountSelectedBenefits() const
{
    if (!mSelectedBenefits) return 0;
    return std::accumulate(mSelectedBenefits, mSelectedBenefits + kBenefitCount, 0);
}

bool cTSWinProcVacationBenefitsDialog::CanChoose(uint32_t benefit)
{
    return CountSelectedBenefits() < mPoints || IsChosen(benefit);
}

bool cTSWinProcVacationBenefitsDialog::IsChosen(uint32_t benefit)
{
    return mSelectedBenefits && mSelectedBenefits[benefit - 1] == 1;
}

bool cTSWinProcVacationBenefitsDialog::AllPointsSpent()
{
    if (!mList) return true;
    const uint32_t rows = mList->GetRowCount();
    for (uint32_t i = 0; i < rows; ++i) {
        const VacationBenefitRow &row = *GetRow(i);
        if (std::accumulate(std::begin(row.mBenefits), std::end(row.mBenefits), 0) < mPoints) return false;
    }
    return true;
}

// ---- cITSObjectDialog ------------------------------------------------------------------------------------------------

void cTSWinProcVacationBenefitsDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcVacationBenefitsDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcVacationBenefitsDialog::Bind(cITSObjectHandle *object, const void *)
{
    mState = kIdle;
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    if (!objects) return;
    mStackObject = As<ifaces::cTSObject>(objects->FindObject(object->GetObjectId()));
    mNeighborId = object->GetObjectId();
}

bool cTSWinProcVacationBenefitsDialog::Show()
{
    if (!LoadDialog() || !mWindow || mShowing) {
        mShowing = false;
        return false;
    }
    ServiceQueryHolder windows{};
    windows.QueryWithIdsA();
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(windows.mObject);
    if (!manager) {
        mShowing = false;
        return false;
    }
    mShowing = true;
    mState = kOpen;
    vacation_ui::CenterInMainWindow(manager, mWindow.Get());
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    manager->DoModal(mWindow.Get());
    if (mWindow) mWindow->Teardown();
    if (toolbar) toolbar->PopPause();
    mShowing = false;
    windows.ReleaseObject();
    return true;
}

cRZString &cTSWinProcVacationBenefitsDialog::GetName()
{
    static cRZString name;
    return name;
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using PopupAdapters = cTSWinProcVacationBenefitsPopupAdapters;

cTSWinProcVacationBenefitsPopup *__fastcall PopupAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcVacationBenefitsPopup::~cTSWinProcVacationBenefitsPopup(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
void __fastcall PopupAdapters::SetContent(Self *self, void *, cIGZBuffer *image, const cIGZString *title,
                                          const cIGZString *description)
{
    self->Self::SetContent(image, title, description);
}

using Adapters = cTSWinProcVacationBenefitsDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcVacationBenefitsDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcVacationBenefitsDialog::~cTSWinProcVacationBenefitsDialog(); // not through the table: this is its slot 5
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
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::AcceptBenefits(Self *self) { return self->Self::AcceptBenefits(); }
bool __fastcall Adapters::ApplyToAll(Self *self) { return self->Self::ApplyToAll(); }
bool __fastcall Adapters::LoadDialog(Self *self) { return self->Self::LoadDialog(); }
void __fastcall Adapters::InitList(Self *self) { self->Self::InitList(); }
bool __fastcall Adapters::InitListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out)
{
    return self->Self::InitListBox(id, iid, out);
}
void __fastcall Adapters::ListTravelers(Self *self) { self->Self::ListTravelers(); }
void __fastcall Adapters::UpdateSelection(Self *self) { self->Self::UpdateSelection(); }
void __fastcall Adapters::CreatePanels(Self *self) { self->Self::CreatePanels(); }
void __fastcall Adapters::UpdatePanel(Self *self, void *, uint32_t benefit, ifaces::cIGZWin *panel)
{
    self->Self::UpdatePanel(benefit, panel);
}
bool __fastcall Adapters::SetBenefit(Self *self, void *, uint32_t benefit, bool chosen)
{
    return self->Self::SetBenefit(benefit, chosen);
}
bool __fastcall Adapters::GetBenefitImage(Self *self, void *, uint32_t benefit, uint32_t iid, void **out)
{
    return self->Self::GetBenefitImage(benefit, iid, out);
}
bool __fastcall Adapters::GetBenefitTexts(Self *self, void *, uint32_t entry, cIGZString *title,
                                          cIGZString *description)
{
    return self->Self::GetBenefitTexts(entry, title, description);
}
void __fastcall Adapters::UpdatePanels(Self *self) { self->Self::UpdatePanels(); }
bool __fastcall Adapters::CanChoose(Self *self, void *, uint32_t benefit) { return self->Self::CanChoose(benefit); }
bool __fastcall Adapters::IsChosen(Self *self, void *, uint32_t benefit) { return self->Self::IsChosen(benefit); }
bool __fastcall Adapters::AllPointsSpent(Self *self) { return self->Self::AllPointsSpent(); }

void __fastcall Adapters::SetTarget(cITSObjectDialog *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(cITSObjectDialog *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::MarkClosed(cITSObjectDialog *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(cITSObjectDialog *face) { return &static_cast<Self *>(face)->Self::GetName(); }
bool __fastcall Adapters::FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                        WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::FilterMessage(window, message);
}
cITSObjectDialog *__fastcall Adapters::AsObjectDialog(cITSWinProcVacationBenefitsDialog *face)
{
    return static_cast<Self *>(face)->Self::AsObjectDialog();
}
