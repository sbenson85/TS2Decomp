#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSPiecewiseFunction.h"
#include "ui/cITSWinAnimatedBMP.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cIGZWinGen.h"

#include <cstddef>
#include <cstdint>
#include <memory>

class cITSPerson;

TS2_OWNED_STATIC(uint32_t, 10de65c); // sting_datemeter_bad sound key
TS2_OWNED_STATIC(uint32_t, 10de660); // sting_datemeter_good sound key

// cITSWinProcDatingScoreMeter (iid 0xaf85e20f, 11 slots): what the lot view asks of the meter of a date or an outing.
class cITSWinProcDatingScoreMeter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xaf85e20f;
    enum Kind : uint32_t {
        kDate = 0,
        kGroupOuting = 1,
    };

    virtual cIGZWinProc *AsWinProc() = 0;             // slot 3
    virtual cIGZWin *GetWindow() = 0;                 // slot 4
    virtual bool LoadWindow(Kind kind) = 0;           // slot 5: builds the window in the lot view
    virtual void UpdatePosition() = 0;                // slot 6: at the right of the screen, below the panel there
    virtual void Show() = 0;                          // slot 7: the window alone, whatever the state
    virtual void Hide() = 0;                          // slot 8
    virtual void SetAllowed(bool allowed) = 0;        // slot 9: false hides the meter until it is allowed again
    virtual void SetShown(bool shown, bool force) = 0; // slot 10: `force` applies a state that has not changed
};

// cTSWinProcDatingScoreMeter (0xf0 bytes; RVAs 1.18.0.187): the meter of the selected Sim's date or group outing, a bar for
// the score with a picture for each of its seven levels, the time left (it blinks when there is little), the portrait of the
// partner and, on a click on the partner's aspiration, the partner's wants and fears.
//
// Faces: cRZWinProc4 (the game's vtable 0xde47a4), cITSWinProcDatingScoreMeter (0xde4810 at +8) and cIGZMessageTarget2
// (0xde4840 at +0xc).
class cTSWinProcDatingScoreMeter : public cRZWinProc4, public cITSWinProcDatingScoreMeter, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xf0;
    static constexpr uint32_t kClassId = 0xaf85e209;
    static constexpr uint32_t kOriginalVTable = 0xde47a4;
    static constexpr uint32_t kOriginalFaceVTable = 0xde4810;
    static constexpr uint32_t kOriginalTargetVTable = 0xde4840;

    static constexpr int32_t kLevelCount = 7;
    static constexpr int32_t kNoLevel = -1; // the next score is shown at once

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnTargetVTable();
    static cITSWinProcDatingScoreMeter *__cdecl Create(); // 0x62b2a4: the COM factory

    cTSWinProcDatingScoreMeter();                    // 0x62ad06
    ~cTSWinProcDatingScoreMeter() noexcept override; // 0x62aef8 (deleting: slot 5, 0x62b13e)
    cTSWinProcDatingScoreMeter(const cTSWinProcDatingScoreMeter &) = delete;
    cTSWinProcDatingScoreMeter &operator=(const cTSWinProcDatingScoreMeter &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x62b3f2
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x62b249
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x62c6f0: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x62d028: detached
    bool OnGenMessage3(ifaces::cIGZWin *, int32_t) override { return true; }         // slot 8, folded 0x1477b0
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, folded 0x62d007
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x62d171
    // slot 25, 0x62cf52: a click on the partner's aspiration opens and closes the wants; with Ctrl and the testing cheats it
    // rolls them anew.
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);

    // cITSWinProcDatingScoreMeter
    cIGZWinProc *AsWinProc() override { return this; }        // slot 3, folded 0x5bde30
    cIGZWin *GetWindow() override { return mWindow.Get(); }   // slot 4, folded 0x149cf0
    bool LoadWindow(Kind kind) override;                      // slot 5, 0x62b2fa
    void UpdatePosition() override;                           // slot 6, 0x62b363
    void Show() override { if (mWindow) mWindow->SetVisible(1); } // slot 7, folded 0x62bb67
    void Hide() override { if (mWindow) mWindow->Hide(); }        // slot 8, folded 0x62b2ea
    void SetAllowed(bool allowed) override;                   // slot 9, 0x62b83e
    void SetShown(bool shown, bool force) override;           // slot 10, 0x62b460

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x62b160

    void Refresh(); // 0x62c383: from the selected Sim's person data
    // 0x62be46: whose portrait and wants. `force` shows a partner that has not changed anew.
    void SetPartner(uint32_t personDataId, uint16_t neighborId, uint16_t aspiration, bool force);
    void SetExpanded(bool expanded, bool force, bool fade); // 0x62ba0f: opens or closes the partner's wants
    void UpdateFrames(bool fade, bool ofMeter, bool ofWants); // 0x62bb79: the pictures behind the meter and behind the wants
    void SetScore(float fraction, bool atOnce);             // 0x62b4af: 0 to 1; `atOnce` plays no picture and no sound
    void SetTimeLeft(int32_t minutes, bool atOnce);         // 0x62b7ae: `atOnce` is not used
    void LoadTuning();                                      // 0x62b85a: the levels and the warning time, from the game's constants
    void Blink();                                           // 0x62c309: swaps the two time texts every 30 ticks
    void AnimateWants();                                    // 0x62c67e

    // DEVIATION(init): 0x62ad06 leaves mRightMargin, mTop and mUnidentifiedC4 unset; attaching the window sets them.
    int32_t mRightMargin = 0;                                          // +0x10: of the window's left edge
    int32_t mTop = 0;                                                  // +0x14
    cRZAutoRefCount<cIGZWin> mWindow;                                  // +0x18
    cRZAutoRefCount<cITSWinProcGradientFillBar> mBar;                  // +0x1c: 0 to 1000
    cRZAutoRefCount<cIGZWinText> mTime;                                // +0x20
    cRZAutoRefCount<cIGZWinText> mTimeWarning;                         // +0x24: the same text, shown in turn with mTime
    cRZAutoRefCount<cIGZWin> mLevelOff[kLevelCount];                   // +0x28: the marks of the levels
    cRZAutoRefCount<cIGZWin> mLevelOn[kLevelCount];                    // +0x44
    cRZAutoRefCount<cIGZWin> mMeterPart, mMeterPartEmpty;              // +0x60: the second when the score is 0
    cRZAutoRefCount<cIGZWin> mBarPart, mBarPartEmpty;                  // +0x68
    cRZAutoRefCount<cITSWinAnimatedBMP> mRiseAnimation;                // +0x70: a level gained
    cRZAutoRefCount<cITSWinAnimatedBMP> mFallAnimation;                // +0x74
    cRZAutoRefCount<cITSWinAnimatedBMP> mTopAnimation;                 // +0x78: as long as the top level is held
    cRZAutoRefCount<cITSWinAnimatedBMP> mRiseImage, mFallImage;        // +0x7c: what the bar is filled with
    cRZAutoRefCount<cIGZWinGen> mWantsWindow;                          // +0x84
    cRZAutoRefCount<cIGZWinProc> mWantsPanel;                          // +0x88: a cITSWinProcPanelWantsAndFears
    cRZAutoRefCount<cIGZWin> mWantsArea;                               // +0x8c: all that opens with the wants
    // The pictures behind the wants: for up to four and for more, and each again for a score of 0.
    cRZAutoRefCount<cIGZWin> mFewWants, mManyWants;                    // +0x90
    cRZAutoRefCount<cIGZWin> mFewWantsEmpty, mManyWantsEmpty;          // +0x98
    cRZAutoRefCount<cIGZWin> mWantsHost;                               // +0xa0: the panel's place
    bool mHasFewWants = true;                                          // +0xa4
    Kind mKind = kDate;                                                // +0xa8
    int32_t mLevel = 0;                                                // +0xac
    int32_t mWarningMinutes = 45;                                      // +0xb0
    bool mShown = false;                                               // +0xb4
    bool mModeEntered = false;                                         // +0xb5: between the messages of a mode's start and end
    bool mAllowed = true;                                              // +0xb6
    uint16_t mPersonObjectId = 0;                                      // +0xb8: the selected Sim
    uint32_t mPartnerDataId = 0;                                       // +0xbc
    uint16_t mPartnerId = 0;                                           // +0xc0: a neighbour id
    uint16_t mPartnerAspiration = 0;                                   // +0xc2: the primary, or with one the secondary
    // +0xc4: constant 10 of the score levels, kept by LoadTuning (0x62b90c); no function of the class reads it
    int16_t mUnidentifiedC4 = 0;
    std::unique_ptr<cITSPiecewiseFunction> mScoreCurve;                // +0xc8: a score to a fraction of the bar
    int32_t mTicks = 0;                                                // +0xcc
    bool mTimeIsShort = false;                                         // +0xd0
    bool mScoreIsEmpty = false;                                        // +0xd1
    uint32_t mScript = 0;                                              // +0xd4
    bool mExpanded = false;                                            // +0xd8
    bool mPlayerExpanded = false;                                      // +0xd9: for the next partner
    nRZSTD::cNotificationHelp1 mWindowMessages;                        // +0xdc: sent to the window
    MessageIdSet mMessageIds;                                          // +0xe8: sent to the cIGZMessageTarget2 face

private:
    void AttachBar(cIGZWin *area);
    void AttachWants();
    void ShowPartner();
    void PlayLevelChange(int32_t level);
    void ShowLevelAtOnce(int32_t level);
};
static_assert(sizeof(cTSWinProcDatingScoreMeter) == cTSWinProcDatingScoreMeter::kSize, "size");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mRightMargin) == 0x10, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mLevelOff) == 0x28, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mMeterPart) == 0x60, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mRiseImage) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mWantsPanel) == 0x88, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mWantsHost) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mKind) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mShown) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mPartnerDataId) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mScoreCurve) == 0xc8, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mTimeIsShort) == 0xd0, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mScript) == 0xd4, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mWindowMessages) == 0xdc, "layout");
static_assert(offsetof(cTSWinProcDatingScoreMeter, mMessageIds) == 0xe8, "layout");

extern "C" const uint8_t cTSWinProcDatingScoreMeter_Constructor; // 0x62ad06
extern "C" const uint8_t cTSWinProcDatingScoreMeter_Destructor;  // 0x62aef8

extern "C" const OwnedVTable ts2_cTSWinProcDatingScoreMeter_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcDatingScoreMeter_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcDatingScoreMeter_target_vftable;
inline const void *cTSWinProcDatingScoreMeter::OwnVTable() { return &ts2_cTSWinProcDatingScoreMeter_vftable; }
inline const void *cTSWinProcDatingScoreMeter::OwnFaceVTable() { return &ts2_cTSWinProcDatingScoreMeter_face_vftable; }
inline const void *cTSWinProcDatingScoreMeter::OwnTargetVTable() { return &ts2_cTSWinProcDatingScoreMeter_target_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcDatingScoreMeter.cpp): `this` or the face the slot is on in ecx.
struct cTSWinProcDatingScoreMeterAdapters {
    using Self = cTSWinProcDatingScoreMeter;
    using Face = cITSWinProcDatingScoreMeter;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadWindow(Face *face, void *, Face::Kind kind);
    static void __fastcall UpdatePosition(Face *face);
    static void __fastcall SetAllowed(Face *face, void *, bool allowed);
    static void __fastcall SetShown(Face *face, void *, bool shown, bool force);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
