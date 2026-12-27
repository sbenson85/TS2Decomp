#include "ui/cTSWinProcOptionsPanelSound.h"

#include "app/AppServices2.h"
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioMusicManager.h"
#include "audio/cTSAudioSoundManager.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cTSConfigurationManager.h"
#include "ui/ChildWindows.h"
#include "ui/CloneControl.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcCustomPlaylistDialog.h"

#include <list>
#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelSound_Constructor=??0cTSWinProcOptionsPanelSound@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelSound_Destructor=??1cTSWinProcOptionsPanelSound@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelSound_vftable=??_7cTSWinProcOptionsPanelSound@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelSound_face_vftable=??_7cTSWinProcOptionsPanelSound@@6BcITSWinProcOptionsSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelSound_msg_vftable=??_7cTSWinProcOptionsPanelSound@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelSound_sound_vftable=??_7cTSWinProcOptionsPanelSound@@6B@")

namespace {

// Minimal typed interface for the sound renderer service returned by GetSoundRendererService (0x20db8e).
class cIGZSoundRenderer : public padslots::PadAfter<cIGZUnknown, 9> {
public:
    virtual void PostEvent(cITSAudioEvent *event) = 0; // slot 12 (0x30)
};

// Child control IDs toggled by SetListMode (0x64f0fe), named for the list mode that sets their flag.
constexpr uint32_t kChildBuildBuyModeControl = 0x100;
// By the script's captions 0x200 is the live mode's backdrop and 0x400 its station buttons; both get the flag in the
// stations mode.
constexpr uint32_t kChildStationsBackdrop = 0x200;
constexpr uint32_t kChildStationButtons = 0x400;

constexpr const char *kSoundQualityOption = "SoundQuality";
constexpr const char *kSpeakerStereo = "stereo";
constexpr const char *kSpeaker40 = "4.0";
constexpr const char *kSpeaker51 = "5.1";

uint64_t MakeKeyPair(const char *name)
{
    const uint32_t lo = StringKeyParser::Crc24(name, false) | 0xff000000u;
    const uint32_t hi = StringKeyParser::Crc32(name, true);
    return static_cast<uint64_t>(lo) | (static_cast<uint64_t>(hi) << 32);
}

uint64_t KeyPairBuild() { return MakeKeyPair("build"); }
uint64_t KeyPairBuy() { return MakeKeyPair("buy"); }
uint64_t KeyPairNhood() { return MakeKeyPair("nhood"); }
uint64_t KeyPairCas() { return MakeKeyPair("cas"); }

void SetBoolProp(cIGZPropertySetString *settings, const char *name, uint8_t value)
{
    GZServiceString key(name);
    gz::AnyBoolean anyVal(value);
    settings->SetProperty(&key, &anyVal);
}

void SetUintProp(cIGZPropertySetString *settings, const char *name, uint32_t value)
{
    GZServiceString key(name);
    gz::AnyUint32 anyVal(value);
    settings->SetProperty(&key, &anyVal);
}

} // namespace

cTSWinProcOptionsPanelSound::cTSWinProcOptionsPanelSound() = default;

cTSWinProcOptionsPanelSound::~cTSWinProcOptionsPanelSound() noexcept = default;

cITSWinProcOptionsPanelSound *__cdecl cTSWinProcOptionsPanelSound::Create()
{
    auto *obj = new cTSWinProcOptionsPanelSound();
    return obj ? static_cast<cITSWinProcOptionsPanelSound *>(obj) : nullptr;
}

bool cTSWinProcOptionsPanelSound::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsPanelSound::kIID) {
        *ppv = static_cast<cITSWinProcOptionsPanelSound *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcOptionsSubPanel::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsPanelSound::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgScrollbarValueChanged) {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);

        switch (message->param2) {
        case kSliderFX:
            SetUintProp(settings, "FXVolume", static_cast<uint32_t>(mSliderFX->Value()));
            break;
        case kSliderQuality: {
            auto *configMgr = reinterpret_cast<cITSConfigurationManager *>(TSGlobals()->GetConfigurationManager());
            configMgr->SetOptionValue(kSoundQualityOption, static_cast<uint32_t>(mSliderQuality->Value()));
            break;
        }
        case kSliderAmbience:
            SetUintProp(settings, "AmbienceVolume", static_cast<uint32_t>(mSliderAmbience->Value()));
            break;
        case kSliderVox:
            SetUintProp(settings, "VOXVolume", static_cast<uint32_t>(mSliderVox->Value()));
            break;
        case kSliderMusic:
            SetUintProp(settings, "MusicVolume", static_cast<uint32_t>(mSliderMusic->Value()));
            break;
        default:
            break;
        }
        settingsRef.ReleaseObject();
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcOptionsPanelSound::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcOptionsSubPanel::OnGenMessage5(window, message)) return false;

    ScopedRef propMgrRef;
    as2::AcquireTestingService(propMgrRef);
    auto *propMgr = static_cast<cIGZPropertyManagerString *>(propMgrRef.mObject);
    auto *msgTarget = static_cast<cIGZMessageTarget2 *>(this);

    auto watchProp = [&](uint32_t msgType, const char *name) {
        GZServiceString key(name);
        propMgr->AddNotification(msgTarget, msgType, &key, nullptr);
    };
    watchProp(kPropMsgFXVolume, "FXVolume");
    watchProp(kPropMsgAmbienceVolume, "AmbienceVolume");
    watchProp(kPropMsgVoxVolume, "VOXVolume");
    watchProp(kPropMsgMusicVolume, "MusicVolume");
    watchProp(kPropMsgAudioPerformance, "AudioPerformance");

    cTSUIPropertyTable props;
    if (props.LoadFromChild(reinterpret_cast<::cIGZWin *>(mWindow.Get()), 0xffff) && props.Has("kTrackSpacingY")) {
        mTrackSpacingY = props.GetNumber("kTrackSpacingY", false);
    }

    mSongTrack = new cTSWinProcSongTrack;
    mSongTrack->SetTrackSpacingY(mTrackSpacingY);
    AttachChildWinProc(As<::cIGZWin>(mWindow.Get()), kCtrlSongTrackHost, mSongTrack.Get());

    mWindow->GetChildInterface(kBtnStationHeader, cIGZWinBtn::kIID, mBtnStationHeader.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnMuteVox, cIGZWinBtn::kIID, mBtnMuteVox.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnMuteFX, cIGZWinBtn::kIID, mBtnMuteFX.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnMuteMusic, cIGZWinBtn::kIID, mBtnMuteMusic.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnMuteAmbience, cIGZWinBtn::kIID, mBtnMuteAmbience.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnStereo, cIGZWinBtn::kIID, mBtnStereo.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtn40, cIGZWinBtn::kIID, mBtn40.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtn51, cIGZWinBtn::kIID, mBtn51.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnScrollUp, cIGZWinBtn::kIID, mBtnScrollUp.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnScrollDown, cIGZWinBtn::kIID, mBtnScrollDown.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnPlaylistA, cIGZWinBtn::kIID, mBtnPlaylistA.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnPlaylistB, cIGZWinBtn::kIID, mBtnPlaylistB.AsPPVoid());

    ServiceQueryHolder soundRef;
    soundRef.QueryWithIdsB();
    auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef.mObject);
    if (soundMgr != nullptr) {
        if (mBtn40.Get() != nullptr && !soundMgr->UnidentifiedVoiceServiceSlot11(2)) {
            mBtn40->SetOnState(0);
            As<ifaces::cIGZWin>(mBtn40->GetWindow())->SetFlag(2, 0);
        }
        if (mBtn51.Get() != nullptr && !soundMgr->UnidentifiedVoiceServiceSlot11(3)) {
            mBtn51->SetOnState(0);
            As<ifaces::cIGZWin>(mBtn51->GetWindow())->SetFlag(2, 0);
        }
    }

    mWindow->GetChildInterface(kSliderVox, cIGZWinScrollbar2::kIID, mSliderVox.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kSliderFX, cIGZWinScrollbar2::kIID, mSliderFX.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kSliderMusic, cIGZWinScrollbar2::kIID, mSliderMusic.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kSliderAmbience, cIGZWinScrollbar2::kIID, mSliderAmbience.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kSliderQuality, cIGZWinScrollbar2::kIID, mSliderQuality.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBmpSpeakerIcon, cIGZWinBitmap::kIID, mBmpSpeakerIcon.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBmpMusicIcon, cIGZWinBitmap::kIID, mBmpMusicIcon.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBtnStationFirst, cIGZWinBtn::kIID, mBtnStationTemplate.AsPPVoid());

    mListMode = kListModeStations;
    SetListMode(kListModeStations);
    SelectCategoryButton(kBtnCategoryStations);

    if (mBmpSpeakerIcon.Get() != nullptr) {
        static_cast<ifaces::cIGZWin *>(mBmpSpeakerIcon->GetWindow())->SetVisible(1);
    }
    if (mBmpMusicIcon.Get() != nullptr) {
        static_cast<ifaces::cIGZWin *>(mBmpMusicIcon->GetWindow())->Hide();
    }

    ScopedRef musicRef;
    AcquireAudioMusicManager(&musicRef);
    auto *musicMgr = static_cast<cITSAudioMusicManager *>(musicRef.mObject);
    if (musicMgr != nullptr) {
        const music::NameList *const stationList = musicMgr->GetStationTitles();
        mTotalStationCount = static_cast<uint32_t>(stationList->size());
        mStationIndexToKey.clear();

        const uint64_t casKey = KeyPairCas();
        const uint64_t buildKey = KeyPairBuild();
        const uint64_t buyKey = KeyPairBuy();
        const uint64_t nhoodKey = KeyPairNhood();

        uint32_t filteredIdx = 0;
        for (const auto &stationRef : *stationList) {
            cIGZString *rawName = stationRef.Get();
            if (rawName != nullptr) rawName->AddRef();
            const uint64_t key = musicMgr->FindStationId(rawName);

            if (key == casKey || key == buildKey || key == buyKey || key == nhoodKey) {
                if (rawName != nullptr) rawName->Release();
                continue;
            }

            if (musicMgr->GetStationTracks(key)->empty()) {
                if (rawName != nullptr) rawName->Release();
                continue;
            }

            if (mFirstStationKey == 0) {
                mFirstStationKey = key;
            }

            cRZAutoRefCount<cIGZWinBtn> clonedBtn;
            CloneControl(mBtnStationTemplate.Get(), cIGZWinBtn::kIID, clonedBtn.AsPPVoid());
            clonedBtn->SetCaption(rawName);

            auto *templateWin = As<ifaces::cIGZWin>(mBtnStationTemplate->GetWindow());
            auto *clonedWin = As<ifaces::cIGZWin>(clonedBtn->GetWindow());
            const int32_t y = templateWin->GetTop() + templateWin->GetHeight() * static_cast<int32_t>(filteredIdx);
            const int32_t x = templateWin->GetLeft();
            clonedWin->MoveTo(x, y);
            clonedWin->SetVisible(1);
            clonedBtn->SetButtonID(kBtnStationFirst + filteredIdx);
            static_cast<ifaces::cIGZWin *>(templateWin->GetParent())->InsertChild(clonedWin);

            mStationIndexToKey[filteredIdx] = key;
            ++filteredIdx;

            if (rawName != nullptr) rawName->Release();
        }

        mSongTrack->SetStation(mFirstStationKey);
        mFilteredStationCount = filteredIdx;
        SelectStationButton(kBtnStationFirst);
        mSelectedStationIndex = 0;
        mScrollOffset = 0;
        mFirstVisibleBtnId = kBtnStationFirst;

        auto *templateWin = As<ifaces::cIGZWin>(mBtnStationTemplate->GetWindow());
        const uint32_t parentHeight =
            static_cast<uint32_t>(static_cast<ifaces::cIGZWin *>(templateWin->GetParent())->GetHeight());
        const uint32_t btnHeight = static_cast<uint32_t>(templateWin->GetHeight());
        mVisibleStationCount = parentHeight / btnHeight;

        const bool canScrollDown =
            static_cast<uint32_t>(mScrollOffset) + mVisibleStationCount < mFilteredStationCount;
        As<ifaces::cIGZWin>(mBtnScrollDown->GetWindow())->SetFlag(2, canScrollDown ? 1u : 0u);
        As<ifaces::cIGZWin>(mBtnScrollUp->GetWindow())->SetFlag(2, mScrollOffset != 0 ? 1u : 0u);
    }

    musicRef.ReleaseObject();
    soundRef.ReleaseObject();
    propMgrRef.ReleaseObject();
    return true;
}

bool cTSWinProcOptionsPanelSound::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    SetPreviewActive(false);

    ScopedRef propMgrRef;
    as2::AcquireTestingService(propMgrRef);
    auto *propMgr = static_cast<cIGZPropertyManagerString *>(propMgrRef.mObject);
    propMgr->RemoveAllNotifications(static_cast<cIGZMessageTarget2 *>(this));

    mSongTrack = nullptr;
    mUnidentified48 = nullptr;
    mBtnStationHeader = nullptr;
    mBtnMuteVox = nullptr;
    mBtnMuteFX = nullptr;
    mBtnMuteAmbience = nullptr;
    mBtnMuteMusic = nullptr;
    mBtnStationTemplate = nullptr;
    mBmpSpeakerIcon = nullptr;
    mBmpMusicIcon = nullptr;
    mSliderVox = nullptr;
    mSliderMusic = nullptr;
    mSliderFX = nullptr;
    mSliderAmbience = nullptr;
    mSliderQuality = nullptr;
    mBtnStereo = nullptr;
    mBtn40 = nullptr;
    mBtn51 = nullptr;

    const bool result = cTSWinProcOptionsSubPanel::OnGenMessage6(window, message);
    propMgrRef.ReleaseObject();
    return result;
}

bool cTSWinProcOptionsPanelSound::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kMsgTrackPreviewStop) {
        StopTrackPreview(message->param2);
        return true;
    }
    if (message->param1 == kMsgCommandButtonClick) {
        return OnButtonClick(window, message);
    }
    if (message->param1 != kMsgTrackPreviewPlay) {
        return false;
    }

    SetPreviewActive(true);
    ServiceQueryHolder soundRef;
    soundRef.QueryWithIdsB();
    if (soundRef.mObject != nullptr) {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
        gz::AnyBoolean musicEnabled(0);
        {
            GZServiceString key("SoundMasterGroupMusicEnabled");
            settings->GetPropertyValue(&key, &musicEnabled);
        }
        if (musicEnabled.mValue == 0) {
            ServiceQueryHolder soundRef2;
            soundRef2.QueryWithIdsB();
            auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef2.mObject);
            soundMgr->Request51(kAudioGroupMusic, 1);
            SetBoolProp(settings, "SoundMasterGroupMusicEnabled", 1);
            mBtnMuteMusic->SetOff();
            soundRef2.ReleaseObject();
        }
        PlayTrackPreview(message->param2, message->param3, message->param2);
        settingsRef.ReleaseObject();
    }
    soundRef.ReleaseObject();
    return true;
}

bool cTSWinProcOptionsPanelSound::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    const uint32_t controlId = message->param2;
    const uint32_t checked = message->param3;

    if (controlId > 0x200 && controlId <= mTotalStationCount + kBtnStationFirst) {
        mSelectedStationIndex = static_cast<int32_t>(controlId - kBtnStationFirst);
        SelectStationButton(controlId);
        if (mSongTrack.Get() != nullptr) {
            mSongTrack->SetLeft(As<ifaces::cIGZWin>(mBtnStationHeader->GetWindow())->GetRight());
            const uint64_t key = mStationIndexToKey[static_cast<uint32_t>(mSelectedStationIndex)];
            mSongTrack->SetStation(key);
        }
    }

    auto toggleMute = [&](cIGZWinBtn *btn, uint32_t groupId, const char *propName) {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        ServiceQueryHolder soundRef;
        soundRef.QueryWithIdsB();
        auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef.mObject);
        if (soundMgr != nullptr) {
            const uint8_t enabled = btn->IsOn() ? 0u : 1u;
            soundMgr->Request51(groupId, enabled);
            SetBoolProp(static_cast<cIGZPropertySetString *>(settingsRef.mObject), propName, enabled);
        }
        soundRef.ReleaseObject();
        settingsRef.ReleaseObject();
    };

    auto updateScrollControls = [&]() {
        LayoutStationButtons();
        mFirstVisibleBtnId = static_cast<uint32_t>(mScrollOffset) + kBtnStationFirst;
        As<ifaces::cIGZWin>(mBtnScrollUp->GetWindow())->SetFlag(2, mScrollOffset != 0 ? 1u : 0u);
        const bool canScrollDown =
            static_cast<uint32_t>(mScrollOffset) + mVisibleStationCount < mFilteredStationCount;
        As<ifaces::cIGZWin>(mBtnScrollDown->GetWindow())->SetFlag(2, canScrollDown ? 1u : 0u);
    };

    switch (controlId) {
    case kBtnMuteVox:
        toggleMute(mBtnMuteVox.Get(), kAudioGroupVox, "SoundMasterGroupVoxEnabled");
        return true;
    case kBtnMuteFX:
        toggleMute(mBtnMuteFX.Get(), kAudioGroupFX, "SoundMasterGroupFXEnabled");
        return true;
    case kBtnMuteMusic:
        toggleMute(mBtnMuteMusic.Get(), kAudioGroupMusic, "SoundMasterGroupMusicEnabled");
        return true;
    case kBtnMuteAmbience:
        toggleMute(mBtnMuteAmbience.Get(), kAudioGroupAmbience, "SoundMasterGroupAmbienceEnabled");
        return true;
    case kBtnScrollUp:
        mBtnScrollUp->SetOnState(0);
        --mSelectedStationIndex;
        SelectStationButton(static_cast<uint32_t>(mSelectedStationIndex) + kBtnStationFirst);
        --mScrollOffset;
        updateScrollControls();
        if (mSongTrack.Get() != nullptr) {
            mSongTrack->SetLeft(As<ifaces::cIGZWin>(mBtnStationHeader->GetWindow())->GetRight());
            const uint64_t key = mStationIndexToKey[static_cast<uint32_t>(mSelectedStationIndex)];
            mSongTrack->SetStation(key);
        }
        return true;
    case kBtnScrollDown:
        ++mSelectedStationIndex;
        SelectStationButton(static_cast<uint32_t>(mSelectedStationIndex) + kBtnStationFirst);
        ++mScrollOffset;
        updateScrollControls();
        if (mSongTrack.Get() != nullptr) {
            mSongTrack->SetLeft(As<ifaces::cIGZWin>(mBtnStationHeader->GetWindow())->GetRight());
            const uint64_t key = mStationIndexToKey[static_cast<uint32_t>(mSelectedStationIndex)];
            mSongTrack->SetStation(key);
        }
        return true;
    case kBtnStereo:
    case kBtn40:
    case kBtn51: {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        ServiceQueryHolder soundRef;
        soundRef.QueryWithIdsB();
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
        auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef.mObject);

        const char *modeName =
            controlId == kBtnStereo ? kSpeakerStereo : (controlId == kBtn40 ? kSpeaker40 : kSpeaker51);
        gz::AnyString modeAny(modeName);

        gz::AnyString currentMode(kSpeakerStereo);
        {
            GZServiceString key("SoundOutputMode");
            settings->GetPropertyValue(&key, &currentMode);
        }

        if (checked == 1) {
            if (controlId != kBtnStereo) mBtnStereo->SetOnState(0);
            if (controlId != kBtn40) mBtn40->SetOnState(0);
            if (controlId != kBtn51) mBtn51->SetOnState(0);
            if (settings != nullptr && soundMgr != nullptr) {
                soundMgr->SetSpeakerModeByName(modeAny.mString);
                GZServiceString key("SoundOutputMode");
                settings->SetProperty(&key, &modeAny);

                auto *msg = static_cast<cRZMessage2Standard *>(RZMemory::Malloc(sizeof(cRZMessage2Standard)));
                if (msg != nullptr) msg->Construct();
                msg->SetType(kMsgSpeakerModeChanged);
                static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg, false);
            }
        } else if (currentMode.mString != nullptr && currentMode.mString->IsEqual(modeAny.mString, true)) {
            if (controlId == kBtnStereo) mBtnStereo->SetOnState(1);
            else if (controlId == kBtn40) mBtn40->SetOnState(1);
            else if (controlId == kBtn51) mBtn51->SetOnState(1);
        }

        soundRef.ReleaseObject();
        settingsRef.ReleaseObject();
        return false;
    }
    case kBtnCategoryStations:
        SelectCategoryButton(kBtnCategoryStations);
        SelectStationButton(kBtnStationFirst);
        mScrollOffset = 0;
        LayoutStationButtons();
        mFirstVisibleBtnId = kBtnStationFirst;
        SetListMode(kListModeStations);
        As<ifaces::cIGZWin>(mBmpSpeakerIcon->GetWindow())->SetVisible(1);
        As<ifaces::cIGZWin>(mBmpMusicIcon->GetWindow())->Hide();
        As<ifaces::cIGZWin>(mBtnScrollUp->GetWindow())->SetVisible(1);
        As<ifaces::cIGZWin>(mBtnScrollDown->GetWindow())->SetVisible(1);
        {
            const bool canScrollDown =
                static_cast<uint32_t>(mScrollOffset) + mVisibleStationCount < mFilteredStationCount;
            As<ifaces::cIGZWin>(mBtnScrollDown->GetWindow())->SetFlag(2, canScrollDown ? 1u : 0u);
            As<ifaces::cIGZWin>(mBtnScrollUp->GetWindow())->SetFlag(2, mScrollOffset != 0 ? 1u : 0u);
        }
        if (mSongTrack.Get() != nullptr) {
            mSongTrack->SetLeft(As<ifaces::cIGZWin>(mBtnStationHeader->GetWindow())->GetRight());
            mSongTrack->SetStation(mFirstStationKey);
        }
        return true;
    case kBtnCategoryBuy:
    case kBtnCategoryBuild:
    case kBtnCategoryNhood:
    case kBtnCategoryCas: {
        SelectCategoryButton(controlId);
        SetListMode(kListModeBuildBuy);
        As<ifaces::cIGZWin>(mBmpSpeakerIcon->GetWindow())->Hide();
        As<ifaces::cIGZWin>(mBmpMusicIcon->GetWindow())->SetVisible(1);
        if (mSongTrack.Get() != nullptr) {
            mSongTrack->SetLeft(As<ifaces::cIGZWin>(mBtnStationHeader->GetWindow())->GetLeft());
            const uint64_t key = controlId == kBtnCategoryBuy
                                     ? KeyPairBuy()
                                     : (controlId == kBtnCategoryBuild
                                            ? KeyPairBuild()
                                            : (controlId == kBtnCategoryNhood ? KeyPairNhood() : KeyPairCas()));
            mSongTrack->SetStation(key);
        }
        As<ifaces::cIGZWin>(mBtnScrollUp->GetWindow())->Hide();
        As<ifaces::cIGZWin>(mBtnScrollDown->GetWindow())->Hide();
        return true;
    }
    case kBtnPlaylistA:
    case kBtnPlaylistB: {
        StopTrackPreview(mPreviewTrackId);
        mBtnPlaylistA->SetOnState(0);
        mBtnPlaylistB->SetOnState(0);
        const cRZAutoRefCount<cTSWinProcCustomPlaylistDialog> dialog(new cTSWinProcCustomPlaylistDialog);
        cRZAutoRefCount<cIGZScriptableControlSet> controls; // owns the dialog's windows
        dialog->LoadWindow(controls.AsOut());
        dialog->Show();
        return true;
    }
    case kBtnResetDefaults:
        ResetDefaults();
        return false;
    default:
        return false;
    }
}

void cTSWinProcOptionsPanelSound::ResetDefaults()
{
    auto *configMgr = reinterpret_cast<cITSConfigurationManager *>(TSGlobals()->GetConfigurationManager());
    ServiceQueryHolder soundRef;
    soundRef.QueryWithIdsB();
    auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef.mObject);

    if (soundMgr != nullptr && configMgr != nullptr) {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);

        gz::AnyUint32 anyU32(0);
        gz::AnyBoolean anyBool(0);

        auto restoreGroup = [&](uint32_t groupId, const char *enabledProp, const char *volProp) {
            configMgr->NotifyListener(enabledProp, &anyBool);
            soundMgr->Request51(groupId, anyBool.mValue);
            {
                GZServiceString key(enabledProp);
                settings->SetProperty(&key, &anyBool);
            }
            configMgr->NotifyListener(volProp, &anyU32);
            {
                GZServiceString key(volProp);
                settings->SetProperty(&key, &anyU32);
            }
        };

        restoreGroup(kAudioGroupVox, "SoundMasterGroupVoxEnabled", "VOXVolume");
        restoreGroup(kAudioGroupFX, "SoundMasterGroupFXEnabled", "FXVolume");
        restoreGroup(kAudioGroupMusic, "SoundMasterGroupMusicEnabled", "MusicVolume");
        restoreGroup(kAudioGroupAmbience, "SoundMasterGroupAmbienceEnabled", "AmbienceVolume");

        uint32_t savedQuality = 0;
        configMgr->GetSavedOptionValue(kSoundQualityOption, &savedQuality);
        configMgr->SetOptionValue(kSoundQualityOption, savedQuality);

        gz::AnyString anyStr(kSpeakerStereo);
        configMgr->NotifyListener("SoundOutputMode", &anyStr);
        {
            GZServiceString key("SoundOutputMode");
            settings->SetProperty(&key, &anyStr);
        }
        soundMgr->SetSpeakerModeByName(anyStr.mString);

        ScopedRef musicRef;
        AcquireAudioMusicManager(&musicRef);
        auto *musicMgr = static_cast<cITSAudioMusicManager *>(musicRef.mObject);
        if (musicMgr != nullptr) {
            for (const auto &stationRef : *musicMgr->GetStationTitles()) {
                cIGZString *stationName = stationRef.Get();
                if (stationName != nullptr) stationName->AddRef();
                const uint64_t stationKey = musicMgr->FindStationId(stationName);
                for (const auto &trackRef : *musicMgr->GetStationTracks(stationKey)) {
                    cIGZString *const trackName = trackRef.Get();
                    if (trackName != nullptr) trackName->AddRef();
                    musicMgr->SetTrackEnabled(stationKey, musicMgr->FindTrackId(stationKey, trackName), true);
                    if (trackName != nullptr) trackName->Release();
                }
                if (stationName != nullptr) stationName->Release();
            }
            if (mSongTrack.Get() != nullptr) {
                mSongTrack->Refresh();
            }
        }

        Update();
        musicRef.ReleaseObject();
        settingsRef.ReleaseObject();
    }

    soundRef.ReleaseObject();
}

void cTSWinProcOptionsPanelSound::SetListMode(uint32_t mode)
{
    const uint32_t showStations = (mode == kListModeStations) ? 1u : 0u;
    SetChildFlagNotify(mWindow.Get(), kChildStationsBackdrop, showStations, 0);
    SetChildFlagNotify(mWindow.Get(), kChildStationButtons, showStations, 0);
    SetChildFlagNotify(mWindow.Get(), kChildBuildBuyModeControl, mode == kListModeBuildBuy ? 1u : 0u, 0);
}

void cTSWinProcOptionsPanelSound::SelectCategoryButton(uint32_t controlId)
{
    if (mWindow.Get() == nullptr) return;
    for (uint32_t i = 0; i < 6; ++i) {
        const uint32_t id = kBtnCategoryFirst + i;
        cRZAutoRefCount<cIGZWinBtn> btn;
        if (mWindow->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, btn.AsPPVoid())) {
            btn->SetOnState(id == controlId ? 1u : 0u);
        }
    }
    SetChildFlagNotify(mWindow.Get(), kBtnPlaylistA, controlId == kBtnCategoryStations ? 1u : 0u, 0);
    SetChildFlagNotify(mWindow.Get(), kBtnPlaylistB, controlId != kBtnCategoryStations ? 1u : 0u, 0);
}

void cTSWinProcOptionsPanelSound::SelectStationButton(uint32_t controlId)
{
    if (mWindow.Get() == nullptr || mTotalStationCount == 0) return;
    for (uint32_t i = 0; i < mTotalStationCount; ++i) {
        const uint32_t id = kBtnStationFirst + i;
        cRZAutoRefCount<cIGZWinBtn> btn;
        if (mWindow->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, btn.AsPPVoid())) {
            btn->SetOnState(id == controlId ? 1u : 0u);
        }
    }
}

void cTSWinProcOptionsPanelSound::SetPreviewActive(bool active)
{
    ScopedRef musicRef;
    AcquireAudioMusicManager(&musicRef);
    auto *musicMgr = static_cast<cITSAudioMusicManager *>(musicRef.mObject);
    if (musicMgr != nullptr) {
        if (active) {
            if (!mPreviewActive) {
                musicMgr->Pause(0.1f);
            }
        } else if (mPreviewActive) {
            musicMgr->Resume(0.0f);
            StopTrackPreview(mPreviewTrackId);
        }
        mPreviewActive = active;
    }
    musicRef.ReleaseObject();
}

void cTSWinProcOptionsPanelSound::PlayTrackPreview(uint32_t keyLow, uint32_t keyHigh, uint32_t trackId)
{
    if (mPreviewTrackId != 0) {
        StopTrackPreview(mPreviewTrackId);
    }
    mPreviewTrackId = trackId;
    ServiceQueryHolder soundRef;
    soundRef.QueryWithIdsB();
    auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef.mObject);
    if (soundMgr != nullptr) {
        soundMgr->Request25(keyLow, keyHigh, trackId, 0, 4, 0);
    }
    soundRef.ReleaseObject();
}

void cTSWinProcOptionsPanelSound::StopTrackPreview(uint32_t trackId)
{
    if (trackId == 0 || mPreviewTrackId == 0) return;
    ServiceQueryHolder soundRef;
    soundRef.QueryWithIdsB();
    auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef.mObject);
    if (soundMgr != nullptr) {
        soundMgr->Request27(trackId, 1);
    }
    mPreviewTrackId = 0;
    soundRef.ReleaseObject();
}

void cTSWinProcOptionsPanelSound::Update()
{
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr) {
        gz::AnyUint32 vol(0);
        gz::AnyBoolean enabled(1);

        auto syncMute = [&](const char *propName, cIGZWinBtn *btn) {
            GZServiceString key(propName);
            settings->GetPropertyValue(&key, &enabled);
            btn->SetOnState(enabled.mValue == 0 ? 1u : 0u);
        };
        auto syncSlider = [&](const char *propName, cIGZWinScrollbar2 *slider) {
            GZServiceString key(propName);
            settings->GetPropertyValue(&key, &vol);
            slider->SetValue(static_cast<int32_t>(vol.mValue), false);
        };

        syncMute("SoundMasterGroupVoxEnabled", mBtnMuteVox.Get());
        syncMute("SoundMasterGroupFXEnabled", mBtnMuteFX.Get());
        syncMute("SoundMasterGroupMusicEnabled", mBtnMuteMusic.Get());
        syncMute("SoundMasterGroupAmbienceEnabled", mBtnMuteAmbience.Get());

        syncSlider("MusicVolume", mSliderMusic.Get());
        syncSlider("AmbienceVolume", mSliderAmbience.Get());
        syncSlider("VOXVolume", mSliderVox.Get());
        syncSlider("FXVolume", mSliderFX.Get());

        gz::AnyString modeStr("");
        GZServiceString modeKey("SoundOutputMode");
        if (settings->GetPropertyValue(&modeKey, &modeStr)) {
            mBtnStereo->SetOnState(0);
            mBtn40->SetOnState(0);
            mBtn51->SetOnState(0);
            if (modeStr.mString->IsEqual(kSpeakerStereo, false)) {
                mBtnStereo->SetOnState(1);
            } else if (modeStr.mString->IsEqual(kSpeaker40, false)) {
                mBtn40->SetOnState(1);
            } else if (modeStr.mString->IsEqual(kSpeaker51, false)) {
                mBtn51->SetOnState(1);
            }
        } else {
            mBtnStereo->SetOnState(1);
            mBtn40->SetOnState(0);
            mBtn51->SetOnState(0);
            gz::AnyString defaultMode(kSpeakerStereo);
            GZServiceString writeKey("SoundOutputMode");
            settings->SetProperty(&writeKey, &defaultMode);
        }

        uint32_t quality = 0;
        auto *configMgr = reinterpret_cast<cITSConfigurationManager *>(TSGlobals()->GetConfigurationManager());
        configMgr->GetOptionValue(kSoundQualityOption, &quality);
        mSliderQuality->SetValue(static_cast<int32_t>(quality), false);

        if (mSongTrack.Get() != nullptr) {
            mSongTrack->Refresh();
        }
    }

    cTSWinProcOptionsSubPanel::Update();
    settingsRef.ReleaseObject();
}

void cTSWinProcOptionsPanelSound::SetShown(bool shown)
{
    if (!shown) {
        SetPreviewActive(false);
    }
    cTSWinProcOptionsSubPanel::SetShown(shown);
}

bool cTSWinProcOptionsPanelSound::DoMessage(void *message)
{
    if (message != nullptr) {
        cRZAutoRefCount<cIGZMessage2Standard> msg;
        if (static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, msg.AsPPVoid())) {
            const uint32_t msgType = msg->GetType();
            bool handled = true;
            if (msgType == kPropMsgFXVolume) {
                if (msg->HasData2() && msg->GetVoid2() != nullptr) {
                    const uint32_t v = static_cast<const uint32_t *>(msg->GetVoid2())[1];
                    PostVolumeChangeEvent(kAudioGroupFX, static_cast<float>(v) / 100.0f);
                }
            } else if (msgType == kPropMsgAudioPerformance) {
                if (msg->HasData2() && msg->GetVoid2() != nullptr) {
                    const uint32_t v = static_cast<const uint32_t *>(msg->GetVoid2())[1];
                    ServiceQueryHolder soundRef;
                    soundRef.QueryWithIdsB();
                    if (soundRef.mObject != nullptr) {
                        static_cast<cITSAudioSoundManager *>(soundRef.mObject)->Request52(v);
                    }
                    soundRef.ReleaseObject();
                }
            } else if (msgType == kPropMsgAmbienceVolume) {
                if (msg->HasData2() && msg->GetVoid2() != nullptr) {
                    const uint32_t v = static_cast<const uint32_t *>(msg->GetVoid2())[1];
                    PostVolumeChangeEvent(kAudioGroupAmbience, static_cast<float>(v) / 100.0f);
                }
            } else if (msgType == kPropMsgVoxVolume) {
                if (msg->HasData2() && msg->GetVoid2() != nullptr) {
                    const uint32_t v = static_cast<const uint32_t *>(msg->GetVoid2())[1];
                    PostVolumeChangeEvent(kAudioGroupVox, static_cast<float>(v) / 100.0f);
                }
            } else if (msgType == kPropMsgMusicVolume) {
                if (msg->HasData2() && msg->GetVoid2() != nullptr) {
                    const uint32_t v = static_cast<const uint32_t *>(msg->GetVoid2())[1];
                    PostVolumeChangeEvent(kAudioGroupMusic, static_cast<float>(v) / 100.0f);
                }
            } else {
                handled = false;
            }
            if (handled) return true;
        }
    }
    return cTSWinProcOptionsSubPanel::DoMessage(message);
}

void cTSWinProcOptionsPanelSound::LayoutStationButtons()
{
    if (mWindow.Get() == nullptr || mTotalStationCount == 0) return;

    int32_t baseTop = 0;
    int32_t baseLeft = 0;
    int32_t itemHeight = 0;
    cRZAutoRefCount<cIGZWinBtn> anchorBtn;
    if (mWindow->GetChildInterfaceRecursive(mFirstVisibleBtnId, cIGZWinBtn::kIID, anchorBtn.AsPPVoid())) {
        auto *win = As<ifaces::cIGZWin>(anchorBtn->GetWindow());
        baseTop = win->GetTop();
        baseLeft = win->GetLeft();
        itemHeight = win->GetHeight();
    }

    for (uint32_t i = 0; i < mFilteredStationCount; ++i) {
        const int32_t delta = static_cast<int32_t>(i) - mScrollOffset;
        const int32_t slotOffset = delta >= 0 ? delta : (delta - 1);
        cRZAutoRefCount<cIGZWinBtn> btn;
        if (mWindow->GetChildInterfaceRecursive(kBtnStationFirst + i, cIGZWinBtn::kIID, btn.AsPPVoid())) {
            As<ifaces::cIGZWin>(btn->GetWindow())->MoveTo(baseLeft, slotOffset * itemHeight + baseTop);
        }
    }
}

bool cTSWinProcOptionsPanelSound::PostVolumeChangeEvent(uint32_t groupId, float volume)
{
    ScopedRef rendererRef;
    GetSoundRendererService(&rendererRef);
    auto *renderer = static_cast<cIGZSoundRenderer *>(rendererRef.mObject);
    bool posted = false;
    if (renderer != nullptr) {
        cRZAutoRefCount<cITSAudioEvent> event;
        if (GZCOM()->GetClassObject(0xcbc79579, cITSAudioEvent::kIid, event.AsPPVoid())) {
            event->SetEventId(kAudioEventVolumeChange);
            event->SetUint32(kAudioParamGroupId, groupId);
            event->SetFloat(kAudioParamVolume, volume);
            renderer->PostEvent(event.Get());
            posted = true;
        }
    }
    rendererRef.ReleaseObject();
    return posted;
}

using Adapters = cTSWinProcOptionsPanelSoundAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}

cTSWinProcOptionsPanelSound *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsPanelSound::~cTSWinProcOptionsPanelSound();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsPanelSound));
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

void __fastcall Adapters::ResetDefaults(Self *self)
{
    self->Self::ResetDefaults();
}

void __fastcall Adapters::SetListMode(Self *self, void *, uint32_t mode)
{
    self->Self::SetListMode(mode);
}

void __fastcall Adapters::SelectCategoryButton(Self *self, void *, uint32_t controlId)
{
    self->Self::SelectCategoryButton(controlId);
}

void __fastcall Adapters::SelectStationButton(Self *self, void *, uint32_t controlId)
{
    self->Self::SelectStationButton(controlId);
}

void __fastcall Adapters::SetPreviewActive(Self *self, void *, bool active)
{
    self->Self::SetPreviewActive(active);
}

void __fastcall Adapters::PlayTrackPreview(Self *self, void *, uint32_t keyLow, uint32_t keyHigh, uint32_t trackId)
{
    self->Self::PlayTrackPreview(keyLow, keyHigh, trackId);
}

void __fastcall Adapters::StopTrackPreview(Self *self, void *, uint32_t trackId)
{
    self->Self::StopTrackPreview(trackId);
}

void __fastcall Adapters::Update(cITSWinProcOptionsSubPanel *face)
{
    static_cast<Self *>(face)->Self::Update();
}

void __fastcall Adapters::SetShown(cITSWinProcOptionsSubPanel *face, void *, bool shown)
{
    static_cast<Self *>(face)->Self::SetShown(shown);
}

bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}

void __fastcall Adapters::LayoutStationButtons(Self *self)
{
    self->LayoutStationButtons();
}

bool __fastcall Adapters::PostVolumeChangeEvent(Self *self, void *, uint32_t groupId, float volume)
{
    return self->PostVolumeChangeEvent(groupId, volume);
}
