#pragma once
#include "ui/cTSWinProcOptionsSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcOptionsPanelHouse (iid 0xecc70aa2, 3 slots): marker face at +0x28 of cTSWinProcOptionsPanelHouse
// (game vtable 0xde59c8).
class cITSWinProcOptionsPanelHouse : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xecc70aa2;
};

// cTSWinProcOptionsPanelHouse (0x30 bytes; RVAs 1.18.0.187): house/lot options sub-panel controlling free-will
// (buttons 0x11/0x12) and object errors / sim option 0x2a (buttons 0x21/0x22) on cITSSimSystem, plus reset-to-defaults (0xaabbccdd).
//   +0x00 cTSWinProcOptionsSubPanel (vtable 0xde5924, 28 slots; +8 0xde5998; +12 0xde59b4)
//   +0x28 cITSWinProcOptionsPanelHouse (vtable 0xde59c8, 3 slots)
//
// Standalone shape: constructor, destructor, factory, and every own virtual slot body are hooked to ours.
// Folded shared_vf_6514c0 (slot 7, OnGenMessage6) and shared_vf_5d6cc9 (slot 13, OnCommand) are overridden on
// our vtable without hooking the shared bodies.
class cTSWinProcOptionsPanelHouse : public cTSWinProcOptionsSubPanel, public cITSWinProcOptionsPanelHouse {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xde5924;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5998;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde59b4;
    static constexpr uint32_t kOriginalHouseFaceVTable = 0xde59c8;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kBtnFreeWillOn = 0x11;
    static constexpr uint32_t kBtnFreeWillOff = 0x12;
    static constexpr uint32_t kBtnObjectErrorsOn = 0x21;
    static constexpr uint32_t kBtnObjectErrorsOff = 0x22;
    static constexpr uint32_t kBtnResetDefaults = 0xaabbccdd;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnHouseFaceVTable();

    cTSWinProcOptionsPanelHouse();                    // 0x6514e0
    ~cTSWinProcOptionsPanelHouse() noexcept override; // 0x65152b (deleting dtor 0x65157c)

    cTSWinProcOptionsPanelHouse(const cTSWinProcOptionsPanelHouse &) = delete;
    cTSWinProcOptionsPanelHouse &operator=(const cTSWinProcOptionsPanelHouse &) = delete;

    // 0x65159b (__cdecl): allocates and constructs a cTSWinProcOptionsPanelHouse, returning its +0x28 face.
    static cITSWinProcOptionsPanelHouse *__cdecl Create();

    // cIGZUnknown (all four faces; compiler emits +8, +12, +40 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6515de
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 / cTSWinProcOptionsSubPanel overrides
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x651795
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6514c0)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)

    // New primary-face virtuals
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6517b7
    virtual void SelectRadioButton(uint32_t controlId);                          // slot 26, 0x6516be
    virtual void ResetDefaults();                                                // slot 27, 0x651693

    // cITSWinProcOptionsSubPanel override (face +8)
    void Update() override; // slot 3, 0x651633

    cRZAutoRefCount<ifaces::cIGZWin> mPanelWindow; // +0x2c
};

static_assert(sizeof(cTSWinProcOptionsPanelHouse) == cTSWinProcOptionsPanelHouse::kSize,
              "cTSWinProcOptionsPanelHouse size");
static_assert(offsetof(cTSWinProcOptionsPanelHouse, mPanelWindow) == 0x2c, "mPanelWindow offset");

extern "C" const uint8_t cTSWinProcOptionsPanelHouse_Constructor; // 0x6514e0
extern "C" const uint8_t cTSWinProcOptionsPanelHouse_Destructor;  // 0x65152b

extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelHouse_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelHouse_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelHouse_msg_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelHouse_house_vftable;
inline const void *cTSWinProcOptionsPanelHouse::OwnVTable() { return &ts2_cTSWinProcOptionsPanelHouse_vftable; }
inline const void *cTSWinProcOptionsPanelHouse::OwnFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelHouse_face_vftable;
}
inline const void *cTSWinProcOptionsPanelHouse::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcOptionsPanelHouse_msg_vftable;
}
inline const void *cTSWinProcOptionsPanelHouse::OwnHouseFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelHouse_house_vftable;
}

struct cTSWinProcOptionsPanelHouseAdapters {
    using Self = cTSWinProcOptionsPanelHouse;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x6515de
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x65157c
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x651795
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x6517b7
    static void __fastcall SelectRadioButton(Self *self, void *, uint32_t controlId);                  // 0x6516be
    static void __fastcall ResetDefaults(Self *self);                                                  // 0x651693
    static void __fastcall Update(cITSWinProcOptionsSubPanel *face);                                   // 0x651633
};
