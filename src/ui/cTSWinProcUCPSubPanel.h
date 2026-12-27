#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cITSPerson;

// cITSWinProcUCPSubPanel (iid 0xcbb39432, 16 slots): what the user control panel asks of a sub-panel's window procedure
// (the motives, build, buy, sell, options, job, pet-career, personality and rewards panels derive from it).
class cITSWinProcUCPSubPanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcbb39432;

    virtual void UnidentifiedPanel3() = 0;              // slot 3 (shared nop)
    virtual void UnidentifiedPanel4() = 0;              // slot 4 (shared nop)
    virtual void UnidentifiedPanel5() = 0;              // slot 5 (shared nop)
    virtual RZUnknownSlot *SetFirst(void *object) = 0;  // slot 6: the first held object
    virtual void SetShown(bool shown) = 0;              // slot 7, 0x672d26
    virtual bool IsShown() = 0;                         // slot 8, 0x6729ec
    virtual void UnidentifiedPanel9(uint32_t) = 0;      // slot 9 (shared nop, ret 4)
    // slot 10 (shared nop, ret 4): whether the wants and fears are shown beside it
    virtual void SetWantsShown(uint32_t) = 0;
    virtual uint32_t UnidentifiedPanel11(uint32_t) = 0; // slot 11 (0x18a7a0, ret 4): 0
    virtual void UnidentifiedPanel12(uint32_t) = 0;     // slot 12 (shared nop, ret 4)
    virtual void UnidentifiedPanel13(cITSPerson *) = 0; // slot 13 (shared nop, ret 4): the selected Sim
    virtual RZUnknownSlot *SetSecond(void *window) = 0; // slot 14: the panel's window
    virtual void *GetSecond() = 0;                      // slot 15 (0x46390): the window
};

// cTSWinProcUCPSubPanel (0x14 bytes; RVAs 1.18.0.187): cRZWinProc4 (game vtable 0xde799c) and cITSWinProcUCPSubPanel
// (0xde7a04 at +8). The base of the user control panel's sub-panels.
//   +0xc  mFirst: a held object (counted), set with SetFirst; slot 7 forgets it
//   +0x10 mSecond: the panel's window (counted), set with SetSecond or kept by slot 6; slot 7 forgets it
//
// A real class: the constructor, the destructor body and the slot bodies are hooked to ours (the nine game-built
// sub-panels call them); the deleting destructor (0x671f80) is the base vtable's only and is trapped. The face's
// QueryInterface stays the hook in rz/QueryInterfaces.h.
class cTSWinProcUCPSubPanel : public cRZWinProc4, public cITSWinProcUCPSubPanel {
public:
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kOriginalVTable = 0xde799c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde7a04;
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcUCPSubPanel();           // 0x671ce6
    ~cTSWinProcUCPSubPanel() override; // 0x671e9b: lets go of both, then cRZWinProc4's

    cTSWinProcUCPSubPanel(const cTSWinProcUCPSubPanel &) = delete;
    cTSWinProcUCPSubPanel &operator=(const cTSWinProcUCPSubPanel &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (0x672a95 for the face)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x67382b (ret 8)
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x67434e (ret 8)

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel3() override {}
    void UnidentifiedPanel4() override {}
    void UnidentifiedPanel5() override {}
    RZUnknownSlot *SetFirst(void *object) override { return mFirst.Assign(object); }
    // 0x672d26 (ret 4): shows or hides the window (when there is one); showing runs slot 4, and slot 9 runs last.
    void SetShown(bool shown) override;
    bool IsShown() override; // 0x6729ec: the window is visible
    void UnidentifiedPanel9(uint32_t) override {}
    void SetWantsShown(uint32_t) override {}
    uint32_t UnidentifiedPanel11(uint32_t) override { return 0; }
    void UnidentifiedPanel12(uint32_t) override {}
    void UnidentifiedPanel13(cITSPerson *) override {}
    RZUnknownSlot *SetSecond(void *window) override { return mSecond.Assign(window); }
    void *GetSecond() override { return mSecond.mObject; }

    RZUnknownSlot mFirst;  // +0xc
    RZUnknownSlot mSecond; // +0x10
};
static_assert(sizeof(cTSWinProcUCPSubPanel) == cTSWinProcUCPSubPanel::kSize, "layout");
static_assert(offsetof(cTSWinProcUCPSubPanel, mFirst) == 0xc, "layout");
static_assert(offsetof(cTSWinProcUCPSubPanel, mSecond) == 0x10, "layout");

extern "C" const uint8_t cTSWinProcUCPSubPanel_Constructor; // 0x671ce6
extern "C" const uint8_t cTSWinProcUCPSubPanel_Destructor;  // 0x671e9b

extern "C" const OwnedVTable ts2_cTSWinProcUCPSubPanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcUCPSubPanel_face_vftable;
inline const void *cTSWinProcUCPSubPanel::OwnVTable() { return &ts2_cTSWinProcUCPSubPanel_vftable; }
inline const void *cTSWinProcUCPSubPanel::OwnFaceVTable() { return &ts2_cTSWinProcUCPSubPanel_face_vftable; }

// The game's slot RVAs: `this` in ecx (the face's address for the face bodies), each running the member qualified.
struct cTSWinProcUCPSubPanelAdapters {
    using Self = cTSWinProcUCPSubPanel;
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x67382b
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x67434e
    static void __fastcall SetShown(cITSWinProcUCPSubPanel *face, void *, bool shown);                         // 0x672d26
    static bool __fastcall IsShown(cITSWinProcUCPSubPanel *face);                                              // 0x6729ec
};
