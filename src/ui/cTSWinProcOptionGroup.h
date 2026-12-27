#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cIGZWin;
}

// cITSWinProcOptionGroup (iid 0xac991e3b, 4 slots): face at +8 of cTSWinProcOptionGroup (game vtable 0xde54d8).
class cITSWinProcOptionGroup : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xac991e3b;

    virtual void Update() = 0; // slot 3, 0x648806
};

// cTSWinProcOptionGroup (0x48 bytes; RVAs 1.18.0.187): window procedure binding a radio group or slider
// control to a settings property (cIGZPropertySetString via AcquireSettingsService) or graphics configuration
// option (cITSConfigurationManager via TSGlobals).
//   +0x00 cRZWinProc4 (vtable 0xde546c, 26 slots)
//   +0x08 cITSWinProcOptionGroup (vtable 0xde54d8, 4 slots)
//
// Script caption syntax (':' separated):
//   radio:<name>:<bool|int>:<val1>:<val2>...
//   radiooption:<name>:<bool|int>:<val1>:<val2>...
//   slider:<name>:<min>:<max>
//
// Standalone shape: constructor, destructor, factory, and every own virtual slot body are hooked to ours.
// Folded shared_vf_5d6cc9 (slot 13, OnCommand) is overridden without hooking the shared body.
class cTSWinProcOptionGroup : public cRZWinProc4, public cITSWinProcOptionGroup {
public:
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kOriginalVTable = 0xde546c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde54d8;

    static constexpr uint32_t kControlNone = 0;
    static constexpr uint32_t kControlRadio = 1;       // settings property (AcquireSettingsService)
    static constexpr uint32_t kControlRadioOption = 2; // configuration option (cITSConfigurationManager)
    static constexpr uint32_t kControlSlider = 3;      // settings property uint32 via cIGZWinScrollbar2

    static constexpr uint32_t kValueNone = 0;
    static constexpr uint32_t kValueBool = 1;
    static constexpr uint32_t kValueInt = 2;

    static constexpr uint32_t kMsgScrollbarChanged = 0x4b42dcc7;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;

    // Option value entry in mOptions (+0x34, 12 bytes, CRT std::allocator).
    struct OptionEntry {
        uint32_t mUintValue = 0;                // +0x00
        bool mBoolValue = false;                // +0x04
        cRZAutoRefCount<cIGZWinBtn> mButton;    // +0x08
    };
    static_assert(sizeof(OptionEntry) == 0x0c, "OptionEntry layout");
    static_assert(offsetof(OptionEntry, mBoolValue) == 0x04, "OptionEntry::mBoolValue offset");
    static_assert(offsetof(OptionEntry, mButton) == 0x08, "OptionEntry::mButton offset");

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcOptionGroup();                    // 0x647309
    ~cTSWinProcOptionGroup() noexcept override; // 0x6474b4 (deleting dtor 0x647633)

    cTSWinProcOptionGroup(const cTSWinProcOptionGroup &) = delete;
    cTSWinProcOptionGroup &operator=(const cTSWinProcOptionGroup &) = delete;

    // 0x647bea (__cdecl): allocates and constructs a cTSWinProcOptionGroup, returning its +8 face.
    static cITSWinProcOptionGroup *__cdecl Create();

    // cIGZUnknown (both faces; compiler emits +8 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x64871f (+8 thunk 0x64875c)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x647a38
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x649404
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x64a6e6
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d6cc9)

    // New primary-face virtual (slot 25, 0x649c97)
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);

    // cITSWinProcOptionGroup (face +8, slot 3, 0x648806)
    void Update() override;

    uint32_t mControlType = kControlNone;          // +0x0c
    uint32_t mValueType = kValueNone;              // +0x10
    cRZString mOptionName;                         // +0x14 (0x20 bytes)
    std::vector<OptionEntry> mOptions;             // +0x34 (0x0c bytes, CRT allocator)
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;      // +0x40
    cRZAutoRefCount<cIGZWinScrollbar2> mSlider;    // +0x44
};

static_assert(sizeof(cTSWinProcOptionGroup) == cTSWinProcOptionGroup::kSize, "cTSWinProcOptionGroup size");
static_assert(offsetof(cTSWinProcOptionGroup, mControlType) == 0x0c, "mControlType offset");
static_assert(offsetof(cTSWinProcOptionGroup, mValueType) == 0x10, "mValueType offset");
static_assert(offsetof(cTSWinProcOptionGroup, mOptionName) == 0x14, "mOptionName offset");
static_assert(offsetof(cTSWinProcOptionGroup, mOptions) == 0x34, "mOptions offset");
static_assert(offsetof(cTSWinProcOptionGroup, mWindow) == 0x40, "mWindow offset");
static_assert(offsetof(cTSWinProcOptionGroup, mSlider) == 0x44, "mSlider offset");

extern "C" const uint8_t cTSWinProcOptionGroup_Constructor; // 0x647309
extern "C" const uint8_t cTSWinProcOptionGroup_Destructor;  // 0x6474b4

extern "C" const OwnedVTable ts2_cTSWinProcOptionGroup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionGroup_face_vftable;
inline const void *cTSWinProcOptionGroup::OwnVTable() { return &ts2_cTSWinProcOptionGroup_vftable; }
inline const void *cTSWinProcOptionGroup::OwnFaceVTable() { return &ts2_cTSWinProcOptionGroup_face_vftable; }

struct cTSWinProcOptionGroupAdapters {
    using Self = cTSWinProcOptionGroup;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x64871f
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                   // 0x647a38
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x647633
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x649404
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64a6e6
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x649c97
    static void __fastcall Update(cITSWinProcOptionGroup *face);                                       // 0x648806
};
