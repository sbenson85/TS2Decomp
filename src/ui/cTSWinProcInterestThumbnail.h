#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUIBridge.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

// cITSWinProcInterestThumbnail (iid 0x0caa12a8, 7 slots): the +8 face, through which the interests panel fills its cells.
class cITSWinProcInterestThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0caa12a8;

    virtual void SetInterest(uint32_t personData) = 0; // slot 3: where a person's data keeps it; 0 to show nothing
    virtual void SetTexts(const cIGZString &name, const cIGZString &description) = 0; // slot 4
    virtual void Refresh() = 0;                                                       // slot 5
    virtual cIGZWin *GetWindow() = 0;                                                 // slot 6
};

// cTSWinProcInterestThumbnail (0x20 bytes; RVAs 1.18.0.187): one interest of the selected Sim in the panel's grid: a button
// with its name, and a bar with how much the Sim cares. With testing cheats on, the player can drag the bar.
//   +0x00 cRZWinProc4 (the game's vtable 0xde6648, 25 slots)
//   +0x08 cITSWinProcInterestThumbnail (0xde66b0, 7 slots)
class cTSWinProcInterestThumbnail : public cRZWinProc4, public cITSWinProcInterestThumbnail {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xde6648;
    static constexpr uint32_t kOriginalFaceVTable = 0xde66b0;

    enum Control : uint32_t { kButton = 1, kBar = 2 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcInterestThumbnail();                    // 0x661a53
    ~cTSWinProcInterestThumbnail() noexcept override; // 0x661bfe (deleting: 0x661d2f)
    cTSWinProcInterestThumbnail(const cTSWinProcInterestThumbnail &) = delete;
    cTSWinProcInterestThumbnail &operator=(const cTSWinProcInterestThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x661f8e
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x662522: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x662780: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x662761

    // cITSWinProcInterestThumbnail
    void SetInterest(uint32_t personData) override;                                 // slot 3, 0x6622ce
    void SetTexts(const cIGZString &name, const cIGZString &description) override;  // slot 4, 0x662310
    // Slot 5, 0x66204b: a value the player has dragged is stored first.
    void Refresh() override;
    cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 6 (folded)

    cRZAutoRefCount<cIGZWin> mWindow;             // +0x0c
    cRZAutoRefCount<cITSWinProcStepFillBar> mBar; // +0x10
    cRZAutoRefCount<cIGZWinBtn> mButton;          // +0x14
    cRZAutoRefCount<cITSUIBridge> mBridge;        // +0x18
    uint32_t mPersonData = 0;                     // +0x1c: the interest, 0 for none

private:
    void AttachBar();
};
static_assert(sizeof(cTSWinProcInterestThumbnail) == cTSWinProcInterestThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcInterestThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcInterestThumbnail, mBar) == 0x10, "layout");
static_assert(offsetof(cTSWinProcInterestThumbnail, mButton) == 0x14, "layout");
static_assert(offsetof(cTSWinProcInterestThumbnail, mBridge) == 0x18, "layout");
static_assert(offsetof(cTSWinProcInterestThumbnail, mPersonData) == 0x1c, "layout");

extern "C" const uint8_t cTSWinProcInterestThumbnail_Constructor; // 0x661a53
extern "C" const uint8_t cTSWinProcInterestThumbnail_Destructor;  // 0x661bfe

extern "C" const OwnedVTable ts2_cTSWinProcInterestThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInterestThumbnail_face_vftable;
inline const void *cTSWinProcInterestThumbnail::OwnVTable() { return &ts2_cTSWinProcInterestThumbnail_vftable; }
inline const void *cTSWinProcInterestThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcInterestThumbnail_face_vftable;
}
