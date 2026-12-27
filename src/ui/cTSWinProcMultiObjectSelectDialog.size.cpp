// cTSWinProcMultiObjectSelectDialog (src/ui/cTSWinProcMultiObjectSelectDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcMultiObjectSelectDialog.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/DialogPrimitiveParameters.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"

#include <algorithm>
#include <bit>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSWinProcMultiObjectSelectDialog_Constructor=??0cTSWinProcMultiObjectSelectDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcMultiObjectSelectDialog_Destructor=??1cTSWinProcMultiObjectSelectDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMultiObjectSelectDialog_vftable=??_7cTSWinProcMultiObjectSelectDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMultiObjectSelectDialog_face_vftable=??_7cTSWinProcMultiObjectSelectDialog@@6BcITSWinProcMultiObjectSelectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMultiObjectSelectDialog_object_dialog_vftable=??_7cTSWinProcMultiObjectSelectDialog@@6BcITSObjectDialog@@@")

namespace {

using vacation_ui::TableText;
using Dialog = cTSWinProcMultiObjectSelectDialog;
using ObjectIds = Dialog::ObjectIds;

constexpr uint16_t kDialogTextTable = 0x12d; // the dialog primitive's private strings
constexpr uint32_t kFlagEnabled = 2;         // the window's flag for SetFlag
constexpr int32_t kKeyEscape = 0x1b;
constexpr int32_t kNoRow = -1;

constexpr uint32_t kMarginColumnWidth = 3;
constexpr uint32_t kNameColumnMargin = 0x21; // the width of a list the name column leaves
constexpr int32_t kValueSteps = 10;
constexpr uint32_t kDefaultValueColor = 0xff0000;

void SetEnabled(cIGZWinBtn *button, bool enabled)
{
    if (button) button->GetWindow()->SetFlag(kFlagEnabled, enabled);
}

// The object's id list at `index`, or null when it has none.
ObjectIds *GetIdList(ifaces::cTSObject *owner, int32_t index)
{
    return static_cast<ObjectIds *>(owner->GetCinematicTarget(index));
}

// The list at `index` if it has a number for each of `count` objects, or null.
const ObjectIds *GetParallelList(ifaces::cTSObject *owner, int32_t index, size_t count)
{
    const ObjectIds *const list = GetIdList(owner, index);
    return list && list->size() >= count ? list : nullptr;
}

// Shows the object's thumbnail in the dialog's picture frame, cut to the frame's mask.
void ShowThumbnail(cIGZWin *frame, ifaces::cTSObject *object)
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!frame->GetChildInterface(Dialog::kPictureMask, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    if (!picture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid())) return;
    if (!frame->GetChildInterface(Dialog::kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;

    ScopedRef services{};
    services.AcquireUIServiceManagerRef();
    auto *const manager = static_cast<cITSUIServiceManager *>(services.mObject);
    if (auto *const thumbnails = manager ? As<cITSUIThumbnailService>(manager->GetService3()) : nullptr) {
        cRZAutoRefCount<cIGZBuffer> thumbnail;
        if (thumbnails->RenderScaledObjectThumbnail(As<cITSObject>(object), mask->GetWidth(), mask->GetHeight(),
                                                    cIGZBuffer::kIid, thumbnail.AsPPVoid(), true, 0)) {
            ui_image::ApplyAlphaMask(mask.Get(), thumbnail.Get());
            picture->SetImage(As<cIGZLegacyImage>(thumbnail.Get()));
            frame->SetVisible(1);
        }
    }
    services.ReleaseObject();
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cITSWinProcMultiObjectSelectDialog *__cdecl cTSWinProcMultiObjectSelectDialog::Create()
{
    return new cTSWinProcMultiObjectSelectDialog;
}

cTSWinProcMultiObjectSelectDialog::cTSWinProcMultiObjectSelectDialog() {}

cTSWinProcMultiObjectSelectDialog::~cTSWinProcMultiObjectSelectDialog() noexcept {}

bool cTSWinProcMultiObjectSelectDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcMultiObjectSelectDialog::kIID) {
        *ppv = static_cast<cITSWinProcMultiObjectSelectDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcMultiObjectSelectDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == kKeyEscape) return CancelChoice();
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcMultiObjectSelectDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCancelButton, cIGZWinBtn::kIID, mCancelBtn.AsPPVoid());
    mWindow->GetChildInterface(kAvailableTitle, cIGZWinText::kIID, mAvailableTitle.AsPPVoid());
    mWindow->GetChildInterface(kChosenTitle, cIGZWinText::kIID, mChosenTitle.AsPPVoid());
    mWindow->GetChildInterface(kValueTitle, cIGZWinText::kIID, mValueTitle.AsPPVoid());
    mWindow->GetChildInterface(kValueText, cIGZWinText::kIID, mValueText.AsPPVoid());
    mWindow->GetChildInterface(kMessage, cIGZWinText::kIID, mMessage.AsPPVoid());
    mWindow->GetChildInterface(kAddButton, cIGZWinBtn::kIID, mAddBtn.AsPPVoid());
    mWindow->GetChildInterface(kRemoveButton, cIGZWinBtn::kIID, mRemoveBtn.AsPPVoid());
    mWindow->GetChildInterface(kAvailableList, cITSWinListBox::kIid, mAvailableList.AsPPVoid());
    mWindow->GetChildInterface(kChosenList, cITSWinListBox::kIid, mChosenList.AsPPVoid());

    GZCOM()->GetClassObject(cITSWinProcStepFillBar::kClassId, cITSWinProcStepFillBar::kIid, mValueBar.AsPPVoid());
    cRZAutoRefCount<cIGZWinGen> bar;
    mWindow->GetChildInterface(kValueBar, cIGZWinGen::kIID, bar.AsPPVoid());
    bar->SetWinProc(mValueBar->AsWinProc());
    mValueBar->SetEditable(false);
    mValueBar->SetValue(0, true, false);
    mValueBar->SetMax(kValueSteps);
    mValueBar->SetUpperLimit(kValueSteps);
    mValueBar->SetStep(kValueSteps);
    if (!mValueText->GetColorRGB(0, &mValueColor)) mValueColor = kDefaultValueColor;

    if (mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertyHost)) {
        using vacation_ui::LoadPropertyImage;
        LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
        LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
        LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
        mColors.Load(mProperties);
        cTSUIWinListBoxAdapters::ParseColorProperty(&mProperties, nullptr, "kNumericValueOutOfRange", &mTooLargeColor);
        vacation_ui::LoadListFont(mProperties, mFont);
        mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);
    }
    InitObjectList(kAvailableList, mAvailableList);
    InitObjectList(kChosenList, mChosenList);
    return true;
}

bool cTSWinProcMultiObjectSelectDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mAcceptBtn = nullptr;
    mCancelBtn = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    mAddBtn = nullptr;
    mRemoveBtn = nullptr;
    mAvailableList = nullptr;
    mChosenList = nullptr;
    mAvailableTitle = nullptr;
    mChosenTitle = nullptr;
    mValueTitle = nullptr;
    mValueText = nullptr;
    mMessage = nullptr;
    mValueBar = nullptr;
    mEntriesByGuid.clear();
    mEntries.clear();
    return true;
}

bool cTSWinProcMultiObjectSelectDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandButtonClick)) return OnButtonClick(window, message);
    if (message->param1 != static_cast<int32_t>(kCommandListSelection)) return false;

    // Only one of the lists has a selected row at a time, and only its button is enabled.
    const auto onSelection = [this](cITSWinListBox *list, cIGZWinBtn *button, cITSWinListBox *other) {
        const bool selected = list->GetFirstSelectedRow() != kNoRow;
        SetEnabled(button, selected);
        if (!selected) return;
        if (other) other->SelectRow(kNoRow, true, true, false);
        UpdatePreview();
    };
    if (mAvailableList && message->param2 == kAvailableList) {
        onSelection(mAvailableList.Get(), mAddBtn.Get(), mChosenList.Get());
        return true;
    }
    if (mChosenList && message->param2 == kChosenList) {
        onSelection(mChosenList.Get(), mRemoveBtn.Get(), mAvailableList.Get());
        return true;
    }
    return false;
}

bool cTSWinProcMultiObjectSelectDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    const auto moveSelected = [this](cITSWinListBox *from, cITSWinListBox *to, bool (Dialog::*add)(uint32_t)) {
        const int32_t row = from ? from->GetFirstSelectedRow() : kNoRow;
        uint32_t guid = 0;
        if (row == kNoRow || !from->GetRowKey(row, &guid) || !(this->*add)(guid)) return;
        from->RemoveRow(row);
        MoveSelection(from, row, to);
    };
    switch (message->param2) {
    case kAcceptButton: return AcceptChoice();
    case kCancelButton: return CancelChoice();
    case kAddButton: moveSelected(mAvailableList.Get(), mChosenList.Get(), &Dialog::AddToChosen); return true;
    case kRemoveButton: moveSelected(mChosenList.Get(), mAvailableList.Get(), &Dialog::AddToAvailable); return true;
    default: return false;
    }
}

// Selects the row after the one removed, or the last; without a row left the first of the other list.
void cTSWinProcMultiObjectSelectDialog::MoveSelection(cITSWinListBox *list, uint32_t removedRow, cITSWinListBox *other)
{
    if (const uint32_t count = list->GetRowCount()) {
        list->SelectRow(static_cast<int32_t>((std::min)(removedRow, count - 1)), true, true, false);
    } else if (other) {
        other->Sort();
        other->SelectRow(0, true, true, false);
    }
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcMultiObjectSelectDialog::AcceptChoice()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    if (!mListOwner) return false;
    if (ObjectIds *const answer = GetIdList(mListOwner, mListIndex)) GetChosenIds(*answer);
    return true;
}

bool cTSWinProcMultiObjectSelectDialog::CancelChoice()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

bool cTSWinProcMultiObjectSelectDialog::OnBeforeModal()
{
    const auto setText = [this](cIGZWinText *control, Text text) {
        if (control && mTexts[text].Strlen() != 0) control->SetCaption(&mTexts[text]);
    };
    setText(mAvailableTitle.Get(), kAvailableTitleText);
    setText(mChosenTitle.Get(), kChosenTitleText);
    if (mValueTitle) {
        if (mTexts[kValueTitleText].Strlen() != 0 && mShowValues) {
            mValueTitle->SetCaption(&mTexts[kValueTitleText]);
            mValueTitle->GetWindow()->SetVisible(1);
            const cRZString empty;
            mValueText->SetCaption(&empty);
        } else {
            mValueTitle->GetWindow()->Hide();
        }
        mValueText->GetWindow()->Hide();
    }
    setText(mMessage.Get(), kMessageText);

    if (mAvailableList) {
        GatherEntries();
        FillList(mAvailableList.Get(), false);
    }
    if (mChosenList) FillList(mChosenList.Get(), true);
    SetEnabled(mAddBtn.Get(), false);
    SetEnabled(mRemoveBtn.Get(), false);
    SetAvailableSort();
    SetChosenSort();
    if (mAvailableList) {
        mAvailableList->Sort();
        mAvailableList->SelectRow(0, true, true, false);
    }
    if (mChosenList) mChosenList->Sort();
    return true;
}

bool cTSWinProcMultiObjectSelectDialog::OnAfterModal()
{
    if (mWindow) mWindow->Teardown();
    return true;
}

bool cTSWinProcMultiObjectSelectDialog::LoadDialog()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(mScriptInstance, this);
    return static_cast<bool>(mWindow);
}

void cTSWinProcMultiObjectSelectDialog::SetAcceptEnabled(uint32_t enabled)
{
    if (mAcceptBtn) mAcceptBtn->GetWindow()->SetFlag(kFlagEnabled, enabled);
}

// ---- the objects to choose from --------------------------------------------------------------------------------------

void cTSWinProcMultiObjectSelectDialog::GatherEntries()
{
    mEntriesByGuid.clear();
    mEntries.clear();
    if (!mListOwner) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    if (!objects) return;
    const ObjectIds *const ids = GetIdList(mListOwner, mListIndex);
    if (!ids) return;

    // DEVIATION(ub-fix): 0x6f6877 takes its own vector of entries for a list the script does not give (0x6f693b,
    // 0x6f6978), and so reads the addresses of the entries gathered so far, or past them, as flags and values.
    const ObjectIds *chosen = nullptr;
    const ObjectIds *values = nullptr;
    if (mHasChosenList) {
        chosen = GetParallelList(mListOwner, mListIndex + 1, ids->size());
        if (!chosen) return;
    }
    if (mShowValues) {
        // ORIGINAL-BUG: without a list of the chosen the values are always the owner's list 1, whichever list the ids are.
        values = GetParallelList(mListOwner, mHasChosenList ? mListIndex + 2 : 1, ids->size());
        if (!values) return;
    }

    for (size_t i = 0; i < ids->size(); ++i) {
        auto *const object = static_cast<ifaces::cTSObject *>(objects->FindObject((*ids)[i]));
        auto *const selector = As<cITSObjectSelector>(object->GetObjectInfo());
        const EntryRef entry(new cTSUIMultiObjectSelectEntryObject);
        entry->SetGuid(selector->GetGUID());
        entry->SetObjectId(static_cast<int16_t>(object->GetObjectId()));
        entry->SetChosen(chosen && (*chosen)[i] != 0);
        entry->SetValue(values ? (*values)[i] : 0);
        cRZString name;
        selector->CopyCatalogName(&name);
        entry->SetName(name);
        if (mEntriesByGuid.emplace(entry->GetGuid(), entry).second) mEntries.push_back(entry);
    }
}

cITSUIMultiObjectSelectEntryObject *cTSWinProcMultiObjectSelectDialog::FindEntry(uint32_t guid)
{
    const auto found = mEntriesByGuid.find(guid);
    return found != mEntriesByGuid.end() ? found->second.Get() : nullptr;
}

void cTSWinProcMultiObjectSelectDialog::SortByName()
{
    auto *const language = appinit::LanguageManager()->GetLanguageUtility(0);
    std::sort(mEntries.begin(), mEntries.end(), [language](const EntryRef &a, const EntryRef &b) {
        return a && b && language->Compare(a->GetName(), b->GetName(), false) < 0;
    });
}

// ---- the lists -------------------------------------------------------------------------------------------------------

bool cTSWinProcMultiObjectSelectDialog::InitListBox(uint32_t id, uint32_t iid, void **out)
{
    const vacation_ui::ListStyle style{mFont.Get(),
                                       mRowHeight,
                                       mScrollbarArrows.Get(),
                                       mScrollbarContainer.Get(),
                                       mScrollbarThumb.Get(),
                                       mColors.mSelectedRow};
    return vacation_ui::SetUpListBox(mWindow.Get(), id, style, iid, out);
}

// Sets up the list `id` with a margin and a column for the names.
void cTSWinProcMultiObjectSelectDialog::InitObjectList(uint32_t id, cRZAutoRefCount<cITSWinListBox> &list)
{
    if (!InitListBox(id, cITSWinListBox::kIid, list.AsPPVoid())) return;
    list->AddColumn(kMarginColumnWidth);
    list->AddColumn(static_cast<uint32_t>(list->AsIGZWin()->GetWidth()) - kNameColumnMargin);
}

// A list box keeps a cell's data as a 32-bit word (cITSWinListBox slot 22), here the dialog's address for CompareRows.
void cTSWinProcMultiObjectSelectDialog::AddEntryRow(cITSWinListBox *list, Entry &entry)
{
    const cRZString empty;
    list->AddTextRow(&empty, nullptr, std::bit_cast<uint32_t>(this), entry.GetGuid());
    list->AddTextCellWithColors(list->GetRowCount() - 1, entry.GetName(), mColors.mText, nullptr, 0);
}

void cTSWinProcMultiObjectSelectDialog::FillList(cITSWinListBox *list, bool chosen)
{
    list->ClearRows(true);
    for (const EntryRef &entry : mEntries) {
        if (entry && entry->IsChosen() == chosen) AddEntryRow(list, *entry.Get());
    }
}

bool cTSWinProcMultiObjectSelectDialog::AddToChosen(uint32_t guid)
{
    Entry *const entry = mChosenList ? FindEntry(guid) : nullptr;
    if (!entry) return false;
    AddEntryRow(mChosenList.Get(), *entry);
    return true;
}

bool cTSWinProcMultiObjectSelectDialog::AddToAvailable(uint32_t guid)
{
    Entry *const entry = mAvailableList ? FindEntry(guid) : nullptr;
    if (!entry) return false;
    AddEntryRow(mAvailableList.Get(), *entry);
    return true;
}

bool cTSWinProcMultiObjectSelectDialog::GetChosenIds(ObjectIds &ids)
{
    ids.clear();
    const uint32_t count = mChosenList ? mChosenList->GetRowCount() : 0;
    for (uint32_t row = 0; row < count; ++row) {
        uint32_t guid = 0;
        if (!mChosenList->GetRowKey(row, &guid)) continue;
        if (Entry *const entry = FindEntry(guid)) ids.push_back(static_cast<int16_t>(entry->GetObjectId()));
    }
    return !ids.empty();
}

void cTSWinProcMultiObjectSelectDialog::SetChosenSort()
{
    if (!mChosenList || !mWindow) return;
    mChosenList->ClearSortCriteria();
    mChosenList->AddSortCriterion(0, true, &CompareRows);
}

void cTSWinProcMultiObjectSelectDialog::SetAvailableSort()
{
    if (!mAvailableList || !mWindow) return;
    mAvailableList->ClearSortCriteria();
    mAvailableList->AddSortCriterion(0, true, &CompareRows);
}

int8_t __cdecl cTSWinProcMultiObjectSelectDialog::CompareRows(uint32_t dialogA, uint32_t dialogB, uint32_t guidA,
                                                              uint32_t guidB, bool)
{
    auto *const dialog = std::bit_cast<Dialog *>(dialogA);
    if (!dialog || !dialogB) return 0;
    Entry *const a = dialog->FindEntry(guidA);
    Entry *const b = dialog->FindEntry(guidB);
    return a && b ? a->Compare(b) : 0;
}

// The guid of the object selected in either list, or 0.
uint32_t cTSWinProcMultiObjectSelectDialog::GetSelectedGuid() const
{
    uint32_t guid = 0;
    for (cITSWinListBox *const list : {mAvailableList.Get(), mChosenList.Get()}) {
        const int32_t row = list ? list->GetFirstSelectedRow() : kNoRow;
        if (row == kNoRow) continue;
        list->GetRowKey(row, &guid);
        break;
    }
    return guid;
}

void cTSWinProcMultiObjectSelectDialog::UpdatePreview()
{
    if (!mWindow) return;
    Entry *const entry = FindEntry(GetSelectedGuid());
    cRZAutoRefCount<cIGZWin> frame;
    if (mWindow->GetChildInterface(kPictureFrame, cIGZWin::kIid, frame.AsPPVoid())) {
        frame->Hide();
        if (entry) {
            void *const object = TSGlobals()->GetObjectTable()->FindObject(entry->GetObjectId());
            ShowThumbnail(frame.Get(), static_cast<ifaces::cTSObject *>(object));
        }
    }
    if (!entry || !mShowValues) return;
    const int32_t value = entry->GetValue();
    mValueText->SetCaption(FormatIntegerLocalized(value));
    mValueText->GetWindow()->Hide(); // the bar shows the value
    mValueBar->SetValue(value, true, false);
    mValueText->SetColorRGB(0, static_cast<uint32_t>(value) > mMaxValue ? mTooLargeColor : mValueColor);
}

// ---- cITSObjectDialog ------------------------------------------------------------------------------------------------

void cTSWinProcMultiObjectSelectDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcMultiObjectSelectDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcMultiObjectSelectDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    if (ifaces::GscObjectTable *const objects = globals->GetObjectTable())
        mListOwner = static_cast<ifaces::cTSObject *>(objects->FindObject(mTarget->GetArgument(0)));
    mListIndex = static_cast<uint16_t>(mTarget->GetArgument(1));
    mHasChosenList = mTarget->GetArgument(2);
    mShowValues = mTarget->GetArgument(3) != 0;
    mMaxValue = static_cast<uint16_t>(mTarget->GetArgument(4));
    for (cRZString &text : mTexts) text.mString.clear();

    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    if (!definitions) return;
    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    const uint32_t ownerId = As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner();
    auto *const record = As<cITSObjectSelector>(definitions->FindRecord(ownerId));
    if (!record) return;
    const auto &dialog = *static_cast<const DialogPrimitiveParameters *>(parameters);
    cITSObjectFileRef *source = record->GetSourceFileRef();
    if (dialog.HasFlag(DialogPrimitiveParameters::kTextsFromObjectFile)) {
        source = record->GetFileRef();
    } else if (dialog.HasFlag(DialogPrimitiveParameters::kTextsFromGlobals)) {
        source = As<cITSObjectFileRef>(definitions->GetConstantsSegment());
    }
    if (!source) return;

    const uint32_t group = source->GetGroup();
    const uint16_t entries[kTextCount] = {dialog.mTitle, dialog.mMessage, dialog.mFirstLabel, dialog.mSecondLabel};
    for (size_t i = 0; i < std::size(entries); ++i)
        mTexts[i].Copy(TableText(kDialogTextTable, entries[i], group).mString);
    for (cRZString &text : mTexts)
        mTarget->ExpandStringTokens(&text, frame->GetStackObjectId(), object, nullptr, nullptr);
}

bool cTSWinProcMultiObjectSelectDialog::Show()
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
    OnBeforeModal();
    manager->DoModal(mWindow.Get());
    OnAfterModal();
    if (toolbar) toolbar->PopPause();
    mShowing = false;
    windows.ReleaseObject();
    return true;
}

void cTSWinProcMultiObjectSelectDialog::Accept()
{
    CancelChoice();
    mState = kClosed;
}

void cTSWinProcMultiObjectSelectDialog::MarkClosed() { mState = kClosed; }

cRZString &cTSWinProcMultiObjectSelectDialog::GetName()
{
    static cRZString name;
    return name;
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcMultiObjectSelectDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcMultiObjectSelectDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcMultiObjectSelectDialog::~cTSWinProcMultiObjectSelectDialog(); // not through the table: its slot 5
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
bool __fastcall Adapters::AcceptChoice(Self *self) { return self->Self::AcceptChoice(); }
bool __fastcall Adapters::CancelChoice(Self *self) { return self->Self::CancelChoice(); }
bool __fastcall Adapters::OnBeforeModal(Self *self) { return self->Self::OnBeforeModal(); }
bool __fastcall Adapters::LoadDialog(Self *self) { return self->Self::LoadDialog(); }
bool __fastcall Adapters::InitListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out)
{
    return self->Self::InitListBox(id, iid, out);
}
void __fastcall Adapters::GatherEntries(Self *self) { self->Self::GatherEntries(); }
void __fastcall Adapters::SortByName(Self *self) { self->Self::SortByName(); }
cITSUIMultiObjectSelectEntryObject *__fastcall Adapters::FindEntry(Self *self, void *, uint32_t guid)
{
    return self->Self::FindEntry(guid);
}

void __fastcall Adapters::SetTarget(cITSObjectDialog *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(cITSObjectDialog *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(cITSObjectDialog *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(cITSObjectDialog *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(cITSObjectDialog *face) { return &static_cast<Self *>(face)->Self::GetName(); }
