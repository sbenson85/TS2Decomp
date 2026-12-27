#pragma once
#include "game/owned.h"
#include "gz/cIGZWinProc.h"

#include <cstddef>
#include <cstdint>

namespace nTSUI {

// cITSWinProcViewfinder (iid 0x4c968061): cIGZUnknown's slots only.
class cITSWinProcViewfinder : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c968061;
};

// The camera's viewfinder over the game (0xc bytes): the window procedure cAlbumManager::StartCapture gives its window.
// Escape puts the camera away. RVAs are 1.18.0.187.
//   +0x00 cIGZWinProc (game vtable 0xde1634, 6 slots)
//   +0x04 cITSWinProcViewfinder (game vtable 0xde1650, 3 slots)
class cTSWinProcViewfinder : public cIGZWinProc, public cITSWinProcViewfinder {
public:
    static constexpr uint32_t kClassId = 0x4c968065;
    static constexpr uint32_t kSize = 0xc;
    static constexpr uint32_t kOriginalVTable = 0xde1634;
    static constexpr uint32_t kOriginalFaceVTable = 0xde1650;
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    // 0x612dc1: a new one, not counted; the COM object's factory for kClassId.
    static cITSWinProcViewfinder *__cdecl Create();

    cTSWinProcViewfinder();          // 0x612cf0
    virtual ~cTSWinProcViewfinder(); // 0x612d04 (slot 5, the deleting destructor 0x612d12)
    cTSWinProcViewfinder(const cTSWinProcViewfinder &) = delete;
    cTSWinProcViewfinder &operator=(const cTSWinProcViewfinder &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x612df0
    uint32_t AddRef() override;                              // slot 1 (folded 0x145260)
    uint32_t Release() override;                             // slot 2, 0x612e38: the last one deletes

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x612d31
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; } // slot 4

    uint32_t mRefCount = 0; // +0x08
};

static_assert(sizeof(cTSWinProcViewfinder) == cTSWinProcViewfinder::kSize, "size");
static_assert(offsetof(cTSWinProcViewfinder, mRefCount) == 0x08, "layout");

} // namespace nTSUI

extern "C" const uint8_t nTSUI_cTSWinProcViewfinder_Constructor; // 0x612cf0
extern "C" const uint8_t nTSUI_cTSWinProcViewfinder_Destructor;  // 0x612d04
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcViewfinder_vftable;
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcViewfinder_face_vftable;
inline const void *nTSUI::cTSWinProcViewfinder::OwnVTable() { return &ts2_nTSUI_cTSWinProcViewfinder_vftable; }
inline const void *nTSUI::cTSWinProcViewfinder::OwnFaceVTable() { return &ts2_nTSUI_cTSWinProcViewfinder_face_vftable; }
