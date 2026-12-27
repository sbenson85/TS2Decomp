// cTSWinProcLTARewards (src/ui/cTSWinProcLTARewards.h). Built /O1 as the game's.
#include "ui/cTSWinProcLTARewards.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h" // WantGetSecondaryAspiration
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/RelationshipParts.h" // SelectedPerson
#include "ui/UIQueries.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcBusinessRewardPopup.h" // popup_picture
#include "ui/cTSWinProcSecondaryAspirationChooser.h"
#include "ui/cTSWinProcSetAspirationDialog.h"    // aspiration, RemoveSecondaryAspiration
#include "ui/cTSWinProcTutorialProgressDialog.h" // ui_text::SetChildCaption

#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSWinProcLTARewards_Constructor=??0cTSWinProcLTARewards@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLTARewards_Destructor=??1cTSWinProcLTARewards@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLTARewards_vftable=??_7cTSWinProcLTARewards@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLTARewards_filter_vftable=??_7cTSWinProcLTARewards@@6BcIGZWinMessageFilter@@@")

namespace {

using popup_picture::Resize;
using popup_picture::ResizeImage;

// Text tables of the benefits' object.
constexpr uint16_t kNoAspirationTexts = 0x93; // what is shown instead of an aspiration's name
enum NoAspirationText : uint16_t { kToddlerText = 1, kChildText = 2, kNoSecondaryText = 3, kGrowUpText = 4 };
constexpr uint16_t kAspirationNames = 0x94; // by the aspiration's track constant, from 1
constexpr uint16_t kBenefitTexts = 0x95;    // "title|description"
constexpr char kTextDelimiter[] = "|";

// Person data words.
constexpr uint32_t kDataNeighborId = 0x1f;
constexpr uint32_t kDataAspiration = 0x2e;
constexpr uint32_t kDataPointsEarned = 0xd9;
constexpr uint32_t kDataPointsSpent = 0xda;

// The inventory token with the benefits a Sim has: how many of track t is property t + 2.
constexpr uint32_t kBenefitsToken = 0x33e355c0;
constexpr int16_t kTokenPropertyCount = 8;
constexpr int32_t kFirstTrackProperty = 3;
constexpr int16_t PropertyOfTrack(int32_t track) { return static_cast<int16_t>(kFirstTrackProperty + track - 1); }

// The benefits that a script gives; those of the secondary track after them have to do with the choice of its aspiration.
constexpr int32_t kScriptedBenefitCount = 0x25;
constexpr char kOpenedScript[] = "CT - Tech Tree UI Opened";
constexpr char kGiveScript[] = "CT - GiveBenefits";

constexpr uint32_t kRightOfAvoidRect = 0x10; // cTSWinProcPopup::mAlignFlags

cITSNeighbor *FindNeighbor(int32_t id)
{
    return As<cITSNeighbor>(TSGlobals()->GetNeighborManager()->GetNeighbor(id, 1));
}

uint32_t RewardId(int32_t track, int32_t reward)
{
    return static_cast<uint32_t>(track) << 16 | static_cast<uint16_t>(reward);
}

} // namespace

// ---- the benefits' object --------------------------------------------------------------------------------------------

cITSObjectSelector *lifetime_benefits::FindObject()
{
    return As<cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->FindRecord(kObjectId));
}

void lifetime_benefits::GetTexts(cITSObjectSelector *object, uint16_t index, cIGZString *title, cIGZString *description)
{
    vacation_ui::TableText text(kBenefitTexts, index, object->GetGroup());
    cRZString part;
    rzini::SplitOff(text.mString, kTextDelimiter, part);
    *title = part;
    rzini::SplitOff(text.mString, kTextDelimiter, part);
    *description = part;
}

bool lifetime_benefits::GetImage(cITSObjectSelector *object, int32_t index, uint32_t iid, void **out)
{
    return As<cITSUIThumbnailService>(GetUIServiceManager()->GetService3())
        ->GetPrebuiltThumbnail(object, iid, out, index);
}

cTSWinProcLTARewards::cTSWinProcLTARewards() {}

cTSWinProcLTARewards::~cTSWinProcLTARewards() noexcept {}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcLTARewards::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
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

bool cTSWinProcLTARewards::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mControls = nullptr;
    mTracks = nullptr;
    mUnidentifiedC8.clear();
    if (mPopup) {
        mPopup->DestroyWindow();
        mPopup = nullptr;
    }
    return true;
}

bool cTSWinProcLTARewards::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcLTARewards::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    const uint32_t id = static_cast<uint32_t>(message->param2);
    if (id == kAcceptButton || id == kCancelButton) {
        if (id == kAcceptButton) AcceptRewards();
        else CancelRewards();
        ServiceCallWithHeld(window, 0);
        return true;
    }
    if (id & kRewardButton) return SetReward(id & ~kRewardButton, FindChildIsOn(mWindow.Get(), id) != 0);
    return false;
}

// Mouse enter and exit of the rewards' buttons.
bool cTSWinProcLTARewards::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kMouseEnter && message->id != WindowMessage::kMouseExit) return false;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window || !window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) return false;
    if (!mPopup) {
        mPopup = new cTSWinProcLTARewardPopup;
        mPopup->LoadWindow();
    }
    if (message->id == WindowMessage::kMouseExit) {
        mPopup->Hide();
        return false;
    }

    const uint32_t id = window->GetID() & ~kRewardButton;
    const int32_t track = static_cast<int32_t>(id >> 16);
    const int32_t reward = static_cast<int32_t>(id & 0xffff);
    if (IsTrackLocked(track)) return false;
    if (track == kSecondaryTrack && reward > 1 && mSecondaryAspiration < 0) return false; // what it is depends on that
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

bool cTSWinProcLTARewards::LoadDialog(int32_t neighborId)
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

uint32_t cTSWinProcLTARewards::ShowModal()
{
    uint32_t result = 0;
    if (mWindow && !mShowing) {
        // Runs the tree of that name, for the tutorials.
        if (cITSObject *const controller = FindGlobalSimulationObject()) controller->ReportAnimError(kOpenedScript, false);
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

// ---- the Sim's rewards -----------------------------------------------------------------------------------------------

int32_t cTSWinProcLTARewards::GetPersonData(uint32_t field)
{
    return static_cast<int16_t>(mPerson->GetPersonData(field, 1));
}

// Without a lifetime aspiration of its own yet, a Sim has the general tracks only.
bool cTSWinProcLTARewards::IsTrackLocked(int32_t track)
{
    return track > kLastGeneralTrack &&
           (mPerson->IsChild() || mPerson->IsToddler() || GetPersonData(kDataAspiration) == aspiration::kGrowUp);
}

bool cTSWinProcLTARewards::LoadRewards()
{
    cITSGlobals *const globals = TSGlobals();
    if (!mWindow || !globals) return false;
    mPerson = globals->GetObjectTable()->GetSelectedPerson();
    if (!mPerson) return false;
    mNeighborId = GetPersonData(kDataNeighborId);
    cITSNeighbor *const neighbor = FindNeighbor(mNeighborId);
    auto *const inventory =
        As<cITSInventory>(globals->GetNeighborhood()->GetSimInventory(static_cast<uint16_t>(mNeighborId)));
    if (!neighbor || !inventory) return false;

    ShowTitle(neighbor);
    mPoints = GetPersonData(kDataPointsEarned) - GetPersonData(kDataPointsSpent);
    LoadToken(inventory);
    LoadRewardObject();
    ShowAspirations();
    CreatePanels();
    return true;
}

void cTSWinProcLTARewards::ShowTitle(cITSNeighbor *neighbor)
{
    cRZString name;
    neighbor->BuildDisplayName(&name);
    cRZString title;
    title.Sprintf(mTitleFormat.ToChar(), name.ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kTitleText, &title);
}

// The Sim's token, or a new one with nothing in it.
void cTSWinProcLTARewards::LoadToken(cITSInventory *inventory)
{
    const cITSInventory::Iterator found = inventory->FindToken(kBenefitsToken, 0, 0, 0xffff, false, 0);
    if (found != inventory->TokensEnd()) {
        mToken = *found;
        return;
    }
    GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, mToken.AsPPVoid());
    mToken->SetGuid(kBenefitsToken);
    mToken->SetFlags(0);
    for (int16_t i = 0; i < kTokenPropertyCount; ++i) mToken->SetProperty(i, 0);
    inventory->AddToken(mToken.Get());
}

void cTSWinProcLTARewards::LoadRewardObject()
{
    mRewardObject = lifetime_benefits::FindObject();
    if (!mRewardObject) return;
    cITSBehavior *const behavior = mRewardObject->GetBehavior();
    behavior->GetConstants(lifetime_benefits::kTrackConstants, cITSBehaviorConstants::kIid, mTracks.AsPPVoid());
    behavior->GetConstants(lifetime_benefits::kCostConstants, cITSBehaviorConstants::kIid, mCosts.AsPPVoid());
    for (int32_t track = 1; track <= mTrackCount; ++track)
        mOwned[track] = mChosen[track] = static_cast<int16_t>(mToken->GetProperty(PropertyOfTrack(track)));
}

void cTSWinProcLTARewards::ShowText(uint32_t textId, uint16_t table, uint16_t entry)
{
    const vacation_ui::TableText text(table, entry, mRewardObject->GetGroup());
    ui_text::SetChildCaption(mWindow.Get(), textId, &text.mString);
}

void cTSWinProcLTARewards::ShowAspiration(uint32_t textId, int16_t aspiration)
{
    const int16_t track = mTracks->GetConstant(lifetime_benefits::kFirstAspirationTrack + aspiration);
    ShowText(textId, kAspirationNames, static_cast<uint16_t>(track + 1));
}

void cTSWinProcLTARewards::ShowAspirations()
{
    if (mPerson->IsToddler() || mPerson->IsChild()) {
        const uint16_t entry = mPerson->IsToddler() ? kToddlerText : kChildText;
        ShowText(kPrimaryAspirationText, kNoAspirationTexts, entry);
        ShowText(kSecondaryAspirationText, kNoAspirationTexts, entry);
        return;
    }

    // The primary aspiration is what is left of the Sim's without the secondary one.
    const int32_t aspirations = GetPersonData(kDataAspiration);
    const int16_t secondary = WantGetSecondaryAspiration(mPerson.Get());
    const int32_t primary = secondary > 0 ? aspirations ^ secondary : aspirations;
    mPrimaryAspiration = GetAspirationIndex(static_cast<uint16_t>(primary));
    mSecondaryAspiration = GetAspirationIndex(static_cast<uint16_t>(secondary));
    if (aspirations == aspiration::kGrowUp) ShowText(kPrimaryAspirationText, kNoAspirationTexts, kGrowUpText);
    else ShowAspiration(kPrimaryAspirationText, mPrimaryAspiration);
    if (mSecondaryAspiration < 0) ShowText(kSecondaryAspirationText, kNoAspirationTexts, kNoSecondaryText);
    else ShowAspiration(kSecondaryAspirationText, mSecondaryAspiration);
}

int16_t cTSWinProcLTARewards::GetAspirationIndex(uint16_t bits)
{
    int16_t index = kNoAspiration;
    if (static_cast<int16_t>(bits) < 0) return index; // -1: none
    for (int16_t i = 0; i < 9; ++i) {
        if (bits & (1 << i)) index = i;
    }
    return index;
}

// ---- choosing --------------------------------------------------------------------------------------------------------

void cTSWinProcLTARewards::AcceptRewards()
{
    cITSObject *const controller = FindGlobalSimulationObject();
    for (int32_t track = 1; track <= mTrackCount; ++track) {
        const int32_t chosen = mChosen[track];
        for (int32_t reward = mOwned[track] + 1; reward <= chosen; ++reward) {
            const auto benefit = static_cast<int16_t>(GetRewardIndex(track, reward) - 1);
            // DEVIATION(ub-fix): 0x78642e runs the script on the controller object without checking that there is one.
            if (benefit >= kScriptedBenefitCount || !controller) continue;
            uint16_t args[4] = {static_cast<uint16_t>(mNeighborId), static_cast<uint16_t>(benefit), 0, 0};
            controller->RunTreeByName(As<ifaces::TreeOwner>(mRewardObject->GetBehavior()), 0, kGiveScript, args, 0, 0, 0);
        }
    }
    for (int32_t track = 1; track <= mTrackCount; ++track)
        mToken->SetProperty(PropertyOfTrack(track), static_cast<int16_t>(mChosen[track]));
    mPerson->SetPersonData(kDataPointsSpent, static_cast<uint16_t>(GetPersonData(kDataPointsEarned) - mPoints), 1);
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (!toolbar->IsModified()) toolbar->MarkModified();
}

// ORIGINAL-BUG: 0x7864fa asks for the last track, taking it for the secondary aspiration's; it is, with four tracks.
void cTSWinProcLTARewards::CancelRewards()
{
    if (mOwned[mTrackCount] == 0 && mChosen[mTrackCount] > 0) RemoveSecondaryAspiration(mPerson.Get());
}

bool cTSWinProcLTARewards::SetReward(uint32_t id, bool chosen)
{
    const int32_t track = static_cast<int32_t>(id >> 16);
    const int32_t reward = static_cast<int32_t>(id & 0xffff);
    const bool isSecondaryAspiration = track == kSecondaryTrack && reward == 1;
    const int32_t before = mChosen[track];
    // Taking a reward back takes those after it back as well.
    const int32_t count = chosen ? reward : reward - 1;
    if (!mCosts) {
        mPoints += before - count;
    } else if (chosen) {
        if (isSecondaryAspiration && !ChooseSecondaryAspiration()) {
            UpdatePanels();
            return false;
        }
        mPoints -= GetCost(track, reward);
    } else {
        for (int32_t back = before; back >= reward; --back) mPoints += GetCost(track, back);
        if (isSecondaryAspiration && mSecondaryAspiration >= 0) {
            RemoveSecondaryAspiration(mPerson.Get());
            mSecondaryAspiration = GetAspirationIndex(static_cast<uint16_t>(WantGetSecondaryAspiration(mPerson.Get())));
            ShowText(kSecondaryAspirationText, kNoAspirationTexts, kNoSecondaryText);
        }
    }
    mChosen[track] = count;
    UpdatePanels();
    return true;
}

// Asks the player for the Sim's secondary aspiration; false when none was chosen.
bool cTSWinProcLTARewards::ChooseSecondaryAspiration()
{
    const cRZAutoRefCount<ifaces::cITSPerson> person(As<ifaces::cITSPerson>(relationship_ui::SelectedPerson()));
    if (!person) return true;
    mNeighborId = static_cast<int16_t>(person->GetPersonData(kDataNeighborId, 1));
    cITSNeighbor *const neighbor = FindNeighbor(mNeighborId);
    if (!neighbor) return true;
    const cRZAutoRefCount<cTSWinProcSecondaryAspirationChooser> chooser(
        new cTSWinProcSecondaryAspirationChooser(neighbor));
    chooser->LoadWindow();
    if (!chooser->Show()) return false;
    mSecondaryAspiration = GetAspirationIndex(static_cast<uint16_t>(WantGetSecondaryAspiration(person.Get())));
    if (mSecondaryAspiration >= 0) ShowAspiration(kSecondaryAspirationText, mSecondaryAspiration);
    return true;
}

bool cTSWinProcLTARewards::CanChoose(int32_t track, int32_t reward)
{
    if (IsTrackLocked(track) || mOwned[track] >= reward) return false;
    return (mPoints >= GetCost(track, reward) && mChosen[track] + 1 == reward) || IsChosen(track, reward);
}

bool cTSWinProcLTARewards::IsChosen(int32_t track, int32_t reward)
{
    return mOwned[track] >= reward || mChosen[track] >= reward;
}

// ---- what a reward is ------------------------------------------------------------------------------------------------

int16_t cTSWinProcLTARewards::GetRewardIndex(int32_t track, int32_t reward)
{
    constexpr int32_t kUnknownSecondary = kScriptedBenefitCount; // the secondary aspiration, not chosen yet
    const auto numberOf = [this](int32_t constant) { return static_cast<int32_t>(mTracks->GetConstant(constant)); };
    const auto numberOfAspiration = [&](int16_t aspiration) {
        return numberOf(lifetime_benefits::kFirstAspirationTrack + aspiration);
    };

    if (track <= kLastGeneralTrack) return static_cast<int16_t>(numberOf(track - 1) * mRewardsPerTrack + reward);
    if (track == kPrimaryTrack)
        return static_cast<int16_t>(numberOfAspiration(mPrimaryAspiration) * mRewardsPerTrack + reward);
    if (reward == 1) {
        if (mSecondaryAspiration < 0) return kUnknownSecondary;
        return static_cast<int16_t>(kUnknownSecondary + 1 + numberOfAspiration(mSecondaryAspiration));
    }
    // The secondary track has the aspiration itself first, then the aspiration's benefits.
    if (mSecondaryAspiration < 0) return -1;
    return static_cast<int16_t>(numberOfAspiration(mSecondaryAspiration) * mRewardsPerTrack + reward - 1);
}

int32_t cTSWinProcLTARewards::GetCost(int32_t track, int32_t reward)
{
    const int32_t benefit = GetRewardIndex(track, reward) - 1;
    return mCosts && benefit >= 0 ? mCosts->GetConstant(benefit) : 0;
}

bool cTSWinProcLTARewards::GetRewardImage(int32_t track, int32_t reward, uint32_t iid, void **out)
{
    if (IsTrackLocked(track)) return false;
    const int16_t index = GetRewardIndex(track, reward);
    return index >= 0 && lifetime_benefits::GetImage(mRewardObject.Get(), index, iid, out);
}

bool cTSWinProcLTARewards::GetRewardTexts(int32_t track, int32_t reward, cIGZString *title, cIGZString *description)
{
    if (IsTrackLocked(track)) return false;
    lifetime_benefits::GetTexts(mRewardObject.Get(), static_cast<uint16_t>(GetRewardIndex(track, reward)), title,
                                description);
    return true;
}

// ---- the rewards' panels ---------------------------------------------------------------------------------------------

void cTSWinProcLTARewards::CreatePanels()
{
    for (int32_t track = 1; track <= mTrackCount; ++track) {
        auto *const host = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(track | kTrackHost));
        if (!host) continue;
        host->DestroyChildren();
        CreateTrackPanels(track, host);
    }
    ShowPoints();
}

void cTSWinProcLTARewards::CreateTrackPanels(int32_t track, ifaces::cIGZWin *host)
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

void cTSWinProcLTARewards::UpdatePanels()
{
    for (int32_t track = 1; track <= mTrackCount; ++track) {
        auto *const host = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(track | kTrackHost));
        if (!host) continue;
        for (int32_t reward = 1; reward <= mRewardsPerTrack; ++reward)
            UpdatePanel(track, reward, As<ifaces::cIGZWin>(host->GetChildWindowFromID(RewardId(track, reward))));
    }
    ShowPoints();
}

void cTSWinProcLTARewards::ShowPoints()
{
    auto *const points = As<cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kPointsText));
    if (!points) return;
    cRZString text;
    text.Sprintf("%d", mPoints);
    points->SetCaption(&text);
}

void cTSWinProcLTARewards::UpdatePanel(int32_t track, int32_t reward, ifaces::cIGZWin *panel)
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
            // ORIGINAL-BUG: 0x786d6b compares the mask's height with the icon's, not the picture's.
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

using Adapters = cTSWinProcLTARewardsAdapters;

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
void __fastcall Adapters::CancelRewards(Self *self) { self->CancelRewards(); }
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
int16_t __fastcall Adapters::GetAspirationIndex(Self *self, void *, uint16_t bits)
{
    return self->GetAspirationIndex(bits);
}
int32_t __fastcall Adapters::GetRewardIndex(Self *self, void *, int32_t track, int32_t reward)
{
    return self->GetRewardIndex(track, reward);
}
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
