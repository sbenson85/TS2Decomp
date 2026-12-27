#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cITSObject;

// cITSWinProcSellPanel (iid 0x8c759441, 4 slots): the +0x14 face, by which the panel is known.
class cITSWinProcSellPanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8c759441;

    // Slot 3: shows the object with what it sells for, or with `refusal`, the reason why it cannot be sold. False when there
    // is nothing to show.
    virtual bool ShowObject(cITSObject *object, const cIGZString *refusal) = 0;
};

// cTSWinProcSellPanel (0x18 bytes; RVAs 1.18.0.187): the panel of the buy and the build mode with the object the player
// has picked up, and a button to sell it.
//   +0x00 cRZWinProc4 (the game's vtable 0xde4f78, 26 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xde4fe4, 16 slots)
//   +0x14 cITSWinProcSellPanel (0xde5028, 4 slots)
class cTSWinProcSellPanel : public cTSWinProcUCPSubPanel, public cITSWinProcSellPanel {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kClassId = 0x8c75943d;
    static constexpr uint32_t kOriginalVTable = 0xde4f78;
    static constexpr uint32_t kOriginalFaceVTable = 0xde4fe4;
    static constexpr uint32_t kOriginalPanelVTable = 0xde5028;

    enum Control : uint32_t {
        kBuyModeView = 0xa,
        kBuildModeView = 0xb,
        // Of either view.
        kText = 1,
        kSellButton = 2,
        kPicture = 3,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();

    static cITSWinProcSellPanel *__cdecl Create(); // 0x63d9ae: a new panel's +0x14 face, not counted

    cTSWinProcSellPanel();                    // 0x63d949
    ~cTSWinProcSellPanel() noexcept override; // 0x63d976 (deleting: 0x63d98f)
    cTSWinProcSellPanel(const cTSWinProcSellPanel &) = delete;
    cTSWinProcSellPanel &operator=(const cTSWinProcSellPanel &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x63d9f1
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)
    virtual bool OnButtonClicked(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x63dde4

    // cITSWinProcSellPanel
    bool ShowObject(cITSObject *object, const cIGZString *refusal) override; // slot 3, 0x63da3e

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    ifaces::cIGZWin *PanelWindowArg() { return static_cast<ifaces::cIGZWin *>(GetSecond()); }
    static void ShowPicture(cIGZWin *view, cITSObject *object);
    static void ShowText(cIGZWin *view, cITSObject *object, const cIGZString *refusal);
};
static_assert(sizeof(cTSWinProcSellPanel) == cTSWinProcSellPanel::kSize, "size");

extern "C" const uint8_t cTSWinProcSellPanel_Constructor; // 0x63d949
extern "C" const uint8_t cTSWinProcSellPanel_Destructor;  // 0x63d976

extern "C" const OwnedVTable ts2_cTSWinProcSellPanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSellPanel_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSellPanel_panel_vftable;
inline const void *cTSWinProcSellPanel::OwnVTable() { return &ts2_cTSWinProcSellPanel_vftable; }
inline const void *cTSWinProcSellPanel::OwnFaceVTable() { return &ts2_cTSWinProcSellPanel_face_vftable; }
inline const void *cTSWinProcSellPanel::OwnPanelVTable() { return &ts2_cTSWinProcSellPanel_panel_vftable; }
