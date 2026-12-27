// cTSWinProcPanelLearnedBehaviors (src/ui/cTSWinProcPanelLearnedBehaviors.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelLearnedBehaviors.h"

#include "game/vtable.h"
#include "ui/PetPanelParts.h"
#include "ui/RelationshipParts.h" // kButtonClicked
#include "ui/cIGZWinGen.h"
#include "ui/cTSUICommandManager.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelLearnedBehaviors_Constructor=??0cTSWinProcPanelLearnedBehaviors@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelLearnedBehaviors_Destructor=??1cTSWinProcPanelLearnedBehaviors@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelLearnedBehaviors_vftable=??_7cTSWinProcPanelLearnedBehaviors@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelLearnedBehaviors_face_vftable=??_7cTSWinProcPanelLearnedBehaviors@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelLearnedBehaviors_target_vftable=??_7cTSWinProcPanelLearnedBehaviors@@6B@")

namespace {

constexpr uint32_t kMsgBehaviorsChanged = 0xf1abf6c4; // what cTSUIBridge sends when the selected pet has learned something

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelLearnedBehaviors::cTSWinProcPanelLearnedBehaviors()
{
    mWindowMessages.mIds.insert(kMsgBehaviorsChanged);
    mMessageIds.insert(pet_panel::kMsgObjectDeleted);
}

cTSWinProcPanelLearnedBehaviors::~cTSWinProcPanelLearnedBehaviors() noexcept {}

bool cTSWinProcPanelLearnedBehaviors::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != pet_panel::kMessageTargetIid) return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZMessageTarget2 *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelLearnedBehaviors::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message)) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    cRZAutoRefCount<cIGZWinGen> host;
    if (PanelWindow()->GetChildInterfaceRecursive(kGrid, cIGZWinGen::kIID, host.AsPPVoid())) {
        mGrid = new cTSWinProcLearnedBehaviorsGrid;
        mGrid->AttachToWindow(As<ifaces::cIGZWinGen>(host.Get()), 0);
    }
    return true;
}

bool cTSWinProcPanelLearnedBehaviors::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPerson = nullptr;
    mGrid = nullptr;
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelLearnedBehaviors::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(As<cIGZWin>(window)) || message->id != kMsgBehaviorsChanged)
        return cRZWinProc4::DoWinProcMessage(window, message);
    ShowBehaviors();
    return true;
}

bool cTSWinProcPanelLearnedBehaviors::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    return message->param1 == relationship_ui::kButtonClicked && message->param2 == kUnidentifiedButton;
}

bool cTSWinProcPanelLearnedBehaviors::DoMessage(void *message)
{
    return pet_panel::ForgetDeletedPerson(PanelWindow(), message, mPerson);
}

// ---- the pet ---------------------------------------------------------------------------------------------------------

void cTSWinProcPanelLearnedBehaviors::UnidentifiedPanel4()
{
    if (cITSUIBridge *const bridge = pet_panel::UIBridge()) mPerson = bridge->GetSelectedPerson();
    ShowBehaviors();
}

void cTSWinProcPanelLearnedBehaviors::ShowBehaviors()
{
    if (mGrid) mGrid->SetSimAlias(mPerson.Get(), true);
}
