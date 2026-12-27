// cTSWinProcCASSimChooserHead (src/ui/cTSWinProcCASSimChooserHead.h). Built /O1 as the game's.
#include "ui/cTSWinProcCASSimChooserHead.h"

#include "cas/cTSSimOutfitData.h" // OutfitSpecies
#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZUnknownList.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ui/UINameText.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCASSimChooserHead_vftable=??_7cTSWinProcCASSimChooserHead@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCASSimChooserHead_face_vftable=??_7cTSWinProcCASSimChooserHead@@6BcITSWinProcCASSimChooserHead@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCASSimChooserHead_msg_vftable=??_7cTSWinProcCASSimChooserHead@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcCASSimChooserHead_Constructor=??0cTSWinProcCASSimChooserHead@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCASSimChooserHead_Destructor=??1cTSWinProcCASSimChooserHead@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kCommandButtonClick = 0x287259f6; // param2 the button, param3 whether it is on now

// The head's windows.
constexpr uint32_t kSimButton = 4;       // the Sim's picture
constexpr uint32_t kNewSimButton = 5;    // the plus
constexpr uint32_t kPicture = 0x1000;
constexpr uint32_t kSimMenu = 0xade6b8f0;
constexpr uint32_t kNewSimMenu = 0x2de6b57c;
// The Sim's menu; the edit button is another for each species.
constexpr uint32_t kEditHumanButton = 0xede6b942;
constexpr uint32_t kEditDogButton = 0xede6b943;
constexpr uint32_t kEditCatButton = 0xede6b944;
constexpr uint32_t kDeleteButton = 0x0de6b957;
// The new Sim's menu.
constexpr uint32_t kNewHumanButton = 0xcde6b91f;
constexpr uint32_t kNewDogButton = 0xb101b6e6;
constexpr uint32_t kNewCatButton = 0xf101b722;
constexpr uint32_t kMakeBabyButton = 0xede6b92f;

// The tooltips, with a place for the Sim's name: entry 0x10 of each table.
constexpr uint32_t kTexts = 0x7f549c7f;
constexpr uint16_t kEditTooltip = 0x80, kDeleteTooltip = 0x83;
constexpr uint16_t kTooltipEntry = 0x10;

constexpr uint32_t kUniversity = 2; // cITSNeighborhoodInfo::GetKind

cRZString Tooltip(uint16_t table, const cRZString &name)
{
    cTSString format;
    format.Construct(table, kTooltipEntry, kTexts, cTSString::kStringTableType);
    cRZString text;
    text.Sprintf(format.mString.ToChar(), name.ToChar());
    return text;
}

// 0 without a Sim.
uint32_t ObjectIdOf(cITSPerson *person)
{
    return person ? uint32_t(int16_t(person->GetSimObject()->GetObjectId())) : 0;
}

bool IsInUniversity()
{
    auto *const gameState = As<cITSGameStateController>(TSGlobals()->GetGameStateController());
    return gameState->GetNeighborhoodInfo()->GetKind() == kUniversity;
}

} // namespace

cTSWinProcCASSimChooserHead::cTSWinProcCASSimChooserHead()
{
    mMessageIds.insert(cTSWinProcThumbnail::kMsgObjectChanged);
    mMessageIds.insert(kMsgHeadPicked);
}

cTSWinProcCASSimChooserHead::~cTSWinProcCASSimChooserHead() noexcept {}

cITSWinProcCASSimChooserHead *__cdecl cTSWinProcCASSimChooserHead::Create()
{
    return new (std::nothrow) cTSWinProcCASSimChooserHead;
}

bool cTSWinProcCASSimChooserHead::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else if (riid == cITSWinProcSimChooserThumbnail::kIid || riid == cITSWinProcCASSimChooserHead::kIid) {
        *ppv = static_cast<cITSWinProcCASSimChooserHead *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcCASSimChooserHead::OnGenMessage5(Window *window, WindowMessage *)
{
    mMessageIds.AddNotifications(this, nullptr);
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kSimButton, cIGZWinBtn::kIID, mButton.AsPPVoid());

    mThumbnail = new (std::nothrow) cTSWinProcThumbnail;
    if (mThumbnail && mThumbnail->AttachToChild(As<::cIGZWin>(mWindow.Get()), kPicture)) {
        mThumbnail->SetUseSmallIcon(true);
        mThumbnail->SetUsesCache(true);
    }
    if (cITSGlobals *const globals = TSGlobals()) mBridge = static_cast<cITSUIBridge *>(globals->GetUIBridge());
    SetSim(mPerson.Get());
    return true;
}

bool cTSWinProcCASSimChooserHead::OnGenMessage6(Window *, WindowMessage *)
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mWindow = nullptr;
    mButton = nullptr;
    mThumbnail = nullptr;
    mPerson = nullptr;
    return true;
}

bool cTSWinProcCASSimChooserHead::OnCommand(Window *window, WindowMessage *message)
{
    return uint32_t(message->param1) == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcCASSimChooserHead::OnButtonClick(Window *window, WindowMessage *message)
{
    uint32_t button = uint32_t(message->param2);
    // At university there is nothing to choose: the plus is a new young adult.
    if (button == kNewSimButton && IsInUniversity()) button = kNewHumanButton;

    switch (button) {
    case kSimButton:
        mSelected = message->param3 != 0;
        SetChildFlagNotify(mWindow.Get(), kSimMenu, mSelected, false);
        if (mSelected) AnnouncePicked();
        return true;
    case kNewSimButton:
        mSelected = message->param3 != 0;
        SetChildFlagNotify(mWindow.Get(), kNewSimMenu, mSelected, false);
        if (mSelected) {
            AnnouncePicked();
            OfferNewSims();
        }
        return true;
    case kEditHumanButton:
    case kEditDogButton:
    case kEditCatButton: SendCommand(window, kCommandEditSim); return true;
    case kDeleteButton: SendCommand(window, kCommandDeleteSim); return true;
    case kNewHumanButton: SendCommand(window, kCommandNewSim); return true;
    case kNewDogButton: SendCommand(window, kCommandNewDog); return true;
    case kNewCatButton: SendCommand(window, kCommandNewCat); return true;
    case kMakeBabyButton: SendCommand(window, kCommandMakeBaby); return true;
    default: return false;
    }
}

void cTSWinProcCASSimChooserHead::SendCommand(Window *window, uint32_t command)
{
    auto *const parent = As<Window>(window->GetParent());
    PostWindowMessageWords(As<::cIGZWin>(parent), WindowMessage::kCommand, command, mGuid, parent->GetID());
    ShowMenu(false);
}

void cTSWinProcCASSimChooserHead::AnnouncePicked()
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMsgHeadPicked);
    message->SetData1(ObjectIdOf(mPerson.Get()));
    message->SetData2(1);
    message->SetData3(mPerson ? uint32_t(int16_t(mPerson->GetSimRow())) : 0);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

// Enables what the family has room for in the new Sim's menu. A baby needs a grown man and a grown woman.
void cTSWinProcCASSimChooserHead::OfferNewSims()
{
    const cRZAutoRefCount<cRZUnknownList> family(new cRZUnknownList);
    mBridge->ListFamilyOnLot(family.Get());

    bool hasMan = false, hasWoman = false;
    uint32_t humans = 0, pets = 0;
    const uint32_t count = family->Size();
    for (uint32_t i = 0; i < count; ++i) {
        cRZAutoRefCount<cITSPerson> person;
        family->GetItem(i, cITSPerson::kIid, person.AsPPVoid());
        if (!person) continue;
        const bool canBeParent = person->IsAdult() && !person->IsYoungAdult();
        hasMan |= canBeParent && person->IsMale();
        hasWoman |= canBeParent && person->IsFemale();
        ++(person->IsHuman() ? humans : pets);
    }

    SetWindowEnabled(mWindow.Get(), kMakeBabyButton, count > 1 && hasMan && hasWoman);
    SetWindowEnabled(mWindow.Get(), kNewHumanButton, humans < kMaxHumans);
    SetWindowEnabled(mWindow.Get(), kNewDogButton, pets < kMaxPets);
    SetWindowEnabled(mWindow.Get(), kNewCatButton, pets < kMaxPets);
}

// ---- cITSWinProcCASSimChooserHead -----------------------------------------------------------------------------------

void cTSWinProcCASSimChooserHead::SetSim(cITSPerson *person)
{
    mPerson = person;
    mGuid = 0;
    if (!mWindow) return;

    if (person) {
        cITSObjectSelector *const info = person->GetSimObject()->GetObjectInfo();
        mGuid = info->GetGUID();
        if (mButton) SetTooltips(info);
    }
    SetChildFlagNotify(mWindow.Get(), kSimButton, person != nullptr, false);
    SetChildFlagNotify(mWindow.Get(), kNewSimButton, person == nullptr, false);
    if (person) ChooseEditButton();
    if (mThumbnail) mThumbnail->SetImageKey(person);
    SetSelected(false);
}

void cTSWinProcCASSimChooserHead::SetTooltips(cITSObjectSelector *info)
{
    cRZString first;
    if (!info->CopyCatalogName(&first)) return;
    cRZString last; // a character's catalog description is its last name
    info->CopyCatalogDescription(&last);
    const cRZString name(*ui_text::JoinFullName(&first, &last));

    const cRZString edit = Tooltip(kEditTooltip, name);
    mButton->SetTooltip(&edit);
    for (const uint32_t button : {kEditHumanButton, kEditDogButton, kEditCatButton}) SetTooltip(button, edit);
    SetTooltip(kDeleteButton, Tooltip(kDeleteTooltip, name));
}

void cTSWinProcCASSimChooserHead::SetTooltip(uint32_t buttonId, const cRZString &text)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (mWindow->GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid())) button->SetTooltip(&text);
}

// Shows the edit button of the Sim's species.
void cTSWinProcCASSimChooserHead::ChooseEditButton()
{
    uint32_t shown = kEditHumanButton;
    switch (mPerson->BodyKind()) {
    case nTSCASCore::kSpeciesLargeDog:
    case nTSCASCore::kSpeciesSmallDog: shown = kEditDogButton; break;
    case nTSCASCore::kSpeciesCat: shown = kEditCatButton; break;
    }
    for (const uint32_t button : {kEditDogButton, kEditCatButton, kEditHumanButton})
        SetChildFlagNotify(mWindow.Get(), button, button == shown, false);
}

void cTSWinProcCASSimChooserHead::SetSelected(bool selected)
{
    mSelected = selected;
    if (!mWindow || !mButton) return;
    if (selected) {
        if (mGuid == 0) return;
        mButton->SetOn();
        FindChildAndSetEnabled(mWindow.Get(), kNewSimButton, true);
    } else {
        mButton->SetOff();
        FindChildAndSetEnabled(mWindow.Get(), kNewSimButton, false);
        SetChildFlagNotify(mWindow.Get(), kSimMenu, false, false);
        SetChildFlagNotify(mWindow.Get(), kNewSimMenu, false, false);
    }
}

void cTSWinProcCASSimChooserHead::ShowMenu(bool show)
{
    if (!mWindow) return;
    SetChildFlagNotify(mWindow.Get(), kSimMenu, show && mPerson, false);
    SetChildFlagNotify(mWindow.Get(), kNewSimMenu, show && !mPerson, false);
    SetSelected(false);
}

// ---- cIGZMessageTarget2 ---------------------------------------------------------------------------------------------

bool cTSWinProcCASSimChooserHead::DoMessage(void *message)
{
    if (message == nullptr) return false;
    cRZAutoRefCount<cIGZMessage2Standard> heard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, heard.AsPPVoid())) return false;

    switch (heard->GetType()) {
    case cTSWinProcThumbnail::kMsgObjectChanged:
        if (mPerson) {
            cITSObjectSelector *const info = mPerson->GetSimObject()->GetObjectInfo();
            if (info && heard->GetData1() == cTSWinProcThumbnail::kDirtyKindPrimary &&
                heard->GetData2() == uint32_t(info->GetGUID()))
                SetSim(mPerson.Get());
        }
        return true;
    case kMsgHeadPicked:
        if (heard->GetData2() != 0) SetSelected(heard->GetData1() == ObjectIdOf(mPerson.Get()));
        return false;
    default: return false;
    }
}

// ---- The hooks' entry points ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcCASSimChooserHeadAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) operator delete(self, sizeof(Self));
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
void __fastcall Adapters::SetSim(Face *face, void *, cITSPerson *person)
{
    static_cast<Self *>(face)->Self::SetSim(person);
}
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
void __fastcall Adapters::ShowMenu(Face *face, void *, bool show) { static_cast<Self *>(face)->Self::ShowMenu(show); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
