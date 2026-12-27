#include "ui/cTSWinProcOptionsPanel.h"

#include "app/AppInit.h"
#include "game/original.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSUIDialogManager.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/cTSSimSystem.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cTSIniFile.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIServiceManager.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanel_Constructor=??0cTSWinProcOptionsPanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanel_Destructor=??1cTSWinProcOptionsPanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanel_vftable=??_7cTSWinProcOptionsPanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanel_face_vftable=??_7cTSWinProcOptionsPanel@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanel_options_vftable=??_7cTSWinProcOptionsPanel@@6BcITSWinProcOptionsPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanel_msg_vftable=??_7cTSWinProcOptionsPanel@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kIidGZWinProc = 0x22e85d8e;
constexpr uint32_t kMsgSubPanelChanged = 0x742b6eaf;
constexpr uint32_t kSpecialSubPanelWinId = 0x800600;
constexpr uint32_t kModeWideA = 0x0bea28c2;
constexpr uint32_t kModeWideB = 0x2c1805b0;
constexpr uint32_t kModeNarrowA = 0x0c18059a;
constexpr uint32_t kModeNarrowB = 0xabea28c7;
constexpr uint32_t kModeNarrowC = 0xcbea28f9;
constexpr uint32_t kModeNarrowD = 0xcc18134a;

void AlignBottom(ifaces::cIGZWin *win, ifaces::cIGZWin *panelWin)
{
    const int32_t y = panelWin->GetHeight() - win->GetHeight();
    win->MoveTo(win->GetLeft(), y);
}

void PostSubPanelChangedMessage(uint32_t data1)
{
    cRZAutoRefCount<cRZMessage2Standard> msg;
    void *mem = RZMemory::Malloc(sizeof(cRZMessage2Standard));
    if (mem != nullptr) {
        msg = static_cast<cRZMessage2Standard *>(mem)->Construct();
    }
    if (msg.Get() != nullptr) {
        msg->SetType(kMsgSubPanelChanged);
        msg->SetData1(data1);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
    }
}

cRZMessage2Standard *NewStandardMessage()
{
    void *mem = RZMemory::Malloc(sizeof(cRZMessage2Standard));
    if (mem == nullptr) return nullptr;
    auto *msg = static_cast<cRZMessage2Standard *>(mem);
    msg->Construct();
    return msg;
}

void SetWinFlag(ifaces::cIGZWin *win, uint32_t flag, uint32_t value)
{
    win->SetFlag(flag, value);
}

// Local typed interface views for slots used by cTSWinProcOptionsPanel whose generated interfaces omit them.
class cITSGameStateControllerOptionsView : public padslots::PadAfter<cIGZUnknown, 21> {
public:
    virtual bool HasPendingSaveTransition() = 0; // slot 24 (0xc3c264): reads +0x7c > 0
    virtual bool CanResetNeighborhood() = 0;     // slot 25 (0xc3a3cd): gates kBtnActionA230 & locked-lot save prompt
};

class cITSTutorialManagerOptionsView : public padslots::PadAfter<cIGZUnknown, 16> {
public:
    virtual cIGZUnknown *GetPendingQuitObject() = 0; // slot 19 (0x24bde0): reads +0x94
};

class cITSWinProcModalProgressDialogView : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void ShowModal() = 0; // slot 4 (0x79af78)
};

class cITSUIDialogManagerOptionsView : public padslots::PadAfter<cIGZUnknown, 17> {
public:
    virtual cITSWinProcModalProgressDialogView *CreateModalProgressDialog() = 0; // slot 20 (0x6ca291)
};

cITSGameStateControllerOptionsView *OptionsView(ifaces::cITSGameStateController *ctrl)
{
    return reinterpret_cast<cITSGameStateControllerOptionsView *>(ctrl);
}

bool WinMgrIsModal(cIGZWinMgr *winMgr)
{
    return reinterpret_cast<ifaces::cIGZWinMgr *>(winMgr)->IsModal();
}

void SendQuitMessageHelper(uint32_t msgId)
{
    cRZAutoRefCount<cRZMessage2Standard> msg;
    msg = NewStandardMessage();
    if (msg.Get() != nullptr) {
        msg->SetType(msgId);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
    }
}

} // namespace

cTSWinProcOptionsPanel::cTSWinProcOptionsPanel()
{
    mMessageIds.insert(kMsgRefreshButtons);
    mMessageIds.insert(kMsgSaveComplete);
    mMessageIds.insert(kMsgModeReset);
    mMessageIds.insert(kMsgTabRequest);
}

cTSWinProcOptionsPanel::~cTSWinProcOptionsPanel() noexcept = default;

cITSWinProcOptionsPanel *__cdecl cTSWinProcOptionsPanel::Create()
{
    auto *obj = new cTSWinProcOptionsPanel();
    return obj ? static_cast<cITSWinProcOptionsPanel *>(obj) : nullptr;
}

void __cdecl cTSWinProcOptionsPanel::PostSaveCompleteMessage(uint8_t completed)
{
    cRZAutoRefCount<cRZMessage2Standard> msg;
    msg = NewStandardMessage();
    if (msg.Get() != nullptr) {
        msg->SetType(kMsgSaveComplete);
        msg->SetData1(completed);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
    }
}

void cTSWinProcOptionsPanel::SetSaveQuitButtonsEnabled(uint32_t enabled)
{
    auto *panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
    if (panelWin == nullptr) return;
    if (auto *quitBtn = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnQuitToNeighborhood))) {
        SetWinFlag(quitBtn, 2, enabled);
    }
    if (auto *saveBtn = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnSave))) {
        SetWinFlag(saveBtn, 2, enabled);
    }
}

bool cTSWinProcOptionsPanel::LoadSubPanel(ifaces::cIGZWin *parentWin, uint32_t scriptId, uint32_t clsid, uint32_t iid,
                                          void **out)
{
    if (parentWin == nullptr) return false;
    cRZAutoRefCount<cIGZUnknown> proc;
    if (!GZCOM()->GetClassObject(clsid, kIidGZWinProc, proc.AsPPVoid())) {
        return false;
    }
    cIGZScriptableControlSet *controls = nullptr;
    const bool loaded =
        LoadUIScript(scriptId, As<cIGZUnknown>(parentWin), reinterpret_cast<cIGZWinProc *>(proc.Get()), &controls,
                     true);
    if (!loaded) {
        if (controls != nullptr) controls->Release();
        return false;
    }
    if (auto *rootWin = reinterpret_cast<ifaces::cIGZWin *>(controls->GetWindowAt(0))) {
        rootWin->SetFlag(0x20, 1);
        if (mWinA200.Get() != nullptr) {
            rootWin->SetFlag(0x800, 1);
            rootWin->MoveNextTo(mWinA200.Get(), false);
            rootWin->SetFlag(0x800, 0);
        }
    }
    controls->SetOwnsWindows(false);
    const bool result = proc->QueryInterface(iid, out);
    controls->Release();
    return result;
}

void cTSWinProcOptionsPanel::SelectTab(uint32_t tabId)
{
    if (GetSecond() == nullptr) return;
    mActiveTab = tabId;

    FindChildAndSetEnabled(GetSecond(), kBtnTab1, mActiveTab == 1 ? 1u : 0u);
    FindChildAndSetEnabled(GetSecond(), kBtnTab2, mActiveTab == 2 ? 1u : 0u);
    FindChildAndSetEnabled(GetSecond(), kBtnTab3, mActiveTab == 3 ? 1u : 0u);
    FindChildAndSetEnabled(GetSecond(), kBtnTab5, mActiveTab == 5 ? 1u : 0u);
    FindChildAndSetEnabled(GetSecond(), kBtnTab6, mActiveTab == 6 ? 1u : 0u);
    FindChildAndSetEnabled(GetSecond(), kBtnTab7, mActiveTab == 7 ? 1u : 0u);

    if (mActiveSub.Get() != nullptr) {
        auto *panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
        panelWin->DestroyWindow(mActiveSub->GetWindow());
    }
    mActiveSub = nullptr;

    uint32_t scriptId = 0;
    uint32_t clsid = 0;
    switch (mActiveTab) {
    case 1: scriptId = 0x49060f03u; clsid = 0x4c9809e6u; break;
    case 2: scriptId = 0x49060f01u; clsid = 0x6c980aebu; break;
    case 3: scriptId = 0x49060f02u; clsid = 0x0c980b90u; break;
    case 5: scriptId = 0x49060f05u; clsid = 0x4cc750a9u; break;
    case 6: scriptId = 0x49060f08u; clsid = 0xedb7756fu; break;
    case 7: scriptId = 0x49060f06u; clsid = 0x11807f82u; break;
    default: break;
    }
    if (scriptId != 0) {
        LoadSubPanel(static_cast<ifaces::cIGZWin *>(GetSecond()), scriptId, clsid, cITSWinProcOptionsSubPanel::kIID,
                     mActiveSub.AsPPVoid());
    }

    auto *panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
    const int32_t oldHeight = panelWin->GetHeight();
    if (mActiveSub.Get() != nullptr && mActiveSub->GetWindow() != nullptr) {
        if (mWinA100.Get() != nullptr) {
            mActiveSub->GetWindow()->MoveTo(mWinA100->GetLeft(), 0);
            mWinA100->Hide();
        }
        panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
        panelWin->SetHeight(mActiveSub->GetWindow()->GetHeight());
        panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
        panelWin->SetWidth(mActiveSub->GetWindow()->GetRight());
        if (mActiveSub->GetWindow()->GetID() == kSpecialSubPanelWinId) {
            PostSubPanelChangedMessage(0);
            if (mWinA240.Get() != nullptr) mWinA240->Hide();
            if (mWinA250.Get() != nullptr) mWinA250->SetVisible(1);
            if (mActiveTab == 0) {
                mWinA200->SetWidth(static_cast<int32_t>(mDefaultWidth));
            } else {
                if (mGameModeId == kModeWideA || mGameModeId == kModeWideB) {
                    mWinA200->SetWidth(0xf9);
                } else if (mGameModeId == kModeNarrowA || mGameModeId == kModeNarrowB ||
                           mGameModeId == kModeNarrowC || mGameModeId == kModeNarrowD) {
                    mWinA200->SetWidth(0x95);
                }
                if (static_cast<cITSMainToolbar *>(GetCachedSingletonB())->PanelMode() == 1) {
                    mWinA200->SetWidth(0x95);
                }
            }
        } else {
            if (mWinA240.Get() != nullptr) mWinA240->SetVisible(1);
            if (mWinA250.Get() != nullptr) mWinA250->Hide();
        }
    } else {
        if (mWinA200.Get() != nullptr) {
            mWinA200->SetWidth(static_cast<int32_t>(mDefaultWidth));
            static_cast<ifaces::cIGZWin *>(mWinA200->GetParent())->SetWidth(static_cast<int32_t>(mDefaultWidth));
            panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
            panelWin->SetHeight(mWinA200->GetHeight());
            panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
            panelWin->SetWidth(mWinA200->GetRight());
        }
        if (mWinA100.Get() != nullptr) mWinA100->SetVisible(1);
        if (mWinA240.Get() != nullptr) mWinA240->SetVisible(1);
        if (mWinA250.Get() != nullptr) {
            mWinA250->Hide();
            PostSubPanelChangedMessage(1);
        }
    }

    if (mWinA200.Get() != nullptr) {
        AlignBottom(mWinA200.Get(), static_cast<ifaces::cIGZWin *>(GetSecond()));
    }
    if (mWinA000.Get() != nullptr) {
        AlignBottom(mWinA000.Get(), static_cast<ifaces::cIGZWin *>(GetSecond()));
    }
    if (mWinA100.Get() != nullptr) {
        AlignBottom(mWinA100.Get(), static_cast<ifaces::cIGZWin *>(GetSecond()));
    }

    panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
    panelWin->MoveBy(0, oldHeight - panelWin->GetHeight());
    if (mActiveSub.Get() != nullptr) {
        mActiveSub->Update();
    }
}

bool cTSWinProcOptionsPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsPanel::kIID) {
        *ppv = static_cast<cITSWinProcOptionsPanel *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsPanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message)) return false;

    auto *msgTarget = static_cast<cIGZMessageTarget2 *>(this);
    mMessageIds.AddNotifications(msgTarget, nullptr);

    ifaces::cITSGameStateController *controller = TSGlobals()->GetGameStateController();
    mGameModeId = controller->GetModeId();

    auto *panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
    if (panelWin == nullptr) return false;

    mWinA000 = nullptr;
    panelWin->GetChildInterfaceRecursive(kChildA000, kIidGZWin, mWinA000.AsPPVoid());
    mWinA100 = nullptr;
    panelWin->GetChildInterfaceRecursive(kChildA100, kIidGZWin, mWinA100.AsPPVoid());
    mWinA200 = nullptr;
    panelWin->GetChildInterfaceRecursive(kChildA200, kIidGZWin, mWinA200.AsPPVoid());
    mWinA240 = nullptr;
    panelWin->GetChildInterfaceRecursive(kChildA240, kIidGZWin, mWinA240.AsPPVoid());
    mWinA250 = nullptr;
    panelWin->GetChildInterfaceRecursive(kChildA250, kIidGZWin, mWinA250.AsPPVoid());

    if (mWinA200.Get() != nullptr) {
        mDefaultWidth = static_cast<uint32_t>(mWinA200->GetWidth());
    }

    cRZAutoRefCount<cIGZWinBtn> closeBtn;
    panelWin->GetChildInterfaceRecursive(kBtnTab2, cIGZWinBtn::kIID, closeBtn.AsPPVoid());
    ScopedRef svcB;
    AcquireAudioMusicManager(&svcB);
    ServiceQueryHolder svcQueryB;
    svcQueryB.QueryWithIdsB();
    if ((svcB.mObject == nullptr || svcQueryB.mObject == nullptr) && closeBtn.Get() != nullptr) {
        reinterpret_cast<ifaces::cIGZWin *>(closeBtn->GetWindow())->SetFlag(2, 0);
    }

    if (auto *btnA230 = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnActionA230))) {
        SetWinFlag(btnA230, 2, OptionsView(controller)->CanResetNeighborhood() ? 1u : 0u);
    }

    SetSaveQuitButtonsEnabled(1);

    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (auto *ucpState = toolbar->GetControlPanelState()) {
        ucpState->GetUint32(kUcpStateKey, &mActiveTab);
    }

    if (auto *gsc = static_cast<ifaces::cITSGameStateController *>(GetGameStateController())) {
        if (auto *lotInfo = static_cast<ifaces::cITSNeighborhoodInfo *>(gsc->GetNeighborhoodInfo())) {
            auto *winA211 = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnSaveAndQuit));
            auto *winA210 = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnSave));
            auto *winA241 = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnTab1));
            const bool isTutorial = lotInfo->MatchesName(const_cast<char *>("Tutorial"));
            if (isTutorial) {
                mActiveTab = 0;
            }
            if (winA211 != nullptr && winA210 != nullptr) {
                SetWinFlag(winA211, 1, isTutorial ? 1u : 0u);
                SetWinFlag(winA210, 1, !isTutorial ? 1u : 0u);
            }
            if (winA241 != nullptr) {
                SetWinFlag(winA241, 2, !isTutorial ? 1u : 0u);
            }
        }
    }

    if ((appinit::HasOptionBits(0x02) & 0xffu) == 0u &&
        (appinit::HasOptionBits(0x04) & 0xffu) == 0u &&
        (appinit::HasOptionBits(0x08) & 0xffu) == 0u &&
        (appinit::HasOptionBits(0x40) & 0xffu) == 0u &&
        (appinit::HasOptionBits(0x80) & 0xffu) == 0u &&
        (appinit::HasOptionBits(0x400) & 0xffu) == 0u &&
        (appinit::HasOptionBits(0x2000) & 0xffu) == 0u &&
        (appinit::HasOptionBits(0x10000) & 0xffu) == 0u) {
        SetWindowEnabled(panelWin, kBtnTab7, 0);
    }

    svcQueryB.ReleaseObject();
    svcB.ReleaseObject();
    return true;
}

bool cTSWinProcOptionsPanel::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (auto *ucpState = toolbar->GetControlPanelState()) {
        ucpState->SetUint32(kUcpStateKey, mActiveTab);
    }
    auto *msgTarget = static_cast<cIGZMessageTarget2 *>(this);
    mMessageIds.RemoveNotifications(msgTarget, nullptr);
    mActiveSub = nullptr;
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcOptionsPanel::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return false;
}

bool cTSWinProcOptionsPanel::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    const uint32_t controlId = message->param2;
    switch (controlId) {
    case kBtnTab2:
        SelectTab(mActiveTab == 2 ? 0u : 2u);
        return true;
    case kBtnTab3:
        SelectTab(mActiveTab == 3 ? 0u : 3u);
        return true;
    case kBtnTab5:
        SelectTab(mActiveTab == 5 ? 0u : 5u);
        return true;
    case kBtnTab6:
        SelectTab(mActiveTab == 6 ? 0u : 6u);
        return true;
    case kBtnTab7:
        SelectTab(mActiveTab == 7 ? 0u : 7u);
        return true;
    case kBtnTabClose:
        SelectTab(0u);
        return true;
    case kBtnTab1:
        SelectTab(mActiveTab != 1 ? 1u : 0u);
        return true;
    case kBtnSave: {
        cRZAutoRefCount<cRZMessage2Standard> msg;
        msg = NewStandardMessage();
        if (msg.Get() != nullptr) {
            bool sendMsg = true;
            msg->SetType(kMsgQuitSaveAction);
            ifaces::cITSGameStateController *gsc = TSGlobals()->GetGameStateController();
            auto *gscView = OptionsView(gsc);
            uint32_t data1 = 0x3801;
            if (!gscView->HasPendingSaveTransition() && !gsc->IsLotFlagsLocked()) {
                auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
                cTSString prompt;
                prompt.Construct(kSavePromptTable, kSavePromptEntryDefault, kStringGroupDialogs, kStringResType);
                if (toolbar->ShowDialog(prompt.AsInterface(), toolbar->GetGameTitle(), 3, 0, 0) != kSaveDialogConfirmed) {
                    return false;
                }
                data1 = 0x40000;
            }
            if (gsc->IsLotFlagsLocked() && !gscView->CanResetNeighborhood()) {
                PostSaveCompleteMessage(0);
                data1 = 0;
                auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
                cTSString prompt;
                prompt.ConstructEmpty();
                cTSString chosen;
                chosen.Construct(kSavePromptTable,
                                 gscView->HasPendingSaveTransition() ? kSavePromptEntryAlt : kSavePromptEntryDefault,
                                 kStringGroupDialogs, kStringResType);
                prompt.Assign(&chosen);
                const uint32_t dialogRes = toolbar->ShowDialog(prompt.AsInterface(), toolbar->GetGameTitle(), 3, 0, 0);
                PostSaveCompleteMessage(1);
                sendMsg = (dialogRes == kSaveDialogConfirmed);
                if (sendMsg) {
                    data1 = gscView->HasPendingSaveTransition() ? 0u : 0x40000u;
                    ifaces::cITSFamilyManager *familyMgr = TSGlobals()->GetFamilyManager();
                    auto *lotInfo = static_cast<ifaces::cITSLotInfo *>(gsc->GetNeighborhoodSubInfo());
                    if (familyMgr->GetApartmentFamilyByLot(lotInfo->GetLotNumber()) != gsc->GetActiveFamily()) {
                        cRZAutoRefCount<cRZMessage2Standard> lotMsg;
                        lotMsg = NewStandardMessage();
                        if (lotMsg.Get() != nullptr) {
                            lotMsg->SetType(kMsgLotChanged);
                            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(lotMsg.Get());
                        }
                    }
                }
            }
            msg->SetData1(data1);
            if (sendMsg) {
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
            }
        }
        return true;
    }
    case kBtnSaveAndQuit: {
        cRZAutoRefCount<cRZMessage2Standard> msg;
        msg = NewStandardMessage();
        if (msg.Get() != nullptr) {
            if (auto *uiSvcMgr = GetUIServiceManager()) {
                if (auto *svc10 = reinterpret_cast<cITSTutorialManagerOptionsView *>(uiSvcMgr->GetService10())) {
                    cIGZUnknown *pendingObj = svc10->GetPendingQuitObject();
                    msg->SetData1(4);
                    if (pendingObj == nullptr) {
                        msg->SetType(kMsgQuitNoSave);
                    } else {
                        msg->SetType(kMsgQuitSaveAction);
                        msg->SetIGZUnknown(pendingObj);
                    }
                }
            }
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
        }
        return true;
    }
    case kBtnQuitToNeighborhood: {
        cRZAutoRefCount<cRZMessage2Standard> msg;
        msg = NewStandardMessage();
        if (msg.Get() != nullptr) {
            // SafeDisc/SecuROM XBreak checks (0x647e34..0x647d84) dropped per notes/decisions.md, 2026-12-21
            // (user-approved 2026-12-21): authentic copies always pass 0x3801u.
            msg->SetType(kMsgQuitToNeighborhood);
            msg->SetData1(0x3801u);
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
        }
        return true;
    }
    case kBtnExitGame: {
        if (auto *msgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())) {
            cRZAutoRefCount<cRZMessage2Standard> msg;
            msg = NewStandardMessage();
            if (msg.Get() != nullptr) {
                msg->SetType(kMsgExitGame);
                msgServer->MessagePost(msg.Get(), false);
            }
        }
        return true;
    }
    case kBtnActionA230: {
        // SafeDisc/SecuROM XBreak checks (0x647d2c..0x647c7c) dropped per notes/decisions.md, 2026-12-21
        // (user-approved 2026-12-21): authentic copies always proceed when not modal.
        cIGZWinMgr *winMgr = static_cast<cIGZWinMgr *>(GetCachedWinMgr());
        if (!WinMgrIsModal(winMgr)) {
            if (auto *uiSvcMgr = GetUIServiceManager()) {
                auto *dialogMgr = reinterpret_cast<cITSUIDialogManagerOptionsView *>(uiSvcMgr->GetService2());
                if (cITSWinProcModalProgressDialogView *progressDlg = dialogMgr->CreateModalProgressDialog()) {
                    cRZAutoRefCount<cRZMessage2Standard> msg;
                    msg = NewStandardMessage();
                    if (msg.Get() != nullptr) {
                        if (auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
                            toolbar->MarkModified();
                        }
                        msg->SetType(kMsgResetNeighborhood);
                        msg->SetData1(0);
                        msg->SetData2(0);
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
                        progressDlg->ShowModal();
                    }
                }
            }
        }
        return true;
    }
    default:
        return false;
    }
}

void cTSWinProcOptionsPanel::UnidentifiedPanel4()
{
    SelectTab(mActiveTab);
    ifaces::cITSGameStateController *gsc = TSGlobals()->GetGameStateController();
    SetSaveQuitButtonsEnabled(1);
    auto *panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
    if (panelWin == nullptr) return;
    if (auto *btnA230 = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnActionA230))) {
        SetWinFlag(btnA230, 2, OptionsView(gsc)->CanResetNeighborhood() ? 1u : 0u);
    }
}

void cTSWinProcOptionsPanel::SetShown(bool shown)
{
    if (!shown && mActiveSub.Get() != nullptr) {
        mActiveSub->SetShown(false);
    }
    cTSWinProcUCPSubPanel::SetShown(shown);
}

uint32_t cTSWinProcOptionsPanel::UnidentifiedPanel11(uint32_t id)
{
    const bool match = (id == kTabCmd7 || id == kTabCmd1 || id == kTabCmd2 || id == kTabCmd3 || id == kTabCmd5 ||
                        id == kTabCmd6 || id == kTabCmd0);
    return match ? 1u : 0u;
}

void cTSWinProcOptionsPanel::UnidentifiedPanel12(uint32_t id)
{
    uint32_t tab = 0;
    if (id == kTabCmd7) tab = 7;
    else if (id == kTabCmd1) tab = 1;
    else if (id == kTabCmd2) tab = 2;
    else if (id == kTabCmd3) tab = 3;
    else if (id == kTabCmd5) tab = 5;
    else if (id == kTabCmd6) tab = 6;
    else if (id == kTabCmd0) tab = 0;
    else return;
    SelectTab(tab);
}

bool cTSWinProcOptionsPanel::DoMessage(void *message)
{
    if (message == nullptr) return false;
    cRZAutoRefCount<cIGZMessage2Standard> stdMsg;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, stdMsg.AsPPVoid())) {
        return false;
    }

    const uint32_t msgId = stdMsg->GetType();
    if (msgId == kMsgTabRequest) {
        const uint32_t activeTab = mActiveTab;
        if (activeTab != 0) {
            SelectTab(0);
            SelectTab(activeTab);
        }
    } else if (msgId == kMsgSaveComplete) {
        SendQuitMessageHelper(kMsgRefreshButtons);
    } else if (msgId == kMsgModeReset) {
        SendQuitMessageHelper(kMsgRefreshButtons);
        auto *panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
        if (auto *btnA230 = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnActionA230))) {
            SetWinFlag(btnA230, 2, 0);
        }
    } else if (msgId == kMsgRefreshButtons) {
        SetSaveQuitButtonsEnabled(1);
        auto *panelWin = static_cast<ifaces::cIGZWin *>(GetSecond());
        if (auto *btnA230 = static_cast<ifaces::cIGZWin *>(panelWin->GetChildWindowFromIDRecursive(kBtnActionA230))) {
            auto *gsc = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
            SetWinFlag(btnA230, 2, OptionsView(gsc)->CanResetNeighborhood() ? 1u : 0u);
        }
    }
    return true;
}

using Adapters = cTSWinProcOptionsPanelAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSWinProcOptionsPanel *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsPanel::~cTSWinProcOptionsPanel();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsPanel));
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

bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}

void __fastcall Adapters::UnidentifiedPanel4(cITSWinProcUCPSubPanel *face)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel4();
}

void __fastcall Adapters::SetShown(cITSWinProcUCPSubPanel *face, void *, bool shown)
{
    static_cast<Self *>(face)->Self::SetShown(shown);
}

uint32_t __fastcall Adapters::UnidentifiedPanel11(cITSWinProcUCPSubPanel *face, void *, uint32_t id)
{
    return static_cast<Self *>(face)->Self::UnidentifiedPanel11(id);
}

void __fastcall Adapters::UnidentifiedPanel12(cITSWinProcUCPSubPanel *face, void *, uint32_t id)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel12(id);
}

bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}

void __fastcall Adapters::SetSaveQuitButtonsEnabled(Self *self, void *, uint32_t enabled)
{
    self->Self::SetSaveQuitButtonsEnabled(enabled);
}

bool __fastcall Adapters::LoadSubPanel(Self *self, void *, ifaces::cIGZWin *parentWin, uint32_t scriptId,
                                       uint32_t clsid, uint32_t iid, void **out)
{
    return self->Self::LoadSubPanel(parentWin, scriptId, clsid, iid, out);
}

void __fastcall Adapters::SelectTab(Self *self, void *, uint32_t tabId)
{
    self->Self::SelectTab(tabId);
}
