#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"

#include <cstddef>
#include <cstdint>

struct cTSAttraction;

// cTSWinProcChemistryThumbnail (0x1c bytes, the game's vtable 0xdfd80c, 30 slots; RVAs 1.18.0.187): one turn-on or turn-off
// in cTSWinProcPanelChemistry: its picture, and a button with its name as the tooltip.
class cTSWinProcChemistryThumbnail : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xdfd80c;

    // The first parameter of the command a click posts to the parent window; the second is the index. The panel does not listen.
    static constexpr uint32_t kAttractionClicked = 0x8fa2f113;

    enum Control : uint32_t { kButton = 5, kPicture = 6 };

    static const void *OwnVTable();

    cTSWinProcChemistryThumbnail();                    // 0x7895b3
    ~cTSWinProcChemistryThumbnail() noexcept override; // 0x78966d (deleting: 0x78973f)
    cTSWinProcChemistryThumbnail(const cTSWinProcChemistryThumbnail &) = delete;
    cTSWinProcChemistryThumbnail &operator=(const cTSWinProcChemistryThumbnail &) = delete;

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x789c5f: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x789f45: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x789efa

    virtual void SetAttraction(const cTSAttraction *attraction); // slot 25, 0x789a85: null to show nothing
    virtual void SetSelected(bool selected);                     // slot 26 (folded 0x75dcbd)
    virtual void SetIndex(uint32_t index) { mIndex = index; }    // slot 27 (folded 0x14a260)
    virtual uint32_t GetIndex() { return mIndex; }               // slot 28 (folded 0x46390)
    virtual cIGZWin *GetWindow() { return mWindow.Get(); }       // slot 29 (folded 0x145770)

    uint32_t mIndex = 0;                     // +0x08  DEVIATION(init): 0x7895b3 leaves it unset, and the panel never sets it
    cRZAutoRefCount<cIGZWin> mWindow;        // +0x0c
    cRZAutoRefCount<cIGZWinBtn> mButton;     // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mPicture; // +0x14
    cRZAutoRefCount<cIGZBuffer> mImage;      // +0x18: what mPicture shows: a copy of the script's image, to draw into

private:
    void CopyPictureImage();
    void ShowPicture(uint32_t image);
};
static_assert(sizeof(cTSWinProcChemistryThumbnail) == cTSWinProcChemistryThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcChemistryThumbnail, mIndex) == 0x08, "layout");
static_assert(offsetof(cTSWinProcChemistryThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcChemistryThumbnail, mButton) == 0x10, "layout");
static_assert(offsetof(cTSWinProcChemistryThumbnail, mPicture) == 0x14, "layout");
static_assert(offsetof(cTSWinProcChemistryThumbnail, mImage) == 0x18, "layout");

extern "C" const uint8_t cTSWinProcChemistryThumbnail_Constructor; // 0x7895b3
extern "C" const uint8_t cTSWinProcChemistryThumbnail_Destructor;  // 0x78966d
extern "C" const OwnedVTable ts2_cTSWinProcChemistryThumbnail_vftable;
inline const void *cTSWinProcChemistryThumbnail::OwnVTable() { return &ts2_cTSWinProcChemistryThumbnail_vftable; }
