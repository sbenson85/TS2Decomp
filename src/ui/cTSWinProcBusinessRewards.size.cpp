// cTSWinProcBusinessRewards (src/ui/cTSWinProcBusinessRewards.h). Built /O1 as the game's.
#include "ui/cTSWinProcBusinessRewards.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZLua5.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcTutorialProgressDialog.h" // ui_text::SetChildCaption
#include "ui/cTSWinProcVacationBenefitsDialog.h" // FindControllerObject

#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSWinProcBusinessRewards_Constructor=??0cTSWinProcBusinessRewards@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBusinessRewards_Destructor=??1cTSWinProcBusinessRewards@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBusinessRewards_vftable=??_7cTSWinProcBusinessRewards@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBusinessRewards_filter_vftable=??_7cTSWinProcBusinessRewards@@6BcIGZWinMessageFilter@@@")

namespace {

using popup_picture::Resize;
using popup_picture::ResizeImage;

// The object with the rewards' pictures, texts and constants.
constexpr uint32_t kRewardObjectId = 0x50728f08;
constexpr uint32_t kTrackListConstants = 0x1000;
constexpr uint16_t kRewardTextTable = 0x93; // "title|description"
constexpr char kTextDelimiter[] = "|";

// The owner's data table: a flag for each reward, by name, and the points.
constexpr int32_t kRewardTable = 1;
constexpr char kPointsEntry[] = "Reward Points";
constexpr char kRewardNamesTable[] = "gRewardNames"; // the Lua global: [reward index] = name
constexpr char kGivenScript[] = "CT - Business Rewards Callback";

constexpr uint32_t kRightOfAvoidRect = 0x10; // cTSWinProcPopup::mAlignFlags

constexpr int32_t kLuaGlobalsIndex = -10001;
enum LuaType : int32_t { kLuaNumber = 3, kLuaString = 4, kLuaTable = 5 };

// The simulator script parser (GetCachedSingletonC, then its slot 67) and the Lua interpreter it gives.
class cITSScriptParserOwner : public padslots::PadAfter<cIGZUnknown, 64> {
public:
    virtual cIGZUnknown *GetScriptParser() = 0; // slot 67
};
class cITSScriptParserView : public padslots::PadAfter<cIGZUnknown, 11> {
public:
    virtual bool GetInterface(uint32_t iid, void **out) = 0; // slot 14
};

cITSNeighbor *FindNeighbor(int32_t id)
{
    return As<cITSNeighbor>(TSGlobals()->GetNeighborManager()->GetNeighbor(id, 1));
}

DataTableValue Flag(bool on)
{
    DataTableValue value;
    value.SetBool(on);
    return value;
}

bool HasReward(cITSDataTables &ownerData, const char *name)
{
    return ownerData.HasEntry(kRewardTable, DataTableValue(name)) && ownerData.GetFlagValue(kRewardTable, name);
}

uint32_t RewardId(int32_t track, int32_t reward)
{
    return static_cast<uint32_t>(track) << 16 | static_cast<uint16_t>(reward);
}

} // namespace

cTSWinProcBusinessRewards::cTSWinProcBusinessRewards() {}

cTSWinProcBusinessRewards::~cTSWinProcBusinessRewards() noexcept {}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcBusinessRewards::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    if (mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertyHost)) {
        mTrackCount = mProperties.GetInt("kNumRewardTracks");
        mRewardsPerTrack = mProperties.GetInt("kNumRewardsPerTrack");
        nhood_preview::GetChildCaption(mWindow.Get(), kTitleText, &mTitleFormat);
    }
    return true;
}

bool cTSWinProcBusinessRewards::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mControls = nullptr;
    mTracks = nullptr;
    mTrackRewards.clear();
    if (mPopup) {
        mPopup->DestroyWindow();
        mPopup = nullptr;
    }
    return true;
}

bool cTSWinProcBusinessRewards::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcBusinessRewards::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    const uint32_t id = static_cast<uint32_t>(message->param2);
    if (id == kAcceptButton || id == kCancelButton) {
        if (id == kAcceptButton) AcceptRewards();
        ServiceCallWithHeld(window, 0);
        return true;
    }
    if (id & kRewardButton) return SetReward(id & ~kRewardButton, FindChildIsOn(mWindow.Get(), id) != 0);
    return false;
}

// Mouse enter and exit of the rewards' buttons.
bool cTSWinProcBusinessRewards::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kMouseEnter && message->id != WindowMessage::kMouseExit) return false;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window || !window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) return false;
    if (!mPopup) {
        mPopup = new cTSWinProcBusinessRewardPopup;
        mPopup->LoadWindow();
    }
    if (message->id == WindowMessage::kMouseExit) {
        mPopup->Hide();
        return false;
    }

    const uint32_t id = window->GetID() & ~kRewardButton;
    const int32_t track = static_cast<int32_t>(id >> 16);
    const int32_t reward = static_cast<int32_t>(id & 0xffff);
    cRZAutoRefCount<cIGZBuffer> image;
    GetRewardImage(track, reward, cIGZBuffer::kIid, image.AsPPVoid());
    cRZString title;
    cRZString description;
    GetRewardTexts(track, reward, &title, &description);
    int32_t avoid[4];
    std::copy_n(window->GetScreenAreaPtr(), std::size(avoid), avoid);
    mPopup->SetContent(image.Get(), &title, &description);
    mPopup->SetAvoidRect(avoid);
    mPopup->SetAvoidPlacement(true, kRightOfAvoidRect);
    mPopup->Show();
    return false;
}

// ---- showing the dialog ----------------------------------------------------------------------------------------------

bool cTSWinProcBusinessRewards::LoadDialog(int32_t neighborId)
{
    mNeighborId = neighborId;
    const bool loaded = LoadUIScript(kScriptInstance, nullptr, nullptr, mControls.AsOut(), true);
    if (!loaded || !mControls) return false;
    mControls->SetOwnsWindows(false);
    auto *const window = As<ifaces::cIGZWin>(mControls->GetWindowAt(0));
    if (!window) return false;
    if (auto *const parent = As<ifaces::cIGZWin>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinGen> host;
    return window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid()) && host->SetWinProc(this);
}

uint32_t cTSWinProcBusinessRewards::ShowModal()
{
    uint32_t result = 0;
    if (mWindow && !mShowing) {
        ServiceQueryHolder windows{};
        windows.QueryWithIdsA();
        if (auto *const manager = static_cast<ifaces::cIGZWinMgr *>(windows.mObject)) {
            if (LoadRewards()) {
                vacation_ui::CenterInMainWindow(manager, mWindow.Get());
                mShowing = true;
                auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
                if (toolbar) toolbar->PushPause();
                result = manager->DoModal(mWindow.Get());
                mWindow->Hide();
                if (toolbar) toolbar->PopPause();
            }
            mShowing = false;
            mWindow->Teardown();
        }
        windows.ReleaseObject();
    }
    mShowing = false;
    return result;
}

// ---- the owner's rewards ---------------------------------------------------------------------------------------------

bool cTSWinProcBusinessRewards::LoadRewards()
{
    if (!mWindow) return false;
    cITSNeighbor *const owner = FindNeighbor(mNeighborId);
    if (!owner) return false;
    cRZString ownerName;
    owner->BuildDisplayName(&ownerName);
    ShowTitle(&ownerName);
    cITSDataTables *const ownerData = owner->GetRecord(1);
    mPoints = ownerData->GetIntValue(kRewardTable, kPointsEntry);
    LoadRewardNames();

    mRewardObject = As<cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->FindRecord(kRewardObjectId));
    if (mRewardObject) {
        mRewardObject->GetBehavior()->GetConstants(kTrackListConstants, cITSBehaviorConstants::kIid, mTracks.AsPPVoid());
        mTrackCount = static_cast<int32_t>(mTracks->GetCount());
        for (int32_t track = 1; track <= mTrackCount; ++track) LoadTrack(track, *ownerData);
    }
    CreatePanels();
    return true;
}

void cTSWinProcBusinessRewards::ShowTitle(cIGZString *ownerName)
{
    cRZString title;
    title.Sprintf(mTitleFormat.ToChar(), ownerName->ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kTitleText, &title);
}

void cTSWinProcBusinessRewards::LoadRewardNames()
{
    auto *const parser =
        As<cITSScriptParserView>(static_cast<cITSScriptParserOwner *>(GetCachedSingletonC())->GetScriptParser());
    cRZAutoRefCount<cIGZLua5> interpreter;
    parser->GetInterface(cIGZLua5::kIid, interpreter.AsPPVoid());
    cIGZLua5Thread *const lua = interpreter->GetMainThread();
    lua->PushString(kRewardNamesTable);
    lua->GetTable(kLuaGlobalsIndex);
    if (lua->Type(-1) == kLuaTable) {
        const int32_t table = lua->GetTop();
        lua->PushNil();
        while (lua->Next(table)) {
            if (lua->Type(-1) == kLuaString && lua->Type(-2) == kLuaNumber) {
                const char *const name = lua->ToString(-1);
                mRewardNames[static_cast<int32_t>(lua->ToNumber(-2))] = name;
            }
            lua->Pop(1);
        }
    }
    lua->Pop(1);
}

// The owner has a track's rewards up to the last one that is in their data table.
void cTSWinProcBusinessRewards::LoadTrack(int32_t track, cITSDataTables &ownerData)
{
    cRZAutoRefCount<cITSBehaviorConstants> rewards;
    mRewardObject->GetBehavior()->GetConstants(static_cast<uint16_t>(mTracks->GetConstant(track - 1)),
                                               cITSBehaviorConstants::kIid, rewards.AsPPVoid());
    mTrackRewards[track] = rewards;
    mRewardsPerTrack = static_cast<int32_t>(rewards->GetCount());
    int32_t owned = mRewardsPerTrack;
    while (owned > 0 && !HasReward(ownerData, mRewardNames[rewards->GetConstant(owned - 1)])) --owned;
    mOwned[track] = owned;
    mChosen[track] = owned;
}

void cTSWinProcBusinessRewards::AcceptRewards()
{
    cITSNeighbor *const owner = FindNeighbor(mNeighborId);
    cITSDataTables *const ownerData = owner ? owner->GetRecord(1) : nullptr;
    if (!ownerData) return;
    ifaces::cTSObject *const controller = FindControllerObject();
    for (int32_t track = 1; track <= mTrackCount; ++track) {
        const int32_t chosen = mChosen[track];
        for (int32_t reward = mOwned[track] + 1; reward <= chosen; ++reward) {
            const int16_t index = GetRewardIndex(track, reward);
            ownerData->SetValue(kRewardTable, DataTableValue(mRewardNames[index]), Flag(true));
            // DEVIATION(ub-fix): 0x77caa4 runs the script on the controller object without checking that there is one.
            if (!controller) continue;
            uint16_t args[4] = {static_cast<uint16_t>(mNeighborId), static_cast<uint16_t>(index), 0, 0};
            controller->RunTreeByName(controller->GetTreeOwner(), 0, const_cast<char *>(kGivenScript), args, 0, 0, 0);
        }
    }
    ownerData->SetValue(kRewardTable, DataTableValue(kPointsEntry), DataTableValue(mPoints));
}

bool cTSWinProcBusinessRewards::SetReward(uint32_t id, bool chosen)
{
    const int32_t track = static_cast<int32_t>(id >> 16);
    const int32_t reward = static_cast<int32_t>(id & 0xffff);
    // Taking a reward back takes those after it back as well.
    const int32_t count = chosen ? reward : reward - 1;
    mPoints += mChosen[track] - count;
    mChosen[track] = count;
    UpdatePanels();
    return true;
}

bool cTSWinProcBusinessRewards::CanChoose(int32_t track, int32_t reward)
{
    if (mOwned[track] >= reward) return false;
    return (mPoints > 0 && mChosen[track] + 1 == reward) || IsChosen(track, reward);
}

bool cTSWinProcBusinessRewards::IsChosen(int32_t track, int32_t reward)
{
    return mOwned[track] >= reward || mChosen[track] >= reward;
}

// ---- what a reward is ------------------------------------------------------------------------------------------------

int16_t cTSWinProcBusinessRewards::GetRewardIndex(int32_t track, int32_t reward)
{
    return mTrackRewards[track]->GetConstant(reward - 1);
}

bool cTSWinProcBusinessRewards::GetRewardImage(int32_t track, int32_t reward, uint32_t iid, void **out)
{
    const int16_t index = GetRewardIndex(track, reward);
    return As<cITSUIThumbnailService>(GetUIServiceManager()->GetService3())
        ->GetPrebuiltThumbnail(mRewardObject.Get(), iid, out, index);
}

bool cTSWinProcBusinessRewards::GetRewardTexts(int32_t track, int32_t reward, cIGZString *title, cIGZString *description)
{
    const uint16_t entry = static_cast<uint16_t>(GetRewardIndex(track, reward));
    vacation_ui::TableText text(kRewardTextTable, entry, mRewardObject->GetGroup());
    cRZString part;
    rzini::SplitOff(text.mString, kTextDelimiter, part);
    *title = part;
    rzini::SplitOff(text.mString, kTextDelimiter, part);
    *description = part;
    return true;
}

// ---- the rewards' panels ---------------------------------------------------------------------------------------------

void cTSWinProcBusinessRewards::CreatePanels()
{
    for (int32_t track = 1; track <= mTrackCount; ++track) {
        auto *const host = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(track | kTrackHost));
        if (!host) continue;
        host->DestroyChildren();
        CreateTrackPanels(track, host);
    }
    ShowPoints();
}

void cTSWinProcBusinessRewards::CreateTrackPanels(int32_t track, ifaces::cIGZWin *host)
{
    int32_t y = 0;
    for (int32_t reward = mRewardsPerTrack; reward >= 1; --reward) {
        cRZAutoRefCount<cIGZScriptableControlSet> controls;
        LoadUIScript(kPanelScriptInstance, nullptr, nullptr, controls.AsOut(), false);
        if (!controls) continue;
        controls->SetOwnsWindows(false);
        auto *const panel = As<ifaces::cIGZWin>(controls->GetWindowAt(0));
        host->InsertChild(panel);
        panel->MoveTo(0, y);
        y += panel->GetHeight();
        UpdatePanel(track, reward, panel);
    }
}

void cTSWinProcBusinessRewards::UpdatePanels()
{
    for (int32_t track = 1; track <= mTrackCount; ++track) {
        auto *const host = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(track | kTrackHost));
        if (!host) continue;
        for (int32_t reward = 1; reward <= mRewardsPerTrack; ++reward)
            UpdatePanel(track, reward, As<ifaces::cIGZWin>(host->GetChildWindowFromID(RewardId(track, reward))));
    }
    ShowPoints();
}

void cTSWinProcBusinessRewards::ShowPoints()
{
    auto *const points = As<cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kPointsText));
    if (!points) return;
    cRZString text;
    text.Sprintf("%d", mPoints);
    points->SetCaption(&text);
}

void cTSWinProcBusinessRewards::UpdatePanel(int32_t track, int32_t reward, ifaces::cIGZWin *panel)
{
    const bool enabled = CanChoose(track, reward);
    const bool chosen = IsChosen(track, reward);
    const bool owned = reward <= mOwned[track];
    const uint32_t buttonId = RewardId(track, reward) | kRewardButton;
    panel->SetID(RewardId(track, reward));

    cRZAutoRefCount<cIGZWinBtn> button;
    if (panel->GetChildInterfaceRecursive(owned ? kPanelOwnedButton : kPanelButton, cIGZWinBtn::kIID,
                                          button.AsPPVoid()) ||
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
    if (panel->GetChildInterfaceRecursive(owned ? kPanelOwnedIcon : kPanelIcon, cIGZWinBitmap::kIID, icon.AsPPVoid()) &&
        panel->GetChildInterfaceRecursive(kPanelMask, cIGZWinBitmap::kIID, maskPicture.AsPPVoid())) {
        auto *const iconWindow = As<cIGZWin>(icon->GetWindow());
        const uint32_t width = static_cast<uint32_t>(iconWindow->GetWidth());
        const uint32_t height = static_cast<uint32_t>(iconWindow->GetHeight());
        cRZAutoRefCount<cIGZBuffer> mask;
        maskPicture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
        cRZAutoRefCount<cIGZBuffer> image;
        if (!GetRewardImage(track, reward, cIGZBuffer::kIid, image.AsPPVoid()))
            ui_image::CopyBuffer(mask.Get(), cIGZBuffer::kIid, image.AsPPVoid());
        if (image->GetWidth() > width || image->GetHeight() > height) {
            ResizeImage(image, width, height, Resize::kStretch);
        } else if (image->GetWidth() < width || mask->GetHeight() > height) {
            // ORIGINAL-BUG: 0x77d1ca compares the mask's height with the icon's, not the picture's.
            ResizeImage(image, width, height, Resize::kCrop);
        }
        ui_image::ApplyAlphaMask(mask.Get(), image.Get());
        icon->SetImage(As<cIGZLegacyImage>(image.Get()));
        iconWindow->SetVisible(1);
    }

    const bool hasPrevious = reward > 1;
    SetChildFlagNotify(panel, kPanelChosenMark, chosen && !owned, 0);
    SetChildFlagNotify(panel, kPanelOwnedMark, owned, 0);
    SetChildFlagNotify(panel, kPanelDisabledMark, !enabled && !owned, 0);
    SetChildFlagNotify(panel, kPanelLinkOpen, (enabled || chosen) && hasPrevious, 0);
    SetChildFlagNotify(panel, kPanelLinkClosed, !enabled && !chosen && hasPrevious, 0);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcBusinessRewardsAdapters;

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadDialog(Self *self, void *, int32_t neighborId) { return self->Self::LoadDialog(neighborId); }
uint32_t __fastcall Adapters::ShowModal(Self *self) { return self->Self::ShowModal(); }
bool __fastcall Adapters::FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                        WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::FilterMessage(window, message);
}
void __fastcall Adapters::AcceptRewards(Self *self) { self->AcceptRewards(); }
bool __fastcall Adapters::LoadRewards(Self *self) { return self->LoadRewards(); }
void __fastcall Adapters::CreatePanels(Self *self) { self->CreatePanels(); }
void __fastcall Adapters::CreateTrackPanels(Self *self, void *, int32_t track, ifaces::cIGZWin *host)
{
    self->CreateTrackPanels(track, host);
}
void __fastcall Adapters::UpdatePanels(Self *self) { self->UpdatePanels(); }
void __fastcall Adapters::UpdatePanel(Self *self, void *, int32_t track, int32_t reward, ifaces::cIGZWin *panel)
{
    self->UpdatePanel(track, reward, panel);
}
bool __fastcall Adapters::SetReward(Self *self, void *, uint32_t id, bool chosen) { return self->SetReward(id, chosen); }
bool __fastcall Adapters::GetRewardImage(Self *self, void *, int32_t track, int32_t reward, uint32_t iid, void **out)
{
    return self->GetRewardImage(track, reward, iid, out);
}
bool __fastcall Adapters::GetRewardTexts(Self *self, void *, int32_t track, int32_t reward, cIGZString *title,
                                         cIGZString *description)
{
    return self->GetRewardTexts(track, reward, title, description);
}
bool __fastcall Adapters::CanChoose(Self *self, void *, int32_t track, int32_t reward)
{
    return self->CanChoose(track, reward);
}
bool __fastcall Adapters::IsChosen(Self *self, void *, int32_t track, int32_t reward)
{
    return self->IsChosen(track, reward);
}
