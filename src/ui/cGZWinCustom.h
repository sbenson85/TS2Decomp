#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZWin.h"

// cIGZWinCustom (iid 0x678d1e84, 4 slots): the face of the custom window.
class cIGZWinCustom : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x678d1e84;
    virtual cIGZWin *GetWindow() = 0; // 3
};

// cGZWinCustom (class id 0x478d1e6f; RVAs 1.18.0.187): the window a UI script makes for a class it has no other window for
// (GZWinCustom): a plain filled rectangle that hands its messages and keys on, for the code that owns the panel to deal
// with.
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe49c00, 173 slots), cIGZWinCustom at +0xf8 (vtable 0xe49eb8, 4 slots).
class cGZWinCustom : public cGZWin, public cIGZWinCustom {
public:
    static constexpr uint32_t kVTable = 0xe49c00;
    static constexpr uint32_t kCustomVTable = 0xe49eb8;
    static constexpr uint32_t kSize = 0xfc;
    static const void *OwnVTable();
    static const void *OwnCustomVTable();

    // 0x85b28c: the COM class factory (cGZUIScriptCOMDirector's class table); null when the allocation fails.
    static cIGZWinCustom *__cdecl Create();

    cGZWinCustom();                    // 0x86e38e
    ~cGZWinCustom() noexcept override; // 0x86e3aa (deleting: slot 170, 0x86e3ca)
    cGZWinCustom(const cGZWinCustom &) = delete;
    cGZWinCustom &operator=(const cGZWinCustom &) = delete;

    // cIGZUnknown, shared by both faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x86e4c0 (thunk 0x86e4fa)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1
    uint32_t Release() override { return cGZWin::Release(); } // 2

    // cGZWin.
    bool DoMessage(cGZMessage *message) override;              // 3, 0x86e3ec: the parent's, in its coordinates
    bool Draw() override;                                      // 101, 0x86e48b: the background colour
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override; // 151, 0x86e431: the focus fallback's
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;   // 152, 0x86e45e: the focus fallback's

    // cIGZWinCustom (+0xf8).
    cIGZWin *GetWindow() override { return this; } // 3 (folded 0x5b8509)
};
static_assert(sizeof(cGZWinCustom) == cGZWinCustom::kSize, "cGZWinCustom: 0xfc bytes");

extern "C" const OwnedVTable ts2_cGZWinCustom_vftable;
extern "C" const OwnedVTable ts2_cGZWinCustom_cIGZWinCustom_vftable;
inline const void *cGZWinCustom::OwnVTable() { return &ts2_cGZWinCustom_vftable; }
inline const void *cGZWinCustom::OwnCustomVTable() { return &ts2_cGZWinCustom_cIGZWinCustom_vftable; }
