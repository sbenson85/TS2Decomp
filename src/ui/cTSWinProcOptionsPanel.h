#pragma once
#include "gz/cIGZMessageTarget2.h"
#include "rz/MessageIdSet.h"
#include "ui/cTSWinProcOptionsSubPanel.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcOptionsPanel (iid 0x27d98e37, 3 slots): marker face at +0x14 of cTSWinProcOptionsPanel
// (game vtable 0xde5380).
class cITSWinProcOptionsPanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x27d98e37;
};

// cTSWinProcOptionsPanel (0x48 bytes; RVAs 1.18.0.187): top-level UCP options panel container hosting the
// options sub-panels (save/quit/exit actions, tab buttons 0xa241..0xa247/0xa250, tutorial/mode gating,
// and active sub-panel layout).
//   +0x00 cTSWinProcUCPSubPanel (vtable 0xde52d0, 26 slots; +8 0xde533c, 16 slots)
//   +0x14 cITSWinProcOptionsPanel (vtable 0xde5380, 3 slots)
//   +0x18 cIGZMessageTarget2 (vtable 0xde5390, 4 slots)
//
// Standalone shape: constructor, destructor, deleting destructor, factory, PostSaveCompleteMessage (0x647afd),
// SetSaveQuitButtonsEnabled (0x647b83), LoadSubPanel (0x64771e), SelectTab (0x648adf), and every own virtual slot
// body are hooked to ours. Folded shared_vf_5d6cc9 (slot 13, OnCommand) is overridden on our vtable without hooking
// the shared body. Anti-tamper/XBreak helpers (0x647c7c..0x647ee4) are called via OriginalFunction and listed in
// original_calls.
class cTSWinProcOptionsPanel : public cTSWinProcUCPSubPanel,
                               public cITSWinProcOptionsPanel,
                               public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kOriginalVTable = 0xde52d0;
    static constexpr uint32_t kOriginalFaceVTable = 0xde533c;
    static constexpr uint32_t kOriginalOptionsFaceVTable = 0xde5380;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde5390;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kIidGZWin = 0x22ba0121;
    static constexpr uint32_t kUcpStateKey = 0x2daf79f6;

    // Subscribed / broadcast message ids.
    static constexpr uint32_t kMsgTabRequest = 0x0dab45a0;
    static constexpr uint32_t kMsgSaveComplete = 0xcd91ece9;
    static constexpr uint32_t kMsgModeReset = 0xed9217de;
    static constexpr uint32_t kMsgRefreshButtons = 0xee10baae;
    static constexpr uint32_t kMsgQuitSaveAction = 0xcbea26d7;
    static constexpr uint32_t kMsgQuitNoSave = 0xebf16aac;
    static constexpr uint32_t kMsgLotChanged = 0x8d338b1c;
    static constexpr uint32_t kMsgQuitToNeighborhood = 0x4beb45bb;
    static constexpr uint32_t kMsgExitGame = 0xede66b7f;
    static constexpr uint32_t kMsgResetNeighborhood = 0xacfd5984;
    static constexpr uint32_t kSaveDialogConfirmed = 0x5301814c;

    // Child window / button ids.
    static constexpr uint32_t kChildA000 = 0xa000;
    static constexpr uint32_t kChildA100 = 0xa100;
    static constexpr uint32_t kChildA200 = 0xa200;
    static constexpr uint32_t kChildA240 = 0xa240;
    static constexpr uint32_t kChildA250 = 0xa250;

    static constexpr uint32_t kBtnSave = 0xa210;
    static constexpr uint32_t kBtnSaveAndQuit = 0xa211;
    static constexpr uint32_t kBtnQuitToNeighborhood = 0xa220;
    static constexpr uint32_t kBtnExitGame = 0xa221;
    static constexpr uint32_t kBtnActionA230 = 0xa230;
    static constexpr uint32_t kBtnTab1 = 0xa241;
    static constexpr uint32_t kBtnTab2 = 0xa242;
    static constexpr uint32_t kBtnTab3 = 0xa243;
    static constexpr uint32_t kBtnTab5 = 0xa245;
    static constexpr uint32_t kBtnTab6 = 0xa246;
    static constexpr uint32_t kBtnTab7 = 0xa247;
    static constexpr uint32_t kBtnTabClose = 0xa250;

    // Tab request command ids handled by cITSWinProcUCPSubPanel slots 11 & 12.
    static constexpr uint32_t kTabCmd0 = 0xedf1556a;
    static constexpr uint32_t kTabCmd1 = 0xadf14e2d;
    static constexpr uint32_t kTabCmd2 = 0xadf15542;
    static constexpr uint32_t kTabCmd3 = 0xcdf15544;
    static constexpr uint32_t kTabCmd5 = 0xcdf15547;
    static constexpr uint32_t kTabCmd6 = 0xcdf15549;
    static constexpr uint32_t kTabCmd7 = 0x11807e92;

    static constexpr uint32_t kTab7OptionMask = 0x000124ce; // bits 2|4|8|0x40|0x80|0x400|0x2000|0x10000

    static constexpr uint32_t kStringGroupDialogs = 0x7fa7dc7c;
    static constexpr uint32_t kStringResType = 0x2026960b;
    static constexpr uint16_t kSavePromptTable = 0x99;
    static constexpr uint16_t kSavePromptEntryDefault = 0x1f;
    static constexpr uint16_t kSavePromptEntryAlt = 0x11;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnOptionsFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcOptionsPanel();                    // 0x64735b
    ~cTSWinProcOptionsPanel() noexcept override; // 0x647521 (deleting dtor 0x647652)

    cTSWinProcOptionsPanel(const cTSWinProcOptionsPanel &) = delete;
    cTSWinProcOptionsPanel &operator=(const cTSWinProcOptionsPanel &) = delete;

    // 0x647c27 (__cdecl): allocates and constructs a cTSWinProcOptionsPanel, returning its +0x14 face.
    static cITSWinProcOptionsPanel *__cdecl Create();

    // 0x647afd (__cdecl): constructs and posts standard message 0xcd91ece9 with data1 = completed.
    static void __cdecl PostSaveCompleteMessage(uint8_t completed);

    // 0x647b83 (__thiscall, ret 4): enables or disables child buttons 0xa220 and 0xa210 (flag 2).
    void SetSaveQuitButtonsEnabled(uint32_t enabled);

    // 0x64771e (__thiscall, ret 0x14): instantiates `clsid` as cIGZWinProc, loads UI script `scriptId` under
    // `parentWin`, moves its root window next to mWinA200 if present, releases script ownership, and QIs `iid` to *out.
    bool LoadSubPanel(ifaces::cIGZWin *parentWin, uint32_t scriptId, uint32_t clsid, uint32_t iid, void **out);

    // 0x648adf (__thiscall, ret 4): switches the active options tab, updates button checked states, loads the new
    // sub-panel, adjusts panel/child widths and visibility, broadcasts 0x742b6eaf, aligns children, and updates sub.
    void SelectTab(uint32_t tabId);

    // cIGZUnknown (all four faces; compiler emits +8, +20, +24 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x648764
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 / cTSWinProcUCPSubPanel overrides
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x64986b
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x64a6f5
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)

    // New primary-face virtual
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x649eef

    // cITSWinProcUCPSubPanel overrides (face +8)
    void UnidentifiedPanel4() override;                 // slot 4, 0x648a41
    void SetShown(bool shown) override;                 // slot 7, 0x6491b9
    uint32_t UnidentifiedPanel11(uint32_t id) override; // slot 11, 0x6476e1 (returns bool in al)
    void UnidentifiedPanel12(uint32_t id) override;     // slot 12, 0x64915f

    // cIGZMessageTarget2 override (face +24)
    bool DoMessage(void *message) override; // slot 3, 0x64785e

    uint32_t mActiveTab = 0;                                  // +0x1c
    uint32_t mGameModeId = 0;                                 // +0x20
    uint32_t mDefaultWidth = 0;                               // +0x24
    cRZAutoRefCount<cITSWinProcOptionsSubPanel> mActiveSub;   // +0x28
    cRZAutoRefCount<ifaces::cIGZWin> mWinA000;                // +0x2c
    cRZAutoRefCount<ifaces::cIGZWin> mWinA100;                // +0x30
    cRZAutoRefCount<ifaces::cIGZWin> mWinA200;                // +0x34
    cRZAutoRefCount<ifaces::cIGZWin> mWinA240;                // +0x38
    cRZAutoRefCount<ifaces::cIGZWin> mWinA250;                // +0x3c
    MessageIdSet mMessageIds;                                 // +0x40 (0x08 bytes, CRT allocator)
};

static_assert(sizeof(cTSWinProcOptionsPanel) == cTSWinProcOptionsPanel::kSize, "cTSWinProcOptionsPanel size");
static_assert(offsetof(cTSWinProcOptionsPanel, mActiveTab) == 0x1c, "mActiveTab offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mGameModeId) == 0x20, "mGameModeId offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mDefaultWidth) == 0x24, "mDefaultWidth offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mActiveSub) == 0x28, "mActiveSub offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mWinA000) == 0x2c, "mWinA000 offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mWinA100) == 0x30, "mWinA100 offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mWinA200) == 0x34, "mWinA200 offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mWinA240) == 0x38, "mWinA240 offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mWinA250) == 0x3c, "mWinA250 offset");
static_assert(offsetof(cTSWinProcOptionsPanel, mMessageIds) == 0x40, "mMessageIds offset");

extern "C" const uint8_t cTSWinProcOptionsPanel_Constructor; // 0x64735b
extern "C" const uint8_t cTSWinProcOptionsPanel_Destructor;  // 0x647521

extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanel_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanel_options_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanel_msg_vftable;
inline const void *cTSWinProcOptionsPanel::OwnVTable() { return &ts2_cTSWinProcOptionsPanel_vftable; }
inline const void *cTSWinProcOptionsPanel::OwnFaceVTable() { return &ts2_cTSWinProcOptionsPanel_face_vftable; }
inline const void *cTSWinProcOptionsPanel::OwnOptionsFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanel_options_vftable;
}
inline const void *cTSWinProcOptionsPanel::OwnMsgTargetVTable() { return &ts2_cTSWinProcOptionsPanel_msg_vftable; }

struct cTSWinProcOptionsPanelAdapters {
    using Self = cTSWinProcOptionsPanel;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x648764
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x647652
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64986b
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64a6f5
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x649eef
    static void __fastcall UnidentifiedPanel4(cITSWinProcUCPSubPanel *face);                           // 0x648a41
    static void __fastcall SetShown(cITSWinProcUCPSubPanel *face, void *, bool shown);                 // 0x6491b9
    static uint32_t __fastcall UnidentifiedPanel11(cITSWinProcUCPSubPanel *face, void *, uint32_t id); // 0x6476e1
    static void __fastcall UnidentifiedPanel12(cITSWinProcUCPSubPanel *face, void *, uint32_t id);     // 0x64915f
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);                 // 0x64785e
    static void __fastcall SetSaveQuitButtonsEnabled(Self *self, void *, uint32_t enabled);            // 0x647b83
    static bool __fastcall LoadSubPanel(Self *self, void *, ifaces::cIGZWin *parentWin, uint32_t scriptId,
                                        uint32_t clsid, uint32_t iid, void **out);                             // 0x64771e
    static void __fastcall SelectTab(Self *self, void *, uint32_t tabId);                              // 0x648adf
};
