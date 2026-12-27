#include "ui/cTSWinProcOptionsPanelGameplay.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZWin.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSConfigurationManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSKissingPointsCodesDialog.h"
#include "ifaces/cITSUIDialogManager.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/cTSSimSystem.h"
#include "ui/ChildWindows.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcCustomObjectDialog.h"
#include "ui/cTSWinProcOptionsPanelGameTips.h"

#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelGameplay_Constructor=??0cTSWinProcOptionsPanelGameplay@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelGameplay_Destructor=??1cTSWinProcOptionsPanelGameplay@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelGameplay_vftable=??_7cTSWinProcOptionsPanelGameplay@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelGameplay_face_vftable=??_7cTSWinProcOptionsPanelGameplay@@6BcITSWinProcOptionsSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelGameplay_msg_vftable=??_7cTSWinProcOptionsPanelGameplay@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelGameplay_gameplay_vftable=??_7cTSWinProcOptionsPanelGameplay@@6B@")

cTSWinProcOptionsPanelGameplay::cTSWinProcOptionsPanelGameplay() = default;

cTSWinProcOptionsPanelGameplay::~cTSWinProcOptionsPanelGameplay() noexcept = default;

cITSWinProcOptionsPanelGameplay *__cdecl cTSWinProcOptionsPanelGameplay::Create()
{
    auto *obj = new cTSWinProcOptionsPanelGameplay();
    return obj ? static_cast<cITSWinProcOptionsPanelGameplay *>(obj) : nullptr;
}

void __cdecl cTSWinProcOptionsPanelGameplay::OpenKissingPointsCodesDialog()
{
    ScopedRef uiSvcMgrRef;
    uiSvcMgrRef.AcquireUIServiceManagerRef();
    {
        cRZAutoRefCount<ifaces::cITSKissingPointsCodesDialog> dialog;
        auto *uiSvcMgr = static_cast<cITSUIServiceManager *>(uiSvcMgrRef.mObject);
        if (uiSvcMgr != nullptr) {
            auto *dialogMgr = As<ifaces::cITSUIDialogManager>(uiSvcMgr->GetService2());
            if (dialogMgr != nullptr) {
                dialog = dialogMgr->GetKissingPointsCodesDialog();
            }
        }
        if (dialog.Get() != nullptr) {
            dialog->ShowModal();
        }
    }
    uiSvcMgrRef.ReleaseObject();
}

bool cTSWinProcOptionsPanelGameplay::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsPanelGameplay::kIID) {
        *ppv = static_cast<cITSWinProcOptionsPanelGameplay *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcOptionsSubPanel::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsPanelGameplay::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPanelWindow = window;
    cITSGlobals *globals = TSGlobals();
    ifaces::cITSGameStateController *controller = globals->GetGameStateController();
    if (controller != nullptr) {
        const uint32_t mode = controller->GetModeId();
        bool locked = (mode == kModeIdA || mode == kModeNeighborhood || mode == kModeIdC || mode == kModeIdD);
        auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar->PanelMode() == 1) locked = true;

        SetChildFlagNotify(mPanelWindow.Get(), kChildLockedGroup, locked ? 1u : 0u, 0);
        SetChildFlagNotify(mPanelWindow.Get(), kChildActiveGroup, locked ? 0u : 1u, 0);
        if (!locked) {
            FindChildAndSetEnabled(mPanelWindow.Get(), kBtnDisabledWhenUnlocked, 0);
            FindChildAndSetEnabled(mPanelWindow.Get(), kBtnEnabledWhenUnlocked, 1);
        }

        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);

        gz::AnyBoolean useShaders(0);
        {
            GZServiceString key("useShaders");
            settings->GetPropertyValue(&key, &useShaders);
        }
        gz::AnyUint32 hwMajorPSVersion(0);
        {
            GZServiceString key("hwMajorPSVersion");
            settings->GetPropertyValue(&key, &hwMajorPSVersion);
        }

        const uint32_t showShaderGroup = (useShaders.mValue != 0 && hwMajorPSVersion.mValue > 1u) ? 1u : 0u;
        SetChildFlagNotify(mPanelWindow.Get(), kChildShaderOptionsGroup, showShaderGroup, 0);
        settingsRef.ReleaseObject();
    }

    SetChildFlagNotify(mPanelWindow.Get(), kBtnKissingPointsCodes, 0, 0);
    return cTSWinProcOptionsSubPanel::OnGenMessage5(window, message);
}

bool cTSWinProcOptionsPanelGameplay::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPanelWindow = nullptr;
    return cTSWinProcOptionsSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcOptionsPanelGameplay::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return false;
}

bool cTSWinProcOptionsPanelGameplay::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    const uint32_t controlId = message->param2;
    if (controlId == kBtnResetGameTips) {
        cTSWinProcOptionsPanelGameTips::ResetGameTips();
    } else if (controlId == kBtnCustomContentDialog) {
        cRZAutoRefCount<cTSWinProcCustomObjectDialog> dialog;
        dialog = new cTSWinProcCustomObjectDialog();
        if (dialog) {
            dialog->LoadDialog();
            dialog->ShowModal(true);
        }
    } else if (controlId == kBtnKissingPointsCodes) {
        OpenKissingPointsCodesDialog();
    } else if (controlId == kBtnResetDefaults) {
        ResetDefaults();
    } else if (controlId == kBtnFreeWillOn) {
        FindChildAndSetEnabled(mPanelWindow.Get(), kBtnFreeWillOn, 1);
        FindChildAndSetEnabled(mPanelWindow.Get(), kBtnFreeWillOff, 0);
        auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        if (simSys != nullptr) simSys->SetFreeWill(1);
    } else if (controlId == kBtnFreeWillOff) {
        FindChildAndSetEnabled(mPanelWindow.Get(), kBtnFreeWillOn, 0);
        FindChildAndSetEnabled(mPanelWindow.Get(), kBtnFreeWillOff, 1);
        auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        if (simSys != nullptr) simSys->SetFreeWill(0);
    } else {
        return false;
    }
    return true;
}

void cTSWinProcOptionsPanelGameplay::ResetDefaults()
{
    auto *configMgr = As<ifaces::cITSConfigurationManager>(TSGlobals()->GetConfigurationManager());
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);

    auto restoreBool = [&](const char *name, uint8_t initial) {
        gz::AnyBoolean val(initial);
        configMgr->GetDefaultProperty(name, &val);
        GZServiceString key(name);
        settings->SetProperty(&key, &val);
    };

    restoreBool("SimInBackground", 0);
    restoreBool("edgeScrolling", 0);
    restoreBool("quickTips", 0);
    restoreBool("autoLogin", 1);
    restoreBool("allowCustomContent", 0);
    restoreBool("displayCustomObjectInfo", 0);
    restoreBool("rotateCameraSims1Mode", 0);
    restoreBool("clickableLotImposters", 0);

    {
        gz::AnyUint32 fadeDistance(0);
        configMgr->GetDefaultProperty("neighborhoodPropFadeDistance", &fadeDistance);
        GZServiceString key("neighborhoodPropFadeDistance");
        settings->SetProperty(&key, &fadeDistance);
    }

    uint32_t savedValue = 0;
    configMgr->GetSavedOptionValue("EnableNeighborhoodOccupantsInLot", &savedValue);
    configMgr->SetOptionValue("EnableNeighborhoodOccupantsInLot", savedValue);
    configMgr->GetSavedOptionValue("EnableLotImpostersInLot", &savedValue);
    configMgr->SetOptionValue("EnableLotImpostersInLot", savedValue);
    configMgr->GetSavedOptionValue("LotSkirtSizeIncrease", &savedValue);
    configMgr->SetOptionValue("LotSkirtSizeIncrease", savedValue);

    auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (simSys != nullptr) simSys->SetFreeWill(1);

    Update();
    settingsRef.ReleaseObject();
}

void cTSWinProcOptionsPanelGameplay::Update()
{
    auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (simSys != nullptr) {
        const uint8_t freeWill = simSys->GetFreeWill();
        FindChildAndSetEnabled(mPanelWindow.Get(), kBtnFreeWillOn, freeWill);
        FindChildAndSetEnabled(mPanelWindow.Get(), kBtnFreeWillOff, freeWill == 0 ? 1u : 0u);
    }

    if ((appinit::HasOptionBits(kOptionBitNeighborhoodDecor) & 0xffu) == 0u) {
        if (IsChildVisible(As<::cIGZWin>(mPanelWindow.Get()), kChildShaderOptionsGroup)) {
            cRZAutoRefCount<ifaces::cIGZWin> child;
            if (mPanelWindow->GetChildInterfaceRecursive(kChildShaderOptionsGroup, kIidGZWin, child.AsPPVoid()) &&
                child.Get() != nullptr) {
                SetWindowEnabled(child.Get(), 0, 0);
                SetWindowEnabled(child.Get(), 1, 0);
                SetWindowEnabled(child.Get(), 2, 0);
            }
        }
    }

    cTSWinProcOptionsSubPanel::Update();
}

using Adapters = cTSWinProcOptionsPanelGameplayAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSWinProcOptionsPanelGameplay *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsPanelGameplay::~cTSWinProcOptionsPanelGameplay();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsPanelGameplay));
    return self;
}

bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}

bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}

void __fastcall Adapters::ResetDefaults(Self *self)
{
    self->Self::ResetDefaults();
}

void __fastcall Adapters::Update(cITSWinProcOptionsSubPanel *face)
{
    static_cast<Self *>(face)->Self::Update();
}
