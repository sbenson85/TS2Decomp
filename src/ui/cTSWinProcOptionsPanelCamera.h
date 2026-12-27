#pragma once
#include "gz/cIGZWinBtn.h"
#include "rz/cRZStopwatch.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcOptionsSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcOptionsPanelCamera (iid 0x4cc750ad, 3 slots): marker face at +0x28 of cTSWinProcOptionsPanelCamera
// (game vtable 0xde5aac).
class cITSWinProcOptionsPanelCamera : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x4cc750ad;
};

#pragma warning(push)
#pragma warning(disable : 4324) // structure padded due to alignas(8) matching original cRZStopwatch alignment

// cTSWinProcOptionsPanelCamera (0x60 bytes; RVAs 1.18.0.187): camera & video-capture options sub-panel managing
// live PIP, special-event camera, drift cam, snapshot size/quality, video capture size/quality/audio/max seconds,
// repeat-hold up/down buttons via cIGZWinMessageFilter + cRZStopwatch, and reset-to-defaults (0xaabbccdd).
//   +0x00 cTSWinProcOptionsSubPanel (vtable 0xde5a04, 29 slots; +8 0xde5a7c; +12 0xde5a98)
//   +0x28 cITSWinProcOptionsPanelCamera (vtable 0xde5aac, 3 slots)
//   +0x2c cIGZWinMessageFilter (vtable 0xde5abc, 4 slots)
//
// Standalone shape: constructor, destructor, factory, private helper AdjustMaxRecordingSeconds, and every own
// virtual slot body are hooked to ours. Folded shared_vf_5d6cc9 (slot 13, OnCommand) is overridden on our vtable
// without hooking the shared body.
class cTSWinProcOptionsPanelCamera : public cTSWinProcOptionsSubPanel,
                                     public cITSWinProcOptionsPanelCamera,
                                     public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x60;
    static constexpr uint32_t kOriginalVTable = 0xde5a04;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5a7c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde5a98;
    static constexpr uint32_t kOriginalCameraFaceVTable = 0xde5aac;
    static constexpr uint32_t kOriginalFilterVTable = 0xde5abc;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMsgMouseDown = 7;
    static constexpr uint32_t kMsgMouseUp = 10;
    static constexpr uint32_t kMsgTick = 0x1c;
    static constexpr uint32_t kMsgTextEditKeyDown = 0x9b1552d5;
    static constexpr uint32_t kMsgTextEditChanged = 0x9b1552d8;
    static constexpr uint32_t kMsgTextEditLostFocus = 0x9b1552d9;
    static constexpr uint32_t kKeyReturn = 0x0d;

    static constexpr uint32_t kMsgOptionsRefresh = 0x0dd0342c;
    static constexpr uint32_t kMsgLivePIPChanged = 0xac646794;
    static constexpr uint32_t kMsgNotificationAlert = 0x6da7796c;

    // Child control ids.
    static constexpr uint32_t kBtnLivePIPOn = 0x01;
    static constexpr uint32_t kBtnLivePIPOff = 0x02;
    static constexpr uint32_t kCtrlLivePIPLabel = 0x03;
    static constexpr uint32_t kBtnSpecialEventOn = 0x11;
    static constexpr uint32_t kBtnSpecialEventOff = 0x12;
    static constexpr uint32_t kCtrlSpecialEventLabel = 0x13;
    static constexpr uint32_t kBtnDriftCamOn = 0x31;
    static constexpr uint32_t kBtnDriftCamOff = 0x32;
    static constexpr uint32_t kBtnSnapshotQualityLow = 0x41;
    static constexpr uint32_t kBtnSnapshotQualityMed = 0x42;
    static constexpr uint32_t kBtnSnapshotQualityHigh = 0x43;
    static constexpr uint32_t kBtnDurationUp = 0x51;
    static constexpr uint32_t kBtnDurationDown = 0x52;
    static constexpr uint32_t kEditMaxRecordingSeconds = 0x53;
    static constexpr uint32_t kBtnVideoAudioOn = 0x61;
    static constexpr uint32_t kBtnVideoAudioOff = 0x62;
    static constexpr uint32_t kBtnSnapshotSizeSmall = 0x71;
    static constexpr uint32_t kBtnSnapshotSizeMed = 0x72;
    static constexpr uint32_t kBtnSnapshotSizeLarge = 0x73;
    static constexpr uint32_t kBtnVideoSizeSmall = 0x81;
    static constexpr uint32_t kBtnVideoSizeMed = 0x82;
    static constexpr uint32_t kBtnVideoSizeLarge = 0x83;
    static constexpr uint32_t kBtnVideoQualityLow = 0x91;
    static constexpr uint32_t kBtnVideoQualityMed = 0x92;
    static constexpr uint32_t kBtnVideoQualityHigh = 0x93;
    static constexpr uint32_t kBtnVideoQualityUncompressed = 0x94;
    static constexpr uint32_t kBtnResetDefaults = 0xaabbccdd;

    static constexpr int32_t kMinRecordingSeconds = 1;
    static constexpr int32_t kMaxRecordingSeconds = 9999;
    static constexpr uint32_t kRepeatDelayMs = 300;
    static constexpr int32_t kStopwatchModeMs = 4;

    // Session-once warning flags (private to OnButtonClick 0x652a1e; original .bss bytes 0x10dc7da, 0x10dc7db,
    // 0x10dc7e8 have no other xrefs in the image).
    static inline bool sShownHighQualityWarning = false;      // 0x10dc7da
    static inline bool sShownHighQualityAudioWarning = false; // 0x10dc7db
    static inline bool sShownUncompressedWarning = false;     // 0x10dc7e8

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCameraFaceVTable();
    static const void *OwnFilterVTable();

    cTSWinProcOptionsPanelCamera();                    // 0x651834
    ~cTSWinProcOptionsPanelCamera() noexcept override; // 0x6518a8 (deleting dtor 0x651941)

    cTSWinProcOptionsPanelCamera(const cTSWinProcOptionsPanelCamera &) = delete;
    cTSWinProcOptionsPanelCamera &operator=(const cTSWinProcOptionsPanelCamera &) = delete;

    // 0x651c67 (__cdecl): allocates and constructs a cTSWinProcOptionsPanelCamera, returning its +0x28 face.
    static cITSWinProcOptionsPanelCamera *__cdecl Create();

    // cIGZUnknown (all five faces; compiler emits +8, +12, +40, +44 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x651cbd
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 / cTSWinProcOptionsSubPanel overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6519a5
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x652750
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x653216
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d6cc9)

    // New primary-face virtuals
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x652a1e
    virtual void SelectRadioButton(uint32_t controlId);                          // slot 26, 0x652569
    virtual void ResetDefaults();                                                // slot 27, 0x652119
    virtual bool IsDigitChar(uint32_t ch);                                       // slot 28, 0x651caa

    // cITSWinProcOptionsSubPanel override (face +8)
    void Update() override; // slot 3, 0x651d1a

    // cIGZWinMessageFilter (face +44)
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x651968

    // 0x652671 (__thiscall, ret 4): adjusts mMaxRecordingSeconds by delta, clamps to [1, 9999], updates
    // mDurationEdit, and writes videoCaptureMaxRecordingSeconds to the settings property set.
    void AdjustMaxRecordingSeconds(int32_t delta);

    cRZAutoRefCount<ifaces::cIGZWin> mPanelWindow;     // +0x30
    cRZAutoRefCount<cIGZWinTextEdit> mDurationEdit;    // +0x34
    cRZAutoRefCount<cIGZWinBtn> mUpButton;             // +0x38
    cRZAutoRefCount<cIGZWinBtn> mDownButton;           // +0x3c
    // DEVIATION(init): 0x651834 leaves +0x40 uninitialized until OnGenMessage5 clears it to 0.
    int32_t mMaxRecordingSeconds = 0;                  // +0x40
    alignas(8) cRZStopwatch mRepeatTimer;              // +0x48 (0x18 bytes, mode 4)
};
#pragma warning(pop)

static_assert(sizeof(cTSWinProcOptionsPanelCamera) == cTSWinProcOptionsPanelCamera::kSize,
              "cTSWinProcOptionsPanelCamera size");
static_assert(offsetof(cTSWinProcOptionsPanelCamera, mPanelWindow) == 0x30, "mPanelWindow offset");
static_assert(offsetof(cTSWinProcOptionsPanelCamera, mDurationEdit) == 0x34, "mDurationEdit offset");
static_assert(offsetof(cTSWinProcOptionsPanelCamera, mUpButton) == 0x38, "mUpButton offset");
static_assert(offsetof(cTSWinProcOptionsPanelCamera, mDownButton) == 0x3c, "mDownButton offset");
static_assert(offsetof(cTSWinProcOptionsPanelCamera, mMaxRecordingSeconds) == 0x40, "mMaxRecordingSeconds offset");
static_assert(offsetof(cTSWinProcOptionsPanelCamera, mRepeatTimer) == 0x48, "mRepeatTimer offset");

extern "C" const uint8_t cTSWinProcOptionsPanelCamera_Constructor; // 0x651834
extern "C" const uint8_t cTSWinProcOptionsPanelCamera_Destructor;  // 0x6518a8

extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCamera_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCamera_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCamera_msg_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCamera_camera_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCamera_filter_vftable;
inline const void *cTSWinProcOptionsPanelCamera::OwnVTable() { return &ts2_cTSWinProcOptionsPanelCamera_vftable; }
inline const void *cTSWinProcOptionsPanelCamera::OwnFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelCamera_face_vftable;
}
inline const void *cTSWinProcOptionsPanelCamera::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcOptionsPanelCamera_msg_vftable;
}
inline const void *cTSWinProcOptionsPanelCamera::OwnCameraFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelCamera_camera_vftable;
}
inline const void *cTSWinProcOptionsPanelCamera::OwnFilterVTable()
{
    return &ts2_cTSWinProcOptionsPanelCamera_filter_vftable;
}

struct cTSWinProcOptionsPanelCameraAdapters {
    using Self = cTSWinProcOptionsPanelCamera;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x651cbd
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                   // 0x6519a5
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x651941
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x652750
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x653216
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x652a1e
    static void __fastcall SelectRadioButton(Self *self, void *, uint32_t controlId);                  // 0x652569
    static void __fastcall ResetDefaults(Self *self);                                                  // 0x652119
    static bool __fastcall IsDigitChar(Self *self, void *, uint32_t ch);                               // 0x651caa
    static void __fastcall Update(cITSWinProcOptionsSubPanel *face);                                   // 0x651d1a
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x651968
    static void __fastcall AdjustMaxRecordingSeconds(Self *self, void *, int32_t delta);               // 0x652671
};
