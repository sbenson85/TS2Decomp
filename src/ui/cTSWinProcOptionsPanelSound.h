#pragma once
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcOptionsSubPanel.h"
#include "ui/cTSWinProcSongTrack.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

// cITSWinProcOptionsPanelSound (iid 0x6c980af0, 3 slots): marker face at +0x28 of cTSWinProcOptionsPanelSound
// (game vtable 0xde578c).
class cITSWinProcOptionsPanelSound : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x6c980af0;
};

// cTSWinProcOptionsPanelSound (0xf0 bytes; RVAs 1.18.0.187): audio & music options sub-panel managing volume/quality
// sliders (0xb01..0xb41), mute toggles (0x10..0x13), speaker mode buttons (0xa01/0xa03/0xa04), radio station list
// scrolling (0x201+, 0x2aa, 0x2bb), category tabs (0xd02..0xd06), custom playlist dialog (0xd07/0xd08), audio preview
// playback, and reset-to-defaults (0xaabbccdd).
//   +0x00 cTSWinProcOptionsSubPanel (vtable 0xde56d4, 33 slots; +8 0xde575c; +12 0xde5778)
//   +0x28 cITSWinProcOptionsPanelSound (vtable 0xde578c, 3 slots)
//
// Standalone shape: constructor, destructor, factory, private helpers LayoutStationButtons and PostVolumeChangeEvent,
// and every own virtual slot body are hooked to ours.
class cTSWinProcOptionsPanelSound : public cTSWinProcOptionsSubPanel, public cITSWinProcOptionsPanelSound {
public:
    static constexpr uint32_t kSize = 0xf0;
    static constexpr uint32_t kOriginalVTable = 0xde56d4;
    static constexpr uint32_t kOriginalFaceVTable = 0xde575c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde5778;
    static constexpr uint32_t kOriginalSoundFaceVTable = 0xde578c;

    static constexpr uint32_t kMsgScrollbarValueChanged = 0x4b42dcc7;
    static constexpr uint32_t kMsgCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMsgTrackPreviewStop = 0x0d12745b;
    static constexpr uint32_t kMsgTrackPreviewPlay = 0x6ced9114;
    static constexpr uint32_t kMsgSpeakerModeChanged = 0xb2b28373;

    // Property-change notification IDs registered with the testing/settings service.
    static constexpr uint32_t kPropMsgFXVolume = 0x2c9aba32;
    static constexpr uint32_t kPropMsgAudioPerformance = 0x2c9aba33;
    static constexpr uint32_t kPropMsgAmbienceVolume = 0x2c9aba34;
    static constexpr uint32_t kPropMsgVoxVolume = 0x2c9aba35;
    static constexpr uint32_t kPropMsgMusicVolume = 0x2c9aba36;

    // Audio event ID and parameter keys used by PostVolumeChangeEvent (0x64f170).
    static constexpr uint32_t kAudioEventVolumeChange = 0x8bc77093;
    static constexpr uint32_t kAudioParamGroupId = 0x8bd63087;
    static constexpr uint32_t kAudioParamVolume = 0x0bd63084;

    // Audio master group indices.
    static constexpr uint32_t kAudioGroupFX = 0;
    static constexpr uint32_t kAudioGroupVox = 1;
    static constexpr uint32_t kAudioGroupAmbience = 2;
    static constexpr uint32_t kAudioGroupMusic = 4;

    // Child control IDs.
    static constexpr uint32_t kBtnMuteVox = 0x10;
    static constexpr uint32_t kBtnMuteFX = 0x11;
    static constexpr uint32_t kBtnMuteMusic = 0x12;
    static constexpr uint32_t kBtnMuteAmbience = 0x13;
    static constexpr uint32_t kBmpSpeakerIcon = 0xcc;
    static constexpr uint32_t kBmpMusicIcon = 0xdd;
    static constexpr uint32_t kBtnStationFirst = 0x201;
    static constexpr uint32_t kBtnScrollUp = 0x2aa;
    static constexpr uint32_t kBtnScrollDown = 0x2bb;
    static constexpr uint32_t kBtnStationHeader = 0x999;
    static constexpr uint32_t kBtnStereo = 0xa01;
    static constexpr uint32_t kBtn40 = 0xa03;
    static constexpr uint32_t kBtn51 = 0xa04;
    static constexpr uint32_t kSliderFX = 0xb01;
    static constexpr uint32_t kSliderQuality = 0xb11;
    static constexpr uint32_t kSliderAmbience = 0xb21;
    static constexpr uint32_t kSliderVox = 0xb31;
    static constexpr uint32_t kSliderMusic = 0xb41;
    static constexpr uint32_t kBtnCategoryFirst = 0xd01;
    static constexpr uint32_t kBtnCategoryBuy = 0xd02;
    static constexpr uint32_t kBtnCategoryBuild = 0xd03;
    static constexpr uint32_t kBtnCategoryNhood = 0xd04;
    static constexpr uint32_t kBtnCategoryCas = 0xd05;
    static constexpr uint32_t kBtnCategoryStations = 0xd06;
    static constexpr uint32_t kBtnPlaylistA = 0xd07;
    static constexpr uint32_t kBtnPlaylistB = 0xd08;
    static constexpr uint32_t kCtrlSongTrackHost = 0x0cc3ba9b;
    static constexpr uint32_t kBtnResetDefaults = 0xaabbccdd;

    static constexpr uint32_t kListModeBuildBuy = 0x100;
    static constexpr uint32_t kListModeStations = 0x200;
    static constexpr uint32_t kDefaultTrackSpacingY = 5;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnSoundFaceVTable();

    cTSWinProcOptionsPanelSound();                    // 0x64e05e
    ~cTSWinProcOptionsPanelSound() noexcept override; // 0x64e17a (deleting dtor 0x64e3f7)

    cTSWinProcOptionsPanelSound(const cTSWinProcOptionsPanelSound &) = delete;
    cTSWinProcOptionsPanelSound &operator=(const cTSWinProcOptionsPanelSound &) = delete;

    // 0x64e7c2 (__cdecl): allocates and constructs a cTSWinProcOptionsPanelSound, returning its +0x28 face.
    static cITSWinProcOptionsPanelSound *__cdecl Create();

    // cIGZUnknown (all four faces; compiler emits +8, +12, +40 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x64e886
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 / cTSWinProcOptionsSubPanel overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x64e64c
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x64f582
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x650ac6
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x650954

    // New primary-face virtuals
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);                 // slot 25, 0x64fefb
    virtual void ResetDefaults();                                                                // slot 26, 0x64ec93
    virtual void SetListMode(uint32_t mode);                                                     // slot 27, 0x64f0fe
    virtual void SelectCategoryButton(uint32_t controlId);                                       // slot 28, 0x64f39a
    virtual void SelectStationButton(uint32_t controlId);                                        // slot 29, 0x64f30d
    virtual void SetPreviewActive(bool active);                                                  // slot 30, 0x64e808
    virtual void PlayTrackPreview(uint32_t keyLow, uint32_t keyHigh, uint32_t trackId);          // slot 31, 0x64f24c
    virtual void StopTrackPreview(uint32_t trackId);                                             // slot 32, 0x64f2b5

    // cITSWinProcOptionsSubPanel overrides (face +8)
    void Update() override;             // slot 3, 0x64e8db
    void SetShown(bool shown) override; // slot 4, 0x64f14d

    // cIGZMessageTarget2 override (face +12)
    bool DoMessage(void *message) override; // slot 3, 0x64e419

    // Private helpers (hooked at their original RVAs).
    void LayoutStationButtons();                                   // 0x64f455
    bool PostVolumeChangeEvent(uint32_t groupId, float volume);    // 0x64f170

    // +0x2c..+0x40: six counted slots initialized to null and released in reverse order by dtor 0x64e17a.
    cRZAutoRefCount<cIGZUnknown> mUnidentified2c;          // +0x2c
    cRZAutoRefCount<cIGZUnknown> mUnidentified30;          // +0x30
    cRZAutoRefCount<cIGZUnknown> mUnidentified34;          // +0x34
    cRZAutoRefCount<cIGZUnknown> mUnidentified38;          // +0x38
    cRZAutoRefCount<cIGZUnknown> mUnidentified3c;          // +0x3c
    cRZAutoRefCount<cIGZUnknown> mUnidentified40;          // +0x40
    cRZAutoRefCount<cITSWinProcSongTrack> mSongTrack;      // +0x44
    cRZAutoRefCount<cIGZUnknown> mUnidentified48;          // +0x48
    cRZAutoRefCount<cIGZWinBtn> mBtnStationHeader;         // +0x4c (0x999)
    cRZAutoRefCount<cIGZWinBtn> mBtnMuteVox;               // +0x50 (0x10)
    cRZAutoRefCount<cIGZWinBtn> mBtnMuteFX;                // +0x54 (0x11)
    cRZAutoRefCount<cIGZWinBtn> mBtnMuteAmbience;          // +0x58 (0x13)
    cRZAutoRefCount<cIGZWinBtn> mBtnMuteMusic;             // +0x5c (0x12)
    cRZAutoRefCount<cIGZWinBtn> mBtnStationTemplate;       // +0x60 (0x201)
    cRZAutoRefCount<cIGZWinBitmap> mBmpSpeakerIcon;        // +0x64 (0xcc)
    cRZAutoRefCount<cIGZWinBitmap> mBmpMusicIcon;          // +0x68 (0xdd)
    cRZAutoRefCount<cIGZWinScrollbar2> mSliderVox;         // +0x6c (0xb31)
    cRZAutoRefCount<cIGZWinScrollbar2> mSliderMusic;       // +0x70 (0xb41)
    cRZAutoRefCount<cIGZWinScrollbar2> mSliderFX;          // +0x74 (0xb01)
    cRZAutoRefCount<cIGZWinScrollbar2> mSliderAmbience;    // +0x78 (0xb21)
    cRZAutoRefCount<cIGZWinScrollbar2> mSliderQuality;     // +0x7c (0xb11)
    cRZAutoRefCount<cIGZWinBtn> mBtnStereo;                // +0x80 (0xa01)
    cRZAutoRefCount<cIGZWinBtn> mBtn40;                    // +0x84 (0xa03)
    cRZAutoRefCount<cIGZWinBtn> mBtn51;                    // +0x88 (0xa04)
    cRZAutoRefCount<cIGZWinBtn> mBtnScrollDown;            // +0x8c (0x2bb)
    cRZAutoRefCount<cIGZWinBtn> mBtnScrollUp;              // +0x90 (0x2aa)
    cRZAutoRefCount<cIGZWinBtn> mBtnPlaylistA;             // +0x94 (0xd07)
    cRZAutoRefCount<cIGZWinBtn> mBtnPlaylistB;             // +0x98 (0xd08)
    // DEVIATION(init): 0x64e05e leaves +0x9c uninitialized until OnGenMessage5 sets it to 0x200.
    uint32_t mListMode = 0;                                // +0x9c
    bool mPreviewActive = false;                           // +0xa0
    uint32_t mPreviewTrackId = 0;                          // +0xa4
    uint32_t mTotalStationCount = 0;                       // +0xa8
    uint32_t mTrackSpacingY = kDefaultTrackSpacingY;       // +0xac
    std::unordered_map<uint32_t, uint64_t> mStationIndexToKey; // +0xb0 (0x20 B, CRT allocator)
    uint64_t mFirstStationKey = 0;                         // +0xd0
    int32_t mSelectedStationIndex = 0;                     // +0xd8
    uint32_t mFirstVisibleBtnId = 0;                       // +0xdc
    int32_t mScrollOffset = 0;                             // +0xe0
    uint32_t mVisibleStationCount = 0;                     // +0xe4
    uint32_t mFilteredStationCount = 0;                    // +0xe8
};

static_assert(sizeof(cTSWinProcOptionsPanelSound) == cTSWinProcOptionsPanelSound::kSize,
              "cTSWinProcOptionsPanelSound size");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mSongTrack) == 0x44, "mSongTrack offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mBtnMuteVox) == 0x50, "mBtnMuteVox offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mBtnMuteAmbience) == 0x58, "mBtnMuteAmbience offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mBtnMuteMusic) == 0x5c, "mBtnMuteMusic offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mSliderVox) == 0x6c, "mSliderVox offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mSliderQuality) == 0x7c, "mSliderQuality offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mBtnStereo) == 0x80, "mBtnStereo offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mBtnPlaylistB) == 0x98, "mBtnPlaylistB offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mListMode) == 0x9c, "mListMode offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mPreviewActive) == 0xa0, "mPreviewActive offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mPreviewTrackId) == 0xa4, "mPreviewTrackId offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mTotalStationCount) == 0xa8, "mTotalStationCount offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mTrackSpacingY) == 0xac, "mTrackSpacingY offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mStationIndexToKey) == 0xb0, "mStationIndexToKey offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mFirstStationKey) == 0xd0, "mFirstStationKey offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mSelectedStationIndex) == 0xd8, "mSelectedStationIndex offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mFirstVisibleBtnId) == 0xdc, "mFirstVisibleBtnId offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mScrollOffset) == 0xe0, "mScrollOffset offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mVisibleStationCount) == 0xe4, "mVisibleStationCount offset");
static_assert(offsetof(cTSWinProcOptionsPanelSound, mFilteredStationCount) == 0xe8, "mFilteredStationCount offset");

extern "C" const uint8_t cTSWinProcOptionsPanelSound_Constructor; // 0x64e05e
extern "C" const uint8_t cTSWinProcOptionsPanelSound_Destructor;  // 0x64e17a

extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelSound_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelSound_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelSound_msg_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelSound_sound_vftable;
inline const void *cTSWinProcOptionsPanelSound::OwnVTable() { return &ts2_cTSWinProcOptionsPanelSound_vftable; }
inline const void *cTSWinProcOptionsPanelSound::OwnFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelSound_face_vftable;
}
inline const void *cTSWinProcOptionsPanelSound::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcOptionsPanelSound_msg_vftable;
}
inline const void *cTSWinProcOptionsPanelSound::OwnSoundFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelSound_sound_vftable;
}

struct cTSWinProcOptionsPanelSoundAdapters {
    using Self = cTSWinProcOptionsPanelSound;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x64e886
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                   // 0x64e64c
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x64e3f7
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64f582
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x650ac6
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window,
                                     WindowMessage *message);                                          // 0x650954
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64fefb
    static void __fastcall ResetDefaults(Self *self);                                                  // 0x64ec93
    static void __fastcall SetListMode(Self *self, void *, uint32_t mode);                             // 0x64f0fe
    static void __fastcall SelectCategoryButton(Self *self, void *, uint32_t controlId);               // 0x64f39a
    static void __fastcall SelectStationButton(Self *self, void *, uint32_t controlId);                // 0x64f30d
    static void __fastcall SetPreviewActive(Self *self, void *, bool active);                          // 0x64e808
    static void __fastcall PlayTrackPreview(Self *self, void *, uint32_t keyLow, uint32_t keyHigh,
                                            uint32_t trackId);                                         // 0x64f24c
    static void __fastcall StopTrackPreview(Self *self, void *, uint32_t trackId);                     // 0x64f2b5
    static void __fastcall Update(cITSWinProcOptionsSubPanel *face);                                   // 0x64e8db
    static void __fastcall SetShown(cITSWinProcOptionsSubPanel *face, void *, bool shown);             // 0x64f14d
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);                 // 0x64e419
    static void __fastcall LayoutStationButtons(Self *self);                                           // 0x64f455
    static bool __fastcall PostVolumeChangeEvent(Self *self, void *, uint32_t groupId, float volume);  // 0x64f170
};
