#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcSatisfactionPopUp (iid 0xcbe9b51f, 4 slots): the +0x90 face, by which the popup is known.
class cITSWinProcSatisfactionPopUp : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcbe9b51f;

    virtual cITSWinProcPopup *AsPopup() = 0; // slot 3
};

// cTSWinProcSatisfactionPopUp (0x98 bytes; RVAs 1.18.0.187): the popup the live mode's satisfaction panel shows under the
// mouse. Everything in it comes from its UI script.
//   +0x00 cTSWinProcPopup (the game's vtable 0xde7850, 30 slots)
//   +0x08 cITSWinProcPopup (0xde78cc, 21 slots)
//   +0x90 cITSWinProcSatisfactionPopUp (0xde7924, 4 slots)
class cTSWinProcSatisfactionPopUp : public cTSWinProcPopup, public cITSWinProcSatisfactionPopUp {
public:
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kOriginalVTable = 0xde7850;
    static constexpr uint32_t kOriginalPopupVTable = 0xde78cc;
    static constexpr uint32_t kOriginalFaceVTable = 0xde7924;
    static constexpr uint32_t kScript = 0xc11f0010;

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSatisfactionPopUp();                    // 0x67127e
    ~cTSWinProcSatisfactionPopUp() noexcept override; // 0x671334 (deleting: 0x67136f)
    cTSWinProcSatisfactionPopUp(const cTSWinProcSatisfactionPopUp &) = delete;
    cTSWinProcSatisfactionPopUp &operator=(const cTSWinProcSatisfactionPopUp &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x67158e
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cTSWinProcPopup. The game's slots 3 (0x671498) and 6 (folded 0x5d8650) only forward to it: inherited here.
    uint32_t GetScriptInstance() override { return kScript; } // slot 25, 0x6714e0
    void OnBeforeShow() override;                             // slot 26, 0x6714fa

    // cITSWinProcSatisfactionPopUp
    cITSWinProcPopup *AsPopup() override { return this; } // slot 3
};
static_assert(sizeof(cTSWinProcSatisfactionPopUp) == cTSWinProcSatisfactionPopUp::kSize, "size");

extern "C" const uint8_t cTSWinProcSatisfactionPopUp_Constructor; // 0x67127e
extern "C" const uint8_t cTSWinProcSatisfactionPopUp_Destructor;  // 0x671334

extern "C" const OwnedVTable ts2_cTSWinProcSatisfactionPopUp_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSatisfactionPopUp_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSatisfactionPopUp_face_vftable;
inline const void *cTSWinProcSatisfactionPopUp::OwnVTable() { return &ts2_cTSWinProcSatisfactionPopUp_vftable; }
inline const void *cTSWinProcSatisfactionPopUp::OwnPopupVTable()
{
    return &ts2_cTSWinProcSatisfactionPopUp_popup_vftable;
}
inline const void *cTSWinProcSatisfactionPopUp::OwnFaceVTable()
{
    return &ts2_cTSWinProcSatisfactionPopUp_face_vftable;
}
