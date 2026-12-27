#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZRefCount.h"
#include "ts/cTSNeighborhood.h"
#include "ui/cITSWinProcNeighborhoodUCP.h"
#include "ui/cTSWinProcNeighborhoodName.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcNeighborhood (0x28 bytes; class id 0x17f5752a; RVAs 1.18.0.187): the neighbourhood view: a window that holds
// the scene, the control panel at the bottom (cTSWinProcNeighborhoodUCP) and the bar with the name
// (cTSWinProcNeighborhoodName).
//   +0x00 cIGZWinProc (the game's vtable 0xde7bdc, 5 slots)
//   +0x04 cIGZMessageTarget2 (0xde7bf4, 4 slots; QueryInterface does not answer it)
//   +0x08 cRZRefCount (0xde7c08, 5 slots; the destructor is its slot 0)
class cTSWinProcNeighborhood : public cIGZWinProc, public cIGZMessageTarget2, public cRZRefCount {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kClassId = 0x17f5752a;
    static constexpr uint32_t kOriginalVTable = 0xde7bdc;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde7bf4;
    static constexpr uint32_t kOriginalRefCountVTable = 0xde7c08;

    enum Control : uint32_t {
        kPanelWindow = 0x4be6ed7d,
        kNameWindow = 0x4be6ed7e,
        // the choice of a neighbourhood ("Where would you like to go?"); 0x674f93 keeps it in the middle of the top
        // edge
        kChooserWindow = 0x4be6ed80,
        kSceneWindow = 0xe54550fb,
    };

    static const void *OwnVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnRefCountVTable();

    cTSWinProcNeighborhood();                    // 0x674b8d
    ~cTSWinProcNeighborhood() noexcept override; // 0x674c0a (deleting: 0x674c8d)

    static cTSWinProcNeighborhood *__cdecl Create(); // 0x67505e: the class factory; not counted

    // slot 0 (folded 0x67546f, shared with other procedures): itself for cIGZUnknown and cIGZWinProc. `ppv` is not looked
    // at first.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override { return cRZRefCount::AddRef(); }
    uint32_t Release() override { return cRZRefCount::Release(); }

    // cIGZWinProc
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x674f93
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; } // slot 4

    // cIGZMessageTarget2 (+0x04)
    bool DoMessage(void *message) override; // slot 3, 0x674ddf

    void OnAttached(ifaces::cIGZWin *window);        // 0x675096: makes the scene's window, the panel and the name bar
    void OnDetached();                               // 0x6753e7
    bool ShowDebugDisplay(ifaces::cIGZWin *window);  // 0x674cac: its window, below the main one's top left corner. True

    cRZAutoRefCount<cITSNeighborhood> mNeighborhood;       // +0x10: kept when the window goes
    uint8_t mBlue = 0;                                     // +0x14: what is behind the scene
    uint8_t mGreen = 0;                                    // +0x15
    uint8_t mRed = 0;                                      // +0x16
    cRZAutoRefCount<cITSWinProcNeighborhoodUCP> mPanel;    // +0x18
    cRZAutoRefCount<cITSWinProcNeighborhoodName> mNameBar; // +0x1c
    MessageIdSet mMessageIds;                              // +0x20

private:
    void LayOut(ifaces::cIGZWin *window);
    void MakeScene(ifaces::cIGZWin *window);
    void SetFillColor(const char *text);
};
static_assert(sizeof(cTSWinProcNeighborhood) == cTSWinProcNeighborhood::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhood, mNeighborhood) == 0x10, "layout");
static_assert(offsetof(cTSWinProcNeighborhood, mBlue) == 0x14, "layout");
static_assert(offsetof(cTSWinProcNeighborhood, mPanel) == 0x18, "layout");
static_assert(offsetof(cTSWinProcNeighborhood, mMessageIds) == 0x20, "layout");

extern "C" const uint8_t cTSWinProcNeighborhood_Constructor; // 0x674b8d
extern "C" const uint8_t cTSWinProcNeighborhood_Destructor;  // 0x674c0a

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhood_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhood_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhood_refcount_vftable;
inline const void *cTSWinProcNeighborhood::OwnVTable() { return &ts2_cTSWinProcNeighborhood_vftable; }
inline const void *cTSWinProcNeighborhood::OwnMsgTargetVTable() { return &ts2_cTSWinProcNeighborhood_msgtarget_vftable; }
inline const void *cTSWinProcNeighborhood::OwnRefCountVTable() { return &ts2_cTSWinProcNeighborhood_refcount_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhood.cpp): each runs the member qualified.
struct cTSWinProcNeighborhoodAdapters {
    using Self = cTSWinProcNeighborhood;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
