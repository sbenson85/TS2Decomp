#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcOptionGroup.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cIGZWin;
} // namespace ifaces

// cITSWinProcOptionsSubPanel (iid 0x6c9a93a2, 6 slots): face at +8 of cTSWinProcOptionsSubPanel (game vtable 0xde5428).
class cITSWinProcOptionsSubPanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x6c9a93a2;

    virtual void Update() = 0;               // slot 3, 0x648aab
    virtual void SetShown(bool shown) = 0;   // slot 4, 0x6491e0
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 5 (folded 0x149d00)
};

// cTSWinProcOptionsSubPanel (0x28 bytes; RVAs 1.18.0.187): base window procedure for the options sub-panels
// (camera, gameplay, house, sound, performance, game tips, credits). Manages the sub-panel's window (+0x1c),
// subscribed message ids (+0x20), and child option-group winprocs (+0x10, attached to children 0xa0, 0xa1, ...).
//   +0x00 cRZWinProc4 (vtable 0xde53c0, 25 slots)
//   +0x08 cITSWinProcOptionsSubPanel (vtable 0xde5428, 6 slots)
//   +0x0c cIGZMessageTarget2 (vtable 0xde5444, 4 slots)
//
// Standalone shape: constructor, destructor, deleting destructor, RegisterOptionGroups, and every own virtual
// slot body are hooked to ours. QueryInterface (0x6487b9) stays hooked in src/hook/tables/QueryInterfaces.cpp
// and is implemented identically on our vtables.
class cTSWinProcOptionsSubPanel : public cRZWinProc4,
                                  public cITSWinProcOptionsSubPanel,
                                  public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xde53c0;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5428;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde5444;

    static constexpr uint32_t kFirstOptionGroupChildId = 0xa0;
    static constexpr uint32_t kOptionGroupClassId = 0xac991e34;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcOptionsSubPanel();                    // 0x64740d
    ~cTSWinProcOptionsSubPanel() noexcept override; // 0x6475d9 (deleting dtor 0x647671)

    cTSWinProcOptionsSubPanel(const cTSWinProcOptionsSubPanel &) = delete;
    cTSWinProcOptionsSubPanel &operator=(const cTSWinProcOptionsSubPanel &) = delete;

    // cIGZUnknown (all three faces; compiler emits +8 and +12 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6487b9
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x649c59
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x64a74a

    // cITSWinProcOptionsSubPanel (face +8)
    void Update() override;              // slot 3, 0x648aab
    void SetShown(bool shown) override;  // slot 4, 0x6491e0
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 5, folded 0x149d00

    // cIGZMessageTarget2 (face +12)
    bool DoMessage(void *) override { return false; } // slot 3, folded 0x18a7a0

    // 0x6485e4 (__thiscall): walks child windows 0xa0, 0xa1, ... for cIGZWinProcHost, instantiates
    // cTSWinProcOptionGroup via GZCOM, attaches it as the child's winproc, and appends it to mOptionGroups.
    void RegisterOptionGroups();

    std::vector<cRZAutoRefCount<cITSWinProcOptionGroup>> mOptionGroups; // +0x10 (0x0c bytes, CRT allocator)
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                           // +0x1c
    MessageIdSet mMessageIds;                                           // +0x20 (0x08 bytes, CRT allocator)
};

static_assert(sizeof(cTSWinProcOptionsSubPanel) == cTSWinProcOptionsSubPanel::kSize,
              "cTSWinProcOptionsSubPanel size");
static_assert(offsetof(cTSWinProcOptionsSubPanel, mOptionGroups) == 0x10, "mOptionGroups offset");
static_assert(offsetof(cTSWinProcOptionsSubPanel, mWindow) == 0x1c, "mWindow offset");
static_assert(offsetof(cTSWinProcOptionsSubPanel, mMessageIds) == 0x20, "mMessageIds offset");

extern "C" const uint8_t cTSWinProcOptionsSubPanel_Constructor; // 0x64740d
extern "C" const uint8_t cTSWinProcOptionsSubPanel_Destructor;  // 0x6475d9

extern "C" const OwnedVTable ts2_cTSWinProcOptionsSubPanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsSubPanel_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsSubPanel_msg_vftable;
inline const void *cTSWinProcOptionsSubPanel::OwnVTable() { return &ts2_cTSWinProcOptionsSubPanel_vftable; }
inline const void *cTSWinProcOptionsSubPanel::OwnFaceVTable() { return &ts2_cTSWinProcOptionsSubPanel_face_vftable; }
inline const void *cTSWinProcOptionsSubPanel::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcOptionsSubPanel_msg_vftable;
}

struct cTSWinProcOptionsSubPanelAdapters {
    using Self = cTSWinProcOptionsSubPanel;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x647671
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x649c59
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x64a74a
    static void __fastcall Update(cITSWinProcOptionsSubPanel *face);                                   // 0x648aab
    static void __fastcall SetShown(cITSWinProcOptionsSubPanel *face, void *, bool shown);             // 0x6491e0
    static void __fastcall RegisterOptionGroups(Self *self);                                           // 0x6485e4
};
