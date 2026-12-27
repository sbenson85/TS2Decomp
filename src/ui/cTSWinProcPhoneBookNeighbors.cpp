// cTSWinProcPhoneBookNeighbors (src/ui/cTSWinProcPhoneBookNeighbors.h).
#include "ui/cTSWinProcPhoneBookNeighbors.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesD.h"
#include "rz/TopCallersA.h"
#include "ts/cTSNeighbor.h"
#include "ui/ElideText.h"
#include "ui/NeighborLookup.h"
#include "ui/SimPortrait.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcPhoneBookNeighbors_Constructor=??0cTSWinProcPhoneBookNeighbors@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPhoneBookNeighbors_Destructor=??1cTSWinProcPhoneBookNeighbors@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookNeighbors_vftable=??_7cTSWinProcPhoneBookNeighbors@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookNeighbors_face_vftable=??_7cTSWinProcPhoneBookNeighbors@@6BcITSWinProcPhoneBookDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookNeighbors_object_dialog_vftable=??_7cTSWinProcPhoneBookNeighbors@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookNeighbors_neighbors_vftable=??_7cTSWinProcPhoneBookNeighbors@@6B@")

namespace {

constexpr uint32_t kOrderCount = 3; // the grid's modes are the list's, moved up by this

// Shows `text` as the caption of `window`, cut to fit it when the window is a text control with a font of its own.
void ShowElidedCaption(ifaces::cIGZWin *window, cRZString *text)
{
    cRZAutoRefCount<cIGZWinText> control;
    uint32_t fontId = 0;
    if (window->QueryInterface(cIGZWinText::kIID, control.AsPPVoid()) && control->GetFontID(&fontId))
        ui_text::ElideText(text, fontId, window->GetWidth(), window->GetHeight(), false);
    window->SetCaption(text);
    window->SetVisible(1);
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPhoneBookNeighbors::cTSWinProcPhoneBookNeighbors() { mScriptInstance = kDialogScript; }

cTSWinProcPhoneBookNeighbors::~cTSWinProcPhoneBookNeighbors() noexcept {}

cITSWinProcPhoneBookNeighbors *__cdecl cTSWinProcPhoneBookNeighbors::Create()
{
    return new cTSWinProcPhoneBookNeighbors;
}

bool cTSWinProcPhoneBookNeighbors::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPhoneBookNeighbors::kIID) return cTSWinProcPhoneBookDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPhoneBookNeighbors *>(this);
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookNeighbors::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPhoneBookDialog::OnGenMessage5(window, message)) return false;
    InitSimList(kList, mList);

    cRZAutoRefCount<cIGZWinGen> gridHost;
    if (mWindow->GetChildInterfaceRecursive(kGrid, cIGZWinGen::kIID, gridHost.AsPPVoid())) {
        mGrid = new cTSWinProcNeighborsPhoneBookGrid;
        mGrid->SetSize(kGridRows, kGridColumns);
        cRZAutoRefCount<cIGZWinProc> procedure;
        if (mGrid->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) gridHost->SetWinProc(procedure.Get());
    }
    return true;
}

bool cTSWinProcPhoneBookNeighbors::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mList = nullptr;
    mGrid = nullptr;
    return cTSWinProcPhoneBookDialog::OnGenMessage6(window, message);
}

bool cTSWinProcPhoneBookNeighbors::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandListSelection) && mList && message->param2 == kList) {
        const int32_t row = mList->GetFirstSelectedRow();
        uint32_t personDataId = 0;
        if (row != -1 && !mList->GetRowKey(static_cast<uint32_t>(row), &personDataId)) return true;
        SelectEntry(personDataId);
        return true;
    }
    if (message->param1 == static_cast<int32_t>(cTSWinProcNeighborsPhoneBookGrid::kCommandSelectionChanged)) {
        cITSUIPhoneBookEntryNeighbor *const entry = mGrid ? mGrid->GetSelectedEntry() : nullptr;
        if (entry) SelectEntry(entry->GetNeighborId());
        return true;
    }
    return cTSWinProcPhoneBookDialog::OnCommand(window, message);
}

bool cTSWinProcPhoneBookNeighbors::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    const bool inList = IsListMode(mMode);
    switch (message->param2) {
    case kSortByNameButton: SetMode(inList ? kListByName : kGridByName); return true;
    case kSortByRelationshipButton: SetMode(inList ? kListByRelationship : kGridByRelationship); return true;
    case kSortBySortValueButton: SetMode(inList ? kListBySortValue : kGridBySortValue); return true;
    case kGridButton: SetMode(ToGridMode(mMode)); return true;
    case kListButton: SetMode(ToListMode(mMode)); return true;
    default: return cTSWinProcPhoneBookDialog::OnButtonClick(window, message);
    }
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookNeighbors::AcceptChoice()
{
    if (!cTSWinProcPhoneBookDialog::AcceptChoice() || !mStackObject) return false;
    if (ObjectIds *const picked = GetIdList()) {
        picked->clear();
        picked->push_back(static_cast<int16_t>(GetSelectedNeighborId()));
    }
    return true;
}

bool cTSWinProcPhoneBookNeighbors::OnBeforeModal()
{
    if (auto *const title = mWindow ? As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(kTitleText)) : nullptr) {
        cRZString text = GetTextOr(1, kTitleFormatText);
        title->SetCaption(&text);
    }
    GatherEntries();
    SelectEntry(0);
    SetMode(mMode);
    return cTSWinProcPhoneBookDialog::OnBeforeModal();
}

uint32_t cTSWinProcPhoneBookNeighbors::GetSelectedNeighborId()
{
    cITSUIPhoneBookEntryNeighbor *const entry = FindEntry(mSelectedId);
    return entry ? entry->GetFamilyId() : 0;
}

void cTSWinProcPhoneBookNeighbors::SelectEntry(uint32_t personDataId)
{
    SetAcceptEnabled(0);
    mSelectedId = personDataId;
    if (!mWindow) return;
    const auto findChild = [this](uint32_t id) {
        return As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(id));
    };
    ifaces::cIGZWin *const nameText = findChild(kNameText);
    ifaces::cIGZWin *const portraitFrame = findChild(kPortraitFrame);
    ifaces::cIGZWin *const lotText = findChild(kLotText);
    ifaces::cIGZWin *const titleText = findChild(kTitleText);
    if (nameText) nameText->Hide();
    if (portraitFrame) portraitFrame->Hide();
    if (lotText) lotText->Hide();

    cITSUIPhoneBookEntryNeighbor *const entry = FindEntry(personDataId);
    if (!entry) return;
    if (nameText) {
        cRZString text;
        text.Sprintf(GetTextOr(0, kNameFormatText).ToChar(), entry->GetHouseholdName()->ToChar());
        ShowElidedCaption(nameText, &text);
    }
    if (titleText) {
        cRZString text;
        text.Sprintf(GetTextOr(1, kTitleFormatText).ToChar(), entry->GetHouseholdName()->ToChar());
        titleText->SetCaption(&text);
    }
    if (lotText) {
        cRZString text(*entry->GetExtraText());
        ShowElidedCaption(lotText, &text);
    }
    if (portraitFrame) ShowPortrait(portraitFrame, personDataId);
    SetAcceptEnabled(1);
}

void cTSWinProcPhoneBookNeighbors::ShowPortrait(ifaces::cIGZWin *frame, uint32_t personDataId)
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!frame->GetChildInterface(kPortraitMask, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    if (!picture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid())) return;
    if (!frame->GetChildInterface(kPortraitPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    const cRZAutoRefCount<cIGZBuffer> portrait = LoadSimPortrait(personDataId, mask->GetWidth(), mask->GetHeight());
    if (!portrait) return;
    ui_image::ApplyAlphaMask(mask.Get(), portrait.Get());
    picture->SetImage(As<cIGZLegacyImage>(portrait.Get()));
    frame->SetVisible(1);
}

// ---- the list and the grid -------------------------------------------------------------------------------------------

bool __stdcall cTSWinProcPhoneBookNeighbors::IsListMode(uint32_t mode) { return mode <= kListBySortValue; }

uint32_t __stdcall cTSWinProcPhoneBookNeighbors::ToListMode(uint32_t mode)
{
    return IsListMode(mode) ? mode : mode - kOrderCount;
}

uint32_t __stdcall cTSWinProcPhoneBookNeighbors::ToGridMode(uint32_t mode)
{
    return IsListMode(mode) ? mode + kOrderCount : mode;
}

void cTSWinProcPhoneBookNeighbors::SetMode(uint32_t mode)
{
    mMode = mode;
    const bool inList = IsListMode(mode);
    const uint32_t order = ToListMode(mode);
    FindChildAndSetEnabled(mWindow.Get(), kSortByNameButton, order == kListByName);
    FindChildAndSetEnabled(mWindow.Get(), kSortByRelationshipButton, order == kListByRelationship);
    FindChildAndSetEnabled(mWindow.Get(), kSortBySortValueButton, order == kListBySortValue);
    FindChildAndSetEnabled(mWindow.Get(), kGridButton, !inList);
    FindChildAndSetEnabled(mWindow.Get(), kListButton, inList);
    SetChildFlagNotify(mWindow.Get(), kListFrame, inList, 0);
    SetChildFlagNotify(mWindow.Get(), kGrid, !inList, 0);

    // Pets have no such value to sort by.
    const bool onlyPets = std::all_of(mEntries.begin(), mEntries.end(), [](const EntryRef &entry) {
        cITSNeighbor *const neighbor = entry ? NeighborOfPersonData(entry->GetNeighborId()) : nullptr;
        return !neighbor || neighbor->IsPet();
    });
    SetWindowEnabled(mWindow.Get(), kSortBySortValueButton, !onlyPets);

    switch (order) {
    case kListByRelationship: SortByRelationship(); break;
    case kListBySortValue: SortBySortValue(); break;
    default: SortByName(); break;
    }
    if (inList) {
        if (mList) FillList();
    } else if (mGrid) {
        mGrid->SetEntries(mEntries, mSelectedId);
    }
}

void cTSWinProcPhoneBookNeighbors::FillList()
{
    const uint32_t topRow = mList->GetTopRow();
    uint32_t selectedRow = 0;
    mList->ClearRows(true);
    for (const EntryRef &entry : mEntries) {
        if (!entry) continue;
        AddRow(mList.Get(), nullptr, entry->GetNeighborId());
        AddTextToLastRow(mList.Get(), entry->GetHouseholdName());
        AddIconToLastRow(mList.Get(), GetRomanceIcon(*entry.Get()));

        cIGZBuffer *standing = nullptr;
        if (entry->GetUnidentified8C() && mFriendIcon) {
            standing = mFriendIcon.Get();
        } else if (entry->GetUnidentified8D()) {
            standing = mEnemyIcon.Get();
        }
        AddIconToLastRow(mList.Get(), standing);
        if (entry->GetNeighborId() == mSelectedId) selectedRow = mList->GetRowCount() - 1;
    }
    mList->ScrollToRow(topRow);
    mList->SelectRow(static_cast<int32_t>(selectedRow), true, true, false);
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPhoneBookNeighborsAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcPhoneBookNeighbors *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPhoneBookNeighbors::~cTSWinProcPhoneBookNeighbors(); // not through the table: this is its slot 5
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
bool __fastcall Adapters::OnBeforeModal(Self *self) { return self->Self::OnBeforeModal(); }
