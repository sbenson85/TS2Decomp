// cTSWinProcPanelTraits (src/ui/cTSWinProcPanelTraits.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelTraits.h"

#include "game/vtable.h"
#include "gz/cIGZWinBtn.h"
#include "ui/PetPanelParts.h"
#include "ui/RelationshipParts.h" // kButtonClicked
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUICommandManager.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelTraits_Constructor=??0cTSWinProcPanelTraits@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelTraits_Destructor=??1cTSWinProcPanelTraits@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelTraits_vftable=??_7cTSWinProcPanelTraits@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelTraits_face_vftable=??_7cTSWinProcPanelTraits@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelTraits_panel_vftable=??_7cTSWinProcPanelTraits@@6BcITSWinProcPanelTraits@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelTraits_target_vftable=??_7cTSWinProcPanelTraits@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kMsgTraitsChanged = 0x114a895b; // what cTSUIBridge sends when the selected pet's traits have changed
constexpr uint32_t kStarSignData = 0x46;           // of a person

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelTraits::cTSWinProcPanelTraits()
{
    mWindowMessages.mIds.insert(kMsgTraitsChanged);
    mMessageIds.insert(pet_panel::kMsgObjectDeleted);
}

cTSWinProcPanelTraits::~cTSWinProcPanelTraits() noexcept {}

bool cTSWinProcPanelTraits::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcPanelTraits::kIid) *ppv = static_cast<cITSWinProcPanelTraits *>(this);
    else if (riid == pet_panel::kMessageTargetIid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelTraits::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    mTraits.Attach(PanelWindowArg(), kFirstTrait);
    mSigns.Load();
    return true;
}

bool cTSWinProcPanelTraits::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPerson = nullptr;
    mTraits.Detach();
    if (mBiography) {
        mBiography->AsPopup()->DestroyWindow();
        mBiography = nullptr;
    }
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelTraits::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(As<cIGZWin>(window)) || message->id != kMsgTraitsChanged)
        return cRZWinProc4::DoWinProcMessage(window, message);
    ShowTraits();
    return true;
}

bool cTSWinProcPanelTraits::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != relationship_ui::kButtonClicked || message->param2 != kBiographyButton) return false;
    ShowBiography();
    return true;
}

bool cTSWinProcPanelTraits::DoMessage(void *message)
{
    return pet_panel::ForgetDeletedPerson(PanelWindow(), message, mPerson);
}

// ---- the pet ---------------------------------------------------------------------------------------------------------

void cTSWinProcPanelTraits::UnidentifiedPanel4()
{
    if (cITSUIBridge *const bridge = pet_panel::UIBridge()) mPerson = bridge->GetSelectedPerson();
    ShowTraits();
    UpdateSign();
    HideBiography();
}

void cTSWinProcPanelTraits::ShowTraits() { mTraits.ShowPerson(mPerson.Get()); }

void cTSWinProcPanelTraits::UpdateSign()
{
    if (!PanelWindow() || !mPerson) return;
    const auto sign = static_cast<int16_t>(mPerson->GetPersonData(kStarSignData, 1));
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (PanelWindow()->GetChildInterface(kSignPicture, cIGZWinBitmap::kIID, picture.AsPPVoid()))
        picture->SetImage(reinterpret_cast<cIGZLegacyImage *>(mSigns.GetImage(sign)));
    cRZAutoRefCount<cIGZWinBtn> button;
    if (PanelWindow()->GetChildInterface(kSignButton, cIGZWinBtn::kIID, button.AsPPVoid()))
        button->SetTooltip(mSigns.GetName(sign)->AsInterface());
}

// ---- the biography ---------------------------------------------------------------------------------------------------

void cTSWinProcPanelTraits::ShowBiography()
{
    if (!PanelWindow() || !mPerson) return;
    if (!mBiography) {
        mBiography = new cTSWinProcSimBioPopup;
        if (!mBiography->AsPopup()->LoadWindow()) mBiography = nullptr;
    }
    if (!mBiography) return;
    cITSWinProcPopup *const popup = mBiography->AsPopup();
    if (const cRZAutoRefCount<cIGZWin> opener{As<cIGZWin>(PanelWindow()->GetChildWindowFromID(kBiographyButton))})
        popup->SetAvoidRect(opener->GetScreenAreaPtr());
    mBiography->SetPerson(mPerson.Get());
    popup->SetParentWindow(As<cIGZUnknown>(PanelWindow()));
    popup->Show();
}

void cTSWinProcPanelTraits::HideBiography()
{
    if (mBiography) mBiography->AsPopup()->Hide();
}
