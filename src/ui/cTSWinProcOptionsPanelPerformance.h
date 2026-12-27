#pragma once
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "rz/cRZStopwatch.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcOptionsSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace nGZGraphic4 {
class cIGZCanvas;
class cIPixelFormat;
} // namespace nGZGraphic4

// cITSWinProcOptionsPanelPerformance (iid 0x6c9809ee, 3 slots): marker face at +0x28 of
// cTSWinProcOptionsPanelPerformance (game vtable 0xde5648).
class cITSWinProcOptionsPanelPerformance : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x6c9809ee;
};

#pragma warning(push)
#pragma warning(disable : 4324) // structure padded due to alignas(8) matching original cRZStopwatch alignment

// cTSWinProcOptionsPanelPerformance (0xf0 bytes; RVAs 1.18.0.187): graphics/performance options sub-panel managing
// display resolution and refresh-rate list boxes (0x35/0x45), antialiasing scrollbar (0xecd97afe), radio-button
// quality options (OpaqueUI, MaterialDetail, EffectsQuality, LightingQuality, ObjectDetail, ObjectHiding,
// SnowOnGround, Reflection, Shadows, usePixelAspectRatio), Ceiling message broadcast, display-mode revert countdown
// timer, and reset-to-defaults (0xaabbccdd).
//   +0x00 cTSWinProcOptionsSubPanel (vtable 0xde5588, 35 slots; +8 0xde5618; +12 0xde5634)
//   +0x28 cITSWinProcOptionsPanelPerformance (vtable 0xde5648, 3 slots)
//
// Standalone shape: constructor, destructor, deleting destructor, factory, SetAntialiasingQuality (0x64d3f7),
// ApplyChanges (0x64adc6), IsAntialiasingChanged (0x64c3f4), IsDisplayModeChanged (0x64c40d), ApplyDisplayMode
// (0x64d46f), SetShadowsEnabled (0x64b9c7), NotifyConfigChanged (0x64c42a), TickRevertTimer (0x64dd9a),
// IsSupportedDisplayMode (0x64c8f8), AcquireCanvas (0x5b7e68), and every own virtual slot body are hooked to ours.
class cTSWinProcOptionsPanelPerformance : public cTSWinProcOptionsSubPanel,
                                          public cITSWinProcOptionsPanelPerformance {
public:
    static constexpr uint32_t kSize = 0xf0;
    static constexpr uint32_t kOriginalVTable = 0xde5588;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5618;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde5634;
    static constexpr uint32_t kOriginalPerfFaceVTable = 0xde5648;

    static constexpr uint32_t kMsgTimerTick = 0xa2bf8acd;
    static constexpr uint32_t kCommandListSelection = 0x1949781a;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandRevertDisplay = 0xccccec8d;

    static constexpr uint32_t kMsgDisplayChangeA = 0x6ca03a36;
    static constexpr uint32_t kMsgDisplayChangeB = 0x6ca03a37;
    static constexpr uint32_t kMsgCeilingChanged = 0xe0;

    static constexpr uint32_t kModeIdA = 0x0c18059a;
    static constexpr uint32_t kModeNeighborhood = 0xabea28c7;
    static constexpr uint32_t kModeIdC = 0xcbea28f9;
    static constexpr uint32_t kModeIdD = 0xcc18134a;

    static constexpr uint32_t kImageGroupId = 0x499db772;
    static constexpr uint32_t kImageResourceIid = 0x20732180;
    static constexpr uint32_t kImageScrollbarArrows = 0xe9f50520;
    static constexpr uint32_t kImageScrollbarContainer = 0xe9f50525;
    static constexpr uint32_t kImageSelection = 0xac76e169;

    static constexpr uint32_t kDefaultFontId = 0x6c17c8fd;
    static constexpr uint32_t kListFontId = 0x4a80991c;
    static constexpr uint32_t kRevertDialogId = 0x4ccca352;
    static constexpr uint32_t kOptionBitSnowOnGround = 0x80;
    static constexpr int32_t kStopwatchModeMs = 4;

    static constexpr uint32_t kCtrlListResolution = 0x35;
    static constexpr uint32_t kCtrlListRefreshRate = 0x45;
    static constexpr uint32_t kCtrlAAScrollbar = 0xecd97afe;
    static constexpr uint32_t kCtrlAALabelA = 0x0e10c538;
    static constexpr uint32_t kCtrlAALabelB = 0x2e10c541;
    static constexpr uint32_t kCtrlAALabelC = 0x2e10c53d;
    static constexpr uint32_t kCtrlApplyButton = 0xad7faa35;
    static constexpr uint32_t kCtrlSnowGroup = 0xc0;

    static constexpr uint32_t kBtnAspectRatioOn = 0x11;
    static constexpr uint32_t kBtnAspectRatioOff = 0x12;
    static constexpr uint32_t kBtnOpaqueUIOn = 0x21;
    static constexpr uint32_t kBtnOpaqueUIOff = 0x22;
    static constexpr uint32_t kBtnMaterialLow = 0x41;
    static constexpr uint32_t kBtnMaterialMed = 0x42;
    static constexpr uint32_t kBtnMaterialHigh = 0x43;
    static constexpr uint32_t kBtnEffectsLow = 0x51;
    static constexpr uint32_t kBtnEffectsMed = 0x52;
    static constexpr uint32_t kBtnEffectsHigh = 0x53;
    static constexpr uint32_t kBtnObjectDetailMed = 0x61;
    static constexpr uint32_t kBtnObjectDetailHigh = 0x62;
    static constexpr uint32_t kBtnReflectionOff = 0x71;
    static constexpr uint32_t kBtnReflectionOn = 0x72;
    static constexpr uint32_t kBtnLightingLow = 0x81;
    static constexpr uint32_t kBtnLightingMed = 0x82;
    static constexpr uint32_t kBtnLightingHigh = 0x83;
    static constexpr uint32_t kBtnShadowsLow = 0x91;
    static constexpr uint32_t kBtnShadowsMed = 0x92;
    static constexpr uint32_t kBtnShadowsHigh = 0x93;
    static constexpr uint32_t kBtnShadowsOff = 0x94;
    static constexpr uint32_t kBtnObjectHidingOff = 0xa1;
    static constexpr uint32_t kBtnObjectHidingOn = 0xa2;
    static constexpr uint32_t kBtnSnowOff = 0xc1;
    static constexpr uint32_t kBtnSnowOn = 0xc2;
    static constexpr uint32_t kBtnApplyChanges = 0x2d1a5296;
    static constexpr uint32_t kBtnResetDefaults = 0xaabbccdd;

    static constexpr uint32_t kStringGroupUI = 0x7f232750;
    static constexpr uint32_t kStringResType = 0x2026960b;
    static constexpr uint16_t kRefreshDefaultTable = 0x83;
    static constexpr uint16_t kRefreshDefaultEntry = 0x0f;

    // 20-byte display mode record (stored at +0x4c and +0x60; value type of mModeMap at +0x2c, node size 0x20).
    struct DisplayMode {
        uint32_t mWidth = 0;                                // +0x00
        uint32_t mHeight = 0;                               // +0x04
        uint32_t mUnidentified8 = 0;                        // +0x08 (not written by sscanf in Update)
        uint32_t mRefreshRate = 0;                          // +0x0c
        nGZGraphic4::cIPixelFormat *mPixelFormat = nullptr; // +0x10
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnPerfFaceVTable();

    cTSWinProcOptionsPanelPerformance();                    // 0x64ab12
    ~cTSWinProcOptionsPanelPerformance() noexcept override; // 0x64ac80 (deleting dtor 0x64ad9c)

    cTSWinProcOptionsPanelPerformance(const cTSWinProcOptionsPanelPerformance &) = delete;
    cTSWinProcOptionsPanelPerformance &operator=(const cTSWinProcOptionsPanelPerformance &) = delete;

    // 0x64c256 (__cdecl): allocates and constructs a cTSWinProcOptionsPanelPerformance, returning its +0x28 face.
    static cITSWinProcOptionsPanelPerformance *__cdecl Create();

    // cIGZUnknown (all four faces; compiler emits +8, +12, +40 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x64caec
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 / cTSWinProcOptionsSubPanel overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x64b9a5
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x64d92b
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x64dd46
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x64db5b

    // New primary-face virtuals (slots 25..34)
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x64db2b
    virtual void SelectRadioButton(uint32_t controlId);                          // slot 26, 0x64d72b
    virtual void ResetDefaults();                                                // slot 27, 0x64d186
    virtual void ApplyOption(uint32_t controlId);                                // slot 28, 0x64d4ad
    virtual bool SetupListBox(uint32_t controlId, uint32_t fontId, int32_t rowHeightDelta, uint32_t riid,
                              void **out);                                       // slot 29, 0x64c29c
    virtual void PopulateResolutions(bool enabled);                              // slot 30, 0x64bf29
    virtual void SetupResolutionList();                                          // slot 31, 0x64b854
    virtual void SetupRefreshRateList();                                         // slot 32, 0x64b780
    virtual void PopulateRefreshRates();                                         // slot 33, 0x64bb6d
    virtual void InitAntialiasingSlider();                                       // slot 34, 0x64d80d

    // cITSWinProcOptionsSubPanel override (face +8)
    void Update() override; // slot 3, 0x64cb41

    // cIGZMessageTarget2 override (face +12)
    bool DoMessage(void *message) override; // slot 3, 0x64b928

    // 0x64d3f7 (__thiscall, ret 4): writes antialiasingQuality to the settings property set and caches it at +0xcc.
    void SetAntialiasingQuality(uint32_t quality);

    // 0x64c3f4 (__thiscall): true when the AA scrollbar value differs from cached mAAQuality (+0xcc).
    bool IsAntialiasingChanged() const;

    // 0x64c40d (__thiscall): true when mCurrentMode's width, height, or refresh rate differs from mSavedMode.
    bool IsDisplayModeChanged() const;

    // 0x64d46f (__thiscall, ret 4): queries device windowed state and applies `mode` via SetDeviceMode.
    void ApplyDisplayMode(const DisplayMode *mode);

    // 0x64b9c7 (__thiscall, ret 4): enables or disables shadow radio buttons 0x94, 0x91, 0x92, 0x93 (flag 2).
    void SetShadowsEnabled(uint32_t enabled);

    // 0x64c42a (__cdecl): notifies the configuration change manager's sub-object (slot 20 -> slot 6).
    static void __cdecl NotifyConfigChanged();

    // 0x64dd9a (__thiscall): advances the display-mode revert countdown dialog once per second and posts revert at 0.
    void TickRevertTimer();

    // 0x64c8f8 (__thiscall, ret 4): checks whether `mode` matches mCurrentMode's pixel format, fits
    // [800..maxResWidth] x [600..maxResHeight] (default 16000), has width > height, and refresh 0 or 45..100.
    // Dead SecuROM XBreak calls (0x64c444, 0x64c49c, 0x64c4f4, 0x64c54c) dropped per notes/decisions.md, 2026-12-21.
    bool IsSupportedDisplayMode(const DisplayMode *mode) const;

    // 0x64adc6 (__thiscall): applies changed graphics/display/AA/PAR settings with a 16-second confirmation/revert.
    void ApplyChanges();

    std::unordered_map<uint32_t, DisplayMode> mModeMap;      // +0x2c (0x20 bytes, CRT allocator, node size 0x20)
    DisplayMode mSavedMode;                                  // +0x4c (0x14 bytes)
    DisplayMode mCurrentMode;                                // +0x60 (0x14 bytes)
    cIGZUnknown *mDevice = nullptr;                          // +0x74 uncounted (compared to GetCurrentDeviceCached)
    uint8_t mRevertFlag = 0;                                 // +0x78
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;    // +0x7c (0xe9f50525)
    // +0x80: never set: null from 0x64ab12, released by 0x64ac80
    cRZAutoRefCount<cIGZUnknown> mUnidentified80;
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;       // +0x84 (0xe9f50520)
    cRZAutoRefCount<cIGZLegacyImage> mSelectionImage;        // +0x88 (0xac76e169)
    cRZAutoRefCount<cITSWinListBox> mResolutionList;         // +0x8c (0x35)
    cRZAutoRefCount<cITSWinListBox> mRefreshRateList;        // +0x90 (0x45)
    cRZAutoRefCount<cIGZWinScrollbar2> mAAScrollbar;         // +0x94 (0xecd97afe)
    cRZAutoRefCount<cIGZWinBtn> mApplyButton;                // +0x98 (0xad7faa35)
    uint32_t mTextColors[5];                                 // +0x9c (init 0xff000000)
    alignas(8) cRZStopwatch mRevertTimer;                    // +0xb0 (0x18 bytes, mode 4)
    uint32_t mRevertCountdown = 0;                           // +0xc8
    uint32_t mAAQuality = 0;                                 // +0xcc
    uint32_t mGameModeId = 0;                                // +0xd0
    cRZAutoRefCount<ifaces::cIGZWin> mPanelWindow;           // +0xd4
    // +0xd8..0xef unused: zeroed by the ctor, touched by nothing else
    uint32_t mUnidentifiedD8[6] = {};

private:
    void SetupComboListGeometry(cRZAutoRefCount<cITSWinListBox> &list, uint32_t controlId);
    void SelectQualityOption(uint32_t val, uint32_t btn1, uint32_t btn2, uint32_t btn3);
};
#pragma warning(pop)

static_assert(sizeof(cTSWinProcOptionsPanelPerformance::DisplayMode) == 0x14, "DisplayMode size");
static_assert(sizeof(std::unordered_map<uint32_t, cTSWinProcOptionsPanelPerformance::DisplayMode>) == 0x20,
              "mModeMap size");
static_assert(sizeof(cTSWinProcOptionsPanelPerformance) == cTSWinProcOptionsPanelPerformance::kSize,
              "cTSWinProcOptionsPanelPerformance size");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mModeMap) == 0x2c, "mModeMap offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mSavedMode) == 0x4c, "mSavedMode offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mCurrentMode) == 0x60, "mCurrentMode offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mDevice) == 0x74, "mDevice offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mRevertFlag) == 0x78, "mRevertFlag offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mScrollbarContainer) == 0x7c, "mScrollbarContainer offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mUnidentified80) == 0x80, "mUnidentified80 offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mScrollbarArrows) == 0x84, "mScrollbarArrows offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mSelectionImage) == 0x88, "mSelectionImage offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mResolutionList) == 0x8c, "mResolutionList offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mRefreshRateList) == 0x90, "mRefreshRateList offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mAAScrollbar) == 0x94, "mAAScrollbar offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mApplyButton) == 0x98, "mApplyButton offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mTextColors) == 0x9c, "mTextColors offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mRevertTimer) == 0xb0, "mRevertTimer offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mRevertCountdown) == 0xc8, "mRevertCountdown offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mAAQuality) == 0xcc, "mAAQuality offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mGameModeId) == 0xd0, "mGameModeId offset");
static_assert(offsetof(cTSWinProcOptionsPanelPerformance, mPanelWindow) == 0xd4, "mPanelWindow offset");

extern "C" const uint8_t cTSWinProcOptionsPanelPerformance_Constructor; // 0x64ab12
extern "C" const uint8_t cTSWinProcOptionsPanelPerformance_Destructor;  // 0x64ac80

extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelPerformance_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelPerformance_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelPerformance_msg_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelPerformance_perf_vftable;
inline const void *cTSWinProcOptionsPanelPerformance::OwnVTable()
{
    return &ts2_cTSWinProcOptionsPanelPerformance_vftable;
}
inline const void *cTSWinProcOptionsPanelPerformance::OwnFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelPerformance_face_vftable;
}
inline const void *cTSWinProcOptionsPanelPerformance::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcOptionsPanelPerformance_msg_vftable;
}
inline const void *cTSWinProcOptionsPanelPerformance::OwnPerfFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelPerformance_perf_vftable;
}

struct cTSWinProcOptionsPanelPerformanceAdapters {
    using Self = cTSWinProcOptionsPanelPerformance;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x64caec
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                   // 0x64b9a5
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x64ad9c
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64d92b
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64dd46
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window,
                                     WindowMessage *message);                                          // 0x64db5b
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64db2b
    static void __fastcall SelectRadioButton(Self *self, void *, uint32_t controlId);                  // 0x64d72b
    static void __fastcall ResetDefaults(Self *self);                                                  // 0x64d186
    static void __fastcall ApplyOption(Self *self, void *, uint32_t controlId);                        // 0x64d4ad
    static bool __fastcall SetupListBox(Self *self, void *, uint32_t controlId, uint32_t fontId,
                                        int32_t rowHeightDelta, uint32_t riid, void **out);            // 0x64c29c
    static void __fastcall PopulateResolutions(Self *self, void *, bool enabled);                      // 0x64bf29
    static void __fastcall SetupResolutionList(Self *self);                                            // 0x64b854
    static void __fastcall SetupRefreshRateList(Self *self);                                           // 0x64b780
    static void __fastcall PopulateRefreshRates(Self *self);                                           // 0x64bb6d
    static void __fastcall InitAntialiasingSlider(Self *self);                                         // 0x64d80d
    static void __fastcall Update(cITSWinProcOptionsSubPanel *face);                                   // 0x64cb41
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);                 // 0x64b928
    static void __fastcall SetAntialiasingQuality(Self *self, void *, uint32_t quality);               // 0x64d3f7
    static bool __fastcall IsAntialiasingChanged(const Self *self);                                    // 0x64c3f4
    static bool __fastcall IsDisplayModeChanged(const Self *self);                                     // 0x64c40d
    static void __fastcall ApplyDisplayMode(Self *self, void *, const Self::DisplayMode *mode);        // 0x64d46f
    static void __fastcall SetShadowsEnabled(Self *self, void *, uint32_t enabled);                    // 0x64b9c7
    static void __fastcall TickRevertTimer(Self *self);                                                // 0x64dd9a
    static bool __fastcall IsSupportedDisplayMode(const Self *self, void *,
                                                  const Self::DisplayMode *mode);                      // 0x64c8f8
    static void __fastcall ApplyChanges(Self *self);                                                   // 0x64adc6
    static cRZAutoRefCount<nGZGraphic4::cIGZCanvas> *__fastcall AcquireCanvas(
        cRZAutoRefCount<nGZGraphic4::cIGZCanvas> *out);                                                // 0x5b7e68
};

// 0x5b7e68 (__thiscall): clears *out, acquires cIGZCanvas (service 0xa3460deb, iid 0x66b217a1) from the
// framework when present, and returns out.
cRZAutoRefCount<nGZGraphic4::cIGZCanvas> *AcquireCanvas(cRZAutoRefCount<nGZGraphic4::cIGZCanvas> *out);
