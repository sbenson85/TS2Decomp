#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcNeighborhoodSubPanel.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcNeighborhoodSubPanel (0x10 bytes; RVAs 1.18.0.187): the base of the pages of the neighbourhood view's panel
// (cTSWinProcNeighborhoodUCPSubPanelFamilies, -Tools and -CANHObjects): the page's window, and showing and hiding it.
//   +0x00 cRZWinProc4 (the pages' own tables; the game keeps none for this base)
//   +0x08 cITSWinProcNeighborhoodSubPanel (0xddad70, 8 slots)
//
// The game never builds one by itself: the pages' constructors have this one inlined.
class cTSWinProcNeighborhoodSubPanel : public cRZWinProc4, public cITSWinProcNeighborhoodSubPanel {
public:
    static constexpr uint32_t kSize = 0x10;
    static constexpr uint32_t kOriginalFaceVTable = 0xddad70;
    static const void *OwnFaceVTable();

    cTSWinProcNeighborhoodSubPanel();
    ~cTSWinProcNeighborhoodSubPanel() noexcept override; // 0x5d70d9: the pages' destructors end with it
    cTSWinProcNeighborhoodSubPanel(const cTSWinProcNeighborhoodSubPanel &) = delete;
    cTSWinProcNeighborhoodSubPanel &operator=(const cTSWinProcNeighborhoodSubPanel &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x74b235
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cITSWinProcNeighborhoodSubPanel
    void Refresh() override {}                                             // slot 3 (folded 0x140fe0)
    void SetWindow(ifaces::cIGZWin *window) override { mWindow = window; } // slot 4 (folded 0x1aa15e; eax-ignored: 0x749faa)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }        // slot 5 (folded 0x147a30)
    void SetShown(bool shown) override;                                    // slot 6, 0x74b5d7
    bool IsShown() override;                                               // slot 7, 0x74a71f

    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0xc
};
static_assert(sizeof(cTSWinProcNeighborhoodSubPanel) == cTSWinProcNeighborhoodSubPanel::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodSubPanel, mWindow) == 0xc, "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodSubPanel_Destructor; // 0x5d70d9

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodSubPanel_face_vftable;
inline const void *cTSWinProcNeighborhoodSubPanel::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodSubPanel_face_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhoodSubPanel.cpp): each runs the member qualified.
struct cTSWinProcNeighborhoodSubPanelAdapters {
    using Self = cTSWinProcNeighborhoodSubPanel;
    using Face = cITSWinProcNeighborhoodSubPanel;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static void __fastcall SetShown(Face *face, void *, bool shown);
    static bool __fastcall IsShown(Face *face);
};
