#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

// The control panel's menu of the four wall views. RVAs are 1.18.0.187.

class cITSWinProcWallChooser : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4cbf3459;

    // slot 3: runs the menu; whether a view was picked. False too while the menu is open or without its window.
    virtual bool ChooseView() = 0;
};

// cTSWinProcWallChooser (0x10 bytes; made by the control panel, 0x6731a0): a button for each wall view, of which the
// current one is on. A click on one sets the main toolbar's view and closes the menu; so does a click anywhere else, with
// the view as it was.
//   +0x00 cRZWinProc4 (game vtable 0xde7afc, 26 slots)
//   +0x08 cITSWinProcWallChooser (game vtable 0xde7b68, 4 slots)
class cTSWinProcWallChooser : public cRZWinProc4, public cITSWinProcWallChooser {
public:
    static constexpr uint32_t kSize = 0x10;
    static constexpr uint32_t kOriginalVTable = 0xde7afc;
    static constexpr uint32_t kOriginalFaceVTable = 0xde7b68;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcWallChooser();                    // 0x671d27
    ~cTSWinProcWallChooser() noexcept override; // 0x671ef1 (deleting destructor 0x671f9f)
    cTSWinProcWallChooser(const cTSWinProcWallChooser &) = delete;
    cTSWinProcWallChooser &operator=(const cTSWinProcWallChooser &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x672ada
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x67255c
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x673855
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7 (folded 0x674378)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d6cc9)
    bool OnMouseDown(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override; // slot 17, 0x6747a9
    bool OnMouseDownR(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override; // slot 18, 0x6747a9 too
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);     // slot 25, 0x673c74

    // cITSWinProcWallChooser (+0x08)
    bool ChooseView() override; // slot 3, 0x672d65

    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x0c

private:
    void Close(bool picked);
};

static_assert(sizeof(cTSWinProcWallChooser) == cTSWinProcWallChooser::kSize, "size");
static_assert(offsetof(cTSWinProcWallChooser, mWindow) == 0x0c, "layout");

extern "C" const uint8_t cTSWinProcWallChooser_Constructor; // 0x671d27
extern "C" const uint8_t cTSWinProcWallChooser_Destructor;  // 0x671ef1
extern "C" const OwnedVTable ts2_cTSWinProcWallChooser_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWallChooser_face_vftable;
inline const void *cTSWinProcWallChooser::OwnVTable() { return &ts2_cTSWinProcWallChooser_vftable; }
inline const void *cTSWinProcWallChooser::OwnFaceVTable() { return &ts2_cTSWinProcWallChooser_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcWallChooser.cpp).
struct cTSWinProcWallChooserAdapters {
    using Self = cTSWinProcWallChooser;
    using Face = cITSWinProcWallChooser;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnMouseDown(Self *self, void *, Window *window, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall ChooseView(Face *face);
};
