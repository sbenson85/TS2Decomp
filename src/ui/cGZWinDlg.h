#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cIGZUnknown.h"

// cIGZWinDlg (iid 0xc12e57e2, 4 slots): the dialog face of cGZWinDlg (+0xf8, vtable 0xe56854).
class cIGZWinDlg : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xc12e57e2;

    // Slot 3 (0x970ddd): posts modal-end input event 0xf for this dialog's window with `result`.
    virtual bool EndDialog(uint32_t result) = 0;
};

// cGZWinDlg: base class for modal dialog windows (RVAs 1.18.0.187).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe5659c, 173 slots), cIGZWinDlg at +0xf8 (vtable 0xe56854, 4 slots).
// Size 0xfc (the deleting destructor 0x95292b frees 0xfc bytes).
class cGZWinDlg : public cGZWin, public cIGZWinDlg {
public:
    static constexpr uint32_t kVTable = 0xe5659c;    // cGZWin face (+0)
    static constexpr uint32_t kDlgVTable = 0xe56854; // cIGZWinDlg face (+0xf8)
    static constexpr uint32_t kSize = 0xfc;
    static const void *OwnVTable();
    static const void *OwnDlgVTable();

    cGZWinDlg();                      // 0x952858
    ~cGZWinDlg() noexcept override;   // 0x970dbd (deleting: slot 170, 0x95292b)
    cGZWinDlg(const cGZWinDlg &) = delete;
    cGZWinDlg &operator=(const cGZWinDlg &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x970e4c (thunk 0x95339e)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // slot 1 (folded 0x15e520, thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619, thunk 0x5c6ab7)

    // cGZWin overrides.
    bool OnKeyChar(uint8_t) override { return true; }         // slot 150 (folded 0x148260)
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override; // slot 151, 0x970dfd
    bool OnKeyUp(uint32_t, uint32_t) override { return true; } // slot 152 (folded 0x1477b0)

    // cIGZWinDlg (+0xf8).
    bool EndDialog(uint32_t result) override;                 // slot 3, 0x970ddd
};

static_assert(sizeof(cGZWinDlg) == cGZWinDlg::kSize, "cGZWinDlg is 0xfc bytes");

extern "C" const OwnedVTable ts2_cGZWinDlg_vftable;
extern "C" const OwnedVTable ts2_cGZWinDlg_cIGZWinDlg_vftable;
inline const void *cGZWinDlg::OwnVTable() { return &ts2_cGZWinDlg_vftable; }
inline const void *cGZWinDlg::OwnDlgVTable() { return &ts2_cGZWinDlg_cIGZWinDlg_vftable; }
