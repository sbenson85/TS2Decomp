#pragma once
#include "game/owned.h"
#include "gz/cIGZWinProc.h"

#include <cstddef>
#include <cstdint>

namespace nTSUI {

// nTSUI::cTSGenericDialogWinProc (8 bytes; vtable 0xdf63c4; RVAs 1.18.0.187): the procedure of a dialog that only has to
// say which button closed it: a click ends the window's modal run with the button's id.
class cTSGenericDialogWinProc : public cIGZWinProc {
public:
    static constexpr uint32_t kSize = 8;
    static constexpr uint32_t kOriginalVTable = 0xdf63c4;
    static const void *OwnVTable();

    static cTSGenericDialogWinProc *__cdecl Create(); // 0x742995: not counted

    // slot 0 (folded 0x67546f, shared with other procedures): itself for cIGZUnknown and cIGZWinProc. `ppv` is not looked
    // at first.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                       // slot 2, 0x743f73

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x742bea
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; } // slot 4

    uint32_t mRefCount = 0; // +4
};
static_assert(sizeof(cTSGenericDialogWinProc) == cTSGenericDialogWinProc::kSize, "size");
static_assert(offsetof(cTSGenericDialogWinProc, mRefCount) == 4, "layout");

} // namespace nTSUI

extern "C" const OwnedVTable ts2_cTSGenericDialogWinProc_vftable;
inline const void *nTSUI::cTSGenericDialogWinProc::OwnVTable() { return &ts2_cTSGenericDialogWinProc_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhood.cpp): each runs the member qualified.
struct cTSGenericDialogWinProcAdapters {
    using Self = nTSUI::cTSGenericDialogWinProc;
    static uint32_t __fastcall Release(Self *self);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
};
