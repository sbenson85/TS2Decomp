// The dialog that sends Sims to college (src/ui/cTSWinProcSendSimsToCollege.h). Built /O1 as the game's.
#include "ui/cTSWinProcSendSimsToCollege.h"

#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZCursor.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/SimTuning.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h" // rzini::TrimBoth
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSInventory.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectSelector.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/UINameText.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcRequiredText.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidLotName
#include "ui/cTSWinSceneGraph.h"         // UIMakeMoneyString

#include <algorithm>
#include <set>

#undef PostMessage // of <windows.h>, which a header takes in: nhood_ui has a function of that name

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSendSimsToCollege_vftable=??_7cTSWinProcSendSimsToCollege@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSendSimsToCollege_face_vftable=??_7cTSWinProcSendSimsToCollege@@6BcITSWinProcSendSimsToCollege@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSendSimsToCollege_target_vftable=??_7cTSWinProcSendSimsToCollege@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSendSimsToCollege_Constructor=??0cTSWinProcSendSimsToCollege@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSendSimsToCollege_Destructor=??1cTSWinProcSendSimsToCollege@@UAE@XZ")

using Window = ifaces::cIGZWin;
using nhood_ui::TableText;

namespace {

constexpr uint32_t kPlumbobColumnWidth = 15;

constexpr uint32_t kMsgFamilyCreated = 0xa5; // data1 its id
constexpr uint32_t kMsgLotEmptied = 0xec1aac03; // the lot's name, and what happened to it
constexpr uint32_t kLotLeftForCollege = 8;

// The dialog's texts in the game's string tables.
constexpr uint16_t kCollegeTexts = 0xca;
constexpr uint16_t kFamilyArrivedText = 6;        // with a place for the neighbourhood's name
constexpr uint16_t kFamilyArrivedAtCollegeText = 8; // the same, in a university
constexpr uint16_t kNobodyChosenText = 9;
constexpr uint16_t kFamilyNameTexts = 0xc8;
constexpr uint32_t kFamilyNameTextGroup = 0x7f2128d7;
constexpr uint16_t kNoNameText = 0xc;
constexpr uint16_t kBadNameText = 0xd;

// The neighbours' attributes that decide who may go.
constexpr int32_t kAttributeGrades = 0x38; // the school grade; compared with the tuning's kMinimumGrades (0x7be529)
constexpr int32_t kAttributeAge = 0x3a;
constexpr int32_t kAttributeFamily = 0x3d;
constexpr int32_t kAttributeGhostFlags = 0x44;
// the engine's "Unlinked?": set once the neighbour manager retires a neighbour, who can't go (0x7be589)
constexpr int32_t kAttributeUnlinked = 0xa5;
constexpr int16_t kFirstTeenAge = 0x10;
constexpr int16_t kLastTeenAge = 0x12;
constexpr uint16_t kIsGhost = 1;
constexpr int16_t kLastPlayableFamily = 0x7cff; // the families after it, and none at all, are the townies'

constexpr uint32_t kTuningBaseScholarship = 1; // the simulator's tuning values
constexpr uint32_t kTuningMinimumGrades = 2;

constexpr uint32_t kScholarshipToken = 0x4ecdb7a1; // in a Sim's inventory: pairs of a kind and an amount won

constexpr uint32_t kCountSims = 3; // cITSFamily::CountMembers

uint32_t GetTuning(uint32_t index)
{
    auto *const service = static_cast<ifaces::SimServiceC *>(GetCachedSingletonC());
    ifaces::SimTuning *const tuning = service ? service->GetTuning() : nullptr;
    uint32_t value = 0;
    if (tuning) tuning->GetValue(index, &value);
    return value;
}

int16_t GetAttribute(ifaces::cITSNeighbor *neighbor, int32_t index)
{
    return static_cast<int16_t>(neighbor->GetAttribute(index));
}

int16_t GetNeighborId(ifaces::cITSNeighbor *neighbor) { return static_cast<int16_t>(neighbor->GetId()); }

cITSObjectSelector *GetPersonData(ifaces::cITSNeighbor *neighbor) { return As<cITSObjectSelector>(neighbor->GetPersonData()); }

cITSFamily *GetFamily(ifaces::cITSFamilyManager *families, ifaces::cITSNeighbor *neighbor)
{
    return As<cITSFamily>(families->GetFamily(static_cast<uint32_t>(GetAttribute(neighbor, kAttributeFamily))));
}

// Whether the neighbour is a teenager at home, of a family that isn't at college already.
bool IsTeenAtHome(ifaces::cITSNeighbor *neighbor, cITSFamily *family)
{
    const int16_t age = GetAttribute(neighbor, kAttributeAge);
    return age >= kFirstTeenAge && age <= kLastTeenAge && family && family->GetField0C() != nhood_ui::kUniversity &&
           family->GetHomeLot() == family->GetBusinessLot();
}

bool IsPlayable(ifaces::cITSNeighbor *neighbor)
{
    const int16_t family = GetAttribute(neighbor, kAttributeFamily);
    return family > 0 && family <= kLastPlayableFamily;
}

bool HasGrades(ifaces::cITSNeighbor *neighbor, uint32_t minimum)
{
    return static_cast<uint32_t>(GetAttribute(neighbor, kAttributeGrades)) >= minimum;
}

bool OwnsHome(ifaces::cITSNeighbor *neighbor, cITSFamily *family)
{
    auto *const lots = static_cast<cITSNeighborhoodGroupData *>(TSGlobals()->GetUnidentified34());
    auto *const home = As<ifaces::cITSLotInfo>(lots->QueryByKey(static_cast<int32_t>(family->GetHomeLot())));
    return home && static_cast<int32_t>(home->GetOwnerFamily()) == GetNeighborId(neighbor);
}

void EnableButton(cIGZWinBtn *button, bool enabled)
{
    if (button) button->GetWindow()->SetFlag(nhood_preview::kFlagEnabled, enabled);
}

void SelectOnly(cITSWinListBox *list, int32_t row) { list->SelectRow(row, true, true, false); }

void Unselect(cITSWinListBox *list)
{
    if (list) SelectOnly(list, -1);
}

bool HasSelection(cITSWinListBox *list) { return list && list->GetFirstSelectedRow() != -1; }

uint32_t GetRowKey(cITSWinListBox *list, uint32_t row)
{
    uint32_t key = 0;
    list->GetRowKey(row, &key);
    return key;
}

void ShowMoney(Window *window, uint32_t id, int32_t amount)
{
    auto *const text = static_cast<Window *>(window->GetChildWindowFromIDRecursive(id));
    if (text) text->SetCaption(UIMakeMoneyString(amount));
}

// Tells the neighbourhood view about a lot that has nobody left on it.
void AnnounceEmptyLot(cITSLotInfo *lot)
{
    const auto message = nhood_ui::NewMessage(kMsgLotEmptied);
    message->SetData1(kLotLeftForCollege);
    message->SetString(new cRZString(*static_cast<const cIGZString *>(lot->GetBaseName())));
    nhood_ui::PostMessage(message);
}

cIGZCursorManager *CursorManager()
{
    auto *const windows = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    return static_cast<cIGZCursorManager *>(windows->GetCursorManager());
}

} // namespace

cTSWinProcSendSimsToCollege::cTSWinProcSendSimsToCollege() {}

cTSWinProcSendSimsToCollege::~cTSWinProcSendSimsToCollege() noexcept {}

bool cTSWinProcSendSimsToCollege::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcSendSimsToCollege::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSendSimsToCollege *>(this);
    AddRef();
    return true;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcSendSimsToCollege::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mBaseScholarship = GetTuning(kTuningBaseScholarship);
    mWindow->GetChildInterface(kAddButton, cIGZWinBtn::kIID, mAddBtn.AsPPVoid());
    mWindow->GetChildInterface(kTakeBackButton, cIGZWinBtn::kIID, mTakeBackBtn.AsPPVoid());
    if (mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), nhood_preview::kPropertiesWindow)) {
        LoadListStyle();
        SetUpList(kAvailableList, mAvailableList);
        SetUpList(kChosenList, mChosenList);
    }
    if (mAvailableList) FillAvailableList();
    ShowPrompt();
    if (mChosenList) {
        mChosenList->ClearRows(true);
        mChosenList->AddSortCriterion(0, true, &CompareRows);
    }
    EnableButton(mAddBtn.Get(), false);
    EnableButton(mTakeBackBtn.Get(), false);
    SetUpNameField();
    if (mAvailableList) {
        mAvailableList->Sort();
        SelectOnly(mAvailableList.Get(), 0);
    }
    ShowScholarships();
    return true;
}

void cTSWinProcSendSimsToCollege::LoadListStyle()
{
    using vacation_ui::LoadPropertyImage;
    LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
    LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
    LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
    LoadPropertyImage(mProperties, "kListBoxIconPlumbob", mPlumbob);
    mColors.Load(mProperties);
    vacation_ui::LoadListFont(mProperties, mFont);
    mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);
}

void cTSWinProcSendSimsToCollege::SetUpList(uint32_t id, cRZAutoRefCount<cITSWinListBox> &list)
{
    if (!SetUpListBox(id, cITSWinListBox::kIid, list.AsPPVoid())) return;
    list->AddColumn(kPlumbobColumnWidth);
    list->AddColumn(static_cast<uint32_t>(list->AsIGZWin()->GetWidth()) - kPlumbobColumnWidth);
}

bool cTSWinProcSendSimsToCollege::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    const vacation_ui::ListStyle style{mFont.Get(),
                                       mRowHeight,
                                       mScrollbarArrows.Get(),
                                       mScrollbarContainer.Get(),
                                       mScrollbarThumb.Get(),
                                       mColors.mSelectedRow};
    return vacation_ui::SetUpListBox(mWindow.Get(), id, style, iid, out);
}

void cTSWinProcSendSimsToCollege::FillAvailableList()
{
    ListStudents();
    mAvailableList->ClearRows(true);
    mAvailableList->AddSortCriterion(0, true, &CompareRows);
    for (const auto &[id, student] : mStudents) AddToAvailable(id);
}

// The window's own text has a place for the name of the main neighbourhood, whose file prefix this one shares.
void cTSWinProcSendSimsToCollege::ShowPrompt()
{
    cRZString format;
    if (!nhood_preview::GetChildCaption(mWindow.Get(), kPrompt, &format)) return;
    cITSGameStateController *const controller = nhood_ui::GameStateController();
    cITSNeighborhoodManager *const neighborhoods = nhood_ui::NeighborhoodManager();
    cITSNeighborhoodInfo *const here = controller && neighborhoods ? controller->GetNeighborhoodInfo() : nullptr;
    if (here == nullptr) return;
    cITSNeighborhoodInfo *const main = As<cITSNeighborhoodInfo>(neighborhoods->GetByName(here->GetFilePrefix()->ToChar()));
    if (main == nullptr) return;

    cRZString prompt;
    prompt.Sprintf(format.ToChar(), main->GetName()->ToChar());
    cRZAutoRefCount<cIGZWinTextEdit> text;
    mWindow->GetChildInterfaceRecursive(kPrompt, cIGZWinTextEdit::kIID, text.AsPPVoid());
    if (text) text->SetText(&prompt, false);
}

void cTSWinProcSendSimsToCollege::SetUpNameField()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterfaceRecursive(kFamilyNameField, cIGZWinGen::kIID, host.AsPPVoid())) return;
    cRZAutoRefCount<cITSWinProcRequiredText> field;
    GZCOM()->GetClassObject(cTSWinProcRequiredText::kClassId, cITSWinProcRequiredText::kIid, field.AsPPVoid());
    if (!field) return;
    host->SetWinProc(static_cast<cIGZWinProc *>(field->AsWinProc()));
    field->SetTarget(this);
}

bool cTSWinProcSendSimsToCollege::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mAddBtn = nullptr;
    mTakeBackBtn = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    mStudents.clear();
    return true;
}

bool cTSWinProcSendSimsToCollege::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == nhood_preview::kKeyEscape) return Cancel();
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcSendSimsToCollege::DoMessage(cGZMessage *message)
{
    if (message->mId != WindowMessage::kCommand || message->mData1 != cITSWinProcRequiredText::kCommandTextChanged) return false;
    auto *const field = reinterpret_cast<cITSWinProcRequiredText *>(message->mData3);
    if (field == nullptr) return false;
    field->GetText(&mFamilyName);
    rzini::TrimBoth(mFamilyName);
    return true;
}

bool cTSWinProcSendSimsToCollege::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == nhood_preview::kCommandButtonClick) return OnButtonClick(window, message);
    if (message->param1 != nhood_preview::kCommandRowSelected) return false;

    // The two lists have one selection between them.
    if (mAvailableList && message->param2 == kAvailableList) {
        const bool isSelected = HasSelection(mAvailableList.Get());
        EnableButton(mAddBtn.Get(), isSelected && mChosenList->GetRowCount() < kMaxStudents);
        if (isSelected) {
            Unselect(mChosenList.Get());
            ShowStudent();
        }
    } else if (mChosenList && message->param2 == kChosenList) {
        const bool isSelected = HasSelection(mChosenList.Get());
        EnableButton(mTakeBackBtn.Get(), isSelected);
        if (isSelected) {
            Unselect(mAvailableList.Get());
            ShowStudent();
        }
    } else {
        return false;
    }
    ShowScholarships();
    return true;
}

bool cTSWinProcSendSimsToCollege::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kAddButton:
        MoveSelected(mAvailableList.Get(), mChosenList.Get());
        return true;
    case kTakeBackButton:
        MoveSelected(mChosenList.Get(), mAvailableList.Get());
        return true;
    case kAcceptButton:
        return Accept();
    case kCancelButton:
        return Cancel();
    default:
        return false;
    }
}

bool cTSWinProcSendSimsToCollege::Accept()
{
    if (!mWindow || !CanSend(true)) return false;
    ServiceCallWithHeld(mWindow.Get(), 1);
    return true;
}

bool cTSWinProcSendSimsToCollege::Cancel()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    return true;
}

bool cTSWinProcSendSimsToCollege::CanSend(bool tellWhyNot)
{
    const bool isAnyChosen = mChosenList->GetRowCount() != 0;
    const bool isNamed = !mFamilyName.IsEmpty();
    const bool isNameGood = isNamed && IsValidLotName(&mFamilyName);
    if (isAnyChosen && isNameGood) return true;

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (!tellWhyNot || toolbar == nullptr) return false;
    const TableText whyNot = !isAnyChosen ? TableText(kCollegeTexts, kNobodyChosenText)
                                          : TableText(kFamilyNameTexts, isNamed ? kBadNameText : kNoNameText, kFamilyNameTextGroup);
    const cRZString noTitle;
    toolbar->ShowDialog(&whyNot.mString, &noTitle, 0, 0, nullptr);
    if (!isNameGood) FocusNameField();
    return false;
}

void cTSWinProcSendSimsToCollege::FocusNameField()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterfaceRecursive(kFamilyNameField, cIGZWinGen::kIID, host.AsPPVoid())) return;
    cRZAutoRefCount<cITSWinProcRequiredText> field;
    if (host->GetWinProcInterface(cITSWinProcRequiredText::kIid, field.AsPPVoid())) field->TakeFocus();
}

// ---- The students ---------------------------------------------------------------------------------------------------

void cTSWinProcSendSimsToCollege::ListStudents()
{
    const uint32_t minimumGrades = GetTuning(kTuningMinimumGrades);
    mStudents.clear();
    cITSGlobals *const globals = TSGlobals();
    if (globals == nullptr) return;
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    ifaces::cITSFamilyManager *const families = globals->GetFamilyManager();
    if (neighbors == nullptr || families == nullptr) return;

    for (int16_t id = neighbors->NextNeighborId(0, 0); id != 0; id = neighbors->NextNeighborId(id, 0)) {
        ifaces::cITSNeighbor *const neighbor = neighbors->GetNeighbor(id, 1);
        cITSObjectSelector *const person = neighbor ? GetPersonData(neighbor) : nullptr;
        // The object table's closed portals are left out, as from the other lists of neighbours (0x7be485).
        if (person == nullptr || person->IsClosedPortal()) continue;
        cITSFamily *const family = GetFamily(families, neighbor);
        if (!IsTeenAtHome(neighbor, family)) continue;
        const bool isTownie = !IsPlayable(neighbor);
        if (!isTownie && (!HasGrades(neighbor, minimumGrades) || OwnsHome(neighbor, family))) continue;
        const bool isGhost = (neighbor->GetAttribute(kAttributeGhostFlags) & kIsGhost) != 0;
        if (isGhost || neighbor->GetAttribute(kAttributeUnlinked) != 0) continue;
        AddStudentInfo(neighbor, isTownie);
    }
}

void cTSWinProcSendSimsToCollege::AddStudentInfo(ifaces::cITSNeighbor *neighbor, bool isTownie)
{
    const cRZAutoRefCount<cITSUIStudentInfo> student(new cTSUIStudentInfo);
    student->SetPersonDataId(neighbor->GetPersonDataId());
    student->SetNeighborId(GetNeighborId(neighbor));
    student->SetIsTownie(isTownie);
    cRZString first, last;
    GetPersonData(neighbor)->CopyCatalogName(&first);
    GetPersonData(neighbor)->CopyCatalogDescription(&last);
    student->SetFirstName(first);
    student->SetLastName(last);
    student->SetFullName(*ui_text::JoinFullName(&first, &last));
    student->SetScholarship(GetScholarship(neighbor));
    mStudents.emplace(student->GetPersonDataId(), student);
}

// What everybody gets, and the amounts of the Sim's scholarship tokens: every second property of each.
int32_t cTSWinProcSendSimsToCollege::GetScholarship(ifaces::cITSNeighbor *neighbor)
{
    auto amount = static_cast<int32_t>(mBaseScholarship);
    auto *const inventory = As<cITSInventory>(TSGlobals()->GetNeighborhood()->GetSimInventory(neighbor->GetId()));
    if (inventory == nullptr) return amount;
    const auto findToken = [inventory](int16_t start) {
        return inventory->FindToken(kScholarshipToken, start, 0, 0xffff, false, 0);
    };
    for (auto token = findToken(0); token != inventory->TokensEnd();
         token = findToken(static_cast<int16_t>(token - inventory->TokensBegin() + 1))) {
        if ((*token)->GetPropertyCount() % 2 != 0) continue;
        const auto end = (*token)->PropertiesEnd();
        for (auto property = (*token)->PropertiesBegin(); property != end; property += 2) amount += property[1];
    }
    return amount;
}

cITSUIStudentInfo *cTSWinProcSendSimsToCollege::FindStudent(uint32_t id)
{
    const auto found = mStudents.find(id);
    return found != mStudents.end() ? found->second.Get() : nullptr;
}

// Makes a family of the chosen Sims, with all they bring along as its money.
bool cTSWinProcSendSimsToCollege::SendStudents()
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    auto *const families = As<cITSFamilyManager>(globals->GetFamilyManager());
    auto *const thumbnails = static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3());
    mNewFamilyId = 0;
    const uint32_t count = mChosenList->GetRowCount();
    if (count == 0) return false;

    CursorManager()->PushAutoCursor(cRZCursorManager::kWait);
    cRZAutoRefCount<cITSFamily> family;
    // ORIGINAL-BUG: the wait cursor stays when this fails. (0x7becda)
    if (!families->CreateFamily(family.AsPPVoid(), 1)) return false;
    family->SetField0C(nhood_ui::kUniversity);
    family->SetName(&mFamilyName);
    mNewFamilyId = family->GetFamilyId();

    std::set<int32_t> oldLots;
    int32_t money = 0;
    for (uint32_t row = 0; row < count; ++row) {
        cITSUIStudentInfo *const student = FindStudent(GetRowKey(mChosenList.Get(), row));
        ifaces::cITSNeighbor *const neighbor = neighbors->GetNeighbor(student->GetNeighborId(), 1);
        cITSFamily *const oldFamily = As<cITSFamily>(families->GetFamily(GetAttribute(neighbor, kAttributeFamily)));
        oldLots.insert(static_cast<int32_t>(oldFamily->GetHomeLot()));
        families->RemoveNeighborFromFamily(neighbor, oldFamily);
        families->AddNeighborToFamily(neighbor, family.Get(), nullptr);
        family->ImportLotIntoGroup1(neighbor->GetPersonDataId());
        money += student->GetScholarship();
    }
    family->SetFunds(money);
    family->SetField70(static_cast<uint32_t>(money));

    for (const int32_t lotNumber : oldLots) {
        cITSFamily *const oldFamily = families->FindFamilyByLot(lotNumber);
        thumbnails->RemoveFamilyThumbnail(oldFamily->GetFamilyId());
        if (oldFamily->CountMembers(kCountSims) != 0) continue;
        if (auto *const lot = static_cast<cITSLotInfo *>(globals->GetNeighborhood()->GetLot(lotNumber))) AnnounceEmptyLot(lot);
    }
    families->RemoveEmptyFamilies();
    CursorManager()->PopAutoCursor();
    return true;
}

// ---- The lists ------------------------------------------------------------------------------------------------------

int8_t __cdecl cTSWinProcSendSimsToCollege::CompareRows(uint32_t dialogA, uint32_t dialogB, uint32_t studentA, uint32_t studentB,
                                                        bool)
{
    if (dialogA == 0 || dialogB == 0) return 0;
    auto *const dialog = reinterpret_cast<cTSWinProcSendSimsToCollege *>(dialogA);
    cITSUIStudentInfo *const a = dialog->FindStudent(studentA);
    cITSUIStudentInfo *const b = dialog->FindStudent(studentB);
    return a && b ? a->Compare(b) : 0;
}

bool cTSWinProcSendSimsToCollege::AddToAvailable(uint32_t id) { return AddStudent(mAvailableList.Get(), id); }

bool cTSWinProcSendSimsToCollege::AddToChosen(uint32_t id) { return AddStudent(mChosenList.Get(), id); }

bool cTSWinProcSendSimsToCollege::AddStudent(cITSWinListBox *list, uint32_t id)
{
    cITSUIStudentInfo *const student = FindStudent(id);
    if (list == nullptr || student == nullptr) return false;
    const auto dialog = reinterpret_cast<uint32_t>(this); // for CompareRows
    if (mPlumbob && !student->IsTownie()) {
        list->AddImageRow(mPlumbob.Get(), dialog, id, true);
    } else {
        const cRZString empty;
        list->AddTextRow(&empty, nullptr, dialog, id);
    }
    list->AddTextCellWithColors(list->GetRowCount() - 1, student->GetFullName(), mColors.mText, nullptr, 0);
    return true;
}

// Moves the selected Sim and selects the next one, or the first of the other list after the last.
bool cTSWinProcSendSimsToCollege::MoveSelected(cITSWinListBox *from, cITSWinListBox *to)
{
    if (!HasSelection(from)) return false;
    const int32_t row = from->GetFirstSelectedRow();
    if (!AddStudent(to, GetRowKey(from, row))) return false;
    from->RemoveRow(row);
    const auto count = static_cast<int32_t>(from->GetRowCount());
    if (count != 0) {
        SelectOnly(from, std::min(row, count - 1));
    } else {
        to->Sort();
        SelectOnly(to, 0);
    }
    return true;
}

// 0 for none.
uint32_t cTSWinProcSendSimsToCollege::GetSelectedStudent()
{
    for (cITSWinListBox *const list : {mAvailableList.Get(), mChosenList.Get()}) {
        if (HasSelection(list)) return GetRowKey(list, list->GetFirstSelectedRow());
    }
    return 0;
}

void cTSWinProcSendSimsToCollege::ShowStudent()
{
    if (!mWindow) return;
    const uint32_t id = GetSelectedStudent();
    cITSUIStudentInfo *const student = FindStudent(id);
    if (auto *const text = static_cast<Window *>(mWindow->GetChildWindowFromIDRecursive(kStudentName))) {
        cRZString nobody;
        text->SetCaption(&nobody);
        if (student) {
            ifaces::cITSNeighbor *const neighbor = TSGlobals()->GetNeighborManager()->GetNeighbor(student->GetNeighborId(), 1);
            cRZString first, last;
            GetPersonData(neighbor)->CopyCatalogName(&first);
            GetPersonData(neighbor)->CopyCatalogDescription(&last);
            text->SetCaption(const_cast<cRZString *>(ui_text::JoinFullName(&first, &last)));
        }
    }
    cRZAutoRefCount<Window> frame;
    if (mWindow->GetChildInterface(kPortraitFrame, cIGZWin::kIid, frame.AsPPVoid())) frame->Hide();
    if (student) vacation_ui::ShowPortrait(mWindow.Get(), id);
}

void cTSWinProcSendSimsToCollege::ShowScholarships()
{
    if (!mWindow) return;
    cITSUIStudentInfo *const selected = FindStudent(GetSelectedStudent());
    ShowMoney(mWindow.Get(), kStudentScholarship, selected ? selected->GetScholarship() : 0);

    int32_t total = 0;
    const uint32_t count = mChosenList ? mChosenList->GetRowCount() : 0;
    for (uint32_t row = 0; row < count; ++row) total += FindStudent(GetRowKey(mChosenList.Get(), row))->GetScholarship();
    ShowMoney(mWindow.Get(), kTotalScholarship, total);
}

// ---- cITSWinProcSendSimsToCollege -----------------------------------------------------------------------------------

bool cTSWinProcSendSimsToCollege::ShowModal()
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, controls.AsOut(), true)) return false;
    const auto host = nhood_ui::TakeDialogWindow(controls.Get());
    if (!host || !host->SetWinProc(this)) return false;

    bool accepted = false;
    const nhood_ui::WindowManagerRef windowManager;
    if (mWindow && windowManager) {
        vacation_ui::CenterInMainWindow(windowManager.Get(), mWindow.Get());
        accepted = windowManager->DoModal(mWindow.Get()) != 0;
        if (accepted && SendStudents()) AnnounceNewFamily();
    }
    host->SetWinProc(nullptr);
    return accepted;
}

void cTSWinProcSendSimsToCollege::AnnounceNewFamily()
{
    cITSNeighborhoodInfo *const here = nhood_ui::GameStateController()->GetNeighborhoodInfo();
    if (here == nullptr) return;
    if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
        const bool isUniversity = here->GetKind() == nhood_ui::kUniversity;
        const TableText format(kCollegeTexts, isUniversity ? kFamilyArrivedAtCollegeText : kFamilyArrivedText);
        cRZString text;
        text.Sprintf(format.mString.ToChar(), here->GetName()->ToChar());
        toolbar->ShowDialog(&text, toolbar->GetGameTitle(), 0, 0, nullptr);
    }
    const auto message = nhood_ui::NewMessage(kMsgFamilyCreated);
    message->SetData1(mNewFamilyId);
    nhood_ui::PostMessage(message);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSendSimsToCollegeAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSWinProcSendSimsToCollege *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcSendSimsToCollege::~cTSWinProcSendSimsToCollege();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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

bool __fastcall Adapters::ShowModal(cITSWinProcSendSimsToCollege *face) { return static_cast<Self *>(face)->Self::ShowModal(); }

bool __fastcall Adapters::DoMessage(cIGZMessageTarget *face, void *, cGZMessage *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
