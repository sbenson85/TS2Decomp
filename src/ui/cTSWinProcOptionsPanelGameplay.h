#pragma once
#include "ui/cTSWinProcOptionsSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcOptionsPanelGameplay (iid 0x0c980b95, 3 slots): marker face at +0x28 of cTSWinProcOptionsPanelGameplay
// (game vtable 0xde58c8).
class cITSWinProcOptionsPanelGameplay : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x0c980b95;
};

// cTSWinProcOptionsPanelGameplay (0x30 bytes; RVAs 1.18.0.187): gameplay options sub-panel managing free-will
// buttons (0xcdfa287f / 0xcdfa2884), custom-content dialog (0x2fbc027e), tutorial/tips reset (0x2ef28a86),
// kissing-points codes dialog (0x719a685f), shader-gated neighborhood option group (0xab), and reset-to-defaults
// (0xaabbccdd).
//   +0x00 cTSWinProcOptionsSubPanel (vtable 0xde5828, 27 slots; +8 0xde5898; +12 0xde58b4)
//   +0x28 cITSWinProcOptionsPanelGameplay (vtable 0xde58c8, 3 slots)
//
// Standalone shape: constructor, destructor, factory, private helper OpenKissingPointsCodesDialog, and every own
// virtual slot body are hooked to ours. Folded shared_vf_6514c0 (slot 7, OnGenMessage6) and shared_vf_5d6cc9
// (slot 13, OnCommand) are overridden on our vtable without hooking the shared bodies.
class cTSWinProcOptionsPanelGameplay : public cTSWinProcOptionsSubPanel, public cITSWinProcOptionsPanelGameplay {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xde5828;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5898;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde58b4;
    static constexpr uint32_t kOriginalGameplayFaceVTable = 0xde58c8;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;

    // Game-state mode ids that lock/switch the in-lot gameplay option widgets.
    static constexpr uint32_t kModeIdA = 0x0c18059a;
    static constexpr uint32_t kModeNeighborhood = 0xabea28c7;
    static constexpr uint32_t kModeIdC = 0xcbea28f9;
    static constexpr uint32_t kModeIdD = 0xcc18134a;

    // Child control ids.
    static constexpr uint32_t kChildShaderOptionsGroup = 0xab;
    static constexpr uint32_t kChildLockedGroup = 0xedfa25b0;
    static constexpr uint32_t kChildActiveGroup = 0xedfa259b;
    static constexpr uint32_t kBtnDisabledWhenUnlocked = 0x0dfa25c6;
    static constexpr uint32_t kBtnEnabledWhenUnlocked = 0x2dfa25d9;
    static constexpr uint32_t kBtnResetGameTips = 0x2ef28a86;
    static constexpr uint32_t kBtnCustomContentDialog = 0x2fbc027e;
    static constexpr uint32_t kBtnKissingPointsCodes = 0x719a685f;
    static constexpr uint32_t kBtnResetDefaults = 0xaabbccdd;
    static constexpr uint32_t kBtnFreeWillOn = 0xcdfa287f;
    static constexpr uint32_t kBtnFreeWillOff = 0xcdfa2884;

    static constexpr uint32_t kOptionBitNeighborhoodDecor = 0x80;
    static constexpr uint32_t kIidGZWin = 0x22ba0121;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnGameplayFaceVTable();

    cTSWinProcOptionsPanelGameplay();                    // 0x650bd2
    ~cTSWinProcOptionsPanelGameplay() noexcept override; // 0x650c1d (deleting dtor 0x650c6e)

    cTSWinProcOptionsPanelGameplay(const cTSWinProcOptionsPanelGameplay &) = delete;
    cTSWinProcOptionsPanelGameplay &operator=(const cTSWinProcOptionsPanelGameplay &) = delete;

    // 0x650c8d (__cdecl): allocates and constructs a cTSWinProcOptionsPanelGameplay, returning its +0x28 face.
    static cITSWinProcOptionsPanelGameplay *__cdecl Create();

    // 0x651162 (__cdecl): acquires the UI service manager, fetches the kissing-points codes dialog from the
    // dialog manager (slot 23), and shows it modal.
    static void __cdecl OpenKissingPointsCodesDialog();

    // cIGZUnknown (all four faces; compiler emits +8, +12, +40 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x650cd0
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 / cTSWinProcOptionsSubPanel overrides
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6511db
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6514c0)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)

    // New primary-face virtuals
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x651388
    virtual void ResetDefaults();                                                // slot 26, 0x650e0d

    // cITSWinProcOptionsSubPanel override (face +8)
    void Update() override; // slot 3, 0x650d25

    cRZAutoRefCount<ifaces::cIGZWin> mPanelWindow; // +0x2c
};

static_assert(sizeof(cTSWinProcOptionsPanelGameplay) == cTSWinProcOptionsPanelGameplay::kSize,
              "cTSWinProcOptionsPanelGameplay size");
static_assert(offsetof(cTSWinProcOptionsPanelGameplay, mPanelWindow) == 0x2c, "mPanelWindow offset");

extern "C" const uint8_t cTSWinProcOptionsPanelGameplay_Constructor; // 0x650bd2
extern "C" const uint8_t cTSWinProcOptionsPanelGameplay_Destructor;  // 0x650c1d

extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelGameplay_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelGameplay_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelGameplay_msg_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelGameplay_gameplay_vftable;
inline const void *cTSWinProcOptionsPanelGameplay::OwnVTable() { return &ts2_cTSWinProcOptionsPanelGameplay_vftable; }
inline const void *cTSWinProcOptionsPanelGameplay::OwnFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelGameplay_face_vftable;
}
inline const void *cTSWinProcOptionsPanelGameplay::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcOptionsPanelGameplay_msg_vftable;
}
inline const void *cTSWinProcOptionsPanelGameplay::OwnGameplayFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelGameplay_gameplay_vftable;
}

struct cTSWinProcOptionsPanelGameplayAdapters {
    using Self = cTSWinProcOptionsPanelGameplay;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x650cd0
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x650c6e
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x6511db
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x651388
    static void __fastcall ResetDefaults(Self *self);                                                  // 0x650e0d
    static void __fastcall Update(cITSWinProcOptionsSubPanel *face);                                   // 0x650d25
};
