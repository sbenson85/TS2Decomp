#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcCustomerPopup (iid 0x909c08be, 4 slots): face at +0x90 (144) of cTSWinProcCustomerPopup.
class cITSWinProcCustomerPopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x909c08be;

    virtual cITSWinProcPopup *GetPopup() = 0; // slot 3, folded 0x5d723b (returns this - 0x88)
};

// cTSWinProcCustomerPopup (0x98 bytes; RVAs 1.18.0.187): concrete popup derived from cTSWinProcPopup,
// adding cITSWinProcCustomerPopup at +0x90 and a configurable UI script instance at +0x94 (defaulting
// to 0xabba8006 when constructed with 0).
//   +0x00 cTSWinProcPopup (vtable 0xdef924, 30 slots)
//   +0x08 cITSWinProcPopup (vtable 0xdef9a0, 21 slots)
//   +0x90 cITSWinProcCustomerPopup (vtable 0xdef9f8, 4 slots)
//   +0x94 mScriptInstance
class cTSWinProcCustomerPopup : public cTSWinProcPopup, public cITSWinProcCustomerPopup {
public:
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kDefaultScriptInstance = 0xabba8006;
    static constexpr uint32_t kOriginalVTable = 0xdef924;
    static constexpr uint32_t kOriginalPopupVTable = 0xdef9a0;
    static constexpr uint32_t kOriginalCustomerVTable = 0xdef9f8;
    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnCustomerVTable();

    explicit cTSWinProcCustomerPopup(uint32_t scriptInstance = 0); // 0x6f0bfe
    ~cTSWinProcCustomerPopup() override;                           // 0x6f1015 (deleting dtor 0x6f13fd)

    cTSWinProcCustomerPopup(const cTSWinProcCustomerPopup &) = delete;
    cTSWinProcCustomerPopup &operator=(const cTSWinProcCustomerPopup &) = delete;

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6f2dd5 (thunks 0x6f2e15, 0x6f2e1d)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcPopup slot 25 (folded 0x24bde0)
    uint32_t GetScriptInstance() override { return mScriptInstance; }

    // cITSWinProcCustomerPopup slot 3 (folded 0x5d723b; never hooked)
    cITSWinProcPopup *GetPopup() override { return static_cast<cITSWinProcPopup *>(this); }

    uint32_t mScriptInstance = kDefaultScriptInstance; // +0x94
};

static_assert(sizeof(cTSWinProcCustomerPopup) == cTSWinProcCustomerPopup::kSize, "cTSWinProcCustomerPopup size");
static_assert(offsetof(cTSWinProcCustomerPopup, mScriptInstance) == 0x94, "layout");

extern "C" const uint8_t cTSWinProcCustomerPopup_Constructor; // 0x6f0bfe
extern "C" const uint8_t cTSWinProcCustomerPopup_Destructor;  // 0x6f1015

extern "C" const OwnedVTable ts2_cTSWinProcCustomerPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomerPopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomerPopup_customer_vftable;
inline const void *cTSWinProcCustomerPopup::OwnVTable() { return &ts2_cTSWinProcCustomerPopup_vftable; }
inline const void *cTSWinProcCustomerPopup::OwnPopupVTable() { return &ts2_cTSWinProcCustomerPopup_popup_vftable; }
inline const void *cTSWinProcCustomerPopup::OwnCustomerVTable() { return &ts2_cTSWinProcCustomerPopup_customer_vftable; }
