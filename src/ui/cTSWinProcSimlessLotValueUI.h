#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cRZString;
namespace ifaces {
class cIGZWin;
}

// 0x743d7e (__cdecl): formats `value` using the language service's integer formatter (fallback "%d") into a
// function-local static cRZString.
cRZString *__cdecl FormatIntegerLocalized(int32_t value);

// cITSWinProcSimlessLotValueUI (iid 0x1085eee2, 12 slots): face at +8 of cTSWinProcSimlessLotValueUI
// (game vtable 0xde4924).
class cITSWinProcSimlessLotValueUI : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x1085eee2;

    virtual cIGZWinProc *AsWinProc() = 0;       // slot 3 (folded 0x5bde30: this - 8)
    virtual ifaces::cIGZWin *GetWindow() = 0;   // slot 4 (folded 0x149cf0: +0x18 = face +0x10)
    virtual bool LoadUI() = 0;                  // slot 5, 0x62d38c
    virtual void UpdatePosition() = 0;          // slot 6, 0x62d3d0
    virtual void Show() = 0;                    // slot 7, 0x62d4f0
    virtual void Hide() = 0;                    // slot 8, 0x62d365
    virtual void SetEnabled(bool enabled) = 0;  // slot 9, 0x62d4c5
    virtual void SetFlagA(bool value) = 0;      // slot 10, 0x62d470
    virtual void SetFlagB(bool value) = 0;      // slot 11, 0x62d49a
};

// cTSWinProcSimlessLotValueUI (0x30 bytes; RVAs 1.18.0.187): HUD widget displaying lot name, value, dimensions,
// neighborhood name, lot type, and owner in a modal popup.
//   +0x00 cRZWinProc4 (vtable 0xde48b8, 26 slots)
//   +0x08 cITSWinProcSimlessLotValueUI (vtable 0xde4924, 12 slots)
//   +0x0c cIGZMessageTarget2 (vtable 0xde4958, 4 slots)
//
// Standalone shape: constructor, destructor, factory, local helpers (0x62d2fd, 0x62d520, 0x743d7e), and every
// own virtual slot body are hooked to ours. Folded bodies shared_vf_62d007 (slot 13), cGZLegacyControl::HitTest
// (slot 8), shared_vf_5bde30 (+8 slot 3), cRZSystemService::GetServicePriority (+8 slot 4), and
// shared_vf_18a7a0 (+12 slot 3) are implemented as overrides without hooking the shared bodies.
class cTSWinProcSimlessLotValueUI : public cRZWinProc4,
                                    public cITSWinProcSimlessLotValueUI,
                                    public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xde48b8;
    static constexpr uint32_t kOriginalFaceVTable = 0xde4924;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde4958;

    static constexpr uint32_t kScriptInstance = 0xabba7500;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kPopupChildId = 0xdcba;
    static constexpr uint32_t kCmdOpenPopup = 10;
    static constexpr uint32_t kCmdClosePopup = 0xacb50200;
    static constexpr uint32_t kDefaultPosY = 0x28;
    static constexpr uint32_t kMsgNotifyA = 0x8b;
    static constexpr uint32_t kMsgNotifyB = 0x8c;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcSimlessLotValueUI();                    // 0x62d1e6
    ~cTSWinProcSimlessLotValueUI() noexcept override; // 0x62d26b (deleting dtor 0x62d2de)

    cTSWinProcSimlessLotValueUI(const cTSWinProcSimlessLotValueUI &) = delete;
    cTSWinProcSimlessLotValueUI &operator=(const cTSWinProcSimlessLotValueUI &) = delete;

    // 0x62d322 (__cdecl): allocates and constructs a cTSWinProcSimlessLotValueUI, returning its +8 face.
    static cITSWinProcSimlessLotValueUI *__cdecl Create();

    // cIGZUnknown (all three faces; compiler emits +8 and +12 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x62d41e (thunks 0x62d460, 0x62d468)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x62de12
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x62df03
    bool OnGenMessage3(ifaces::cIGZWin *window, int32_t param1) override;         // slot 8 (folded 0x1477b0: true)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x62d007)

    // New primary-face virtual (slot 25, 0x62de90)
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);

    // cITSWinProcSimlessLotValueUI (face +8)
    cIGZWinProc *AsWinProc() override { return static_cast<cIGZWinProc *>(this); } // slot 3 (folded 0x5bde30)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }                 // slot 4 (folded 0x149cf0)
    bool LoadUI() override;                                                         // slot 5, 0x62d38c
    void UpdatePosition() override;                                                 // slot 6, 0x62d3d0
    void Show() override;                                                           // slot 7, 0x62d4f0
    void Hide() override;                                                           // slot 8, 0x62d365
    void SetEnabled(bool enabled) override;                                         // slot 9, 0x62d4c5
    void SetFlagA(bool value) override;                                             // slot 10, 0x62d470
    void SetFlagB(bool value) override;                                             // slot 11, 0x62d49a

    // cIGZMessageTarget2 (face +12)
    bool DoMessage(void *) override { return false; } // slot 3 (folded 0x18a7a0)

    // Local non-virtual helpers
    void UpdateVisibility();
    void CloseModal();      // 0x62d2fd
    void PopulateLotInfo(); // 0x62d520

    int32_t mPosX = 0;                          // +0x10
    int32_t mPosY = 0;                          // +0x14
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;   // +0x18
    cRZAutoRefCount<ifaces::cIGZWin> mPopupWin; // +0x1c
    bool mInModal = false;                      // +0x20
    bool mFlagA = false;                        // +0x21
    bool mFlagB = false;                        // +0x22
    bool mEnabled = true;                       // +0x23
    // 4 unused bytes at +0x24, between mEnabled (+0x23) and mMessageIds (+0x28): the ctor and methods leave them alone.
    uint32_t mUnidentified24 = 0;               // +0x24
    MessageIdSet mMessageIds;                   // +0x28 (0x08 bytes, CRT std::set<uint32_t>)
};

static_assert(sizeof(cTSWinProcSimlessLotValueUI) == cTSWinProcSimlessLotValueUI::kSize,
              "cTSWinProcSimlessLotValueUI size");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mPosX) == 0x10, "mPosX offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mPosY) == 0x14, "mPosY offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mWindow) == 0x18, "mWindow offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mPopupWin) == 0x1c, "mPopupWin offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mInModal) == 0x20, "mInModal offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mFlagA) == 0x21, "mFlagA offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mFlagB) == 0x22, "mFlagB offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mEnabled) == 0x23, "mEnabled offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mUnidentified24) == 0x24, "mUnidentified24 offset");
static_assert(offsetof(cTSWinProcSimlessLotValueUI, mMessageIds) == 0x28, "mMessageIds offset");

extern "C" const uint8_t cTSWinProcSimlessLotValueUI_Constructor; // 0x62d1e6
extern "C" const uint8_t cTSWinProcSimlessLotValueUI_Destructor;  // 0x62d26b

extern "C" const OwnedVTable ts2_cTSWinProcSimlessLotValueUI_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimlessLotValueUI_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimlessLotValueUI_msg_vftable;
inline const void *cTSWinProcSimlessLotValueUI::OwnVTable() { return &ts2_cTSWinProcSimlessLotValueUI_vftable; }
inline const void *cTSWinProcSimlessLotValueUI::OwnFaceVTable()
{
    return &ts2_cTSWinProcSimlessLotValueUI_face_vftable;
}
inline const void *cTSWinProcSimlessLotValueUI::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcSimlessLotValueUI_msg_vftable;
}

struct cTSWinProcSimlessLotValueUIAdapters {
    using Self = cTSWinProcSimlessLotValueUI;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);            // 0x62d41e
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                  // 0x62d2de
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                    // 0x62de12
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                    // 0x62df03
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                    // 0x62de90
    static bool __fastcall LoadUI(cITSWinProcSimlessLotValueUI *face);                               // 0x62d38c
    static void __fastcall UpdatePosition(cITSWinProcSimlessLotValueUI *face);                       // 0x62d3d0
    static void __fastcall Show(cITSWinProcSimlessLotValueUI *face);                                 // 0x62d4f0
    static void __fastcall Hide(cITSWinProcSimlessLotValueUI *face);                                 // 0x62d365
    static void __fastcall SetEnabled(cITSWinProcSimlessLotValueUI *face, void *, bool enabled);     // 0x62d4c5
    static void __fastcall SetFlagA(cITSWinProcSimlessLotValueUI *face, void *, bool value);         // 0x62d470
    static void __fastcall SetFlagB(cITSWinProcSimlessLotValueUI *face, void *, bool value);         // 0x62d49a
    static void __fastcall CloseModal(Self *self);                                                   // 0x62d2fd
    static void __fastcall PopulateLotInfo(Self *self);                                              // 0x62d520
};
