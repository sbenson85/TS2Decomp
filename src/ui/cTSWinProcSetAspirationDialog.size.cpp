// cTSWinProcSetAspirationDialog and its attraction boxes (src/ui/cTSWinProcSetAspirationDialog.h). Built /O1 as the
// game's.
#include "ui/cTSWinProcSetAspirationDialog.h"

#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesE.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ts/cTSWantSimulator.h"
#include "ui/GZWinHelpers.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcSelectTurnOnOffDialog.h"
#include "ui/cTSWinProcThumbnail.h"
#include "ui/cTSWinProcWantsCatalog.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetAspirationDialog_vftable=??_7cTSWinProcSetAspirationDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetAspirationDialog_face_vftable=??_7cTSWinProcSetAspirationDialog@@6BcITSWinProcSetAspirationDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetAspirationDialog_object_vftable=??_7cTSWinProcSetAspirationDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTurnOnOffThumbnail_vftable=??_7cTSWinProcTurnOnOffThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcSetAspirationDialog_Constructor=??0cTSWinProcSetAspirationDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSetAspirationDialog_Destructor=??1cTSWinProcSetAspirationDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTurnOnOffThumbnail_Constructor=??0cTSWinProcTurnOnOffThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTurnOnOffThumbnail_Destructor=??1cTSWinProcTurnOnOffThumbnail@@UAE@XZ")

using Window = ifaces::cIGZWin;
using WindowRef = cRZAutoRefCount<Window>;
using Person = ifaces::cITSPerson;

namespace {

constexpr uint32_t kWinFlagEnabled = 2;
constexpr uint32_t kWinFlagCenter = 0x2000;

// Windows of the script.
constexpr uint32_t kPanelWindow = 0x0da39a45;
constexpr uint32_t kNameWindow = 0x2d9b8e78;
constexpr uint32_t kPortraitWindow = 0x2d9c8c9e;
constexpr uint32_t kWantsWindow = 0xcda395bb;
constexpr uint32_t kTitleText = 0x4d9b8e8f;
constexpr uint32_t kDescriptionText = 0xcda394ca;
constexpr uint32_t kPanelBackground = 1;
constexpr uint32_t kAttractionWindows[] = {0x8001, 0x9001, 0xa001};

constexpr uint32_t kIconImageGroup = 0x499db772;
constexpr uint32_t kBufferClassId = 0xc470d325; // cGZBuffer
constexpr uint32_t kLockForWriting = 0x8010;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kAspirationTexts = 0x91;
constexpr uint16_t kNamePrompts = 0xc9;

// Person data words.
constexpr uint32_t kDataAspiration = 0x2e;
constexpr uint32_t kDataGender = 0x41;
constexpr uint32_t kDataZodiacSign = 0x46;
constexpr uint16_t kFemale = 1;

constexpr uint32_t kSecondaryAspirationToken = 0x53d08989;
constexpr uint32_t kMessagePersonChanged = 0x93; // data1 the Sim's object id, data3 its neighbour id

// The parameters of the dialog primitive (SimAntics opcode 0x24), as far as Bind reads them.
struct DialogParameters {
    uint8_t mNotRead0[9];
    uint8_t mKind; // +0x09: which dialog
};
constexpr uint8_t kAttractionsOnly = 0x22;

// A text of a string table, destroyed at the end of its scope as cRZString's.
struct TableText {
    union {
        cTSString value;
    };
    TableText(uint16_t table, uint16_t entry, uint32_t group)
    {
        value.Construct(table, entry, group, cTSString::kStringTableType);
    }
    ~TableText() { value.Destruct(); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
};

cRZString LoadText(uint16_t table, uint16_t entry)
{
    const TableText text(table, entry, kTextGroup);
    return text.value.mString;
}

// The person whose attractions and changes the interface follows, as the UI bridge knows it.
class cISelectedPersonSource : public padslots::PadAfter<cIGZUnknown, 6> {
public:
    virtual Person *GetSelectedPerson() = 0; // slot 9
};

cITSAttractionManager *AttractionManager()
{
    return static_cast<cITSAttractionManager *>(TSGlobals()->GetAttractionManager());
}

Window *ParentOf(Window *window) { return static_cast<Window *>(window->GetParent()); }

// Tells the game the selected Sim changed: the interface reads it again.
void AnnounceSelectedPerson()
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessagePersonChanged);
    int16_t objectId = 0;
    int16_t neighborId = 0;
    if (Person *const person = As<cISelectedPersonSource>(TSGlobals()->GetUIBridge())->GetSelectedPerson()) {
        objectId = static_cast<int16_t>(person->GetSimObject()->GetObjectId());
        neighborId = static_cast<int16_t>(person->GetSimRow());
    }
    message->SetData1(static_cast<uint32_t>(objectId));
    message->SetData2(1);
    message->SetData3(static_cast<uint32_t>(neighborId));
    static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

} // namespace

void __cdecl RemoveSecondaryAspiration(Person *person)
{
    auto *const inventory = As<cITSInventory>(person->GetSimInventory());
    const cITSInventory::Iterator found =
        inventory->FindToken(kSecondaryAspirationToken, 0, 0, 0xffff, false, 0);
    if (found == inventory->TokensEnd()) return;
    const cRZAutoRefCount<cITSInventoryToken> token(*found);
    const uint16_t secondary = token->GetProperty(0);
    const uint16_t aspirations = person->GetPersonData(kDataAspiration, 1);
    token->SetProperty(0, -1);
    person->SetPersonData(kDataAspiration, static_cast<uint16_t>(aspirations ^ secondary), 1);
}

bool __cdecl SetSecondaryAspiration(Person *person, uint16_t bit)
{
    const auto secondary = static_cast<int16_t>(bit);
    auto *const inventory = As<cITSInventory>(person->GetSimInventory());
    const cITSInventory::Iterator found = inventory->FindToken(kSecondaryAspirationToken, 0, 0, 0xffff, false, 0);
    if (found != inventory->TokensEnd()) {
        const cRZAutoRefCount<cITSInventoryToken> token(*found);
        return token->SetProperty(0, secondary);
    }
    const int32_t index = inventory->CreateToken(kSecondaryAspirationToken, 0, 0);
    const cRZAutoRefCount<cITSInventoryToken> token(inventory->GetTokenAt(static_cast<int16_t>(index)));
    if (!token) return false;
    token->AddProperty(secondary);
    return true;
}

// ---- The attraction boxes -------------------------------------------------------------------------------------------

cTSWinProcTurnOnOffThumbnail::cTSWinProcTurnOnOffThumbnail() {}

cTSWinProcTurnOnOffThumbnail::~cTSWinProcTurnOnOffThumbnail() noexcept {}

bool cTSWinProcTurnOnOffThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kIid) {
        *ppv = this;
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcTurnOnOffThumbnail::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mButtonId = mWindow->GetID() + 1;
    mIconId = mWindow->GetID() + 2;
    mWindow->GetChildInterfaceRecursive(mIconId, cIGZWinBitmap::kIID, mIcon.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(mButtonId, cIGZWinBtn::kIID, mButton.AsPPVoid());
    if (!mIcon) return true;

    // The icon shows a copy of the script's image from here on, so that SetAttraction can draw into it.
    cRZAutoRefCount<cIGZBuffer> copy;
    GZCOM()->GetClassObject(kBufferClassId, cIGZBuffer::kIid, copy.AsPPVoid());
    mIconImage = copy;
    cRZAutoRefCount<cIGZBuffer> image;
    mIcon->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
    const cGZRect bounds = image->GetBounds();
    const cGZColorType color = image->GetNativeColorType();
    copy->Init(bounds.right - bounds.left, bounds.bottom - bounds.top, color.format, color.bits);
    copy->Lock(kLockForWriting);
    copy->Blt(image.Get(), &bounds, &bounds, nullptr);
    copy->Unlock(kLockForWriting);
    mIcon->SetImage(reinterpret_cast<cIGZLegacyImage *>(copy.Get()));
    return true;
}

bool cTSWinProcTurnOnOffThumbnail::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mIcon = nullptr;
    mIconImage = nullptr;
    mButton = nullptr;
    return true;
}

bool cTSWinProcTurnOnOffThumbnail::OnCommand(Window *, WindowMessage *message)
{
    if (message->param1 != kCommandButtonClick) return false;
    SetButtonOn(true);
    const uint32_t windowId = mWindow->GetID();
    PostWindowMessageWords(As<::cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kCommandPickAttraction, mIndex,
                           windowId);
    return true;
}

void cTSWinProcTurnOnOffThumbnail::SetAttraction(const cTSAttraction *attraction)
{
    if (!mWindow) return;
    if (attraction == nullptr) {
        mAttraction = kNoAttraction;
        if (mIcon) {
            static_cast<Window *>(mIcon->GetWindow())->Hide();
            static_cast<Window *>(mIcon->GetWindow())->Invalidate();
        }
        return;
    }

    mAttraction = static_cast<int32_t>(attraction->mIndex);
    if (mButton) {
        const TableText name(attraction->mNameTable, attraction->mNameString, attraction->mNameGroup);
        mButton->SetTooltip(&name.value.mString);
    }
    if (!mIcon || !mIconImage) return;
    cRZAutoRefCount<cIGZBuffer> image;
    ui_image::LoadUIImageResource(attraction->mIcon, cIGZBuffer::kIid, image.AsPPVoid(), kIconImageGroup);
    if (image) {
        ui_image::ResampleBuffer(mIconImage.Get(), image.Get(), 0);
        mIcon->SetImage(reinterpret_cast<cIGZLegacyImage *>(mIconImage.Get()));
        static_cast<Window *>(mIcon->GetWindow())->SetVisible(1);
    } else {
        static_cast<Window *>(mIcon->GetWindow())->Hide();
    }
    static_cast<Window *>(mIcon->GetWindow())->Invalidate();
}

void cTSWinProcTurnOnOffThumbnail::SetButtonOn(bool on)
{
    if (!mButton) return;
    if (on) {
        mButton->SetOn();
    } else {
        mButton->SetOff();
    }
}

// ---- The dialog -----------------------------------------------------------------------------------------------------

cTSWinProcSetAspirationDialog::cTSWinProcSetAspirationDialog() {}

cTSWinProcSetAspirationDialog::~cTSWinProcSetAspirationDialog() noexcept {}

cITSWinProcSetAspirationDialog *__cdecl cTSWinProcSetAspirationDialog::Create()
{
    return new cTSWinProcSetAspirationDialog;
}

bool cTSWinProcSetAspirationDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcSetAspirationDialog::kIid) {
        *ppv = static_cast<cITSWinProcSetAspirationDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// The Sim as it is on the running lot; null when it is not there.
Person *cTSWinProcSetAspirationDialog::FindPerson()
{
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    if (!mNeighbor || objects == nullptr) return nullptr;
    return As<Person>(objects->FindObjectByHandle(mNeighbor->GetPersonDataId()));
}

// ---- Filling the window ---------------------------------------------------------------------------------------------

bool cTSWinProcSetAspirationDialog::OnGenMessage5(Window *window, WindowMessage *message)
{
    const bool taken = cRZWinProc4::OnGenMessage5(window, message);
    mWindow = window;
    if (!mWindow) return taken;

    mWindow->SetFlag(kWinFlagCenter, 1);
    mWindow->GetChildInterfaceRecursive(kButtonAccept, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPanelWindow, ::cIGZWin::kIid, mPanel.AsPPVoid());
    CreateAttractionBoxes(message);
    LoadAttractions();
    if (mNeighbor) {
        LoadAspiration();
        ShowName();
        CreatePortrait();
    } else {
        mAspiration = aspiration::kNone;
    }

    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    mTimer = timer;
    mPanelLeft.mSteps = 4;
    mPanelLeft.mMinChangeSq = 1.0f;
    mPanelLeft.mMinChange = 1.0f;
    mPanelLeft.Snap(0.0f);

    CreateWants();
    if (mPanel) {
        const int32_t wantsBottom = mWants->GetWindow()->GetBottom();
        mPanelMargin = mPanel->GetHeight() - wantsBottom;
    }
    SelectAspirationButton();
    UpdateAcceptButton();
    return taken;
}

void cTSWinProcSetAspirationDialog::CreateAttractionBoxes(WindowMessage *message)
{
    for (uint32_t i = 0; i < kAttractionCount; ++i) {
        WindowRef boxWindow;
        if (!mWindow->GetChildInterfaceRecursive(kAttractionWindows[i], ::cIGZWin::kIid, boxWindow.AsPPVoid())) continue;
        mAttractions[i] = new cTSWinProcTurnOnOffThumbnail;
        mAttractions[i]->OnGenMessage5(boxWindow.Get(), message);
        mAttractions[i]->SetIndex(i);
    }
}

// The primary aspiration is what is left of the Sim's without the secondary one.
void cTSWinProcSetAspirationDialog::LoadAspiration()
{
    constexpr uint32_t kNoToken = static_cast<uint32_t>(-1);
    if (Person *const person = FindPerson()) {
        mAspiration = static_cast<uint32_t>(static_cast<int16_t>(person->GetPersonData(kDataAspiration, 1)));
        mSecondaryAspiration = static_cast<uint32_t>(static_cast<int32_t>(WantGetSecondaryAspiration(person)));
    } else {
        // ORIGINAL-BUG: the secondary aspiration is left as the constructor left it, which the original's does not
        // initialise; ours is none.
        mAspiration = static_cast<uint32_t>(static_cast<int16_t>(mNeighbor->GetAttribute(kDataAspiration)));
    }
    if (mSecondaryAspiration == kNoToken) mSecondaryAspiration = aspiration::kNone;
    mAspiration ^= mSecondaryAspiration;
}

void cTSWinProcSetAspirationDialog::ShowName()
{
    auto *const label = static_cast<Window *>(mWindow->GetChildWindowFromIDRecursive(kNameWindow));
    if (label == nullptr) return;
    const bool growingUp = mNeighbor->GetAttribute(kDataAspiration) == aspiration::kGrowUp;
    const bool female = mNeighbor->GetAttribute(kDataGender) == kFemale;
    const cRZString prompt = growingUp ? LoadText(kAspirationTexts, female ? 0x15 : 0x14)
                                       : LoadText(kNamePrompts, female ? 2 : 1);
    cRZString first;
    cRZString last;
    As<cITSObjectSelector>(mNeighbor->GetPersonData())->CopyCatalogName(&first);
    As<cITSObjectSelector>(mNeighbor->GetPersonData())->CopyCatalogDescription(&last);
    const cRZString fullName = *ui_text::JoinFullName(&first, &last);
    cRZString caption;
    caption.Sprintf(prompt.ToChar(), fullName.ToChar());
    label->SetCaption(&caption);
}

void cTSWinProcSetAspirationDialog::CreatePortrait()
{
    mPortrait = new cTSWinProcThumbnail;
    if (!mPortrait->AttachToChild(As<::cIGZWin>(mWindow.Get()), kPortraitWindow)) return;
    mPortrait->SetUseSmallIcon(false);
    mPortrait->SetObjectInfo(As<cITSObjectSelector>(mNeighbor->GetPersonData()));
}

void cTSWinProcSetAspirationDialog::CreateWants()
{
    mWants = new cTSWinProcWantsCatalog;
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!mWindow->GetChildInterfaceRecursive(kWantsWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) return;
    cRZAutoRefCount<cIGZWinProc> winProc;
    if (mWants->QueryInterface(cIGZWinProc::kIid, winProc.AsPPVoid())) host->SetWinProc(winProc.Get());
}

// An aspiration that has a button: growing up and grilled cheese cannot be chosen.
void cTSWinProcSetAspirationDialog::SelectAspirationButton()
{
    uint32_t buttonId;
    switch (mAspiration) {
    case aspiration::kRomance: buttonId = kFirstAspirationButton; break;
    case aspiration::kFamily: buttonId = kFirstAspirationButton + 1; break;
    case aspiration::kFortune: buttonId = kFirstAspirationButton + 2; break;
    case aspiration::kPopularity: buttonId = kFirstAspirationButton + 4; break;
    case aspiration::kKnowledge: buttonId = kFirstAspirationButton + 5; break;
    case aspiration::kPleasure: buttonId = kFirstAspirationButton + 7; break;
    default: return;
    }
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mWindow->GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    button->SetOnState(1);
    ShowAspiration();
}

void cTSWinProcSetAspirationDialog::LoadAttractions()
{
    if (TSGlobals() == nullptr || !mNeighbor || AttractionManager() == nullptr) return;
    Person *const person = FindPerson();
    if (person == nullptr) return;

    cITSAttractionManager *const manager = AttractionManager();
    cTSAttractionPtrVector turnOns;
    cTSAttractionPtrVector turnOffs;
    for (const uint32_t word : {kTurnOns1, kTurnOns2, kTurnOns3})
        manager->GetFlaggedAttractions(word, person->GetPersonData(word, 1), &turnOns);
    for (const uint32_t word : {kTurnOffs1, kTurnOffs2, kTurnOffs3})
        manager->GetFlaggedAttractions(word, person->GetPersonData(word, 1), &turnOffs);

    for (size_t i = 0; i < kAttractionCount; ++i) {
        const cTSAttractionPtrVector &from = i < kTurnOnCount ? turnOns : turnOffs;
        const size_t place = i < kTurnOnCount ? i : i - kTurnOnCount;
        if (mAttractions[i]) mAttractions[i]->SetAttraction(place < from.size() ? from[place] : nullptr);
    }
}

void cTSWinProcSetAspirationDialog::ShowAspiration()
{
    struct Texts {
        uint32_t aspiration;
        uint16_t title;
        uint16_t description;
    };
    static constexpr Texts kTexts[] = {
        {aspiration::kRomance, 0xd, 6},    {aspiration::kFamily, 9, 1},     {aspiration::kFortune, 0xb, 3},
        {aspiration::kPopularity, 0xa, 2}, {aspiration::kKnowledge, 0xc, 4}, {aspiration::kGrowUp, 0xe, 7},
        {aspiration::kPleasure, 0x28, 0x2a},
    };
    if (!mPanel) return;

    cRZString title;
    cRZString description;
    for (const Texts &texts : kTexts) {
        if (texts.aspiration != mAspiration) continue;
        title.mString = LoadText(kAspirationTexts, texts.title).mString;
        description.mString = LoadText(kAspirationTexts, texts.description).mString;
    }

    // One under the other: the title, the description, the wants.
    int32_t bottom = 0;
    if (auto *const label = static_cast<Window *>(mPanel->GetChildWindowFromIDRecursive(kTitleText))) {
        label->SetCaption(&title);
        bottom = label->GetBottom();
    }
    cRZAutoRefCount<cIGZWinText> text;
    if (mPanel->GetChildInterfaceRecursive(kDescriptionText, cIGZWinText::kIID, text.AsPPVoid())) {
        text->GetWindow()->MoveTo(text->GetWindow()->GetLeft(), bottom);
        text->SetCaption(&description);
        text->SizeToText(false, false);
        bottom = text->GetWindow()->GetBottom();
    }
    if (mWants) {
        mWants->GetWindow()->MoveTo(mWants->GetWindow()->GetLeft(), bottom);
        mWants->ShowAspiration(mAspiration);
        bottom = mWants->GetWindow()->GetBottom();
    }

    mPanel->SetHeight(mPanelMargin + bottom);
    if (auto *const background = static_cast<Window *>(mPanel->GetChildWindowFromID(kPanelBackground)))
        background->SetHeight(mPanel->GetHeight());
    Window *const parent = ParentOf(mPanel.Get());
    const int32_t height = std::max(mPanel->GetBottom(), parent->GetHeight());
    parent->SetSize(parent->GetWidth(), height);
}

bool cTSWinProcSetAspirationDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mAcceptButton = nullptr;
    mNeighbor = nullptr;
    mTimer = nullptr;
    mPanel = nullptr;
    mPortrait = nullptr;
    mWants = nullptr;
    for (auto &box : mAttractions) box = nullptr;
    return true;
}

// ---- The player's choices -------------------------------------------------------------------------------------------

bool cTSWinProcSetAspirationDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    if (message->param1 == cTSWinProcTurnOnOffThumbnail::kCommandPickAttraction)
        return PickAttraction(static_cast<int32_t>(message->param2));
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcSetAspirationDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t id = message->param2;
    switch (id) {
    case kButtonFirstTurnOn: return PickAttraction(0);
    case kButtonSecondTurnOn: return PickAttraction(1);
    case kButtonTurnOff: return PickAttraction(2);
    case kButtonAccept: return AcceptChoices();
    case kButtonCancel: return CancelChoices();
    default: break;
    }

    constexpr uint32_t kAspirationButtons = 0xcdc0000;
    if ((id & kAspirationButtons) != kAspirationButtons) return false;
    if (mNeighbor) {
        const uint32_t chosen = 1u << ((id - 1) & 31);
        if (chosen == mAspiration) {
            mPanelMove = mPanelMove == kPanelOut ? kPanelIn : kPanelOut;
        } else {
            mAspiration = chosen;
            mNeighbor->SetAttribute(kDataAspiration, static_cast<uint16_t>(chosen));
            mPanelMove = kPanelNewAspiration;
        }
        UpdateAcceptButton();
    }
    GZWinEnableOnlyInRange(mWindow.Get(), kFirstAspirationButton, kAspirationButtonCount, id);
    return false;
}

bool cTSWinProcSetAspirationDialog::PickAttraction(int32_t index)
{
    if (TSGlobals() == nullptr || !mNeighbor || AttractionManager() == nullptr) return true;
    if (FindPerson() == nullptr) return true;

    cITSAttractionManager *const manager = AttractionManager();
    const int32_t current = mAttractions[index]->GetAttraction();
    const cRZAutoRefCount<cTSWinProcSelectTurnOnOffDialog> picker(new cTSWinProcSelectTurnOnOffDialog);
    cTSWinProcSelectTurnOnOffDialog::Taken taken;
    for (const auto &box : mAttractions) taken.push_back(box->GetAttraction());
    picker->Run(current, &taken);
    if (const cTSAttraction *const picked = manager->GetAttraction(static_cast<uint32_t>(picker->GetSelected())))
        mAttractions[index]->SetAttraction(picked);
    UpdateAcceptButton();
    return true;
}

bool cTSWinProcSetAspirationDialog::UpdateAcceptButton()
{
    bool complete = true;
    for (const auto &box : mAttractions) {
        if (box && box->GetAttraction() < 0) complete = false;
    }
    if (mAsksAspiration && (mAspiration == aspiration::kNone || mAspiration == aspiration::kGrowUp ||
                            mAspiration == aspiration::kGrilledCheese)) {
        complete = false;
    }
    if (mAcceptButton) mAcceptButton->GetWindow()->SetFlag(kWinFlagEnabled, complete);
    return complete;
}

bool cTSWinProcSetAspirationDialog::AcceptChoices()
{
    if (!mWindow) return false;
    if (mPersonData != nullptr && mPersonData->GetCatalogResource() != nullptr) {
        if (Person *const person = FindPerson()) {
            uint32_t aspirations = mAspiration | mSecondaryAspiration;
            if (mAspiration == mSecondaryAspiration) {
                RemoveSecondaryAspiration(person); // the new primary one takes its place
                aspirations = mAspiration;
            }
            person->SetPersonData(kDataAspiration, static_cast<uint16_t>(aspirations), 1);
            SaveAttractions(person);
        }
        AnnounceSelectedPerson();
    }
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

void cTSWinProcSetAspirationDialog::SaveAttractions(Person *person)
{
    cITSAttractionManager *const manager = AttractionManager();
    uint16_t turnOns[3] = {};
    uint16_t turnOffs[3] = {};
    for (int i = 0; i < kAttractionCount; ++i) {
        if (!mAttractions[i]) continue;
        const int32_t index = mAttractions[i]->GetAttraction();
        if (index < 0) continue;
        const cTSAttraction *const attraction = manager->GetAttraction(static_cast<uint32_t>(index));
        if (attraction == nullptr) continue;
        const bool turnOn = i < kTurnOnCount;
        uint16_t *const words = turnOn ? turnOns : turnOffs;
        manager->SetFlag(attraction, turnOn, &words[0], &words[1], &words[2]);
    }
    person->SetPersonData(kTurnOns1, turnOns[0], 1);
    person->SetPersonData(kTurnOns2, turnOns[1], 1);
    person->SetPersonData(kTurnOns3, turnOns[2], 1);
    person->SetPersonData(kTurnOffs1, turnOffs[0], 1);
    person->SetPersonData(kTurnOffs2, turnOffs[1], 1);
    person->SetPersonData(kTurnOffs3, turnOffs[2], 1);
}

bool cTSWinProcSetAspirationDialog::CancelChoices()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- The sliding panel ----------------------------------------------------------------------------------------------

bool cTSWinProcSetAspirationDialog::OnTick(Window *)
{
    if (!mTimer || !mPanel) return true;
    const uint32_t now = mTimer->GetTime();
    MovePanel(now);
    mLastTick = now;
    if (!TimedOut(now)) return true;

    mShownAt = 0;
    const auto chosen = static_cast<int16_t>(
        nTSGenetics::zodiac::AspirationOf(static_cast<int16_t>(mNeighbor->GetAttribute(kDataZodiacSign))));
    mAspiration = static_cast<uint32_t>(chosen);
    mNeighbor->SetAttribute(kDataAspiration, static_cast<uint16_t>(chosen));
    return AcceptChoices();
}

void cTSWinProcSetAspirationDialog::MovePanel(uint32_t now)
{
    if (mAspiration != aspiration::kNone) {
        switch (mPanelMove) {
        case kPanelNewAspiration:
            ShowAspiration();
            mPanelMove = kPanelOut;
            break;
        case kPanelIn: mPanelLeft.SetTarget(0.0f); break;
        case kPanelOut: {
            Window *const parent = ParentOf(mPanel.Get());
            const int32_t width = mPanel->GetWidth();
            mPanelLeft.SetTarget(static_cast<float>(parent->GetWidth() - width));
            break;
        }
        default: break;
        }
    }
    mPanelLeft.Step(now - mLastTick);
    PlacePanel();
}

// The panel where its smoothed left edge is now, the window made wide enough to show it.
void cTSWinProcSetAspirationDialog::PlacePanel()
{
    const float left = mPanelLeft.mCurrent;
    const int32_t panelBottom = mPanel->GetBottom();
    const auto panelWidth = static_cast<float>(mPanel->GetWidth());
    cGZRect area{static_cast<int32_t>(left), 0, static_cast<int32_t>(panelWidth + left), panelBottom};
    if (*reinterpret_cast<const cGZRect *>(mPanel->GetAreaPtr()) == area) return;

    mPanel->SetAreaRect(&area.left);
    mPanel->Invalidate();
    int32_t right = mPanel->GetRight();
    int32_t bottom = mPanel->GetBottom();
    mPanel->ConvertPointTo(mWindow.Get(), &right, &bottom);
    int32_t width = mWindow->GetWidth();
    if (right > mWindow->GetRight()) width += right - mWindow->GetRight();
    mWindow->SetSize(width, mWindow->GetHeight());
}

// Unattended test runs close the dialog on their own.
bool cTSWinProcSetAspirationDialog::TimedOut(uint32_t now)
{
    if (!TSGlobals()->TestingCheatsEnabled()) return false;
    const cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    return mShownAt != 0 && commandLine->IsSwitchPresent(cRZString("autoTimeoutDialogs")) &&
           now - mShownAt > mAutoAcceptAfter;
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcSetAspirationDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcSetAspirationDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    if (mTarget == nullptr || object == nullptr) return;
    if (cITSGlobals *const globals = TSGlobals()) {
        if (ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager()) {
            mNeighbor = As<cITSNeighbor>(neighbors->GetNeighbor(object->GetObjectId(), 1));
            if (mNeighbor) mPersonData = As<cITSObjectSelector>(mNeighbor->GetPersonData());
        }
    }
    mAsksAspiration = static_cast<const DialogParameters *>(parameters)->mKind != kAttractionsOnly;
    mScriptInstance = mAsksAspiration ? kScriptInstance : kAttractionsScriptInstance;
}

bool cTSWinProcSetAspirationDialog::LoadWindow()
{
    if (mWindow) return false;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(mScriptInstance, nullptr, nullptr, controls.AsOut(), true)) return false;
    if (!controls) return false;
    controls->SetOwnsWindows(false);
    auto *const window = reinterpret_cast<Window *>(controls->GetWindowAt(0));
    if (window == nullptr) return false;
    if (window->GetParent() != nullptr) ParentOf(window)->RemoveChild(window);
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    return host->SetWinProc(static_cast<cRZWinProc4 *>(this)); // the window comes back through OnGenMessage5
}

bool cTSWinProcSetAspirationDialog::Show()
{
    LoadWindow();
    ServiceQueryHolder winMgrHolder{};
    if (mWindow && !mBusy) winMgrHolder.QueryWithIdsA();
    auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrHolder.mObject);
    if (winMgr == nullptr) {
        mBusy = false;
        return false;
    }
    mBusy = true;
    mState = kOpen;
    if (auto *const mainWindow = static_cast<Window *>(winMgr->GetMainWindow())) {
        const int32_t top = (mainWindow->GetHeight() - mWindow->GetHeight()) / 2;
        const int32_t left = (mainWindow->GetWidth() - mWindow->GetWidth()) / 2;
        mWindow->MoveTo(left, top);
    }
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    if (mTimer) mShownAt = mTimer->GetTime();
    mWindow->SetVisible(1);
    winMgr->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar != nullptr) toolbar->PopPause();
    mBusy = false;
    winMgrHolder.ReleaseObject();
    return true;
}

void cTSWinProcSetAspirationDialog::Accept()
{
    CancelChoices();
    mState = kClosed;
}

cRZString &cTSWinProcSetAspirationDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using BoxAdapters = cTSWinProcTurnOnOffThumbnailAdapters;

BoxAdapters::Self *__fastcall BoxAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall BoxAdapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall BoxAdapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall BoxAdapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall BoxAdapters::SetAttraction(Self *self, void *, const cTSAttraction *attraction)
{
    self->Self::SetAttraction(attraction);
}
void __fastcall BoxAdapters::SetButtonOn(Self *self, void *, bool on) { self->Self::SetButtonOn(on); }

using Adapters = cTSWinProcSetAspirationDialogAdapters;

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
bool __fastcall Adapters::OnTick(Self *self, void *, Window *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadWindow(Self *self) { return self->Self::LoadWindow(); }
bool __fastcall Adapters::AcceptChoices(Self *self) { return self->Self::AcceptChoices(); }
bool __fastcall Adapters::CancelChoices(Self *self) { return self->Self::CancelChoices(); }
bool __fastcall Adapters::PickAttraction(Self *self, void *, int32_t index)
{
    return self->Self::PickAttraction(index);
}
bool __fastcall Adapters::UpdateAcceptButton(Self *self) { return self->Self::UpdateAcceptButton(); }
void __fastcall Adapters::ShowAspiration(Self *self) { self->Self::ShowAspiration(); }
void __fastcall Adapters::LoadAttractions(Self *self) { self->Self::LoadAttractions(); }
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
