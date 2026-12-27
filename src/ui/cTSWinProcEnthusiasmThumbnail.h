#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcEnthusiasmPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cITSInventoryToken;

// cITSWinProcEnthusiasmThumbnail (7 slots): the +8 face, through which the hobby panel fills its cells. It answers to the
// id of cITSWinProcInterestThumbnail, which the game made it from.
class cITSWinProcEnthusiasmThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0caa12a8;

    virtual void SetHobby(uint32_t personData) = 0; // slot 3: where a person's data has the enthusiasm; 0 to show nothing
    virtual void SetTexts(const cIGZString &name, const cIGZString &description) = 0; // slot 4
    // Slot 5. `token` lists the hobbies whose meeting place the Sim knows (FindHobbyToken); null for none.
    virtual void Refresh(cITSInventoryToken *token) = 0;
    virtual cIGZWin *GetWindow() = 0; // slot 6
};

// cTSWinProcEnthusiasmThumbnail (0x2c bytes; RVAs 1.18.0.187): one hobby in the grid of cTSWinProcPanelHobbyEnthusiasm: a
// button with its name, a bar with the selected Sim's enthusiasm, and marks for the Sim's one true hobby and for a known
// meeting place. The callout about the hobby shows while the mouse is over it. With testing cheats on, the player can drag
// the bar.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfdb10, 25 slots)
//   +0x08 cITSWinProcEnthusiasmThumbnail (0xdfdb78, 7 slots)
class cTSWinProcEnthusiasmThumbnail : public cRZWinProc4, public cITSWinProcEnthusiasmThumbnail {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xdfdb10;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfdb78;

    enum Control : uint32_t {
        kButton = 1,
        kBar = 2,
        kTrueHobbyMark = 5,
        kPlaceMark = 7,
        kPopupAnchor = 0x1007, // of the window above
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcEnthusiasmThumbnail();                    // 0x78a064
    ~cTSWinProcEnthusiasmThumbnail() noexcept override; // 0x78a1a0 (deleting: 0x78a321)
    cTSWinProcEnthusiasmThumbnail(const cTSWinProcEnthusiasmThumbnail &) = delete;
    cTSWinProcEnthusiasmThumbnail &operator=(const cTSWinProcEnthusiasmThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // folded 0x661f8e
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x78b7ff: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x78bbd8: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x78bb30

    // cITSWinProcEnthusiasmThumbnail
    void SetHobby(uint32_t personData) override;                                   // slot 3, 0x78b356
    void SetTexts(const cIGZString &name, const cIGZString &description) override; // slot 4, 0x78b3d5
    // Slot 5, 0x78b03f: a value the player has dragged is stored first.
    void Refresh(cITSInventoryToken *token) override;
    cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 6 (folded 0x147a30)

    void ShowPopup(); // 0x78b465
    void HidePopup(); // 0x78a4b7

    cRZAutoRefCount<cIGZWin> mWindow;                   // +0x0c
    cRZAutoRefCount<cITSWinProcStepFillBar> mBar;       // +0x10
    cRZAutoRefCount<cIGZWinBtn> mButton;                // +0x14
    cRZAutoRefCount<cIGZWinBitmap> mTrueHobbyMark;      // +0x18
    cRZAutoRefCount<cIGZWinBtn> mPlaceMark;             // +0x1c
    cRZAutoRefCount<cITSUIBridge> mBridge;              // +0x20
    uint32_t mHobby = 0;                                // +0x24: the hobby's person data, 0 for none
    cRZAutoRefCount<cITSWinProcEnthusiasmPopup> mPopup; // +0x28: made when first shown

private:
    void AttachBar();
    void RouteMouse(ifaces::cIGZWin *window);
    void RefreshForSelectedSim();
    void RefreshBar(cITSPerson *person);
    bool EnsurePopup();
};
static_assert(sizeof(cTSWinProcEnthusiasmThumbnail) == cTSWinProcEnthusiasmThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcEnthusiasmThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmThumbnail, mBar) == 0x10, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmThumbnail, mButton) == 0x14, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmThumbnail, mTrueHobbyMark) == 0x18, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmThumbnail, mPlaceMark) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmThumbnail, mBridge) == 0x20, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmThumbnail, mHobby) == 0x24, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmThumbnail, mPopup) == 0x28, "layout");

extern "C" const uint8_t cTSWinProcEnthusiasmThumbnail_Constructor; // 0x78a064
extern "C" const uint8_t cTSWinProcEnthusiasmThumbnail_Destructor;  // 0x78a1a0

extern "C" const OwnedVTable ts2_cTSWinProcEnthusiasmThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEnthusiasmThumbnail_face_vftable;
inline const void *cTSWinProcEnthusiasmThumbnail::OwnVTable() { return &ts2_cTSWinProcEnthusiasmThumbnail_vftable; }
inline const void *cTSWinProcEnthusiasmThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcEnthusiasmThumbnail_face_vftable;
}

// FindHobbyToken for the Sim that is selected now, counted; null without one.
cRZAutoRefCount<cITSInventoryToken> SelectedSimsHobbyToken(cITSUIBridge *bridge);
