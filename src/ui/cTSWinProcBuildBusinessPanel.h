#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "gz/cIGZMessageTarget2.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cITSMainToolbar;
class cIGZWinGen;
namespace ifaces {
class cIGZWin;
} // namespace ifaces

// cTSWinProcBuildBusinessPanel (0x60 bytes; RVAs 1.18.0.187): the page of a business's window that prices the stock: the
// tool that puts objects up for sale, and the price level the next object gets. The page works in buy and build mode only,
// so showing it goes to buy mode, and hiding it goes back to the mode before it.
//   +0x00 cRZWinProc4 (vtable 0xdef890, 26 slots)
//   +0x08 cIGZMessageTarget2 (vtable 0xdef8fc, 4 slots)
class cTSWinProcBuildBusinessPanel : public cRZWinProc4, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x60;
    static constexpr uint32_t kOriginalVTable = 0xdef890;
    static constexpr uint32_t kOriginalTargetVTable = 0xdef8fc;

    // The page's children; those of a price level (1 to 7) with its number.
    enum Control : uint32_t {
        kLevelButton = 0xa0,
        kLevelName = 0xb0,
        kLevelPicture = 0xc0,
        kProfitText = 0x10ce2216, // only the one that fits is shown
        kLossText = 0x10ce2217,
        kForSaleButton = 0xcc607037,
        kPriceTagsButton = 0xcc607038,
    };

    static const void *OwnVTable();
    static const void *OwnTargetVTable();

    cTSWinProcBuildBusinessPanel();                    // 0x6f0b96
    ~cTSWinProcBuildBusinessPanel() noexcept override; // 0x6f0f65 (deleting: 0x6f13bc)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6f2d90
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6f47f2: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f4d45: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, folded 0x62d007
    bool OnTick(ifaces::cIGZWin *window) override; // slot 24, 0x6f4efb: the button follows the tool in use

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6f495a

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // 0x6f22a7: nothing comes of any message

    void Attach(cIGZWinGen *window, int32_t lotNumber); // 0x6f291b
    bool Enter();                         // 0x6f14c3: the page is shown
    bool Leave();                         // 0x6f206c: the page is hidden
    void UseForSaleTool(bool use);        // 0x6f3312: false only lets the button up
    void OnPriceTagsButton();             // 0x6f3d28
    void UpdatePriceLevel();              // 0x6f4511: the buttons, and the profit or loss of the price level in use

    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x0c
    MessageIdSet mMessageIds;                 // +0x10: none
    int32_t mLotNumber = -1;                  // +0x18
    int32_t mModeBefore = 2;                  // +0x1c: cITSMainToolbar::Mode
    cRZString mProfitFormat;                  // +0x20
    cRZString mLossFormat;                    // +0x40
};
static_assert(sizeof(cTSWinProcBuildBusinessPanel) == cTSWinProcBuildBusinessPanel::kSize, "size");
static_assert(offsetof(cTSWinProcBuildBusinessPanel, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcBuildBusinessPanel, mLotNumber) == 0x18, "layout");
static_assert(offsetof(cTSWinProcBuildBusinessPanel, mLossFormat) == 0x40, "layout");

extern "C" const uint8_t cTSWinProcBuildBusinessPanel_Constructor; // 0x6f0b96
extern "C" const uint8_t cTSWinProcBuildBusinessPanel_Destructor;  // 0x6f0f65
extern "C" const OwnedVTable ts2_cTSWinProcBuildBusinessPanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBuildBusinessPanel_target_vftable;
inline const void *cTSWinProcBuildBusinessPanel::OwnVTable() { return &ts2_cTSWinProcBuildBusinessPanel_vftable; }
inline const void *cTSWinProcBuildBusinessPanel::OwnTargetVTable()
{
    return &ts2_cTSWinProcBuildBusinessPanel_target_vftable;
}
