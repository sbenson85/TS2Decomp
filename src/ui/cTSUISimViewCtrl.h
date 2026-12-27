#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcCameraCtrl.h"
#include "ui/cTSWinSimView.h"

#include <cstdint>

// cTSUISimViewCtrl (0x0c bytes, vtable 0xe010ec with the deleting destructor only; RVAs 1.18.0.187): a dialog's view of a
// Sim and the buttons that turn and zoom it.
class cTSUISimViewCtrl {
public:
    static constexpr uint32_t kSize = 0x0c;
    static constexpr uint32_t kOriginalVTable = 0xe010ec;

    enum Control : uint32_t { kSimView = 0x2cc7315a, kCameraButtons = 0x9097f4d4 };

    static const void *OwnVTable();

    cTSUISimViewCtrl();          // 0x7c3f02
    virtual ~cTSUISimViewCtrl(); // 0x7c3f2c (deleting: 0x7c3f82)
    cTSUISimViewCtrl(const cTSUISimViewCtrl &) = delete;
    cTSUISimViewCtrl &operator=(const cTSUISimViewCtrl &) = delete;

    bool Attach(ifaces::cIGZWin *window); // 0x7c3fa1: false when the window has no view
    void Detach();                        // 0x7c406c
    // 0x7c405d: cITSWinSimView::SetOutfit, when there is a view.
    void SetOutfit(cIGZUnknown *outfit, uint32_t category, uint32_t outfitFlags, bool rotateHalfPi);
    void ApplySpeciesSettings(); // 0x7c4136: cITSWinSimView::ApplySpeciesSettings, when there is a view
    void Update(); // 0x7c4085: each frame: turns and zooms the view as the buttons say

    cRZAutoRefCount<cITSWinSimView> mSimView;           // +0x04
    cRZAutoRefCount<cTSWinProcCameraCtrl> mCameraCtrl;  // +0x08
};
static_assert(sizeof(cTSUISimViewCtrl) == cTSUISimViewCtrl::kSize, "size");

extern "C" const uint8_t cTSUISimViewCtrl_Constructor; // 0x7c3f02
extern "C" const uint8_t cTSUISimViewCtrl_Destructor;  // 0x7c3f2c
extern "C" const OwnedVTable ts2_cTSUISimViewCtrl_vftable;
inline const void *cTSUISimViewCtrl::OwnVTable() { return &ts2_cTSUISimViewCtrl_vftable; }

// The game's RVAs (src/hook/tables/BusinessUI.cpp): each runs the member.
struct cTSUISimViewCtrlAdapters {
    using Self = cTSUISimViewCtrl;
    static bool __fastcall Attach(Self *self, void *, ifaces::cIGZWin *window);
    static void __fastcall Detach(Self *self);
    static void __fastcall SetOutfit(Self *self, void *, cIGZUnknown *outfit, uint32_t category, uint32_t outfitFlags,
                                     bool rotateHalfPi);
    static void __fastcall Update(Self *self);
};
