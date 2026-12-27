#include "ui/cTSWinProcOptionsPanelPerformance.h"

#include "app/AppInit.h"
#include "gz/cGZAny.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIPixelFormat.h"
#include "gz/GraphicServices.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSConfigurationManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cIGZLegacyImage.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cTSConfigDevice.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <set>
#include <string>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelPerformance_Constructor=??0cTSWinProcOptionsPanelPerformance@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelPerformance_Destructor=??1cTSWinProcOptionsPanelPerformance@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelPerformance_vftable=??_7cTSWinProcOptionsPanelPerformance@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelPerformance_face_vftable=??_7cTSWinProcOptionsPanelPerformance@@6BcITSWinProcOptionsSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelPerformance_msg_vftable=??_7cTSWinProcOptionsPanelPerformance@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelPerformance_perf_vftable=??_7cTSWinProcOptionsPanelPerformance@@6B@")

namespace {

constexpr uint32_t kMsgDisplayApplied = 0x2ccf4bf9;
constexpr uint32_t kDialogDeclined = 0x53018149;
constexpr uint32_t kIidWinText = 0x2797d85a;
constexpr uint16_t kRevertTextTable = 0x80;
constexpr uint16_t kRevertTextEntry = 0x10;
constexpr uint32_t kRevertCountdownSeconds = 16;

void *const *VTableOf(const void *target)
{
    void *vt = nullptr;
    std::memcpy(&vt, target, sizeof vt);
    return static_cast<void *const *>(vt);
}

nGZGraphic4::cIPixelFormat *QueryPixelFormat(void *pfMgr, uint32_t bpp, uint32_t a, uint32_t r, uint32_t g, uint32_t b)
{
    void *const *vt = VTableOf(pfMgr);
    using Fn = nGZGraphic4::cIPixelFormat *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    return reinterpret_cast<Fn>(vt[6])(pfMgr, bpp, a, r, g, b);
}

struct DisplayModeIter {
    cIGZUnknown *mCursor = nullptr; // +0x00
    cIGZUnknown *mBegin = nullptr;  // +0x04
    cIGZUnknown *mEnd = nullptr;    // +0x08

    ~DisplayModeIter()
    {
        if (mEnd != nullptr) mEnd->Release();
        if (mBegin != nullptr) mBegin->Release();
        if (mCursor != nullptr) mCursor->Release();
    }

    bool AtEnd() const
    {
        void *const *vt = VTableOf(mCursor);
        using Fn = bool(__thiscall *)(cIGZUnknown *, cIGZUnknown *);
        return reinterpret_cast<Fn>(vt[4])(mCursor, mEnd);
    }

    void Current(cTSWinProcOptionsPanelPerformance::DisplayMode *out) const
    {
        void *const *vt = VTableOf(mCursor);
        using Fn = void(__thiscall *)(cIGZUnknown *, cTSWinProcOptionsPanelPerformance::DisplayMode *);
        reinterpret_cast<Fn>(vt[5])(mCursor, out);
    }

    void Next()
    {
        void *const *vt = VTableOf(mCursor);
        using Fn = void(__thiscall *)(cIGZUnknown *);
        reinterpret_cast<Fn>(vt[6])(mCursor);
    }
};

static_assert(sizeof(DisplayModeIter) == 0x0c, "DisplayModeIter size");

void *GetDeviceEnum(cIGZUnknown *device)
{
    void *const *vt = VTableOf(device);
    using Fn = void *(__thiscall *)(cIGZUnknown *);
    return reinterpret_cast<Fn>(vt[16])(device);
}

void EnumDisplayModes(void *deviceEnum, DisplayModeIter *out, nGZGraphic4::cIPixelFormat *pixelFormat)
{
    void *const *vt = VTableOf(deviceEnum);
    using Fn = void(__thiscall *)(void *, DisplayModeIter *, nGZGraphic4::cIPixelFormat *);
    reinterpret_cast<Fn>(vt[7])(deviceEnum, out, pixelFormat);
}

bool DeviceIsWindowed(cIGZUnknown *device)
{
    void *const *vt = VTableOf(device);
    using Fn = bool(__thiscall *)(cIGZUnknown *);
    return reinterpret_cast<Fn>(vt[37])(device);
}

uint32_t DeviceMaxAntialiasing(void *deviceEnum, uint32_t a,
                               nGZGraphic4::cIPixelFormat *pf1, nGZGraphic4::cIPixelFormat *pf2)
{
    void *const *vt = VTableOf(deviceEnum);
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, nGZGraphic4::cIPixelFormat *, nGZGraphic4::cIPixelFormat *);
    return reinterpret_cast<Fn>(vt[18])(deviceEnum, a, pf1, pf2);
}

uint32_t GetImageWidth(cIGZLegacyImage *image)
{
    return static_cast<uint32_t>(reinterpret_cast<ifaces::cIGZLegacyImage *>(image)->GetWidth());
}

uint32_t GetImageHeight(cIGZLegacyImage *image)
{
    return static_cast<uint32_t>(reinterpret_cast<ifaces::cIGZLegacyImage *>(image)->GetHeight());
}

ifaces::cIGZWin *GetButtonWindow(cIGZWinBtn *btn)
{
    return reinterpret_cast<ifaces::cIGZWin *>(btn->GetWindow());
}

void SetFocusWindow(cIGZWinMgr *winMgr, ifaces::cIGZWin *win)
{
    reinterpret_cast<ifaces::cIGZWinMgr *>(winMgr)->SetFocus(win);
}

ifaces::cIGZWin *GetMainWindow(cIGZWinMgr *winMgr)
{
    return static_cast<ifaces::cIGZWin *>(reinterpret_cast<ifaces::cIGZWinMgr *>(winMgr)->GetMainWindow());
}

cIGZFont *GetFontById(cIGZUnknown *fontMgr, uint32_t fontId)
{
    void *const *vt = VTableOf(fontMgr);
    using Fn = cIGZFont *(__thiscall *)(cIGZUnknown *, uint32_t);
    return reinterpret_cast<Fn>(vt[5])(fontMgr, fontId);
}

cRZMessage2Standard *NewStandardMessage()
{
    void *mem = RZMemory::Malloc(sizeof(cRZMessage2Standard));
    if (mem == nullptr) return nullptr;
    auto *msg = static_cast<cRZMessage2Standard *>(mem);
    msg->Construct();
    return msg;
}

void LoadImageInto(uint32_t resId, cRZAutoRefCount<cIGZLegacyImage> &slot)
{
    ui_image::LoadUIImageResource(resId, cTSWinProcOptionsPanelPerformance::kImageResourceIid,
                                  slot.AsPPVoid(),
                                  cTSWinProcOptionsPanelPerformance::kImageGroupId);
}

uint32_t GetCfgOption(ifaces::cITSConfigurationManager *cfgMgr, const char *name)
{
    void *const *vt = VTableOf(cfgMgr);
    using Fn = void(__thiscall *)(ifaces::cITSConfigurationManager *, const char *, uint32_t *);
    uint32_t val = 0;
    reinterpret_cast<Fn>(vt[14])(cfgMgr, name, &val);
    return val;
}

uint32_t GetCfgDefaultOption(ifaces::cITSConfigurationManager *cfgMgr, const char *name)
{
    uint32_t val = 0;
    cfgMgr->GetSavedOptionValue(name, &val);
    return val;
}

void SetCfgOption(ifaces::cITSConfigurationManager *cfgMgr, const char *name, uint32_t val)
{
    cfgMgr->SetOptionValue(name, val);
}

void CallServiceDBeginUpdate()
{
    auto *svcD = static_cast<cIGZUnknown *>(GetCachedServiceObjectD());
    void *const *vt = VTableOf(svcD);
    using GetSubFn = cIGZUnknown *(__thiscall *)(cIGZUnknown *);
    cIGZUnknown *sub = reinterpret_cast<GetSubFn>(vt[33])(svcD);
    void *const *svt = VTableOf(sub);
    using BeginFn = void(__thiscall *)(cIGZUnknown *, uint32_t);
    reinterpret_cast<BeginFn>(svt[12])(sub, 0xfu);
}

void CallServiceDEndUpdate()
{
    auto *svcD = static_cast<cIGZUnknown *>(GetCachedServiceObjectD());
    void *const *vt = VTableOf(svcD);
    using GetSubFn = cIGZUnknown *(__thiscall *)(cIGZUnknown *);
    cIGZUnknown *sub = reinterpret_cast<GetSubFn>(vt[33])(svcD);
    void *const *svt = VTableOf(sub);
    using EndFn = void(__thiscall *)(cIGZUnknown *);
    reinterpret_cast<EndFn>(svt[13])(sub);
}

void SetWinTextCaption(cIGZUnknown *winText, const cRZString *text)
{
    void *const *vt = VTableOf(winText);
    using Fn = void(__thiscall *)(cIGZUnknown *, const cRZString *);
    reinterpret_cast<Fn>(vt[10])(winText, text);
}

void NotifyConfigSubObject(cIGZUnknown *cfgChangeMgr)
{
    void *const *vt = VTableOf(cfgChangeMgr);
    using GetSubFn = cIGZUnknown *(__thiscall *)(cIGZUnknown *);
    cIGZUnknown *sub = reinterpret_cast<GetSubFn>(vt[20])(cfgChangeMgr);
    void *const *svt = VTableOf(sub);
    using NotifyFn = void(__thiscall *)(cIGZUnknown *);
    reinterpret_cast<NotifyFn>(svt[6])(sub);
}

uint32_t GetPixelFormatBpp(nGZGraphic4::cIPixelFormat *pixelFormat)
{
    return static_cast<uint32_t>(pixelFormat->GetBitsPerPixel());
}

cRZString BuildRevertPrompt(uint32_t seconds)
{
    cTSString base;
    base.Construct(kRevertTextTable, kRevertTextEntry, cTSWinProcOptionsPanelPerformance::kStringGroupUI,
                   cTSWinProcOptionsPanelPerformance::kStringResType);
    cRZString prompt(base.mString.mString);
    cRZString suffix;
    suffix.Sprintf("\n%d", seconds);
    prompt.mString.append(suffix.mString);
    return prompt;
}

bool SyncThreeWayOption(ifaces::cITSConfigurationManager *cfgMgr, ifaces::cIGZWin *panelWin, const char *key,
                        uint32_t btn1, uint32_t val1, uint32_t btn2, uint32_t val2, uint32_t btn3, uint32_t val3,
                        uint32_t *outOldVal)
{
    *outOldVal = GetCfgOption(cfgMgr, key);
    if (FindChildIsOn(panelWin, btn1) != 0) {
        if (*outOldVal != val1) {
            SetCfgOption(cfgMgr, key, val1);
            return true;
        }
    } else if (FindChildIsOn(panelWin, btn2) != 0) {
        if (*outOldVal != val2) {
            SetCfgOption(cfgMgr, key, val2);
            return true;
        }
    } else if (btn3 != 0 && FindChildIsOn(panelWin, btn3) != 0) {
        if (*outOldVal != val3) {
            SetCfgOption(cfgMgr, key, val3);
            return true;
        }
    }
    return false;
}

} // namespace

cTSWinProcOptionsPanelPerformance::cTSWinProcOptionsPanelPerformance()
    : mModeMap(), mSavedMode(), mCurrentMode(), mTextColors{0xff000000, 0xff000000, 0xff000000, 0xff000000, 0xff000000}
{
    mRevertTimer.Construct(kStopwatchModeMs);
}

cTSWinProcOptionsPanelPerformance::~cTSWinProcOptionsPanelPerformance() noexcept = default;

cITSWinProcOptionsPanelPerformance *__cdecl cTSWinProcOptionsPanelPerformance::Create()
{
    auto *obj = new cTSWinProcOptionsPanelPerformance();
    return obj ? static_cast<cITSWinProcOptionsPanelPerformance *>(obj) : nullptr;
}

bool cTSWinProcOptionsPanelPerformance::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsPanelPerformance::kIID) {
        *ppv = static_cast<cITSWinProcOptionsPanelPerformance *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcOptionsSubPanel::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsPanelPerformance::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgTimerTick) {
        TickRevertTimer();
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcOptionsPanelPerformance::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPanelWindow = window;
    ifaces::cITSGameStateController *controller = TSGlobals()->GetGameStateController();
    mGameModeId = controller->GetModeId();

    LoadImageInto(kImageScrollbarArrows, mScrollbarArrows);
    LoadImageInto(kImageScrollbarContainer, mScrollbarContainer);
    LoadImageInto(kImageSelection, mSelectionImage);

    mAAScrollbar = nullptr;
    mPanelWindow->GetChildInterfaceRecursive(kCtrlAAScrollbar, cIGZWinScrollbar2::kIID, mAAScrollbar.AsPPVoid());
    mApplyButton = nullptr;
    mPanelWindow->GetChildInterfaceRecursive(kCtrlApplyButton, cIGZWinBtn::kIID, mApplyButton.AsPPVoid());

    const bool enableShadows = !(mGameModeId == kModeIdA || mGameModeId == kModeNeighborhood ||
                                 mGameModeId == kModeIdC || mGameModeId == kModeIdD);
    SetShadowsEnabled(enableShadows ? 1u : 0u);

    mTextColors[0] = 0xff050671;
    mTextColors[1] = 0xff050671;
    mTextColors[2] = 0xffccd6ff;
    mTextColors[3] = 0xff545569;
    mTextColors[4] = 0xff99a0b7;

    SetupResolutionList();
    SetupRefreshRateList();

    auto *msgTarget = static_cast<cIGZMessageTarget2 *>(this);
    auto *msgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    msgServer->AddNotification(msgTarget, kMsgDisplayChangeA);
    msgServer->AddNotification(msgTarget, kMsgDisplayChangeB);

    return cTSWinProcOptionsSubPanel::OnGenMessage5(window, message);
}

bool cTSWinProcOptionsPanelPerformance::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPanelWindow = nullptr;
    auto *msgTarget = static_cast<cIGZMessageTarget2 *>(this);
    auto *msgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    msgServer->RemoveNotification(msgTarget, kMsgDisplayChangeA);
    msgServer->RemoveNotification(msgTarget, kMsgDisplayChangeB);
    return cTSWinProcOptionsSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcOptionsPanelPerformance::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandListSelection) {
        if (message->param2 == kCtrlListResolution) {
            cRZString text;
            mResolutionList->GetCellText(message->param3, 1, text.AsInterface());
            std::sscanf(text.ToChar(), "%ux%u", &mCurrentMode.mWidth, &mCurrentMode.mHeight);
            PopulateRefreshRates();
            if (!DeviceIsWindowed(mDevice)) {
                if (mRefreshRateList.Get() != nullptr) {
                    mRefreshRateList->ClearRows(true);
                    GetButtonWindow(mApplyButton.Get())->SetFlag(2, 0);
                }
            } else {
                GetButtonWindow(mApplyButton.Get())->SetFlag(2, 1);
            }
        } else if (message->param2 == kCtrlListRefreshRate) {
            if (DeviceIsWindowed(mDevice)) {
                cRZString text;
                mRefreshRateList->GetCellText(message->param3, 1, text.AsInterface());
                std::sscanf(text.ToChar(), "%u", &mCurrentMode.mRefreshRate);
            }
        }
        SetFocusWindow(static_cast<cIGZWinMgr *>(GetCachedWinMgr()), mPanelWindow.Get());
        return true;
    }

    if (message->param1 == kCommandButtonClick) {
        return OnButtonClick(window, message);
    }

    if (message->param1 == kCommandRevertDisplay) {
        mRevertTimer.Stop();
        cRZAutoRefCount<ifaces::cIGZWin> dialog;
        if (auto *winMgr = static_cast<cIGZWinMgr *>(GetCachedWinMgr())) {
            if (auto *root = GetMainWindow(winMgr)) {
                dialog = static_cast<ifaces::cIGZWin *>(root->GetChildWindowFromID(kRevertDialogId));
            }
        }
        ServiceCallWithHeld(dialog.Get(), 0);
        mRevertFlag = 1;
        return true;
    }

    return false;
}

bool cTSWinProcOptionsPanelPerformance::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    const uint32_t controlId = message->param2;
    if (controlId == kBtnResetDefaults) {
        ResetDefaults();
    } else if (controlId == kBtnApplyChanges) {
        ApplyChanges();
    } else {
        SelectRadioButton(controlId);
    }
    return false;
}

void cTSWinProcOptionsPanelPerformance::SelectRadioButton(uint32_t controlId)
{
    if (mPanelWindow.Get() == nullptr) return;
    cRZAutoRefCount<cIGZWinBtn> selected;
    if (!mPanelWindow->GetChildInterfaceRecursive(controlId, cIGZWinBtn::kIID, selected.AsPPVoid())) return;
    selected->SetStyle(cIGZWinBtn::kStyleOn, 1);

    const uint32_t groupBase = controlId & 0xfffffff0u;
    for (int i = 1; i < 5; ++i) {
        const uint32_t siblingId = groupBase + static_cast<uint32_t>(i);
        if (siblingId == controlId) continue;
        cRZAutoRefCount<cIGZWinBtn> sibling;
        if (!mPanelWindow->GetChildInterfaceRecursive(siblingId, cIGZWinBtn::kIID, sibling.AsPPVoid())) return;
        sibling->SetStyle(cIGZWinBtn::kStyleOn, 0);
    }
}

void cTSWinProcOptionsPanelPerformance::ResetDefaults()
{
    auto *cfgMgr = static_cast<ifaces::cITSConfigurationManager *>(TSGlobals()->GetConfigurationManager());

    const uint32_t opaqueUI = GetCfgDefaultOption(cfgMgr, "OpaqueUI");
    if (opaqueUI == 0) SelectRadioButton(kBtnOpaqueUIOff);
    else if (opaqueUI == 1) SelectRadioButton(kBtnOpaqueUIOn);

    SelectQualityOption(GetCfgDefaultOption(cfgMgr, "MaterialDetail"),
                        kBtnMaterialLow, kBtnMaterialMed, kBtnMaterialHigh);
    SelectQualityOption(GetCfgDefaultOption(cfgMgr, "EffectsQuality"),
                        kBtnEffectsLow, kBtnEffectsMed, kBtnEffectsHigh);
    SelectQualityOption(GetCfgDefaultOption(cfgMgr, "LightingQuality"),
                        kBtnLightingLow, kBtnLightingMed, kBtnLightingHigh);

    const uint32_t objectDetail = GetCfgDefaultOption(cfgMgr, "ObjectDetail");
    if (objectDetail == 2) SelectRadioButton(kBtnObjectDetailMed);
    else if (objectDetail == 3) SelectRadioButton(kBtnObjectDetailHigh);

    const uint32_t objectHiding = GetCfgDefaultOption(cfgMgr, "ObjectHiding");
    if (objectHiding == 0) SelectRadioButton(kBtnObjectHidingOff);
    else if (objectHiding == 1) SelectRadioButton(kBtnObjectHidingOn);

    const uint32_t snow = GetCfgDefaultOption(cfgMgr, "SnowOnGround");
    if (snow == 0) SelectRadioButton(kBtnSnowOff);
    else if (snow == 1) SelectRadioButton(kBtnSnowOn);

    const uint32_t reflection = GetCfgDefaultOption(cfgMgr, "Reflection");
    if (reflection == 0) SelectRadioButton(kBtnReflectionOff);
    else if (reflection == 1) SelectRadioButton(kBtnReflectionOn);

    SelectQualityOption(GetCfgDefaultOption(cfgMgr, "Shadows"),
                        kBtnShadowsLow, kBtnShadowsMed, kBtnShadowsHigh);

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        gz::AnyBoolean usePAR(1);
        GZServiceString key("usePixelAspectRatio");
        settings->GetPropertyValue(&key, &usePAR);
        if (usePAR.mValue == 1) SelectRadioButton(kBtnAspectRatioOn);
        else if (usePAR.mValue == 0) SelectRadioButton(kBtnAspectRatioOff);
    }

    if (mAAScrollbar.Get() != nullptr) {
        mAAScrollbar->SetValue(0, false);
    }
    settingsRef.ReleaseObject();
}

void cTSWinProcOptionsPanelPerformance::ApplyOption(uint32_t controlId)
{
    auto *cfgMgr = static_cast<ifaces::cITSConfigurationManager *>(TSGlobals()->GetConfigurationManager());
    if (cfgMgr == nullptr) return;

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        if (controlId == kBtnAspectRatioOn || controlId == kBtnAspectRatioOff) {
            GZServiceString key("usePixelAspectRatio");
            gz::AnyBoolean val(controlId == kBtnAspectRatioOn ? 1u : 0u);
            settings->SetProperty(&key, &val);
        } else {
            const char *optionName = nullptr;
            uint32_t optionValue = 0;
            switch (controlId) {
            case kBtnOpaqueUIOn: optionName = "OpaqueUI"; optionValue = 1; break;
            case kBtnOpaqueUIOff: optionName = "OpaqueUI"; optionValue = 0; break;
            case kBtnMaterialLow: optionName = "MaterialDetail"; optionValue = 1; break;
            case kBtnMaterialMed: optionName = "MaterialDetail"; optionValue = 2; break;
            case kBtnMaterialHigh: optionName = "MaterialDetail"; optionValue = 3; break;
            case kBtnEffectsLow: optionName = "EffectsQuality"; optionValue = 1; break;
            case kBtnEffectsMed: optionName = "EffectsQuality"; optionValue = 2; break;
            case kBtnEffectsHigh: optionName = "EffectsQuality"; optionValue = 3; break;
            case kBtnObjectDetailMed: optionName = "ObjectDetail"; optionValue = 2; break;
            case kBtnObjectDetailHigh: optionName = "ObjectDetail"; optionValue = 3; break;
            case kBtnReflectionOff: optionName = "Reflection"; optionValue = 0; break;
            case kBtnReflectionOn: optionName = "Reflection"; optionValue = 1; break;
            case kBtnLightingLow: optionName = "LightingQuality"; optionValue = 1; break;
            case kBtnLightingMed: optionName = "LightingQuality"; optionValue = 2; break;
            case kBtnLightingHigh: optionName = "LightingQuality"; optionValue = 3; break;
            case kBtnShadowsLow: optionName = "Shadows"; optionValue = 1; break;
            case kBtnShadowsMed: optionName = "Shadows"; optionValue = 2; break;
            case kBtnShadowsHigh: optionName = "Shadows"; optionValue = 3; break;
            case kBtnObjectHidingOff: optionName = "ObjectHiding"; optionValue = 0; break;
            case kBtnObjectHidingOn: optionName = "ObjectHiding"; optionValue = 1; break;
            case kBtnSnowOff: optionName = "SnowOnGround"; optionValue = 0; break;
            case kBtnSnowOn: optionName = "SnowOnGround"; optionValue = 1; break;
            default: break;
            }
            if (optionName != nullptr) {
                SetCfgOption(cfgMgr, optionName, optionValue);
            }
        }
        NotifyConfigChanged();
    }
    settingsRef.ReleaseObject();
}

bool cTSWinProcOptionsPanelPerformance::SetupListBox(uint32_t controlId, uint32_t fontId, int32_t rowHeightDelta,
                                                     uint32_t riid, void **out)
{
    if (mPanelWindow.Get() == nullptr) return false;
    cRZAutoRefCount<cITSWinListBox> list;
    if (!mPanelWindow->GetChildInterfaceRecursive(controlId, cITSWinListBox::kIid, list.AsPPVoid())) return false;

    ServiceQueryHolder fontMgr;
    fontMgr.QueryWithIdsC();
    if (fontMgr.mObject != nullptr) {
        cIGZFont *font = GetFontById(static_cast<cIGZUnknown *>(fontMgr.mObject), fontId != 0 ? fontId : kDefaultFontId);
        if (font != nullptr) {
            list->SetFont(font);
        }
    }

    list->SetRowHeight(list->GetRowHeight() + static_cast<uint32_t>(rowHeightDelta));
    auto *listWin = reinterpret_cast<ifaces::cIGZWin *>(list->AsIGZWin());
    list->SetVisibleRowCount(static_cast<uint32_t>(listWin->GetHeight()) / list->GetRowHeight());
    list->SetTransparentBackground(true);
    list->SetScrollbar(true, false, nullptr,
                       reinterpret_cast<cIGZLegacyImage *>(mScrollbarContainer.Get()),
                       reinterpret_cast<cIGZLegacyImage *>(mScrollbarArrows.Get()), 3);
    list->SetSelectedBgColor(mTextColors[4], false);
    const bool result = list->QueryInterface(riid, out);
    fontMgr.ReleaseObject();
    return result;
}

void cTSWinProcOptionsPanelPerformance::PopulateResolutions(bool enabled)
{
    mResolutionList->ClearRows(false);
    std::set<std::string> seen;

    void *deviceEnum = GetDeviceEnum(mDevice);
    {
        DisplayModeIter iter;
        EnumDisplayModes(deviceEnum, &iter, mCurrentMode.mPixelFormat);
        while (!iter.AtEnd()) {
            DisplayMode mode;
            iter.Current(&mode);
            if (IsSupportedDisplayMode(&mode)) {
                cRZString label;
                label.Sprintf("%ux%u", mode.mWidth, mode.mHeight);
                if (seen.find(label.mString) == seen.end()) {
                    seen.insert(label.mString);
                    mResolutionList->AddImageRow(reinterpret_cast<cIGZBuffer *>(mSelectionImage.Get()), 0, 0, true);
                    const uint32_t rowIdx = mResolutionList->GetRowCount() - 1;
                    mResolutionList->AddTextCellWithColors(rowIdx, label.AsInterface(), mTextColors, nullptr, 0);
                    if (mode.mWidth == mCurrentMode.mWidth && mode.mHeight == mCurrentMode.mHeight) {
                        mResolutionList->SelectRow(static_cast<int32_t>(rowIdx), true, false, false);
                    }
                    mResolutionList->SetRowEnabled(rowIdx, enabled);
                }
            }
            iter.Next();
        }
    }

    mResolutionList->GetFirstSelectedRow();
    if (seen.empty()) {
        DisplayModeIter iter;
        EnumDisplayModes(GetDeviceEnum(mDevice), &iter, mCurrentMode.mPixelFormat);
        DisplayMode mode;
        iter.Current(&mode);
        cRZString label;
        label.Sprintf("%ux%u", mode.mWidth, mode.mHeight);
        seen.insert(label.mString);
        mResolutionList->AddImageRow(reinterpret_cast<cIGZBuffer *>(mSelectionImage.Get()), 0, 0, true);
        const uint32_t rowIdx = mResolutionList->GetRowCount() - 1;
        mResolutionList->AddTextCellWithColors(rowIdx, label.AsInterface(), mTextColors, nullptr, 0);
        mResolutionList->SetRowEnabled(rowIdx, enabled);
    }

    if (mResolutionList->GetFirstSelectedRow() == -1) {
        cRZString label;
        mResolutionList->GetCellText(0, 1, label.AsInterface());
        std::sscanf(label.ToChar(), "%ux%u", &mCurrentMode.mWidth, &mCurrentMode.mHeight);
        mResolutionList->SelectRow(0, true, false, false);
    }

    PopulateRefreshRates();
    if (!DeviceIsWindowed(mDevice)) {
        if (mRefreshRateList.Get() != nullptr && mApplyButton.Get() != nullptr) {
            mRefreshRateList->ClearRows(true);
            GetButtonWindow(mApplyButton.Get())->SetFlag(2, 0);
        }
    } else if (mApplyButton.Get() != nullptr) {
        GetButtonWindow(mApplyButton.Get())->SetFlag(2, 1);
    }
}

void cTSWinProcOptionsPanelPerformance::SetupComboListGeometry(
    cRZAutoRefCount<cITSWinListBox> &list, uint32_t controlId)
{
    list = nullptr;
    if (!SetupListBox(controlId, kListFontId, 4, cITSWinListBox::kIid, list.AsPPVoid())) {
        return;
    }
    list->SetMultiSelect(false, true);
    if (list->GetColumnCount() == 0) {
        const uint32_t imgW = GetImageWidth(mSelectionImage.Get());
        const uint32_t col0W = (imgW >> 2) + 4;
        list->AddColumn(col0W);
        auto *listWin = reinterpret_cast<ifaces::cIGZWin *>(list->AsIGZWin());
        list->AddColumn(static_cast<uint32_t>(listWin->GetWidth()) - col0W);
        const uint32_t minRowH = GetImageHeight(mSelectionImage.Get()) + 2;
        if (list->GetRowHeight() < minRowH) {
            list->SetRowHeight(minRowH);
        }
    }
}

void cTSWinProcOptionsPanelPerformance::SelectQualityOption(
    uint32_t val, uint32_t btn1, uint32_t btn2, uint32_t btn3)
{
    if (val == 1) SelectRadioButton(btn1);
    else if (val == 2) SelectRadioButton(btn2);
    else if (val == 3) SelectRadioButton(btn3);
}

void cTSWinProcOptionsPanelPerformance::SetupResolutionList()
{
    SetupComboListGeometry(mResolutionList, kCtrlListResolution);
}

void cTSWinProcOptionsPanelPerformance::SetupRefreshRateList()
{
    SetupComboListGeometry(mRefreshRateList, kCtrlListRefreshRate);
}

void cTSWinProcOptionsPanelPerformance::PopulateRefreshRates()
{
    mRefreshRateList->ClearRows(false);
    std::set<uint32_t> seen;

    {
        DisplayModeIter iter;
        EnumDisplayModes(GetDeviceEnum(mDevice), &iter, mCurrentMode.mPixelFormat);
        while (!iter.AtEnd()) {
            DisplayMode mode;
            iter.Current(&mode);
            if (IsSupportedDisplayMode(&mode) &&
                mode.mWidth == mCurrentMode.mWidth && mode.mHeight == mCurrentMode.mHeight) {
                const uint32_t rate = mode.mRefreshRate;
                if (seen.find(rate) == seen.end()) {
                    seen.insert(rate);
                    cRZString label;
                    if (rate == 0) {
                        cTSString defaultText;
                        defaultText.Construct(kRefreshDefaultTable, kRefreshDefaultEntry, kStringGroupUI,
                                              kStringResType);
                        label.mString.assign(defaultText.mString.mString);
                    } else {
                        label.Sprintf("%u", rate);
                    }
                    mRefreshRateList->AddImageRow(reinterpret_cast<cIGZBuffer *>(mSelectionImage.Get()), 0, 0, true);
                    const uint32_t rowIdx = mRefreshRateList->GetRowCount() - 1;
                    mRefreshRateList->AddTextCellWithColors(rowIdx, label.AsInterface(), mTextColors, nullptr, 0);
                    if (rate == mCurrentMode.mRefreshRate) {
                        mRefreshRateList->SelectRow(static_cast<int32_t>(rowIdx), true, false, false);
                    }
                }
            }
            iter.Next();
        }
    }

    if (seen.empty()) {
        DisplayModeIter iter;
        EnumDisplayModes(GetDeviceEnum(mDevice), &iter, mCurrentMode.mPixelFormat);
        DisplayMode mode;
        iter.Current(&mode);
        const uint32_t rate = mode.mRefreshRate;
        seen.insert(rate);
        cRZString label;
        if (rate == 0) {
            cTSString defaultText;
            defaultText.Construct(kRefreshDefaultTable, kRefreshDefaultEntry, kStringGroupUI, kStringResType);
            label.mString.assign(defaultText.mString.mString);
        } else {
            label.Sprintf("%u", rate);
        }
        mRefreshRateList->AddImageRow(reinterpret_cast<cIGZBuffer *>(mSelectionImage.Get()), 0, 0, true);
        const uint32_t rowIdx = mRefreshRateList->GetRowCount() - 1;
        mRefreshRateList->AddTextCellWithColors(rowIdx, label.AsInterface(), mTextColors, nullptr, 0);
    }

    if (mRefreshRateList->GetFirstSelectedRow() == -1) {
        cRZString label;
        mRefreshRateList->GetCellText(0, 1, label.AsInterface());
        cTSString defaultText;
        defaultText.Construct(kRefreshDefaultTable, kRefreshDefaultEntry, kStringGroupUI, kStringResType);
        if (std::strcmp(label.ToChar(), defaultText.mString.ToChar()) == 0) {
            mCurrentMode.mRefreshRate = 0;
        } else {
            std::sscanf(label.ToChar(), "%u", &mCurrentMode.mRefreshRate);
        }
        mRefreshRateList->SelectRow(0, true, false, false);
    }
}

void cTSWinProcOptionsPanelPerformance::InitAntialiasingSlider()
{
    void *pfMgr = nGZGraphic4::GetPixelFormatsManagerCached();
    nGZGraphic4::cIPixelFormat *pixelFormat = QueryPixelFormat(pfMgr, 32, 0, 8, 8, 8);
    void *deviceEnum = GetDeviceEnum(mDevice);
    const uint32_t maxAA = DeviceMaxAntialiasing(deviceEnum, 1, pixelFormat, pixelFormat) + 2;

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    gz::AnyUint32 aaQuality(0);
    {
        GZServiceString key("antialiasingQuality");
        settings->GetPropertyValue(&key, &aaQuality);
    }
    if (aaQuality.mValue > maxAA) {
        SetAntialiasingQuality(0);
    }

    mAAScrollbar->SetMinValue(0, false);
    mAAScrollbar->SetMaxValue(static_cast<int32_t>(maxAA), true);

    const uint32_t enabled = (static_cast<int32_t>(maxAA) > 1) ? 1u : 0u;
    SetWindowEnabled(mPanelWindow.Get(), kCtrlAAScrollbar, enabled);
    SetWindowEnabled(mPanelWindow.Get(), kCtrlAALabelA, enabled);
    SetWindowEnabled(mPanelWindow.Get(), kCtrlAALabelB, enabled);
    SetWindowEnabled(mPanelWindow.Get(), kCtrlAALabelC, enabled);
    settingsRef.ReleaseObject();
}

void cTSWinProcOptionsPanelPerformance::Update()
{
    cITSGlobals *globals = TSGlobals();
    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    auto *cfgMgr = static_cast<ifaces::cITSConfigurationManager *>(globals->GetConfigurationManager());

    cRZAutoRefCount<nGZGraphic4::cIGZCanvas> canvas;
    AcquireCanvas(&canvas);
    const bool isCaptionless = canvas->IsCaptionless();

    auto *curDevice = reinterpret_cast<cIGZUnknown *>(nGZGraphic4::GetCurrentDeviceCached());
    if (mDevice == curDevice) {
        PopulateResolutions(!isCaptionless);
    } else {
        mDevice = reinterpret_cast<cIGZUnknown *>(nGZGraphic4::GetCurrentDeviceCached());
        void *pfMgr = nGZGraphic4::GetPixelFormatsManagerCached();
        nGZGraphic4::cIPixelFormat *pixelFormat = QueryPixelFormat(pfMgr, 32, 0, 8, 8, 8);

        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
        gz::AnyString modeStr;
        bool parsed = false;
        uint32_t width = 0, height = 0, bpp = 0, refresh = 0;
        {
            GZServiceString key("activeDeviceDisplayMode");
            if (settings->GetPropertyValue(&key, &modeStr) && modeStr.mString != nullptr) {
                parsed = (std::sscanf(modeStr.mString->ToChar(), "%ux%ux%ux%u", &width, &height, &bpp, &refresh) == 4);
            }
        }
        if (parsed) {
            mCurrentMode.mWidth = width;
            mCurrentMode.mHeight = height;
            mCurrentMode.mRefreshRate = refresh;
        }
        mCurrentMode.mPixelFormat = pixelFormat;
        InitAntialiasingSlider();
        PopulateResolutions(!isCaptionless);
        mSavedMode = mCurrentMode;
        settingsRef.ReleaseObject();
    }

    const uint32_t opaqueUI = GetCfgOption(cfgMgr, "OpaqueUI");
    if (opaqueUI == 1) SelectRadioButton(kBtnOpaqueUIOn);
    else if (opaqueUI == 0) SelectRadioButton(kBtnOpaqueUIOff);

    const uint32_t objectDetail = GetCfgOption(cfgMgr, "ObjectDetail");
    if (objectDetail == 2) SelectRadioButton(kBtnObjectDetailMed);
    else if (objectDetail == 3) SelectRadioButton(kBtnObjectDetailHigh);

    const uint32_t objectHiding = GetCfgOption(cfgMgr, "ObjectHiding");
    if (objectHiding == 1) SelectRadioButton(kBtnObjectHidingOn);
    else if (objectHiding == 0) SelectRadioButton(kBtnObjectHidingOff);

    const uint32_t snow = GetCfgOption(cfgMgr, "SnowOnGround");
    if (snow == 1) SelectRadioButton(kBtnSnowOn);
    else if (snow == 0) SelectRadioButton(kBtnSnowOff);

    if (toolbar != nullptr) {
        const uint32_t enable = (toolbar->PanelMode() != 1) ? 1u : 0u;
        SetWindowEnabled(mPanelWindow.Get(), kBtnObjectDetailMed, enable);
        SetWindowEnabled(mPanelWindow.Get(), kBtnObjectDetailHigh, enable);
        SetWindowEnabled(mPanelWindow.Get(), kBtnObjectHidingOff, enable);
        SetWindowEnabled(mPanelWindow.Get(), kBtnObjectHidingOn, enable);
        SetWindowEnabled(mPanelWindow.Get(), kBtnSnowOff, enable);
        SetWindowEnabled(mPanelWindow.Get(), kBtnSnowOn, enable);
    }

    if ((appinit::HasOptionBits(kOptionBitSnowOnGround) & 0xffu) == 0u) {
        SetWindowEnabled(mPanelWindow.Get(), kCtrlSnowGroup, 0);
        SetWindowEnabled(mPanelWindow.Get(), kBtnSnowOff, 0);
        SetWindowEnabled(mPanelWindow.Get(), kBtnSnowOn, 0);
    }

    SelectQualityOption(GetCfgOption(cfgMgr, "EffectsQuality"),
                        kBtnEffectsLow, kBtnEffectsMed, kBtnEffectsHigh);
    SelectQualityOption(GetCfgOption(cfgMgr, "LightingQuality"),
                        kBtnLightingLow, kBtnLightingMed, kBtnLightingHigh);
    SelectQualityOption(GetCfgOption(cfgMgr, "Shadows"),
                        kBtnShadowsLow, kBtnShadowsMed, kBtnShadowsHigh);
    SelectQualityOption(GetCfgOption(cfgMgr, "MaterialDetail"),
                        kBtnMaterialLow, kBtnMaterialMed, kBtnMaterialHigh);

    if (mResolutionList.Get() != nullptr) {
        SetWindowEnabled(mPanelWindow.Get(), kCtrlListResolution, !isCaptionless ? 1u : 0u);
        reinterpret_cast<ifaces::cIGZWin *>(mResolutionList->AsIGZWin())->SetVisible(1);
    }

    const uint32_t reflection = GetCfgOption(cfgMgr, "Reflection");
    if (reflection == 0) SelectRadioButton(kBtnReflectionOff);
    else if (reflection == 1) SelectRadioButton(kBtnReflectionOn);

    const uint32_t ceiling = GetCfgOption(cfgMgr, "Ceiling");
    if (ceiling == 0 || ceiling == 1) {
        cRZAutoRefCount<cRZMessage2Standard> msg;
        msg = NewStandardMessage();
        if (msg.Get() != nullptr) {
            msg->SetType(kMsgCeilingChanged);
            msg->SetData1(ceiling);
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
        }
    }

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        gz::AnyUint32 aaQuality(0);
        {
            GZServiceString key("antialiasingQuality");
            settings->GetPropertyValue(&key, &aaQuality);
        }
        mAAScrollbar->SetValue(static_cast<int32_t>(aaQuality.mValue), false);
        mAAQuality = aaQuality.mValue;

        gz::AnyBoolean usePAR(1);
        {
            GZServiceString key("usePixelAspectRatio");
            settings->GetPropertyValue(&key, &usePAR);
        }
        SelectRadioButton(usePAR.mValue == 1 ? kBtnAspectRatioOn : kBtnAspectRatioOff);
    }
    settingsRef.ReleaseObject();
}

bool cTSWinProcOptionsPanelPerformance::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> stdMsg;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, stdMsg.AsPPVoid())) {
        const uint32_t msgId = static_cast<cIGZMessage2 *>(message)->GetType();
        if (msgId == kMsgDisplayChangeA || msgId == kMsgDisplayChangeB) {
            static_cast<cITSWinProcOptionsSubPanel *>(this)->Update();
            return true;
        }
    }
    return false;
}

void cTSWinProcOptionsPanelPerformance::SetAntialiasingQuality(uint32_t quality)
{
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        GZServiceString key("antialiasingQuality");
        gz::AnyUint32 val(quality);
        settings->SetProperty(&key, &val);
    }
    mAAQuality = quality;
    settingsRef.ReleaseObject();
}

bool cTSWinProcOptionsPanelPerformance::IsAntialiasingChanged() const
{
    return mAAQuality != static_cast<uint32_t>(mAAScrollbar->Value());
}

bool cTSWinProcOptionsPanelPerformance::IsDisplayModeChanged() const
{
    return mCurrentMode.mWidth != mSavedMode.mWidth ||
           mCurrentMode.mHeight != mSavedMode.mHeight ||
           mCurrentMode.mRefreshRate != mSavedMode.mRefreshRate;
}

void cTSWinProcOptionsPanelPerformance::ApplyDisplayMode(const DisplayMode *mode)
{
    // 0x1021298 is a constant 1 in .data (only read at 0x64d471): queries IsWindowed before SetDeviceMode too.
    DeviceIsWindowed(mDevice);
    TSGlobals();
    const bool fullscreen = DeviceIsWindowed(mDevice);
    cTSConfigDeviceSettings::SetDeviceMode(reinterpret_cast<nGZGraphic4::cIDeviceDX *>(mDevice),
                                           reinterpret_cast<const nGZGraphic4::cDisplayMode *>(mode), nullptr,
                                           fullscreen);
}

void cTSWinProcOptionsPanelPerformance::SetShadowsEnabled(uint32_t enabled)
{
    if (mPanelWindow.Get() == nullptr) return;
    cRZAutoRefCount<cIGZWinBtn> btn94;
    cRZAutoRefCount<cIGZWinBtn> btn91;
    cRZAutoRefCount<cIGZWinBtn> btn92;
    cRZAutoRefCount<cIGZWinBtn> btn93;
    mPanelWindow->GetChildInterfaceRecursive(kBtnShadowsOff, cIGZWinBtn::kIID, btn94.AsPPVoid());
    mPanelWindow->GetChildInterfaceRecursive(kBtnShadowsLow, cIGZWinBtn::kIID, btn91.AsPPVoid());
    mPanelWindow->GetChildInterfaceRecursive(kBtnShadowsMed, cIGZWinBtn::kIID, btn92.AsPPVoid());
    mPanelWindow->GetChildInterfaceRecursive(kBtnShadowsHigh, cIGZWinBtn::kIID, btn93.AsPPVoid());
    if (btn94.Get() != nullptr) GetButtonWindow(btn94.Get())->SetFlag(2, enabled);
    if (btn91.Get() != nullptr) GetButtonWindow(btn91.Get())->SetFlag(2, enabled);
    if (btn92.Get() != nullptr) GetButtonWindow(btn92.Get())->SetFlag(2, enabled);
    if (btn93.Get() != nullptr) GetButtonWindow(btn93.Get())->SetFlag(2, enabled);
}

void __cdecl cTSWinProcOptionsPanelPerformance::NotifyConfigChanged()
{
    cITSGlobals *globals = TSGlobals();
    NotifyConfigSubObject(reinterpret_cast<cIGZUnknown *>(globals->GetConfigurationChangeManager()));
}

void cTSWinProcOptionsPanelPerformance::TickRevertTimer()
{
    if (!mRevertTimer.IsRunning() || mRevertTimer.Elapsed() < 1000u) {
        return;
    }

    cRZAutoRefCount<ifaces::cIGZWin> dialog;
    if (auto *winMgr = static_cast<cIGZWinMgr *>(GetCachedWinMgr())) {
        if (auto *root = GetMainWindow(winMgr)) {
            dialog = static_cast<ifaces::cIGZWin *>(root->GetChildWindowFromID(kRevertDialogId));
        }
    }

    cRZAutoRefCount<cIGZUnknown> textCtrl;
    if (dialog.Get() != nullptr) {
        dialog->QueryInterface(kIidWinText, textCtrl.AsPPVoid());
        if (textCtrl.Get() != nullptr) {
            cTSString base;
            base.Construct(kRevertTextTable, kRevertTextEntry, kStringGroupUI, kStringResType);
            cRZString prompt(base.mString.mString);
            --mRevertCountdown;
            cRZString suffix;
            suffix.Sprintf("\n%d", mRevertCountdown);
            prompt.mString.append(suffix.mString);
            SetWinTextCaption(textCtrl.Get(), &prompt);
        }
    }

    if (mRevertCountdown == 0) {
        PostWindowMessageWords(reinterpret_cast<cIGZWin *>(mPanelWindow.Get()), 3, kCommandRevertDisplay, 0, 0);
    }
    mRevertTimer.Restart();
}

bool cTSWinProcOptionsPanelPerformance::IsSupportedDisplayMode(const DisplayMode *mode) const
{
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    uint32_t maxWidth = 16000;
    uint32_t maxHeight = 16000;
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        gz::AnyUint32 anyMaxWidth(16000);
        {
            GZServiceString key("maxResWidth");
            settings->GetPropertyValue(&key, &anyMaxWidth);
        }
        gz::AnyUint32 anyMaxHeight(16000);
        {
            GZServiceString key("maxResHeight");
            settings->GetPropertyValue(&key, &anyMaxHeight);
        }
        maxWidth = anyMaxWidth.mValue;
        maxHeight = anyMaxHeight.mValue;
    }

    const bool supported = mode->mPixelFormat == mCurrentMode.mPixelFormat &&
                           mode->mWidth >= 800 && mode->mWidth <= maxWidth &&
                           mode->mHeight >= 600 && mode->mHeight <= maxHeight &&
                           mode->mWidth > mode->mHeight &&
                           (mode->mRefreshRate == 0 || (mode->mRefreshRate >= 45 && mode->mRefreshRate <= 100));
    settingsRef.ReleaseObject();
    return supported;
}

void cTSWinProcOptionsPanelPerformance::ApplyChanges()
{
    cITSGlobals *globals = TSGlobals();
    if (globals == nullptr) return;
    auto *cfgMgr = static_cast<ifaces::cITSConfigurationManager *>(globals->GetConfigurationManager());
    if (cfgMgr == nullptr) return;

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings == nullptr) return;

    CallServiceDBeginUpdate();

    uint32_t oldShadows = 0, oldLighting = 0, oldEffects = 0, oldObjDetail = 0, oldObjHiding = 0;
    uint32_t oldSnow = 0, oldMatDetail = 0, oldReflection = 0, oldOpaqueUI = 0;
    const bool shadowsChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "Shadows", kBtnShadowsLow, 1,
                                                   kBtnShadowsMed, 2, kBtnShadowsHigh, 3, &oldShadows);
    const bool lightingChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "LightingQuality", kBtnLightingLow, 1,
                                                    kBtnLightingMed, 2, kBtnLightingHigh, 3, &oldLighting);
    const bool effectsChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "EffectsQuality", kBtnEffectsLow, 1,
                                                   kBtnEffectsMed, 2, kBtnEffectsHigh, 3, &oldEffects);
    const bool objDetailChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "ObjectDetail", kBtnObjectDetailMed, 2,
                                                     kBtnObjectDetailHigh, 3, 0, 0, &oldObjDetail);
    const bool objHidingChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "ObjectHiding", kBtnObjectHidingOff, 0,
                                                     kBtnObjectHidingOn, 1, 0, 0, &oldObjHiding);
    const bool snowChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "SnowOnGround", kBtnSnowOff, 0, kBtnSnowOn,
                                                1, 0, 0, &oldSnow);
    const bool matDetailChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "MaterialDetail", kBtnMaterialLow, 1,
                                                     kBtnMaterialMed, 2, kBtnMaterialHigh, 3, &oldMatDetail);
    const bool reflectionChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "Reflection", kBtnReflectionOn, 1,
                                                      kBtnReflectionOff, 0, 0, 0, &oldReflection);
    const bool opaqueUIChanged = SyncThreeWayOption(cfgMgr, mPanelWindow.Get(), "OpaqueUI", kBtnOpaqueUIOff, 0,
                                                    kBtnOpaqueUIOn, 1, 0, 0, &oldOpaqueUI);

    gz::AnyBoolean oldPAR(1);
    {
        GZServiceString key("usePixelAspectRatio");
        settings->GetPropertyValue(&key, &oldPAR);
    }
    bool parChanged = false;
    if (FindChildIsOn(mPanelWindow.Get(), kBtnAspectRatioOff) != 0) {
        if (oldPAR.mValue != 0) {
            GZServiceString key("usePixelAspectRatio");
            gz::AnyBoolean val(0);
            settings->SetProperty(&key, &val);
            parChanged = true;
        }
    } else if (FindChildIsOn(mPanelWindow.Get(), kBtnAspectRatioOn) != 0) {
        if (oldPAR.mValue != 1) {
            GZServiceString key("usePixelAspectRatio");
            gz::AnyBoolean val(1);
            settings->SetProperty(&key, &val);
            parChanged = true;
        }
    }

    cRZAutoRefCount<cRZMessage2Standard> msg;
    msg = NewStandardMessage();
    if (msg.Get() != nullptr) {
        msg->SetType(kMsgDisplayApplied);
        msg->SetData1(0);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
    }

    gz::AnyUint32 oldAA(0);
    {
        GZServiceString key("antialiasingQuality");
        settings->GetPropertyValue(&key, &oldAA);
    }

    const bool modeChanged = IsDisplayModeChanged();
    if (modeChanged) {
        ApplyDisplayMode(&mCurrentMode);
    }
    const bool aaChanged = IsAntialiasingChanged();
    if (aaChanged) {
        SetAntialiasingQuality(static_cast<uint32_t>(mAAScrollbar->Value()));
    }

    if (!aaChanged && !modeChanged && !parChanged && !opaqueUIChanged && !lightingChanged && !objDetailChanged &&
        !matDetailChanged && !effectsChanged && !shadowsChanged && !reflectionChanged && !objHidingChanged &&
        !snowChanged) {
        CallServiceDEndUpdate();
        settingsRef.ReleaseObject();
        return;
    }

    NotifyConfigChanged();
    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    mRevertCountdown = kRevertCountdownSeconds;
    cRZString prompt = BuildRevertPrompt(mRevertCountdown);
    mRevertFlag = 0;
    mRevertTimer.Restart();
    const uint32_t dlgRes = toolbar->ShowDialog(prompt.AsInterface(), toolbar->GetGameTitle(), 3, kRevertDialogId, 0);
    mRevertTimer.Stop();

    if (mRevertFlag == 0 && dlgRes != kDialogDeclined) {
        mSavedMode = mCurrentMode;
        cRZString modeStr;
        modeStr.Sprintf("%ux%ux%ux%u", mCurrentMode.mWidth, mCurrentMode.mHeight,
                        GetPixelFormatBpp(mCurrentMode.mPixelFormat), mCurrentMode.mRefreshRate);
        gz::AnyString anyMode(*modeStr.AsInterface());
        GZServiceString key("activeDeviceDisplayMode");
        settings->SetProperty(&key, &anyMode);
    } else {
        if (modeChanged) ApplyDisplayMode(&mSavedMode);
        if (aaChanged) SetAntialiasingQuality(oldAA.mValue);
        mCurrentMode = mSavedMode;
        if (shadowsChanged) SetCfgOption(cfgMgr, "Shadows", oldShadows);
        if (reflectionChanged) SetCfgOption(cfgMgr, "Reflection", oldReflection);
        if (objDetailChanged) SetCfgOption(cfgMgr, "ObjectDetail", oldObjDetail);
        if (matDetailChanged) SetCfgOption(cfgMgr, "MaterialDetail", oldMatDetail);
        if (opaqueUIChanged) SetCfgOption(cfgMgr, "OpaqueUI", oldOpaqueUI);
        if (lightingChanged) SetCfgOption(cfgMgr, "LightingQuality", oldLighting);
        if (effectsChanged) SetCfgOption(cfgMgr, "EffectsQuality", oldEffects);
        if (parChanged) {
            GZServiceString key("usePixelAspectRatio");
            settings->SetProperty(&key, &oldPAR);
        }
        if (objHidingChanged) SetCfgOption(cfgMgr, "ObjectHiding", oldObjHiding);
        if (snowChanged) SetCfgOption(cfgMgr, "SnowOnGround", oldSnow);
        NotifyConfigChanged();
    }

    static_cast<cITSWinProcOptionsSubPanel *>(this)->Update();
    CallServiceDEndUpdate();
    settingsRef.ReleaseObject();
}

cRZAutoRefCount<nGZGraphic4::cIGZCanvas> *AcquireCanvas(cRZAutoRefCount<nGZGraphic4::cIGZCanvas> *out)
{
    // Constructor semantics (0x5b7e6b: and [esi], 0): initializes uninitialized storage without releasing.
    void *zero = nullptr;
    std::memcpy(out, &zero, sizeof(zero));
    if (cIGZFrameWork *fw = RZFramework()) {
        fw->GetSystemService(nGZGraphic4::cGZCanvas::kServiceId, nGZGraphic4::cIGZCanvas::kIid, out->AsPPVoid());
    }
    return out;
}

using Adapters = cTSWinProcOptionsPanelPerformanceAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}

cTSWinProcOptionsPanelPerformance *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsPanelPerformance::~cTSWinProcOptionsPanelPerformance();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsPanelPerformance));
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

bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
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

void __fastcall Adapters::ApplyOption(Self *self, void *, uint32_t controlId)
{
    self->Self::ApplyOption(controlId);
}

bool __fastcall Adapters::SetupListBox(Self *self, void *, uint32_t controlId, uint32_t fontId,
                                        int32_t rowHeightDelta, uint32_t riid, void **out)
{
    return self->Self::SetupListBox(controlId, fontId, rowHeightDelta, riid, out);
}

void __fastcall Adapters::PopulateResolutions(Self *self, void *, bool enabled)
{
    self->Self::PopulateResolutions(enabled);
}

void __fastcall Adapters::SetupResolutionList(Self *self)
{
    self->Self::SetupResolutionList();
}

void __fastcall Adapters::SetupRefreshRateList(Self *self)
{
    self->Self::SetupRefreshRateList();
}

void __fastcall Adapters::PopulateRefreshRates(Self *self)
{
    self->Self::PopulateRefreshRates();
}

void __fastcall Adapters::InitAntialiasingSlider(Self *self)
{
    self->Self::InitAntialiasingSlider();
}

void __fastcall Adapters::Update(cITSWinProcOptionsSubPanel *face)
{
    static_cast<Self *>(face)->Self::Update();
}

bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}

void __fastcall Adapters::SetAntialiasingQuality(Self *self, void *, uint32_t quality)
{
    self->Self::SetAntialiasingQuality(quality);
}

bool __fastcall Adapters::IsAntialiasingChanged(const Self *self)
{
    return self->Self::IsAntialiasingChanged();
}

bool __fastcall Adapters::IsDisplayModeChanged(const Self *self)
{
    return self->Self::IsDisplayModeChanged();
}

void __fastcall Adapters::ApplyDisplayMode(Self *self, void *, const Self::DisplayMode *mode)
{
    self->Self::ApplyDisplayMode(mode);
}

void __fastcall Adapters::SetShadowsEnabled(Self *self, void *, uint32_t enabled)
{
    self->Self::SetShadowsEnabled(enabled);
}

void __fastcall Adapters::TickRevertTimer(Self *self)
{
    self->Self::TickRevertTimer();
}

bool __fastcall Adapters::IsSupportedDisplayMode(const Self *self, void *, const Self::DisplayMode *mode)
{
    return self->Self::IsSupportedDisplayMode(mode);
}

void __fastcall Adapters::ApplyChanges(Self *self)
{
    self->Self::ApplyChanges();
}

cRZAutoRefCount<nGZGraphic4::cIGZCanvas> *__fastcall Adapters::AcquireCanvas(
    cRZAutoRefCount<nGZGraphic4::cIGZCanvas> *out)
{
    return ::AcquireCanvas(out);
}
