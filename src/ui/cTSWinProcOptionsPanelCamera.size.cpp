#include "ui/cTSWinProcOptionsPanelCamera.h"

#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSConfigurationManager.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelCamera_Constructor=??0cTSWinProcOptionsPanelCamera@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelCamera_Destructor=??1cTSWinProcOptionsPanelCamera@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCamera_vftable=??_7cTSWinProcOptionsPanelCamera@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCamera_face_vftable=??_7cTSWinProcOptionsPanelCamera@@6BcITSWinProcOptionsSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCamera_msg_vftable=??_7cTSWinProcOptionsPanelCamera@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCamera_camera_vftable=??_7cTSWinProcOptionsPanelCamera@@6BcITSWinProcOptionsPanelCamera@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCamera_filter_vftable=??_7cTSWinProcOptionsPanelCamera@@6BcIGZWinMessageFilter@@@")

namespace {

constexpr uint32_t kCameraAlertStringGroup = 0x7fa7dc7c;
constexpr uint16_t kCameraAlertTable = 0xa9;
constexpr uint16_t kCameraAlertTitleEntry = 0x2a;
constexpr uint16_t kCameraAlertBodyEntry = 0x59;
constexpr uint32_t kAlertData2HighQuality = 0x43;
constexpr uint32_t kAlertData2HighQualityAudio = 0x44;
constexpr uint32_t kEditFlag8000 = 0x8000;
constexpr uint32_t kWinFlagRepeatTick = 0x2000;

void SetBoolSetting(const char *name, uint8_t value)
{
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        GZServiceString key(name);
        gz::AnyBoolean anyVal(value);
        settings->SetProperty(&key, &anyVal);
    }
    settingsRef.ReleaseObject();
}

void SetUintSetting(const char *name, uint32_t value)
{
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        GZServiceString key(name);
        gz::AnyUint32 anyVal(value);
        settings->SetProperty(&key, &anyVal);
    }
    settingsRef.ReleaseObject();
}

void SendCameraAlertMessage(cIGZMessageServer2 *msgServer, uint32_t alertData2)
{
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (GZCOM()->GetClassObject(cGZMessageServer2::kStandardMessageClsid, cIGZMessage2Standard::kIid, msg.AsPPVoid())) {
        msg->SetType(cTSWinProcOptionsPanelCamera::kMsgNotificationAlert);
        msg->SetData2(alertData2);
        msgServer->MessageSend(msg.Get());
    }
}

} // namespace

cTSWinProcOptionsPanelCamera::cTSWinProcOptionsPanelCamera()
{
    mRepeatTimer.Construct(kStopwatchModeMs);
}

cTSWinProcOptionsPanelCamera::~cTSWinProcOptionsPanelCamera() noexcept = default;

cITSWinProcOptionsPanelCamera *__cdecl cTSWinProcOptionsPanelCamera::Create()
{
    auto *obj = new cTSWinProcOptionsPanelCamera();
    return obj ? static_cast<cITSWinProcOptionsPanelCamera *>(obj) : nullptr;
}

bool cTSWinProcOptionsPanelCamera::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsPanelCamera::kIID) {
        *ppv = static_cast<cITSWinProcOptionsPanelCamera *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcOptionsSubPanel::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsPanelCamera::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgTick) {
        if (mRepeatTimer.IsRunning() && mRepeatTimer.Elapsed() >= kRepeatDelayMs && (mRepeatTimer.Elapsed() & 1u) == 0u) {
            if (mUpButton->IsStyleSet(cIGZWinBtn::kStylePressed)) {
                AdjustMaxRecordingSeconds(1);
            } else if (mDownButton->IsStyleSet(cIGZWinBtn::kStylePressed)) {
                AdjustMaxRecordingSeconds(-1);
            }
        }
    } else if (message->id == kMsgTextEditKeyDown) {
        if (message->param2 == kKeyReturn) {
            ServiceQueryHolder winMgrHolder;
            winMgrHolder.QueryWithIdsA();
            auto *winMgr = static_cast<cIGZWinMgr *>(winMgrHolder.mObject);
            winMgr->SetFocus(reinterpret_cast<cIGZUnknown *>(mPanelWindow.Get()));
            winMgrHolder.ReleaseObject();
        }
    } else if (message->id == kMsgTextEditChanged) {
        cRZString text;
        mDurationEdit->GetText(*text.AsInterface());
        rzini::TrimBoth(text);

        int32_t len = static_cast<int32_t>(text.Strlen());
        for (int32_t i = 0; i < len; ++i) {
            const char ch = text.mString[static_cast<size_t>(i)];
            if (ch < 0 || !std::isdigit(static_cast<unsigned char>(ch))) {
                // ORIGINAL-BUG: 0x651a5c..0x651a79 increments i after erasing at i, skipping the next character.
                text.Erase(static_cast<uint32_t>(i), 1);
                len = static_cast<int32_t>(text.Strlen());
            }
        }

        mDurationEdit->SetText(text.AsInterface(), false);
        mDurationEdit->SetInsertIndex(text.Strlen());

        const char *currentText = mDurationEdit->GetInitialValue();
        if (std::strlen(currentText) == 0) {
            mMaxRecordingSeconds = kMinRecordingSeconds;
            cRZString fallback("1");
            mDurationEdit->SetText(fallback.AsInterface(), false);
        } else {
            mMaxRecordingSeconds = std::atoi(mDurationEdit->GetInitialValue());
        }
        if (mMaxRecordingSeconds < kMinRecordingSeconds) {
            mMaxRecordingSeconds = kMinRecordingSeconds;
        }
        SetUintSetting("videoCaptureMaxRecordingSeconds", static_cast<uint32_t>(mMaxRecordingSeconds));
    } else if (message->id == kMsgTextEditLostFocus) {
        AdjustMaxRecordingSeconds(0);
    }

    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcOptionsPanelCamera::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPanelWindow = window;
    mMaxRecordingSeconds = 0;

    mPanelWindow->GetChildInterfaceRecursive(kEditMaxRecordingSeconds, cIGZWinTextEdit::kIID, mDurationEdit.AsPPVoid());
    mDurationEdit->SetFlagBits(kEditFlag8000);

    if (mPanelWindow->GetChildInterfaceRecursive(kBtnDurationUp, cIGZWinBtn::kIID, mUpButton.AsPPVoid())) {
        As<ifaces::cIGZWin>(mUpButton->GetWindow())->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
        mUpButton->SetStyle(cIGZWinBtn::kStyleTracking, 1);
    }

    if (mPanelWindow->GetChildInterfaceRecursive(kBtnDurationDown, cIGZWinBtn::kIID, mDownButton.AsPPVoid())) {
        As<ifaces::cIGZWin>(mDownButton->GetWindow())->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
        mDownButton->SetStyle(cIGZWinBtn::kStyleTracking, 1);
    }

    // Inline equivalent of 0x1c981d (cRZStopwatch::SetMode(4)): sets mode and resets counters.
    mRepeatTimer.mMode = kStopwatchModeMs;
    mRepeatTimer.mStart = 0;
    mRepeatTimer.mAccumulated = 0;

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        gz::AnyBoolean chooseSpecial(1);
        {
            GZServiceString key("chooseCameraSpecialEventEnabled");
            if (settings->GetPropertyValue(&key, &chooseSpecial) && chooseSpecial.mValue == 0) {
                GZServiceString targetKey("CameraSpecialEventEnabled");
                gz::AnyBoolean offVal(0);
                settings->SetProperty(&targetKey, &offVal);
            }
        }
        SetWindowEnabled(mPanelWindow.Get(), kBtnSpecialEventOn, chooseSpecial.mValue);
        SetWindowEnabled(mPanelWindow.Get(), kBtnSpecialEventOff, chooseSpecial.mValue);
        SetWindowEnabled(mPanelWindow.Get(), kCtrlSpecialEventLabel, chooseSpecial.mValue);

        gz::AnyBoolean chooseLivePIP(1);
        {
            GZServiceString key("chooseLivePIP");
            if (settings->GetPropertyValue(&key, &chooseLivePIP) && chooseLivePIP.mValue == 0) {
                GZServiceString targetKey("livePIP");
                gz::AnyBoolean offVal(0);
                settings->SetProperty(&targetKey, &offVal);
            }
        }
        SetWindowEnabled(mPanelWindow.Get(), kBtnLivePIPOn, chooseLivePIP.mValue);
        SetWindowEnabled(mPanelWindow.Get(), kBtnLivePIPOff, chooseLivePIP.mValue);
        SetWindowEnabled(mPanelWindow.Get(), kCtrlLivePIPLabel, chooseLivePIP.mValue);
    }

    auto *msgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    msgServer->AddNotification(static_cast<cIGZMessageTarget2 *>(this), kMsgOptionsRefresh);

    const bool result = cTSWinProcOptionsSubPanel::OnGenMessage5(window, message);
    settingsRef.ReleaseObject();
    return result;
}

bool cTSWinProcOptionsPanelCamera::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (mPanelWindow.Get() != nullptr && mUpButton.Get() != nullptr && mDownButton.Get() != nullptr) {
        auto *filterFace = static_cast<cIGZWinMessageFilter *>(this);
        As<ifaces::cIGZWin>(mUpButton->GetWindow())->RemoveMessageHook(filterFace);
        As<ifaces::cIGZWin>(mDownButton->GetWindow())->RemoveMessageHook(filterFace);
    }

    auto *msgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    msgServer->RemoveNotification(static_cast<cIGZMessageTarget2 *>(this), kMsgOptionsRefresh);

    mPanelWindow = nullptr;
    mDurationEdit = nullptr;
    return cTSWinProcOptionsSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcOptionsPanelCamera::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return false;
}

bool cTSWinProcOptionsPanelCamera::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    const uint32_t controlId = message->param2;
    if (controlId != kBtnDurationUp && controlId != kBtnDurationDown) {
        SelectRadioButton(controlId);
    }

    switch (controlId) {
    case kBtnLivePIPOn:
        SetBoolSetting("livePIP", 1);
        break;
    case kBtnLivePIPOff:
        SetBoolSetting("livePIP", 0);
        break;
    case kBtnSpecialEventOn:
        SetBoolSetting("CameraSpecialEventEnabled", 1);
        break;
    case kBtnSpecialEventOff:
        SetBoolSetting("CameraSpecialEventEnabled", 0);
        break;
    case kBtnDriftCamOn:
        SetBoolSetting("CameraDriftCamEnabled", 1);
        break;
    case kBtnDriftCamOff:
        SetBoolSetting("CameraDriftCamEnabled", 0);
        break;
    case kBtnSnapshotQualityLow:
        SetUintSetting("snapshotPictureQuality", 1);
        break;
    case kBtnSnapshotQualityMed:
        SetUintSetting("snapshotPictureQuality", 2);
        break;
    case kBtnSnapshotQualityHigh:
        SetUintSetting("snapshotPictureQuality", 3);
        break;
    case kBtnDurationUp:
        AdjustMaxRecordingSeconds(1);
        break;
    case kBtnDurationDown:
        AdjustMaxRecordingSeconds(-1);
        break;
    case kBtnVideoAudioOn: {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
        if (settings != nullptr) {
            {
                GZServiceString key("videoCaptureAudioOn");
                gz::AnyBoolean onVal(1);
                settings->SetProperty(&key, &onVal);
            }
            if (!sShownHighQualityAudioWarning) {
                gz::AnyUint32 quality(0);
                {
                    GZServiceString key("videoCaptureQuality");
                    settings->GetPropertyValue(&key, &quality);
                }
                if (quality.mValue == 3u) {
                    ServiceHolder msgServerHolder;
                    msgServerHolder.QueryFromService();
                    if (msgServerHolder.mObject != nullptr) {
                        SendCameraAlertMessage(static_cast<cIGZMessageServer2 *>(msgServerHolder.mObject),
                                               kAlertData2HighQualityAudio);
                    }
                    sShownHighQualityAudioWarning = true;
                    RZAutoRef releaseRef{msgServerHolder.mObject};
                    releaseRef.ReleaseObject();
                }
            }
        }
        settingsRef.ReleaseObject();
        break;
    }
    case kBtnVideoAudioOff:
        SetBoolSetting("videoCaptureAudioOn", 0);
        break;
    case kBtnSnapshotSizeSmall:
        SetUintSetting("snapshotPictureSize", 1);
        break;
    case kBtnSnapshotSizeMed:
        SetUintSetting("snapshotPictureSize", 2);
        break;
    case kBtnSnapshotSizeLarge:
        SetUintSetting("snapshotPictureSize", 3);
        break;
    case kBtnVideoSizeSmall:
        SetUintSetting("videoCaptureSize", 1);
        break;
    case kBtnVideoSizeMed:
        SetUintSetting("videoCaptureSize", 2);
        break;
    case kBtnVideoSizeLarge:
        SetUintSetting("videoCaptureSize", 3);
        break;
    case kBtnVideoQualityLow:
        SetUintSetting("videoCaptureQuality", 1);
        break;
    case kBtnVideoQualityMed:
        SetUintSetting("videoCaptureQuality", 2);
        break;
    case kBtnVideoQualityHigh: {
        if (!sShownHighQualityWarning) {
            auto *msgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
            if (msgServer != nullptr) {
                SendCameraAlertMessage(msgServer, kAlertData2HighQuality);
            }
            sShownHighQualityWarning = true;
        }
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
        if (settings != nullptr) {
            {
                GZServiceString key("videoCaptureQuality");
                gz::AnyUint32 val(3);
                settings->SetProperty(&key, &val);
            }
            {
                GZServiceString key("videoCaptureAudioOn");
                gz::AnyBoolean offVal(0);
                settings->SetProperty(&key, &offVal);
            }
        }
        settingsRef.ReleaseObject();
        break;
    }
    case kBtnVideoQualityUncompressed: {
        if (!sShownUncompressedWarning) {
            if (GetCachedSingletonB() != nullptr) {
                cTSString title;
                title.Construct(kCameraAlertTable, kCameraAlertTitleEntry, kCameraAlertStringGroup,
                                cTSString::kStringTableType);
                cTSString body;
                body.Construct(kCameraAlertTable, kCameraAlertBodyEntry, kCameraAlertStringGroup,
                               cTSString::kStringTableType);
                auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
                toolbar->ShowDialog(body.AsInterface(), title.AsInterface(), 0, 0, 0);
                body.Destruct();
                title.Destruct();
            }
            sShownUncompressedWarning = true;
        }
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
        if (settings != nullptr) {
            {
                GZServiceString key("videoCaptureQuality");
                gz::AnyUint32 val(4);
                settings->SetProperty(&key, &val);
            }
            {
                GZServiceString key("videoCaptureAudioOn");
                gz::AnyBoolean offVal(0);
                settings->SetProperty(&key, &offVal);
            }
        }
        settingsRef.ReleaseObject();
        break;
    }
    case kBtnResetDefaults:
        ResetDefaults();
        break;
    default:
        break;
    }

    Update();
    return false;
}

void cTSWinProcOptionsPanelCamera::SelectRadioButton(uint32_t controlId)
{
    if (mPanelWindow.Get() == nullptr) return;
    cRZAutoRefCount<cIGZWinBtn> selectedBtn;
    if (mPanelWindow->GetChildInterfaceRecursive(controlId, cIGZWinBtn::kIID, selectedBtn.AsPPVoid())) {
        selectedBtn->SetStyle(cIGZWinBtn::kStyleOn, 1);
    }

    cRZAutoRefCount<cIGZWinBtn> siblingBtn;
    for (uint32_t offset = 1; offset <= 3; ++offset) {
        if (mPanelWindow->GetChildInterfaceRecursive(controlId + offset, cIGZWinBtn::kIID, siblingBtn.AsPPVoid())) {
            siblingBtn->SetStyle(cIGZWinBtn::kStyleOn, 0);
        }
        if (mPanelWindow->GetChildInterfaceRecursive(controlId - offset, cIGZWinBtn::kIID, siblingBtn.AsPPVoid())) {
            siblingBtn->SetStyle(cIGZWinBtn::kStyleOn, 0);
        }
    }
}

void cTSWinProcOptionsPanelCamera::ResetDefaults()
{
    auto *configMgr = As<ifaces::cITSConfigurationManager>(TSGlobals()->GetConfigurationManager());
    if (configMgr == nullptr) return;

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);

    auto restoreBool = [&](const char *name) {
        gz::AnyBoolean val(0);
        configMgr->GetDefaultProperty(name, &val);
        GZServiceString key(name);
        settings->SetProperty(&key, &val);
    };

    auto restoreUint = [&](const char *name) {
        gz::AnyUint32 val(0);
        configMgr->GetDefaultProperty(name, &val);
        GZServiceString key(name);
        settings->SetProperty(&key, &val);
    };

    restoreBool("livePIP");
    restoreBool("CameraSpecialEventEnabled");

    if (settings != nullptr) {
        gz::AnyBoolean chooseSpecial(1);
        {
            GZServiceString key("chooseCameraSpecialEventEnabled");
            if (settings->GetPropertyValue(&key, &chooseSpecial) && chooseSpecial.mValue == 0) {
                GZServiceString targetKey("CameraSpecialEventEnabled");
                gz::AnyBoolean offVal(0);
                settings->SetProperty(&targetKey, &offVal);
            }
        }
        gz::AnyBoolean livePIPDefault(1);
        {
            GZServiceString key("livePIPDefault");
            if (settings->GetPropertyValue(&key, &livePIPDefault)) {
                GZServiceString targetKey("livePIP");
                settings->SetProperty(&targetKey, &livePIPDefault);
            }
        }
    }

    restoreUint("videoCaptureSize");
    restoreBool("CameraDriftCamEnabled");
    restoreUint("snapshotPictureQuality");
    restoreUint("snapshotPictureSize");
    restoreUint("videoCaptureMaxRecordingSeconds");
    restoreBool("videoCaptureAudioOn");
    restoreUint("videoCaptureQuality");

    Update();
    settingsRef.ReleaseObject();
}

bool cTSWinProcOptionsPanelCamera::IsDigitChar(uint32_t ch)
{
    return (ch - static_cast<uint32_t>('0')) <= 9u;
}

void cTSWinProcOptionsPanelCamera::Update()
{
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);

    gz::AnyUint32 snapshotQuality(0);
    gz::AnyUint32 maxRecSeconds(0);
    gz::AnyBoolean driftCam(0);
    gz::AnyBoolean videoAudio(0);
    gz::AnyBoolean specialEvent(0);
    gz::AnyUint32 snapshotSize(0);
    gz::AnyUint32 videoSize(0);
    gz::AnyUint32 videoQuality(0);
    gz::AnyBoolean livePIP(0);

    if (settings != nullptr) {
        auto readProp = [&](const char *name, cIGZAny *out) {
            GZServiceString key(name);
            settings->GetPropertyValue(&key, out);
        };
        readProp("snapshotPictureQuality", &snapshotQuality);
        readProp("CameraDriftCamEnabled", &driftCam);
        readProp("videoCaptureMaxRecordingSeconds", &maxRecSeconds);
        readProp("videoCaptureAudioOn", &videoAudio);
        readProp("CameraSpecialEventEnabled", &specialEvent);
        readProp("livePIP", &livePIP);
        readProp("snapshotPictureSize", &snapshotSize);
        readProp("videoCaptureSize", &videoSize);
        readProp("videoCaptureQuality", &videoQuality);
    }

    mMaxRecordingSeconds = static_cast<int32_t>(maxRecSeconds.mValue);

    cRZString durationText;
    durationText.Sprintf("%d", mMaxRecordingSeconds);
    if (mDurationEdit.Get() != nullptr) {
        mDurationEdit->SetText(durationText.AsInterface(), false);
    }

    if (snapshotQuality.mValue == 1u) {
        SelectRadioButton(kBtnSnapshotQualityLow);
    } else if (snapshotQuality.mValue == 2u) {
        SelectRadioButton(kBtnSnapshotQualityMed);
    } else if (snapshotQuality.mValue == 3u) {
        SelectRadioButton(kBtnSnapshotQualityHigh);
    }

    if (snapshotSize.mValue == 1u) {
        SelectRadioButton(kBtnSnapshotSizeSmall);
    } else if (snapshotSize.mValue == 2u) {
        SelectRadioButton(kBtnSnapshotSizeMed);
    } else if (snapshotSize.mValue == 3u) {
        SelectRadioButton(kBtnSnapshotSizeLarge);
    }

    SelectRadioButton(videoAudio.mValue != 0 ? kBtnVideoAudioOn : kBtnVideoAudioOff);

    if (videoSize.mValue == 1u) {
        SelectRadioButton(kBtnVideoSizeSmall);
    } else if (videoSize.mValue == 2u) {
        SelectRadioButton(kBtnVideoSizeMed);
    } else if (videoSize.mValue == 3u) {
        SelectRadioButton(kBtnVideoSizeLarge);
    }

    if (videoQuality.mValue == 1u) {
        SelectRadioButton(kBtnVideoQualityLow);
    } else if (videoQuality.mValue == 2u) {
        SelectRadioButton(kBtnVideoQualityMed);
    } else if (videoQuality.mValue == 3u) {
        SelectRadioButton(kBtnVideoQualityHigh);
    } else if (videoQuality.mValue == 4u) {
        SelectRadioButton(kBtnVideoQualityUncompressed);
    }

    SelectRadioButton(driftCam.mValue != 0 ? kBtnDriftCamOn : kBtnDriftCamOff);
    SelectRadioButton(livePIP.mValue != 0 ? kBtnLivePIPOn : kBtnLivePIPOff);

    cRZAutoRefCount<cIGZMessage2Standard> livePIPMsg(new cRZMessage2Standard());
    livePIPMsg->SetType(kMsgLivePIPChanged);
    livePIPMsg->SetData1(static_cast<uint32_t>(livePIP.mValue));
    auto *msgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    msgServer->MessagePost(livePIPMsg.Get(), false);

    SelectRadioButton(specialEvent.mValue != 0 ? kBtnSpecialEventOn : kBtnSpecialEventOff);
    cTSWinProcOptionsSubPanel::Update();

    livePIPMsg = nullptr;
    settingsRef.ReleaseObject();
}

bool cTSWinProcOptionsPanelCamera::FilterMessage(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->id == kMsgMouseDown) {
        mRepeatTimer.Restart();
        mPanelWindow->SetFlag(kWinFlagRepeatTick, 1);
    } else if (message->id == kMsgMouseUp) {
        mRepeatTimer.Stop();
        mPanelWindow->SetFlag(kWinFlagRepeatTick, 0);
    }
    return false;
}

void cTSWinProcOptionsPanelCamera::AdjustMaxRecordingSeconds(int32_t delta)
{
    mMaxRecordingSeconds += delta;
    if (mMaxRecordingSeconds < kMinRecordingSeconds) {
        mMaxRecordingSeconds = kMinRecordingSeconds;
    } else if (mMaxRecordingSeconds > kMaxRecordingSeconds) {
        mMaxRecordingSeconds = kMaxRecordingSeconds;
    }

    cRZString text;
    text.Sprintf("%d", mMaxRecordingSeconds);
    if (mDurationEdit.Get() != nullptr) {
        mDurationEdit->SetText(text.AsInterface(), false);
    }

    SetUintSetting("videoCaptureMaxRecordingSeconds", static_cast<uint32_t>(mMaxRecordingSeconds));
}

using Adapters = cTSWinProcOptionsPanelCameraAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}

cTSWinProcOptionsPanelCamera *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsPanelCamera::~cTSWinProcOptionsPanelCamera();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsPanelCamera));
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

void __fastcall Adapters::SelectRadioButton(Self *self, void *, uint32_t controlId)
{
    self->Self::SelectRadioButton(controlId);
}

void __fastcall Adapters::ResetDefaults(Self *self)
{
    self->Self::ResetDefaults();
}

bool __fastcall Adapters::IsDigitChar(Self *self, void *, uint32_t ch)
{
    return self->Self::IsDigitChar(ch);
}

void __fastcall Adapters::Update(cITSWinProcOptionsSubPanel *face)
{
    static_cast<Self *>(face)->Self::Update();
}

bool __fastcall Adapters::FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                        WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::FilterMessage(window, message);
}

void __fastcall Adapters::AdjustMaxRecordingSeconds(Self *self, void *, int32_t delta)
{
    self->AdjustMaxRecordingSeconds(delta);
}
