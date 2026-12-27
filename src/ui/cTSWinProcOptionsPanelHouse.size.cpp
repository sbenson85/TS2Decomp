#include "ui/cTSWinProcOptionsPanelHouse.h"

#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSSimSystem.h"

#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelHouse_Constructor=??0cTSWinProcOptionsPanelHouse@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelHouse_Destructor=??1cTSWinProcOptionsPanelHouse@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelHouse_vftable=??_7cTSWinProcOptionsPanelHouse@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelHouse_face_vftable=??_7cTSWinProcOptionsPanelHouse@@6BcITSWinProcOptionsSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelHouse_msg_vftable=??_7cTSWinProcOptionsPanelHouse@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelHouse_house_vftable=??_7cTSWinProcOptionsPanelHouse@@6B@")

cTSWinProcOptionsPanelHouse::cTSWinProcOptionsPanelHouse() = default;

cTSWinProcOptionsPanelHouse::~cTSWinProcOptionsPanelHouse() noexcept = default;

cITSWinProcOptionsPanelHouse *__cdecl cTSWinProcOptionsPanelHouse::Create()
{
    auto *obj = new cTSWinProcOptionsPanelHouse();
    return obj ? static_cast<cITSWinProcOptionsPanelHouse *>(obj) : nullptr;
}

bool cTSWinProcOptionsPanelHouse::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsPanelHouse::kIID) {
        *ppv = static_cast<cITSWinProcOptionsPanelHouse *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcOptionsSubPanel::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsPanelHouse::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPanelWindow = window;
    return cTSWinProcOptionsSubPanel::OnGenMessage5(window, message);
}

bool cTSWinProcOptionsPanelHouse::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPanelWindow = nullptr;
    return cTSWinProcOptionsSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcOptionsPanelHouse::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return false;
}

bool cTSWinProcOptionsPanelHouse::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    const uint32_t controlId = message->param2;
    SelectRadioButton(controlId);
    if (controlId == kBtnFreeWillOn) {
        auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        if (simSys != nullptr) simSys->SetFreeWill(1);
    } else if (controlId == kBtnFreeWillOff) {
        auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        if (simSys != nullptr) simSys->SetFreeWill(0);
    } else if (controlId == kBtnObjectErrorsOn) {
        auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        if (simSys != nullptr) simSys->SetFlagA9(1);
    } else if (controlId == kBtnObjectErrorsOff) {
        auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        if (simSys != nullptr) simSys->SetFlagA9(0);
    } else if (controlId == kBtnResetDefaults) {
        ResetDefaults();
    }
    return false;
}

void cTSWinProcOptionsPanelHouse::SelectRadioButton(uint32_t controlId)
{
    if (mPanelWindow.Get() == nullptr) return;
    cRZAutoRefCount<cIGZWinBtn> selectedBtn;
    if (mPanelWindow->GetChildInterfaceRecursive(controlId, cIGZWinBtn::kIID, selectedBtn.AsPPVoid())) {
        selectedBtn->SetStyle(cIGZWinBtn::kStyleOn, 1);
    }
    cRZAutoRefCount<cIGZWinBtn> siblingBtn;
    if (mPanelWindow->GetChildInterfaceRecursive(controlId + 1, cIGZWinBtn::kIID, siblingBtn.AsPPVoid()) ||
        mPanelWindow->GetChildInterfaceRecursive(controlId - 1, cIGZWinBtn::kIID, siblingBtn.AsPPVoid())) {
        siblingBtn->SetStyle(cIGZWinBtn::kStyleOn, 0);
    }
}

void cTSWinProcOptionsPanelHouse::ResetDefaults()
{
    auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (simSys != nullptr) {
        simSys->SetFreeWill(1);
        simSys->SetFlagA9(1);
    }
    Update();
}

void cTSWinProcOptionsPanelHouse::Update()
{
    auto *simSys = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    uint8_t freeWill = 1;
    uint8_t objectErrors = 1;
    if (simSys != nullptr) {
        freeWill = simSys->GetFreeWill();
        objectErrors = simSys->GetFlagA9();
    }
    SelectRadioButton(freeWill != 0 ? kBtnFreeWillOn : kBtnFreeWillOff);
    SelectRadioButton(objectErrors != 0 ? kBtnObjectErrorsOn : kBtnObjectErrorsOff);
    cTSWinProcOptionsSubPanel::Update();
}

using Adapters = cTSWinProcOptionsPanelHouseAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSWinProcOptionsPanelHouse *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsPanelHouse::~cTSWinProcOptionsPanelHouse();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsPanelHouse));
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

void __fastcall Adapters::SelectRadioButton(Self *self, void *, uint32_t controlId)
{
    self->Self::SelectRadioButton(controlId);
}

void __fastcall Adapters::ResetDefaults(Self *self)
{
    self->Self::ResetDefaults();
}

void __fastcall Adapters::Update(cITSWinProcOptionsSubPanel *face)
{
    static_cast<Self *>(face)->Self::Update();
}
