#pragma once
#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcCASSimChooser.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cITSUIBridge;
class cRZUnknownList;
// cTSWinProcCASSimChooser (0x30 bytes, class id 0x6d00efcd; RVAs are 1.18.0.187): the column of the family's Sims in
// Create-a-Sim, between a top and a bottom piece: a head for each Sim, and, while the family has room, a plus above them.
//   +0x00 cRZWinProc4 (game vtable 0xde0e4c, 26 slots)
//   +0x08 cITSWinProcCASSimChooser (game vtable 0xde0eb8, 12 slots)
class cTSWinProcCASSimChooser : public cRZWinProc4, public cITSWinProcCASSimChooser {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kClassId = 0x6d00efcd;
    static constexpr uint32_t kOriginalVTable = 0xde0e4c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde0eb8;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    // The window of a Sim, and the procedure in it.
    struct HeadCell {
        cRZAutoRefCount<cIGZScriptableControlSet> mControls;  // +0x0
        cRZAutoRefCount<cITSWinProcCASSimChooserHead> mHead;  // +0x4
    };

    cTSWinProcCASSimChooser();                    // 0x606888
    ~cTSWinProcCASSimChooser() noexcept override; // 0x6069f7 (deleting destructor 0x606b27)
    cTSWinProcCASSimChooser(const cTSWinProcCASSimChooser &) = delete;
    cTSWinProcCASSimChooser &operator=(const cTSWinProcCASSimChooser &) = delete;

    static cITSWinProcCASSimChooser *__cdecl Create(); // 0x606c95: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x606d8f
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x607abf
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x608201
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x60817f
    // Slot 25, 0x6074d5. It keeps the GUID and closes the heads' menus; no head is picked by it.
    virtual void SelectSim(uint32_t guid);

    // cITSWinProcCASSimChooser (+0x08)
    bool HasOthers() override { return false; }                      // slot 3 (folded 0x147480)
    void Show() override;                                            // slot 4, 0x6079da
    void Hide() override;                                            // slot 5, 0x606d1b
    void Layout() override;                                          // slot 6, 0x607376
    void Update() override;                                          // slot 7, 0x606e44
    void SetAnchor(ifaces::cIGZWin *anchor) override { mAnchor = anchor; } // slot 8 (folded 0x607543; eax-ignored: void)
    bool AttachTo(ifaces::cIGZWin *) override { return false; }      // slot 9 (folded 0x18a7a0)
    bool Detach() override { return false; }                         // slot 10 (folded 0x147480)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }  // slot 11 (folded 0x149d00)

    std::list<HeadCell> mHeads;               // +0x0c: from the top
    uint32_t mFrameHeight = 0;                // +0x14: of the top and bottom pieces. DEVIATION(init): 0x606888 leaves it
    uint32_t mSelectedGuid = 0;               // +0x18
    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x1c
    cRZAutoRefCount<ifaces::cIGZWin> mAnchor; // +0x20
    cRZAutoRefCount<ifaces::cIGZWin> mTop;    // +0x24
    cRZAutoRefCount<ifaces::cIGZWin> mMiddle; // +0x28: as high as the other two leave room for
    cRZAutoRefCount<ifaces::cIGZWin> mBottom; // +0x2c

private:
    void ShowFamily(cITSUIBridge &bridge);
    void SetHeadCount(uint32_t count);
    void AddHead();
};

static_assert(sizeof(cTSWinProcCASSimChooser) == cTSWinProcCASSimChooser::kSize, "size");
static_assert(sizeof(cTSWinProcCASSimChooser::HeadCell) == 8, "layout");
static_assert(offsetof(cTSWinProcCASSimChooser, mHeads) == 0x0c &&
                  offsetof(cTSWinProcCASSimChooser, mFrameHeight) == 0x14 &&
                  offsetof(cTSWinProcCASSimChooser, mSelectedGuid) == 0x18 &&
                  offsetof(cTSWinProcCASSimChooser, mWindow) == 0x1c && offsetof(cTSWinProcCASSimChooser, mAnchor) == 0x20 &&
                  offsetof(cTSWinProcCASSimChooser, mTop) == 0x24 && offsetof(cTSWinProcCASSimChooser, mMiddle) == 0x28 &&
                  offsetof(cTSWinProcCASSimChooser, mBottom) == 0x2c,
              "layout");

extern "C" const uint8_t cTSWinProcCASSimChooser_Constructor; // 0x606888
extern "C" const uint8_t cTSWinProcCASSimChooser_Destructor;  // 0x6069f7
extern "C" const OwnedVTable ts2_cTSWinProcCASSimChooser_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCASSimChooser_face_vftable;
inline const void *cTSWinProcCASSimChooser::OwnVTable() { return &ts2_cTSWinProcCASSimChooser_vftable; }
inline const void *cTSWinProcCASSimChooser::OwnFaceVTable() { return &ts2_cTSWinProcCASSimChooser_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcCASSimChooser.cpp).
struct cTSWinProcCASSimChooserAdapters {
    using Self = cTSWinProcCASSimChooser;
    using Face = cITSWinProcCASSimChooser;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall SelectSim(Self *self, void *, uint32_t guid);
    static void __fastcall Show(Face *face);
    static void __fastcall Hide(Face *face);
    static void __fastcall Layout(Face *face);
    static void __fastcall Update(Self *self); // slot 7 jumps here (0x606e3c) with the object, not the face
    // 0x6069a8: the destructor of any pair of counted references (the body is folded with other lists' elements).
    static void __fastcall DestroyHeadCell(Self::HeadCell *cell);
};
